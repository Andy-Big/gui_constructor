// GuProjectMemory.cpp : расчёт сводки памяти МК по модели проекта.
//
// Отбор используемых шрифтов и изображений повторяет правила экспорта
// (GuExport.cpp/GuExportImages.cpp), чтобы сводка совпадала с generated-набором.
// Изображения кодируются в cimg встроенным кодировщиком (E6) — размер cimg
// зависит от RLE-сжатия растра, поэтому по исходному файлу его не получить.

#include "stdafx.h"
#include "GuProjectMemory.h"
#include "GuExportInternal.h"
#include "../model/GuProject.h"
#include "../model/GuElement.h"
#include "../model/GuScreen.h"
#include "../model/GuPrimitive.h"
#include "../model/GuResources.h"
#include "../model/GuLcdUiFont.h"
#include "../model/GuElementBgBmp.h"
#include "cimg/GuCimgEncoder.h"

#include <vector>

namespace
{

// Размеры структур tgui на 32-битном МК (Cortex-M, указатель 4 байта).
static const size_t kPointerBytes = 4;			// указатель TG_SCREEN*/TG_BUTTON*/char*
static const size_t kLcdUiFontBytes = 12;		// LCDUI_FONT: 2 указателя + height + symCount
static const size_t kTgScreenBytes = 36;		// TG_SCREEN
static const size_t kTgButtonBytes = 104;		// TG_BUTTON
static const size_t kPrimitiveBytes = 32;		// TguiGeneratedPrimitive

// Оценка размера кода generated-функций по эталонной сборке IAR Debug
// (Cortex-M4, laser_z_v1): калибровка по .map-файлу прошивки.
static const size_t kCodeConfigBytes = 122;			// TGUI_ApplyGeneratedConfig
static const size_t kCodeDecorBytes = 818;			// TGUI_GeneratedDrawDecor
static const size_t kCodeInitPerScreen = 30;		// оболочка _tgui_Generated_<Screen>Init
static const size_t kCodeInitPerButton = 330;		// блок инициализации одной кнопки
static const size_t kCodeScreenPaint = 236;			// _tgui_<Screen>ScreenPaint
static const size_t kCodeInitGeneratedPerScreen = 14;	// вызов в TGUI_InitGenerated
static const size_t kCodeStub = 20;					// заглушка пользовательской функции

// Число байт UTF-8 в строке модели (CString — UTF-16).
// text — строка модели; возвращает 0 для пустой строки.
static size_t Utf8Bytes(const CString& text)
{
	if (text.IsEmpty())
		return 0;
	const int bytes = ::WideCharToMultiByte(CP_UTF8, 0, text, text.GetLength(),
		NULL, 0, NULL, NULL);
	return (bytes > 0) ? (size_t)bytes : 0;
}

// Учесть строковый литерал в ПЗУ: UTF-8 байты + завершающий ноль.
// Пустая строка в generated печатается как NULL и места в ПЗУ не занимает.
// text — текст; count — счётчик строк; bytes — накопитель байт ПЗУ.
static void AddStringLiteral(const CString& text, size_t& count, size_t& bytes)
{
	if (text.IsEmpty())
		return;
	++count;
	bytes += Utf8Bytes(text) + 1;
}

// Добавить индекс IMAGE в список используемых без повторов.
// list — список индексов таблицы IMAGE; index — индекс (kGuImageNone игнорируется).
static void AddImageIndex(std::vector<size_t>& list, UINT16 index)
{
	if (index == kGuImageNone)
		return;
	const size_t value = (size_t)index;
	for (size_t i = 0; i < list.size(); ++i)
	{
		if (list[i] == value)
			return;
	}
	list.push_back(value);
}

// Добавить имя пользовательской функции в список без повторов.
// Имена C регистрозависимы; пустые имена не учитываются.
// list — накопитель имён; name — имя функции.
static void AddCustomFuncName(std::vector<CString>& list, const CString& name)
{
	if (name.IsEmpty())
		return;
	for (size_t i = 0; i < list.size(); ++i)
	{
		if (list[i] == name)
			return;
	}
	list.push_back(name);
}

} // namespace

// Оценить память МК для текущего проекта (см. GuProjectMemory.h).
GuProjectMemorySummary GuComputeProjectMemory(const GuProject& project)
{
	GuProjectMemorySummary summary;
	const GuProjectResources& res = project.GetResources();
	const size_t screenCount = project.GetScreenCount();
	summary.m_screenCount = screenCount;

	// --- Шрифты: тот же отбор используемых, что выполняет экспорт ---
	// GuExportContext решает каскад «элемент → экран → TG_CONFIG → первый»
	// и отбрасывает шрифты с пустым растром/неверным именем.
	{
		GuExportReport report;
		GuExportContext ctx(project, report, CString());
		ctx.BuildFontTable();
		ctx.CollectUsedFonts();
		for (size_t i = 0; i < ctx.m_fonts.size(); ++i)
		{
			if (!ctx.m_fonts[i].m_used)
				continue;
			const GuFontResource* font = res.GetFont(ctx.m_fonts[i].m_index);
			if (font == NULL)
				continue;
			++summary.m_fontCount;
			// Структура LCDUI_FONT в generated не const: занимает ОЗУ, а её
			// начальные значения (width/data/height/symCount) — ещё и ПЗУ.
			summary.m_fonts.m_ramBytes += kLcdUiFontBytes;
			summary.m_fonts.m_flashBytes += kLcdUiFontBytes;
			// Таблица ширин (UINT16 × symCount) и упакованные глифы data[].
			summary.m_fonts.m_flashBytes += (size_t)font->GetSymCount() * sizeof(UINT16)
				+ font->GetDataBytes();
		}
	}

	// --- Обход экранов: декор, строки, ссылки на IMAGE, списки и код ---
	std::vector<size_t> usedImages;			// индексы IMAGE, попавшие в generated
	std::vector<CString> customFuncNames;	// уникальные пользовательские функции
	size_t screenButtonsRam = 0;			// память массивов TG_BUTTON, байт
	size_t paintScreenCount = 0;			// экранов с собственной paint-функцией

	for (size_t s = 0; s < screenCount; ++s)
	{
		const GuScreen* scr = project.GetScreen(s);
		if (scr == NULL)
			continue;

		// TG_SCREEN экрана всегда определён в per-screen .cpp.
		screenButtonsRam += kTgScreenBytes;
		if (scr->RequiresGeneratedPaint())
			++paintScreenCount;

		// Пользовательские обработчики экрана: декорная paint-функция
		// генерируется в <screen>.cpp и заглушки не получает.
		if (scr->GetCallPaintKind() == GuScreenFunc_Custom && !scr->RequiresGeneratedPaint())
			AddCustomFuncName(customFuncNames, scr->GetCustomCallPaintName());
		if (scr->GetCallProcessKind() == GuScreenFunc_Custom)
			AddCustomFuncName(customFuncNames, scr->GetCustomCallProcessName());

		// Массив TG_BUTTON[...] при 0 кнопок имеет размер 1 (ограничение C++),
		// поэтому пустой экран всё равно занимает один TG_BUTTON в ОЗУ.
		size_t screenElementCount = 0;

		for (size_t e = 0; e < scr->GetElementCount(); ++e)
		{
			const GuElement* elem = scr->GetElement(e);
			if (elem == NULL)
				continue;
			++summary.m_elementCount;
			++screenElementCount;
			screenButtonsRam += kTgButtonBytes;

			// Фоны кнопки по состояниям — ссылки на IMAGE (как в preflight).
			AddImageIndex(usedImages, elem->GetBgImageEnIndex());
			AddImageIndex(usedImages, elem->GetBgImagePressIndex());
			AddImageIndex(usedImages, elem->GetBgImageDisIndex());
			AddImageIndex(usedImages, elem->GetBgImageActIndex());

			// Подпись кнопки: строковый литерал в .rodata (если не пусто).
			AddStringLiteral(elem->GetTextUtf8(), summary.m_stringCount,
				summary.m_decor.m_flashBytes);

			if (elem->GetCallPaint() == GuElementFunc_Custom)
				AddCustomFuncName(customFuncNames, elem->GetCustomCallPaintName());
			if (elem->GetCallProcess() == GuElementFunc_Custom)
				AddCustomFuncName(customFuncNames, elem->GetCustomCallProcessName());
			if (elem->GetCallPress() == GuElementFunc_Custom)
				AddCustomFuncName(customFuncNames, elem->GetCustomCallPressName());
			if (elem->GetCallLongpress() == GuElementFunc_Custom)
				AddCustomFuncName(customFuncNames, elem->GetCustomCallLongpressName());
		}
		if (screenElementCount == 0)
			screenButtonsRam += kTgButtonBytes;	// массив из одного элемента

		// Декоративные примитивы фона и ссылки на изображения из них.
		for (size_t p = 0; p < scr->GetPrimitiveCount(); ++p)
		{
			const GuPrimitive* prim = scr->GetPrimitive(p);
			if (prim == NULL)
				continue;
			++summary.m_primitiveCount;
			summary.m_decor.m_flashBytes += kPrimitiveBytes;
			if (prim->kind == GuPrim_Image)
				AddImageIndex(usedImages, prim->imageIndex);
			else if (prim->kind == GuPrim_Text)
				AddStringLiteral(prim->text, summary.m_stringCount,
					summary.m_decor.m_flashBytes);
		}

		// Фон экрана: ссылка на IMAGE (как в preflight).
		if (scr->GetBgImageIndex() != kGuImageNone)
			AddImageIndex(usedImages, scr->GetBgImageIndex());
	}

	// --- Изображения: считаем закодированный cimg, как при экспорте ---
	for (size_t i = 0; i < usedImages.size(); ++i)
	{
		const GuImageResource* image = res.GetImage(usedImages[i]);
		if (image == NULL)
			continue;	// ссылка вне таблицы IMAGE — ошибка preflight
		++summary.m_imageCount;

		GuElementBgBmp bmp;
		std::vector<BYTE> cimg;
		CString encodeError;
		if (bmp.LoadFromBytes(image->m_bytes)
			&& GuCimgEncodeRgb565(bmp.GetPixels(), (UINT)bmp.GetWidth(),
				(UINT)bmp.GetHeight(), cimg, encodeError))
		{
			// Массивы cimg в images/<name>.cpp теперь const → только ПЗУ.
			summary.m_images.m_flashBytes += cimg.size();
		}
		else
		{
			// Изображение не кодируется (экспорт тоже остановился бы); для
			// оценки берём исходные байты, чтобы не занижать ПЗУ молча.
			++summary.m_imageEstimateFails;
			summary.m_images.m_flashBytes += image->m_bytes.size();
		}
	}

	// --- Списки tgui_elements: массивы указателей в .data ---
	// Размер массива при пустом списке равен 1 (как в WriteElementsCpp).
	const size_t screenEntries = (screenCount > 0) ? screenCount : 1;
	const size_t elementEntries = (summary.m_elementCount > 0) ? summary.m_elementCount : 1;
	const size_t listBytes = (screenEntries + elementEntries) * kPointerBytes;
	summary.m_lists.m_ramBytes = listBytes;
	// Начальные значения массивов хранятся в ПЗУ (copy table при старте).
	summary.m_lists.m_flashBytes = listBytes;

	// --- Сгенерированный код (оценка) и структуры TG_SCREEN/TG_BUTTON ---
	summary.m_customFuncCount = customFuncNames.size();
	summary.m_code.m_ramBytes = screenButtonsRam;
	summary.m_code.m_flashBytes =
		kCodeConfigBytes
		+ kCodeDecorBytes
		+ screenCount * (kCodeInitPerScreen + kCodeInitGeneratedPerScreen)
		+ summary.m_elementCount * kCodeInitPerButton
		+ paintScreenCount * kCodeScreenPaint
		+ summary.m_customFuncCount * kCodeStub;

	return summary;
}
