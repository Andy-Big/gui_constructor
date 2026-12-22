// GuExportInternal.h : общий контекст генерации E6 (только для модуля export/).
//
// Контекст собирает всё, что нужно шрифтам, изображениям и экранам:
//   * отсортированную таблицу шрифтов с макросами GUIFNT_*;
//   * пометки «шрифт используется» (обход TG_CONFIG, экранов и элементов);
//   * разрешение ссылок на экраны (prevscreen/childscreen) и шрифтов (0xFF);
//   * таблицу используемых изображений, закодированных в cimg (массивы + .cimg).

#pragma once

#include <vector>
#include "GuExport.h"
#include "GuExportWriter.h"
#include "../model/GuProject.h"

// Один шрифт проекта в generated-виде.
struct GuExportFontInfo
{
	CString	m_name;		// имя структуры LCDUI_FONT font_<name> (C-идентификатор)
	CString	m_macro;	// макрос GUIFNT_<UPPERCASE(name)>
	CString	m_fileName;	// имя файла в fonts/, например "font_fnt14.cpp"
	size_t	m_index;	// индекс в таблице шрифтов проекта (исходный порядок)
	BOOL	m_used;		// TRUE — шрифт попал в generated (используется проектом)
};

// Одно используемое изображение проекта в generated-виде (cimg).
struct GuExportImageInfo
{
	CString	m_name;			// имя ресурса IMAGE = C-символ массива (C-идентификатор)
	size_t	m_index;		// индекс в таблице IMAGE проекта (исходный порядок)
	UINT	m_width;		// ширина растра, px
	UINT	m_height;		// высота растра, px
	std::vector<BYTE> m_cimg;	// байты cimg: заголовок (4 байта) + RLE-поток
};

// Контекст одного экспорта: модель (только чтение), отчёт и производные таблицы.
class GuExportContext
{
public:
	// project — экспортируемый проект; report — отчёт; root — корень экспорта.
	GuExportContext(const GuProject& project, GuExportReport& report, const CString& root);

	// --- Диагностика ---
	void Error(const CString& text);
	void Warning(const CString& text);

	// --- Шрифты ---
	// Построить m_fonts: имена/макросы/файлы, сортировка по имени, проверка
	// идентификаторов, макросов без коллизий и непустых растров.
	// FALSE — есть ошибки (они уже добавлены в отчёт).
	BOOL BuildFontTable();
	// Обойти TG_CONFIG, все экраны и элементы, пометить используемые шрифты и
	// добавить предупреждение о подстановке первого шрифта, если она была.
	void CollectUsedFonts();
	// Записать fonts/lcd_ui_fonts.h и fonts/<name>.cpp только для используемых.
	BOOL WriteFonts();

	// Модельный индекс шрифта → макрос GUIFNT_*; пустая строка — шрифт не найден
	// (вызывать только после успешного BuildFontTable/CollectUsedFonts).
	CString FontMacro(GuFont font) const;

	// Цепочки разрешения 0xFF (возвращают модельный индекс существующего шрифта):
	// экран — scrfont → TG_CONFIG scrfont → первый шрифт;
	// элемент — font → font экрана → TG_CONFIG btnfont → первый шрифт;
	// поле конфигурации — заданный шрифт → первый шрифт.
	GuFont ResolveScreenFont(const GuScreen& scr) const;
	GuFont ResolveElementFont(const GuScreen& scr, const GuElement& elem) const;
	GuFont ResolveConfigFont(GuFont font) const;
	// Шрифт текстового примитива декора — тот же каскад, что у элемента:
	// примитив → экран → TG_CONFIG scrfont → первый шрифт проекта.
	GuFont ResolvePrimitiveFont(const GuScreen& scr, const GuPrimitive& prim) const;

	// TRUE — индекс задаёт существующий шрифт таблицы проекта.
	BOOL IsValidFontIndex(GuFont font) const;

	// Пометить шрифт используемым (по модельному индексу).
	void MarkFontUsed(GuFont font);

	// Экран по имени; -1 — не найден (индекс возвращается через indexOut).
	const GuScreen* FindScreen(const CString& name, int& indexOut) const;

	// --- Изображения (cimg, E6) ---
	// Пометить ресурс IMAGE используемым (индекс таблицы проекта; повтор не плодит дубль).
	void MarkImageUsed(size_t index);
	// Декодировать и закодировать используемые IMAGE в cimg, проверить C-имена и
	// коллизии; заполняет m_images (сортировка по имени) и report.m_imageCount.
	// Вызывать после PreflightScreens (ссылки на изображения уже помечены).
	// FALSE — есть ошибки (добавлены в отчёт).
	BOOL BuildImages();
	// Записать images/<name>.h/.cpp (массив байтов cimg), images/<name>.cimg
	// и собирательный images/gui_images.h.
	BOOL WriteImages();
	// Символ массива cimg для модели-индекса IMAGE; пустая строка — индекс
	// не выгружается (kGuImageNone или неизвестен).
	CString ImageSymbol(UINT16 index) const;

	// --- Общие данные ---
	const GuProject& m_project;		// экспортируемый проект (только чтение)
	GuExportReport& m_report;		// отчёт (ошибки/предупреждения/файлы)
	CString m_root;					// корень экспорта без завершающего '\'
	std::vector<GuExportFontInfo> m_fonts;	// шрифты, отсортированные по имени
	std::vector<GuExportImageInfo> m_images;	// используемые изображения (cimg), по имени
	std::vector<size_t> m_usedImageIndices;	// отмеченные индексы IMAGE (порядок первого упоминания)
};

// --- Генерация по разделам (реализация в отдельных .cpp) ---
// Записать tgui/tgui_generated.h, tgui_generated_init.cpp, per-screen .h/.cpp
// и create-once funcs-заглушки. FALSE — ошибка записи (добавлена в отчёт).
BOOL GuExportWriteScreens(GuExportContext& ctx);

// Служебные помощники, общие для генераторов.
// TRUE — строка является допустимым идентификатором C ([A-Za-z_][A-Za-z0-9_]*).
BOOL GuExportIsCIdentifier(const CString& text);
// Верхний регистр для имён макросов (только ASCII: имена уже C-идентификаторы).
CString GuExportUpper(LPCTSTR text);
// RGB565 → 0xRRGGBB (для LCD_RGB), с расширением битов до полного диапазона.
UINT32 GuExportRgb24(UINT16 rgb565);
// Строка UTF-8 в виде C-литерала: кавычки, ESC и управляющие байты экранируются.
// Пустая строка даёт "NULL" (текст в TG_BUTTON::text не задан).
CString GuExportTextLiteral(const CString& text);
// Записать относительный generated-файл (от корня экспорта) и добавить его в отчёт.
// userFile = TRUE — funcs-заглушка: файл не попадает в манифест и не удаляется.
BOOL GuExportWriteGeneratedFile(GuExportContext& ctx, const CString& relativePath,
	GuExportWriter& writer, BOOL userFile = FALSE);
// Записать относительный бинарный generated-файл (images/<name>.cimg) атомарно
// через <path>.tmp + MoveFileEx и учесть его в отчёте. FALSE — ошибка записи.
BOOL GuExportWriteGeneratedBinaryFile(GuExportContext& ctx, const CString& relativePath,
	const std::vector<BYTE>& data);
