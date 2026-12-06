// GuipFile.cpp : сериализация проекта в бинарный .guip и обратно.
//
// Порядок байт фиксирован (см. GuipFormat.h): заголовок, затем тело с экранами
// и элементами. Чтение поддерживает все версии v1..v8, запись — только v8.

#include "stdafx.h"
#include "GuipFile.h"
#include "GuipFormat.h"
#include "GuProject.h"
#include "GuElement.h"
#include "GuScreen.h"
#include "GuTypes.h"
#include <vector>

// Объявления хелперов работы со строками (определены ниже).
static BOOL WriteUtf8String(CFile& file, const CString& text);
static BOOL ReadUtf8String(CFile& file, CString& outText);

// Записать атрибуты экрана и строки v8 (после UTF-8 имени экрана).
static BOOL WriteScreenV8(CFile& file, const GuScreen& scr)
{
	GuipScreenAttrsV8 attrs;
	memset(&attrs, 0, sizeof(attrs));
	attrs.backcolor = scr.GetBackColor();
	attrs.textcolor = scr.GetTextColor();
	attrs.font = (UINT8)scr.GetFont();
	file.Write(&attrs, sizeof(attrs));
	if (!WriteUtf8String(file, scr.GetBgImage()))
		return FALSE;
	if (!WriteUtf8String(file, scr.GetCustomProcessFunc()))
		return FALSE;
	return TRUE;
}

// Прочитать атрибуты экрана v8; для версий < 8 оставить дефолты конструктора GuScreen.
static BOOL ReadScreenBody(CFile& file, UINT formatVersion, GuScreen& scr)
{
	if (formatVersion >= 8)
	{
		GuipScreenAttrsV8 attrs;
		if (file.Read(&attrs, sizeof(attrs)) != sizeof(attrs))
			return FALSE;
		scr.SetBackColor(attrs.backcolor);
		scr.SetTextColor(attrs.textcolor);
		scr.SetFont((GuFont)attrs.font);
		CString bg;
		CString proc;
		if (!ReadUtf8String(file, bg))
			return FALSE;
		if (!ReadUtf8String(file, proc))
			return FALSE;
		scr.SetBgImage(bg);
		scr.SetCustomProcessFunc(proc);
	}
	return TRUE;
}

// Заполнить структуру атрибутов из элемента модели (для записи в файл).
// attrs — выходная структура, полностью перезаписывается.
static void FillAttrsFromElement(const GuElement& elem, GuipElementAttrsV3& attrs)
{
	memset(&attrs, 0, sizeof(attrs));
	attrs.textcolor_en = elem.GetTextColorEn();
	attrs.textcolor_press = elem.GetTextColorPress();
	attrs.textcolor_dis = elem.GetTextColorDis();
	attrs.textcolor_act = elem.GetTextColorAct();
	attrs.backcolor_en = elem.GetBackColorEn();
	attrs.backcolor_press = elem.GetBackColorPress();
	attrs.backcolor_dis = elem.GetBackColorDis();
	attrs.backcolor_act = elem.GetBackColorAct();
	// В файле текст хранится в абсолютных координатах дисплея (TG_RECT).
	const GuRect tr = elem.GetTextPosition();
	attrs.text_left = tr.left;
	attrs.text_top = tr.top;
	attrs.text_right = tr.right;
	attrs.text_bottom = tr.bottom;
	attrs.font = (UINT8)elem.GetFont();
	attrs.bgpaint = (UINT8)elem.GetBgPaint();
	attrs.align_h = (UINT8)elem.GetTextAlignH();
	attrs.align_v = (UINT8)elem.GetTextAlignV();
	attrs.group_id = elem.GetGroupId();
	attrs.button_id = elem.GetButtonId();
	attrs.reserved = elem.GetTextFullElement() ? 1 : 0;	// v5: флаг «Весь элемент»
}

// Перенести атрибуты из файла в элемент модели.
// formatVersion — версия файла: до v5 флаг «Весь элемент» не хранился
// и выводится по совпадению прямоугольника текста с прямоугольником элемента.
static void ApplyAttrsToElement(const GuipElementAttrsV3& attrs, GuElement& elem, UINT formatVersion)
{
	elem.SetTextColorEn(attrs.textcolor_en);
	elem.SetTextColorPress(attrs.textcolor_press);
	elem.SetTextColorDis(attrs.textcolor_dis);
	elem.SetTextColorAct(attrs.textcolor_act);
	elem.SetBackColorEn(attrs.backcolor_en);
	elem.SetBackColorPress(attrs.backcolor_press);
	elem.SetBackColorDis(attrs.backcolor_dis);
	elem.SetBackColorAct(attrs.backcolor_act);
	// Абсолютные координаты текста → смещение относительно угла элемента.
	GuRect tr(attrs.text_left, attrs.text_top, attrs.text_right, attrs.text_bottom);
	GuRectNormalize(tr);
	elem.SetTextPositionAbs(tr);
	elem.SetFont((GuFont)attrs.font);
	elem.SetBgPaint((GuBgPaint)attrs.bgpaint);
	elem.SetTextAlignH((GuTextAlignH)attrs.align_h);
	elem.SetTextAlignV((GuTextAlignV)attrs.align_v);
	elem.SetGroupId(attrs.group_id);
	elem.SetButtonId(attrs.button_id);

	// До v5 флаг не хранился: «Весь элемент» = текстовый прямоугольник совпадает с элементом.
	BOOL full = FALSE;
	if (formatVersion >= 5)
		full = (attrs.reserved != 0);
	else
	{
		const GuRect& pos = elem.GetPosition();
		full = (tr.left == pos.left && tr.top == pos.top
			&& tr.right == pos.right && tr.bottom == pos.bottom);
	}
	elem.SetTextFullElement(full);
}

// Записать один элемент в формате v3+ (это же тело пишет актуальная v5).
// Формат: GuipElementRecord, GuipElementAttrsV3, затем 5 UTF-8 строк.
// Возвращает FALSE при ошибке записи строки.
static BOOL WriteElementV3(CFile& file, const GuElement& elem, const GuElementDesignData& design)
{
	// 1) Геометрия элемента.
	const GuRect& rc = elem.GetPosition();
	GuipElementRecord rec;
	rec.left = rc.left;
	rec.top = rc.top;
	rec.right = rc.right;
	rec.bottom = rc.bottom;
	file.Write(&rec, sizeof(rec));

	// 2) Цвета, шрифт, выравнивание, id и флаг «Весь элемент».
	GuipElementAttrsV3 attrs;
	FillAttrsFromElement(elem, attrs);
	file.Write(&attrs, sizeof(attrs));

	// 2b) v6: группа «Дизайн» (предпросмотр и фиксация).
	GuipElementDesignV6 designV6;
	memset(&designV6, 0, sizeof(designV6));
	designV6.previewState = (UINT8)design.previewState;
	if (design.locked != 0)
		designV6.flags |= kGuipDesignFlagLocked;
	file.Write(&designV6, sizeof(designV6));

	// 2c) v7: имя элемента (UTF-8).
	if (!WriteUtf8String(file, elem.GetElementName()))
		return FALSE;

	// 3) Строки: текст и BMP-фоны по состояниям (порядок важен при чтении).
	if (!WriteUtf8String(file, elem.GetTextUtf8()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetBgImageEn()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetBgImagePress()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetBgImageDis()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetBgImageAct()))
		return FALSE;
	return TRUE;
}

// Прочитать один элемент. formatVersion определяет, есть ли атрибуты (v3+)
// и как трактовать флаг «Весь элемент».
// Возвращает FALSE при нехватке данных или ошибке чтения.
static BOOL ReadElementBody(CFile& file, UINT formatVersion, GuElement& elem, GuElementDesignData& design)
{
	// 1) Геометрия элемента.
	GuipElementRecord rec;
	if (file.Read(&rec, sizeof(rec)) != sizeof(rec))
		return FALSE;
	GuRect rc(rec.left, rec.top, rec.right, rec.bottom);
	GuRectNormalize(rc);
	elem.SetPosition(rc);

	// v1/v2: атрибутов нет — область текста занимала весь элемент.
	if (formatVersion < 3)
	{
		elem.SetTextPositionAbs(rc);
		elem.SetTextFullElement(TRUE);
		design.previewState = GuVisualState_En;
		design.locked = 0;
		return TRUE;
	}

	// 2) Атрибуты (цвета, шрифт, координаты текста, id).
	GuipElementAttrsV3 attrs;
	if (file.Read(&attrs, sizeof(attrs)) != sizeof(attrs))
		return FALSE;
	ApplyAttrsToElement(attrs, elem, formatVersion);

	// 2b) v6+: поля группы «Дизайн»; в v5 и ниже — значения по умолчанию.
	if (formatVersion >= 6)
	{
		GuipElementDesignV6 designV6;
		if (file.Read(&designV6, sizeof(designV6)) != sizeof(designV6))
			return FALSE;
		if (designV6.previewState < GuVisualState_Count)
			design.previewState = (GuVisualState)designV6.previewState;
		else
			design.previewState = GuVisualState_En;
		design.locked = (designV6.flags & kGuipDesignFlagLocked) != 0 ? 1 : 0;
	}
	else
	{
		design.previewState = GuVisualState_En;
		design.locked = 0;
	}

	// 2c) v7+: имя элемента; в v6 и ниже задаётся при загрузке (element_N).
	if (formatVersion >= 7)
	{
		CString elemName;
		if (!ReadUtf8String(file, elemName))
			return FALSE;
		elem.SetElementName(elemName);
	}

	// 3) Строки в том же порядке, в каком их пишет WriteElementV3.
	CString text;
	CString bgEn, bgPress, bgDis, bgAct;
	if (!ReadUtf8String(file, text))
		return FALSE;
	if (!ReadUtf8String(file, bgEn))
		return FALSE;
	if (!ReadUtf8String(file, bgPress))
		return FALSE;
	if (!ReadUtf8String(file, bgDis))
		return FALSE;
	if (!ReadUtf8String(file, bgAct))
		return FALSE;
	elem.SetTextUtf8(text);
	elem.SetBgImageEn(bgEn);
	elem.SetBgImagePress(bgPress);
	elem.SetBgImageDis(bgDis);
	elem.SetBgImageAct(bgAct);
	return TRUE;
}

// Записать строку в UTF-8 с префиксом длины (UINT16, байт).
// Пустая строка пишется как один UINT16 = 0.
// Возвращает FALSE, если строка длиннее 65535 байт или конвертация не удалась.
static BOOL WriteUtf8String(CFile& file, const CString& text)
{
	const int wideLen = text.GetLength();
	if (wideLen == 0)
	{
		const UINT16 zero = 0;
		file.Write(&zero, sizeof(zero));
		return TRUE;
	}
	// Сначала узнаём длину в байтах UTF-8, затем конвертируем в буфер.
	const int byteLen = WideCharToMultiByte(CP_UTF8, 0, (LPCWSTR)(LPCTSTR)text, wideLen, NULL, 0, NULL, NULL);
	if (byteLen <= 0)
		return FALSE;
	if (byteLen > 0xFFFF)
		return FALSE;	// длина поля — UINT16
	const UINT16 lenField = (UINT16)byteLen;
	file.Write(&lenField, sizeof(lenField));
	CArray<char, char> utf8;
	utf8.SetSize(byteLen);
	const int written = WideCharToMultiByte(CP_UTF8, 0, (LPCWSTR)(LPCTSTR)text, wideLen, utf8.GetData(), byteLen, NULL, NULL);
	if (written != byteLen)
		return FALSE;
	file.Write(utf8.GetData(), byteLen);
	return TRUE;
}

// Прочитать UTF-8 строку с префиксом длины (UINT16, байт) в CString.
// Возвращает FALSE при нехватке данных или некорректном UTF-8.
static BOOL ReadUtf8String(CFile& file, CString& outText)
{
	UINT16 byteLen = 0;
	if (file.Read(&byteLen, sizeof(byteLen)) != sizeof(byteLen))
		return FALSE;
	if (byteLen == 0)
	{
		outText.Empty();
		return TRUE;
	}
	CArray<char, char> utf8;
	utf8.SetSize(byteLen);
	if (file.Read(utf8.GetData(), byteLen) != byteLen)
		return FALSE;
	// Двухпроходная конвертация UTF-8 → UTF-16.
	const int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8.GetData(), byteLen, NULL, 0);
	if (wideLen <= 0)
		return FALSE;
	CArray<WCHAR, WCHAR> wide;
	wide.SetSize(wideLen);
	MultiByteToWideChar(CP_UTF8, 0, utf8.GetData(), byteLen, wide.GetData(), wideLen);
	outText = CString(wide.GetData(), wideLen);
	return TRUE;
}

// Сохранить проект в файл .guip (версия kGuipFormatVersion = 5).
// Возвращает TRUE, если файл записан полностью.
BOOL GuipSaveFile(const GuProject& project, LPCTSTR path)
{
	// 1) Заголовок: сигнатура, версия, размер дисплея, число экранов.
	GuipFileHeader header;
	memset(&header, 0, sizeof(header));
	header.magic[0] = 'G';
	header.magic[1] = 'U';
	header.magic[2] = 'I';
	header.magic[3] = 'P';
	header.formatVersion = (UINT16)kGuipFormatVersion;
	header.displayWidth = (UINT16)project.GetDisplayWidth();
	header.displayHeight = (UINT16)project.GetDisplayHeight();
	header.screenCount = (UINT32)project.GetScreenCount();
	header.assetCount = 0;
	header.directoryOffset = (header.screenCount > 0) ? (UINT32)kGuipHeaderSize : 0;

	CFile file;
	if (!file.Open(path, CFile::modeCreate | CFile::modeWrite | CFile::shareExclusive))
		return FALSE;

	file.Write(&header, sizeof(header));

	// 2) Тело: активный экран, настройки сетки, затем экраны с элементами.
	if (header.screenCount > 0)
	{
		const UINT32 activeIndex = (UINT32)project.GetActiveScreenIndex();
		file.Write(&activeIndex, sizeof(activeIndex));

		// Настройки редактора: шаг сетки и флаги (в файл как UINT16 0/1).
		const UINT16 gridSize = (UINT16)project.GetGridSize();
		const UINT16 gridSnap = project.IsGridSnapEnabled() ? 1 : 0;
		const UINT16 gridVisible = project.IsGridVisible() ? 1 : 0;
		file.Write(&gridSize, sizeof(gridSize));
		file.Write(&gridSnap, sizeof(gridSnap));
		file.Write(&gridVisible, sizeof(gridVisible));

		for (UINT32 s = 0; s < header.screenCount; ++s)
		{
			const GuScreen* scr = project.GetScreen(s);
			if (scr == NULL)
				return FALSE;
			// Имя экрана (UTF-8) и количество элементов.
			if (!WriteUtf8String(file, scr->GetName()))
				return FALSE;
			if (!WriteScreenV8(file, *scr))
				return FALSE;

			const UINT32 elemCount = (UINT32)scr->GetElementCount();
			file.Write(&elemCount, sizeof(elemCount));
			for (UINT32 e = 0; e < elemCount; ++e)
			{
				const GuElement* elem = scr->GetElement(e);
				if (elem == NULL)
					return FALSE;
				if (!WriteElementV3(file, *elem, scr->GetElementDesignData(e)))
					return FALSE;
			}
		}
	}

	file.Close();
	return TRUE;
}

// Загрузить проект из файла .guip. Понимает v1..v8.
// Возвращает TRUE при успехе; при любой ошибке — FALSE (проект может быть частично изменён).
BOOL GuipLoadFile(GuProject& project, LPCTSTR path)
{
	CFile file;
	if (!file.Open(path, CFile::modeRead | CFile::shareDenyWrite))
		return FALSE;

	// Проверяем, что файл хотя бы не короче заголовка.
	ULONGLONG length = file.GetLength();
	if (length < kGuipHeaderSize)
		return FALSE;

	GuipFileHeader header;
	if (file.Read(&header, sizeof(header)) != sizeof(header))
		return FALSE;

	// Сигнатура и поддерживаемая версия формата.
	if (!GuipHeaderIsValid(header))
		return FALSE;

	if (!project.SetDisplaySize(header.displayWidth, header.displayHeight))
		return FALSE;

	// Файл без тела (v1, только параметры дисплея): один пустой экран.
	if (header.screenCount == 0 || header.directoryOffset == 0)
	{
		std::vector<GuScreen> empty;
		empty.push_back(GuScreen());
		project.AssignScreens(empty, 0);
		project.SetEditorSettings(GuProject::kDefaultGridSize, TRUE);
		file.Close();
		return TRUE;
	}

	// Тело поддерживается только сразу за заголовком (без каталога ресурсов).
	if (header.directoryOffset != (UINT32)kGuipHeaderSize)
	{
		file.Close();
		return FALSE;
	}

	if (length < kGuipHeaderSize + sizeof(UINT32))
		return FALSE;

	// 1) Индекс активного экрана.
	UINT32 activeIndex = 0;
	if (file.Read(&activeIndex, sizeof(activeIndex)) != sizeof(activeIndex))
		return FALSE;

	// 2) Настройки сетки: v2+ — шаг и привязка, v4+ — ещё и показ сетки.
	UINT gridSize = GuProject::kDefaultGridSize;
	BOOL gridSnap = TRUE;
	BOOL gridVisible = TRUE;
	if (header.formatVersion >= 2)
	{
		UINT16 gridSizeField = 0;
		UINT16 gridSnapField = 0;
		if (file.Read(&gridSizeField, sizeof(gridSizeField)) != sizeof(gridSizeField))
			return FALSE;
		if (file.Read(&gridSnapField, sizeof(gridSnapField)) != sizeof(gridSnapField))
			return FALSE;
		gridSize = gridSizeField;
		gridSnap = (gridSnapField != 0);
	}
	if (header.formatVersion >= 4)
	{
		UINT16 gridVisibleField = 0;
		if (file.Read(&gridVisibleField, sizeof(gridVisibleField)) != sizeof(gridVisibleField))
			return FALSE;
		gridVisible = (gridVisibleField != 0);
	}
	project.SetEditorSettings(gridSize, gridSnap, gridVisible);

	// 3) Экраны: имя, количество элементов, сами элементы.
	std::vector<GuScreen> screens;
	screens.reserve(header.screenCount);

	for (UINT32 s = 0; s < header.screenCount; ++s)
	{
		GuScreen scr;
		CString name;
		if (!ReadUtf8String(file, name))
			return FALSE;
		scr.SetName(name);
		if (!ReadScreenBody(file, header.formatVersion, scr))
			return FALSE;

		UINT32 elemCount = 0;
		if (file.Read(&elemCount, sizeof(elemCount)) != sizeof(elemCount))
			return FALSE;

		for (UINT32 e = 0; e < elemCount; ++e)
		{
			const size_t idx = scr.AddElement();
			GuElement* elem = scr.GetElement(idx);
			if (elem == NULL)
				return FALSE;
			if (!ReadElementBody(file, header.formatVersion, *elem, scr.GetElementDesignData(idx)))
				return FALSE;
			if (header.formatVersion < 7 || elem->GetElementName().IsEmpty())
				elem->SetElementName(scr.AllocateDefaultElementName());
			else
				elem->SetElementName(scr.MakeUniqueElementName(elem->GetElementName(), idx));
		}
		screens.push_back(scr);
	}

	// 4) Применить прочитанные экраны (внутри проверится активный индекс).
	project.AssignScreens(screens, (size_t)activeIndex);
	file.Close();
	return TRUE;
}
