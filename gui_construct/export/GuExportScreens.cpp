// GuExportScreens.cpp : генерация tgui-кода экранов (E5, docs/plan_export.md).
//
// На каждый экран пишутся <screen>.h/<screen>.cpp: массивы TG_BUTTON, сам TG_SCREEN,
// функция _tgui_Generated_<Screen>Init() и (при примитивах фона) декорная функция
// отрисовки _tgui_<Screen>ScreenPaint(). Пользовательские обработчики — в отдельных
// funcs-файлах, которые создаются ОДИН РАЗ и экспортом не перезаписываются.
//
// Общий tgui_generated.h держит extern'ы экранов, тип TguiGeneratedPrimitive,
// прототипы инициализации и всех пользовательских функций (одна функция может
// использоваться несколькими элементами и экранами — заглушка создаётся одна).

#include "stdafx.h"
#include "GuExportInternal.h"

#include <vector>

// ============================================================================
// Имена сгенерированных сущностей
// ============================================================================

// Символ TG_SCREEN экрана: tguiScreen<Name>.
static CString ScreenSymbol(const GuScreen& scr)
{
	return CString(_T("tguiScreen")) + scr.GetName();
}

// Символ массива кнопок: tguiScr<Name>Buttons.
static CString ButtonsSymbol(const GuScreen& scr)
{
	return CString(_T("tguiScr")) + scr.GetName() + _T("Buttons");
}

// Символ таблицы примитивов декора: tguiScr<Name>Decor.
// Отдельно от ButtonsSymbol: это декор ЭКРАНА, а не кнопок; раньше имя
// собиралось как <кнопки>Decor и рядом с самим массивом кнопок читалось
// неверно. Таблица static, поэтому внешних коллизий дать не может.
static CString DecorSymbol(const GuScreen& scr)
{
	return CString(_T("tguiScr")) + scr.GetName() + _T("Decor");
}

// Макрос числа кнопок: TG_BTN_CNT_SCREEN_<UPPER>.
static CString CountMacro(const GuScreen& scr)
{
	return CString(_T("TG_BTN_CNT_SCREEN_")) + GuExportUpper(scr.GetName());
}

// Макрос идентификатора кнопки: TG_BTN_<UPPER_SCREEN>_<UPPER_ELEMENT>.
static CString ButtonMacro(const GuScreen& scr, const GuElement& elem)
{
	CString out(_T("TG_BTN_"));
	out += GuExportUpper(scr.GetName());
	out += _T("_");
	out += GuExportUpper(elem.GetElementName());
	return out;
}

// База имён файлов экрана: tgui/tgui_generated_<Name> (без расширения).
static CString ScreenFileBase(const GuScreen& scr)
{
	return CString(_T("tgui/tgui_generated_")) + scr.GetName();
}

// Guard заголовка экрана: GUI_GENERATED_<UPPER>_H.
static CString ScreenHeaderGuard(const GuScreen& scr)
{
	return CString(_T("GUI_GENERATED_")) + GuExportUpper(scr.GetName()) + _T("_H");
}

// Guard funcs-заголовка: GUI_GENERATED_<UPPER>_FUNCS_H.
static CString FuncsHeaderGuard(const GuScreen& scr)
{
	return CString(_T("GUI_GENERATED_")) + GuExportUpper(scr.GetName()) + _T("_FUNCS_H");
}

// Цвет в виде LCD_RGB(0xRRGGBB): RGB565 модели расширяется до 24 бит.
static CString RgbMacro(UINT16 color)
{
	CString out;
	out.Format(_T("LCD_RGB(0x%06X)"), (unsigned int)GuExportRgb24(color));
	return out;
}

// ============================================================================
// Отображение режимов функций модели на символы tgui
// ============================================================================

// funcs._call_paint кнопки: Default → _tgui_DefaultButtonPaint, иначе имя/NULL.
static CString ElementPaintFunc(const GuElement& elem)
{
	if (elem.GetCallPaint() == GuElementFunc_Default)
		return CString(_T("_tgui_DefaultButtonPaint"));
	if (elem.GetCallPaint() == GuElementFunc_Custom)
		return elem.GetCustomCallPaintName();
	return CString(_T("NULL"));
}

// funcs._call_process кнопки: Default → _tgui_DefaultButtonProcess.
static CString ElementProcessFunc(const GuElement& elem)
{
	if (elem.GetCallProcess() == GuElementFunc_Default)
		return CString(_T("_tgui_DefaultButtonProcess"));
	if (elem.GetCallProcess() == GuElementFunc_Custom)
		return elem.GetCustomCallProcessName();
	return CString(_T("NULL"));
}

// funcs._call_press / _call_longpress кнопки: переходы заданы значениями BTNA_*,
// приведёнными к pressfunc; «По умолчанию» для этих обработчиков — NULL.
static CString ElementPressFunc(GuElementFuncKind kind, const CString& customName)
{
	if (kind == GuElementFunc_NextScreen)
		return CString(_T("(pressfunc)BTNA_GOCHILDSCR"));
	if (kind == GuElementFunc_PrevScreen)
		return CString(_T("(pressfunc)BTNA_GOPREVSCR"));
	if (kind == GuElementFunc_Custom)
		return customName;
	return CString(_T("NULL"));
}

// funcs._callpaint экрана: декор → производное имя, Custom → имя, иначе Default.
static CString ScreenPaintFunc(const GuScreen& scr)
{
	if (scr.GetCallPaintKind() == GuScreenFunc_Custom)
	{
		if (scr.HasDecor())
			return scr.MakeDecorPaintName();
		return scr.GetCustomCallPaintName();
	}
	return CString(_T("_tgui_DefaultScreenPaint"));
}

// funcs._process экрана: Default → _tgui_DefaultScreenProcess, Custom → имя.
static CString ScreenProcessFunc(const GuScreen& scr)
{
	if (scr.GetCallProcessKind() == GuScreenFunc_Custom)
		return scr.GetCustomCallProcessName();
	return CString(_T("_tgui_DefaultScreenProcess"));
}

// options.bgpaint: до E6 картинок нет, поэтому BGP_IMAGE печатается как BGP_FILL
// (фон сплошным цветом) — иначе прошивка пыталась бы рисовать NULL-cimg.
static CString BgPaintMacro(GuBgPaint paint)
{
	switch (paint)
	{
	case GuBgPaint_None:	return CString(_T("BGP_NONE"));
	case GuBgPaint_Screen:	return CString(_T("BGP_SCREEN"));
	case GuBgPaint_Image:	return CString(_T("BGP_FILL"));
	case GuBgPaint_Fill:
	default:				return CString(_T("BGP_FILL"));
	}
}

// Выравнивание текста.
static CString AlignHMacro(GuTextAlignH align)
{
	switch (align)
	{
	case GuAlignH_Center:	return CString(_T("HTA_CENTER"));
	case GuAlignH_Right:	return CString(_T("HTA_RIGHT"));
	default:					return CString(_T("HTA_LEFT"));
	}
}

static CString AlignVMacro(GuTextAlignV align)
{
	switch (align)
	{
	case GuAlignV_Center:	return CString(_T("VTA_CENTER"));
	case GuAlignV_Bottom:	return CString(_T("VTA_BOTTOM"));
	default:					return CString(_T("VTA_TOP"));
	}
}

// ============================================================================
// Пользовательские функции (безопасное дедуплицирование имён)
// ============================================================================

// TRUE — имя уже есть в списке (сравнение точное: имена C регистрозависимы).
static BOOL ListContains(const std::vector<CString>& list, const CString& name)
{
	for (size_t i = 0; i < list.size(); ++i)
	{
		if (list[i] == name)
			return TRUE;
	}
	return FALSE;
}

// Добавить непустое имя в список пользовательских функций без повторов.
static void AppendCustomName(std::vector<CString>& list, const CString& name)
{
	if (name.IsEmpty())
		return;
	if (!ListContains(list, name))
		list.push_back(name);
}

// Пользовательские функции, которые РЕАЛЬНО попадают в код экрана (не декор).
// Декорная функция реализуется в <screen>.cpp и заглушки не получает.
static void CollectScreenCustomNames(const GuScreen& scr, std::vector<CString>& names)
{
	if (scr.GetCallPaintKind() == GuScreenFunc_Custom && !scr.HasDecor())
		AppendCustomName(names, scr.GetCustomCallPaintName());
	if (scr.GetCallProcessKind() == GuScreenFunc_Custom)
		AppendCustomName(names, scr.GetCustomCallProcessName());

	for (size_t e = 0; e < scr.GetElementCount(); ++e)
	{
		const GuElement* elem = scr.GetElement(e);
		if (elem == NULL)
			continue;
		if (elem->GetCallPaint() == GuElementFunc_Custom)
			AppendCustomName(names, elem->GetCustomCallPaintName());
		if (elem->GetCallProcess() == GuElementFunc_Custom)
			AppendCustomName(names, elem->GetCustomCallProcessName());
		if (elem->GetCallPress() == GuElementFunc_Custom)
			AppendCustomName(names, elem->GetCustomCallPressName());
		if (elem->GetCallLongpress() == GuElementFunc_Custom)
			AppendCustomName(names, elem->GetCustomCallLongpressName());
	}
}

// Вид пользовательской функции: определяет, какой обработчик по умолчанию
// вызывается из созданной ОДИН РАЗ заглушки. У press/longpress обработчика по
// умолчанию в tgui нет (там переход BTNA_* или NULL), поэтому их тело пустое.
enum GuExportStubKind
{
	GuStub_None = 0,		// press/longpress: вызова по умолчанию нет
	GuStub_ButtonPaint,		// элемент: _tgui_DefaultButtonPaint
	GuStub_ButtonProcess,	// элемент: _tgui_DefaultButtonProcess
	GuStub_ScreenPaint,		// экран: _tgui_DefaultScreenPaint
	GuStub_ScreenProcess	// экран: _tgui_DefaultScreenProcess
};

// Определить вид пользовательской функции по её имени.
// Параметры: scr — экран-владелец заглушки (заглушка создаётся на экране первого
// вхождения имени); name — имя функции из проекта.
// Возвращает вид заглушки (GuStub_None — обработчик без умолчания).
// Одно имя может стоять в нескольких слотах разных объектов: сигнатура у всех
// одна, поэтому берётся ПЕРВОЕ совпадение в порядке «экран → элементы», и тело
// общей заглушки вызывает соответствующий типовой обработчик.
static GuExportStubKind StubKindForName(const GuScreen& scr, const CString& name)
{
	if (name.IsEmpty())
		return GuStub_None;

	if (scr.GetCallPaintKind() == GuScreenFunc_Custom && !scr.HasDecor()
		&& scr.GetCustomCallPaintName() == name)
		return GuStub_ScreenPaint;
	if (scr.GetCallProcessKind() == GuScreenFunc_Custom
		&& scr.GetCustomCallProcessName() == name)
		return GuStub_ScreenProcess;

	for (size_t e = 0; e < scr.GetElementCount(); ++e)
	{
		const GuElement* elem = scr.GetElement(e);
		if (elem == NULL)
			continue;
		if (elem->GetCallPaint() == GuElementFunc_Custom
			&& elem->GetCustomCallPaintName() == name)
			return GuStub_ButtonPaint;
		if (elem->GetCallProcess() == GuElementFunc_Custom
			&& elem->GetCustomCallProcessName() == name)
			return GuStub_ButtonProcess;
	}
	return GuStub_None;
}

// ============================================================================
// Общий заголовок tgui_generated.h
// ============================================================================

static BOOL WriteCommonHeader(GuExportContext& ctx, const std::vector<CString>& customNames)
{
	GuExportWriter w;
	w.Line(_T("// tgui_generated.h : сгенерировано gui_construct (E5)."));
	w.Line(_T("// Ручная правка будет перезаписана при следующем экспорте."));
	w.Line(_T("// Общие объявления generated-набора tgui: экраны, декор и инициализация."));
	w.Line(_T("#ifndef GUI_GENERATED_TGUI_H"));
	w.Line(_T("#define GUI_GENERATED_TGUI_H"));
	w.Blank();
	w.Line(_T("#include <stdint.h>"));
	w.Line(_T("#include \"tgui.h\""));
	w.Blank();

	// Тип примитива декора. Порядок и смысл полей — как у GuPrimitive (модель),
	// поэтому массив декора заполняется значениями из .guip без преобразований.
	w.Line(_T("// Примитив фона экрана в сгенерированном виде (декоративный слой)."));
	w.Line(_T("// kind: 0 — прямоугольник, 1 — круг, 2 — линия, 3 — текст;"));
	w.Line(_T("// 4 — изображение (до E6 не выгружается: элемент таблицы есть, печать пропущена)."));
	w.Line(_T("// style: бит 0 — заливка, бит 1 — контур; цвета — RGB565."));
	w.Line(_T("// Текст: text — UTF-8 надпись (NULL у фигур), font — GUIFNT_*, alignH/alignV"));
	w.Line(_T("// соответствуют HTA_*/VTA_* и передаются в _tgui_DrawStringInRect."));
	w.Line(_T("typedef struct"));
	w.Line(_T("{"));
	w.Line(_T("\tuint8_t\tkind;"));
	w.Line(_T("\tuint8_t\tstyle;"));
	w.Line(_T("\tuint16_t\tborderWidth;\t// толщина контура/линии, px"));
	w.Line(_T("\tuint16_t\tradius;\t\t// скругление Rect или радиус Circle, px"));
	w.Line(_T("\tuint16_t\tcolorFill;\t// RGB565 заливки"));
	w.Line(_T("\tuint16_t\tcolorBorder;\t// RGB565 контура/линии"));
	w.Line(_T("\tint16_t\tx1;"));
	w.Line(_T("\tint16_t\ty1;"));
	w.Line(_T("\tint16_t\tx2;"));
	w.Line(_T("\tint16_t\ty2;"));
	w.Line(_T("\tconst char *text;\t// надпись текста (kind 3), UTF-8; у фигур NULL"));
	w.Line(_T("\tuint8_t\tfont;\t\t// индекс шрифта (GUIFNT_*), 0xFF — не задан"));
	w.Line(_T("\tuint8_t\talignH;\t\t// HTA_LEFT/HTA_CENTER/HTA_RIGHT"));
	w.Line(_T("\tuint8_t\talignV;\t\t// VTA_TOP/VTA_CENTER/VTA_BOTTOM"));
	w.Line(_T("} TguiGeneratedPrimitive;"));
	w.Blank();

	// Экраны проекта: extern'ы и инициализация.
	w.Line(_T("// Экраны проекта (порядок — порядок проекта)."));
	for (size_t s = 0; s < ctx.m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = ctx.m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		CString line;
		line.Format(_T("extern TG_SCREEN\t%s;"), (LPCTSTR)ScreenSymbol(*scr));
		w.Line(line);
		line.Format(_T("extern TG_BUTTON\t%s[];"), (LPCTSTR)ButtonsSymbol(*scr));
		w.Line(line);
	}
	w.Blank();

	w.Line(_T("// Инициализация экранов (заполнение структур значениями проекта)."));
	for (size_t s = 0; s < ctx.m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = ctx.m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		CString line;
		line.Format(_T("void _tgui_Generated_%sInit(void);"), (LPCTSTR)scr->GetName());
		w.Line(line);
	}
	w.Blank();

	w.Line(_T("// Применить настройки GUI проекта к tguiDefaultConfig (вызвать в TGUI_Init"));
	w.Line(_T("// после memset(tgc, 0, ...) и до настройки message box)."));
	w.Line(_T("void TGUI_ApplyGeneratedConfig(void);"));
	w.Line(_T("// Инициализировать все сгенерированные экраны (после TGUI_ApplyGeneratedConfig)."));
	w.Line(_T("void TGUI_InitGenerated(void);"));
	w.Blank();

	w.Line(_T("// Нарисовать примитивы декора в порядке массива (нижний — первым)."));
	w.Line(_T("void TGUI_GeneratedDrawDecor(const TguiGeneratedPrimitive *items, uint16_t count);"));
	w.Blank();

	// Пользовательские функции: прототип нужен и экрану (присваивание указателя),
	// и funcs-заглушке. Одна функция может использоваться несколькими объектами.
	if (!customNames.empty())
	{
		w.Line(_T("// Пользовательские обработчики (реализация — tgui_generated_*funcs.cpp)."));
		for (size_t i = 0; i < customNames.size(); ++i)
		{
			CString line;
			line.Format(_T("void %s(void *tguiobj, void *param);"), (LPCTSTR)customNames[i]);
			w.Line(line);
		}
		w.Blank();
	}

	w.Line(_T("#endif // GUI_GENERATED_TGUI_H"));
	return GuExportWriteGeneratedFile(ctx, _T("tgui/tgui_generated.h"), w);
}

// ============================================================================
// tgui_generated_init.cpp: TG_CONFIG, инициализация экранов и печать декора
// ============================================================================

static BOOL WriteInitCpp(GuExportContext& ctx)
{
	const GuTguiConfig& cfg = ctx.m_project.GetTguiConfig();

	GuExportWriter w;
	w.Line(_T("// tgui_generated_init.cpp : сгенерировано gui_construct (E5)."));
	w.Line(_T("// Ручная правка будет перезаписана при следующем экспорте."));
	w.Blank();
	w.Line(_T("#include \"tgui_generated.h\""));
	for (size_t s = 0; s < ctx.m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = ctx.m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		CString inc;
		inc.Format(_T("#include \"tgui_generated_%s.h\""), (LPCTSTR)scr->GetName());
		w.Line(inc);
	}
	w.Line(_T("#include \"tgui_defaultfuncs.h\""));
	w.Line(_T("#include <string.h>"));
	w.Blank();
	w.Line(_T("// Дисплей прошивки: декор рисуется теми же примитивами, что и элементы."));
	w.Line(_T("extern LcdILI9341 devLcd;"));
	w.Blank();

	// --- TGUI_ApplyGeneratedConfig ---
	w.Line(_T("// Применить «Настройки GUI» проекта к глобальной TG_CONFIG."));
	w.Line(_T("// Вызывать в TGUI_Init() после обнуления tgc и до настройки message box."));
	w.Line(_T("void TGUI_ApplyGeneratedConfig(void)"));
	w.Line(_T("{"));
	CString line;
	line.Format(_T("\ttguiDefaultConfig.scrtextcolor = %s;"), (LPCTSTR)RgbMacro(cfg.m_scrTextColor));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.scrbackcolor = %s;"), (LPCTSTR)RgbMacro(cfg.m_scrBackColor));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.scrfont = %s;"),
		(LPCTSTR)ctx.FontMacro(ctx.ResolveConfigFont(cfg.m_scrFont)));
	w.Line(line);
	w.Blank();

	line.Format(_T("\ttguiDefaultConfig.btntextcolor_en = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnTextColorEn));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btntextcolor_press = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnTextColorPress));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btntextcolor_dis = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnTextColorDis));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btntextcolor_act = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnTextColorAct));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnbackcolor_en = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnBackColorEn));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnbackcolor_press = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnBackColorPress));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnbackcolor_dis = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnBackColorDis));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnbackcolor_act = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnBackColorAct));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnbordercolor_en = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnBorderColorEn));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnbordercolor_press = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnBorderColorPress));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnbordercolor_dis = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnBorderColorDis));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnbordercolor_act = %s;"), (LPCTSTR)RgbMacro(cfg.m_btnBorderColorAct));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnfont = %s;"),
		(LPCTSTR)ctx.FontMacro(ctx.ResolveConfigFont(cfg.m_btnFont)));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btncorner_radius = %d;"), (int)cfg.m_btnCornerRadius);
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.btnborder_width = %d;"), (int)cfg.m_btnBorderWidth);
	w.Line(line);
	w.Blank();

	line.Format(_T("\ttguiDefaultConfig.mb_text_font = %s;"),
		(LPCTSTR)ctx.FontMacro(ctx.ResolveConfigFont(cfg.m_mbTextFont)));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.mb_capt_font = %s;"),
		(LPCTSTR)ctx.FontMacro(ctx.ResolveConfigFont(cfg.m_mbCaptFont)));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.mb_text_color = %s;"), (LPCTSTR)RgbMacro(cfg.m_mbTextColor));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.mb_box_backcolor = %s;"), (LPCTSTR)RgbMacro(cfg.m_mbBoxBackColor));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.mb_capt_textcolor = %s;"), (LPCTSTR)RgbMacro(cfg.m_mbCaptTextColor));
	w.Line(line);
	line.Format(_T("\ttguiDefaultConfig.mb_capt_backcolor = %s;"), (LPCTSTR)RgbMacro(cfg.m_mbCaptBackColor));
	w.Line(line);
	w.Line(_T("}"));
	w.Blank();

	// --- TGUI_InitGenerated ---
	w.Line(_T("// Инициализировать все сгенерированные экраны."));
	w.Line(_T("// Вызывать после TGUI_ApplyGeneratedConfig(); активный экран назначает прошивка."));
	w.Line(_T("void TGUI_InitGenerated(void)"));
	w.Line(_T("{"));
	for (size_t s = 0; s < ctx.m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = ctx.m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		line.Format(_T("\t_tgui_Generated_%sInit();"), (LPCTSTR)scr->GetName());
		w.Line(line);
	}
	w.Line(_T("}"));
	w.Blank();

	// --- TGUI_GeneratedDrawDecor ---
	w.Line(_T("// Нарисовать примитивы декора. Цвета выставляются перед каждым примитивом:"));
	w.Line(_T("// заливка — bgcolor (SetBackColor), контур/линия — frcolor (SetColor)."));
	w.Line(_T("// Комбинированный стиль Fill|Border использует DrawFill*: библиотека"));
	w.Line(_T("// заливает силуэт frcolor и внутренность bgcolor (plan.md §7.5.3)."));
	w.Line(_T("void TGUI_GeneratedDrawDecor(const TguiGeneratedPrimitive *items, uint16_t count)"));
	w.Line(_T("{"));
	w.Line(_T("\tuint16_t i;"));
	w.Blank();
	w.Line(_T("\tfor (i = 0; i < count; i++)"));
	w.Line(_T("\t{"));
	w.Line(_T("\t\tconst TguiGeneratedPrimitive *p = &items[i];"));
	w.Line(_T("\t\tconst uint8_t fill = (uint8_t)(p->style & 0x01);\t// заливка"));
	w.Line(_T("\t\tconst uint8_t border = (uint8_t)(p->style & 0x02);\t// контур"));
	w.Blank();
	w.Line(_T("\t\tswitch (p->kind)"));
	w.Line(_T("\t\t{"));
	w.Line(_T("\t\tcase 0:\t// прямоугольник; radius > 0 — скруглённые углы"));
	w.Line(_T("\t\t\tif (p->radius > 0)"));
	w.Line(_T("\t\t\t{"));
	w.Line(_T("\t\t\t\tif (fill && border)"));
	w.Line(_T("\t\t\t\t{"));
	w.Line(_T("\t\t\t\t\tdevLcd.SetColor(p->colorBorder);"));
	w.Line(_T("\t\t\t\t\tdevLcd.SetBackColor(p->colorFill);"));
	w.Line(_T("\t\t\t\t\tdevLcd.DrawFillRoundRect(p->x1, p->y1, p->x2, p->y2, (int16_t)p->radius, p->borderWidth);"));
	w.Line(_T("\t\t\t\t}"));
	w.Line(_T("\t\t\t\telse if (fill)"));
	w.Line(_T("\t\t\t\t{"));
	w.Line(_T("\t\t\t\t\tdevLcd.SetBackColor(p->colorFill);"));
	w.Line(_T("\t\t\t\t\tdevLcd.FillRoundRect(p->x1, p->y1, p->x2, p->y2, (int16_t)p->radius);"));
	w.Line(_T("\t\t\t\t}"));
	w.Line(_T("\t\t\t\telse if (border)"));
	w.Line(_T("\t\t\t\t{"));
	w.Line(_T("\t\t\t\t\tdevLcd.SetColor(p->colorBorder);"));
	w.Line(_T("\t\t\t\t\tdevLcd.DrawRoundRect(p->x1, p->y1, p->x2, p->y2, (int16_t)p->radius, p->borderWidth);"));
	w.Line(_T("\t\t\t\t}"));
	w.Line(_T("\t\t\t}"));
	w.Line(_T("\t\t\telse"));
	w.Line(_T("\t\t\t{"));
	w.Line(_T("\t\t\t\tif (fill && border)"));
	w.Line(_T("\t\t\t\t{"));
	w.Line(_T("\t\t\t\t\tdevLcd.SetColor(p->colorBorder);"));
	w.Line(_T("\t\t\t\t\tdevLcd.SetBackColor(p->colorFill);"));
	w.Line(_T("\t\t\t\t\tdevLcd.DrawFillRect(p->x1, p->y1, p->x2, p->y2, p->borderWidth);"));
	w.Line(_T("\t\t\t\t}"));
	w.Line(_T("\t\t\t\telse if (fill)"));
	w.Line(_T("\t\t\t\t{"));
	w.Line(_T("\t\t\t\t\tdevLcd.SetBackColor(p->colorFill);"));
	w.Line(_T("\t\t\t\t\tdevLcd.FillRect(p->x1, p->y1, p->x2, p->y2);"));
	w.Line(_T("\t\t\t\t}"));
	w.Line(_T("\t\t\t\telse if (border)"));
	w.Line(_T("\t\t\t\t{"));
	w.Line(_T("\t\t\t\t\tdevLcd.SetColor(p->colorBorder);"));
	w.Line(_T("\t\t\t\t\tdevLcd.DrawRect(p->x1, p->y1, p->x2, p->y2, p->borderWidth);"));
	w.Line(_T("\t\t\t\t}"));
	w.Line(_T("\t\t\t}"));
	w.Line(_T("\t\t\tbreak;"));
	w.Blank();
	w.Line(_T("\t\tcase 1:\t// круг: (x1, y1) — центр, radius — радиус"));
	w.Line(_T("\t\t\tif (fill && border)"));
	w.Line(_T("\t\t\t{"));
	w.Line(_T("\t\t\t\tdevLcd.SetColor(p->colorBorder);"));
	w.Line(_T("\t\t\t\tdevLcd.SetBackColor(p->colorFill);"));
	w.Line(_T("\t\t\t\tdevLcd.DrawFillCircle(p->x1, p->y1, (int16_t)p->radius, p->borderWidth);"));
	w.Line(_T("\t\t\t}"));
	w.Line(_T("\t\t\telse if (fill)"));
	w.Line(_T("\t\t\t{"));
	w.Line(_T("\t\t\t\tdevLcd.SetBackColor(p->colorFill);"));
	w.Line(_T("\t\t\t\tdevLcd.FillCircle(p->x1, p->y1, (int16_t)p->radius);"));
	w.Line(_T("\t\t\t}"));
	w.Line(_T("\t\t\telse if (border)"));
	w.Line(_T("\t\t\t{"));
	w.Line(_T("\t\t\t\tdevLcd.SetColor(p->colorBorder);"));
	w.Line(_T("\t\t\t\tdevLcd.DrawCircle((uint16_t)p->x1, (uint16_t)p->y1, (uint16_t)p->radius, p->borderWidth);"));
	w.Line(_T("\t\t\t}"));
	w.Line(_T("\t\t\tbreak;"));
	w.Blank();
	w.Line(_T("\t\tcase 2:\t// линия: цвет и толщина, заливки у линии нет"));
	w.Line(_T("\t\t\tdevLcd.SetColor(p->colorBorder);"));
	w.Line(_T("\t\t\tdevLcd.DrawLine((uint16_t)p->x1, (uint16_t)p->y1, (uint16_t)p->x2, (uint16_t)p->y2, p->borderWidth);"));
	w.Line(_T("\t\t\tbreak;"));
	w.Blank();
	w.Line(_T("\t\tcase 3:\t// текст: регион заливается colorFill, надпись — colorBorder"));
	w.Line(_T("\t\t{"));
	w.Line(_T("\t\t\tTG_RECT trect;"));
	w.Line(_T("\t\t\tTG_TEXTOPTIONS topt;"));
	w.Line(_T("\t\t\ttrect.left = p->x1;"));
	w.Line(_T("\t\t\ttrect.top = p->y1;"));
	w.Line(_T("\t\t\ttrect.right = p->x2;"));
	w.Line(_T("\t\t\ttrect.bottom = p->y2;"));
	w.Line(_T("\t\t\tmemset(&topt, 0, sizeof(topt));"));
	w.Line(_T("\t\t\ttopt.textalign_h = (p->alignH == 1) ? HTA_CENTER : ((p->alignH == 2) ? HTA_RIGHT : HTA_LEFT);"));
	w.Line(_T("\t\t\ttopt.textalign_v = (p->alignV == 1) ? VTA_CENTER : ((p->alignV == 2) ? VTA_BOTTOM : VTA_TOP);"));
	w.Line(_T("\t\t\t// Фон региона — непрозрачный прямоугольник примитива (как на МК)."));
	w.Line(_T("\t\t\tdevLcd.SetBackColor(p->colorFill);"));
	w.Line(_T("\t\t\tdevLcd.FillRect(p->x1, p->y1, p->x2, p->y2);"));
	w.Line(_T("\t\t\tdevLcd.SetColor(p->colorBorder);"));
	w.Line(_T("\t\t\tdevLcd.SetFont((LCDUI_FONT_TYPE)p->font);"));
	w.Line(_T("\t\t\t_tgui_DrawStringInRect((char*)p->text, &trect, &topt, LCDUI_TEXT_REGULAR);"));
	w.Line(_T("\t\t\tbreak;"));
	w.Line(_T("\t\t}"));
	w.Blank();
	w.Line(_T("\t\tdefault:"));
	w.Line(_T("\t\t\tbreak;"));
	w.Line(_T("\t\t}"));
	w.Line(_T("\t}"));
	w.Line(_T("}"));

	return GuExportWriteGeneratedFile(ctx, _T("tgui/tgui_generated_init.cpp"), w);
}

// ============================================================================
// Per-screen .h/.cpp
// ============================================================================

// Заголовок экрана: счётчик кнопок, макросы идентификаторов, extern'ы, прототипы.
static BOOL WriteScreenHeader(GuExportContext& ctx, const GuScreen& scr)
{
	GuExportWriter w;
	w.Line(_T("// Сгенерировано gui_construct (E5). Ручная правка будет перезаписана."));
	CString line;
	line.Format(_T("// Экран «%s»: макросы кнопок и объявления generated-структур."), (LPCTSTR)scr.GetName());
	w.Line(line);
	line.Format(_T("#ifndef %s"), (LPCTSTR)ScreenHeaderGuard(scr));
	w.Line(line);
	line.Format(_T("#define %s"), (LPCTSTR)ScreenHeaderGuard(scr));
	w.Line(line);
	w.Blank();
	w.Line(_T("#include \"tgui.h\""));
	w.Line(_T("#include \"lcd_ui_fonts.h\""));
	w.Blank();

	// Число реально записываемых кнопок: NULL-элементов в модели не бывает, но
	// индекс массива и btns_count обязаны совпадать с числом блоков инициализации.
	size_t buttonCount = 0;
	for (size_t e = 0; e < scr.GetElementCount(); ++e)
	{
		if (scr.GetElement(e) != NULL)
			++buttonCount;
	}

	line.Format(_T("// Число кнопок экрана (TG_SCREEN::btns_count, UINT8)."));
	w.Line(line);
	line.Format(_T("#define %s %d"), (LPCTSTR)CountMacro(scr), (int)buttonCount);
	w.Line(line);
	w.Blank();

	// Индексы кнопок в массиве tguiScr<Screen>Buttons[] — именованные константы,
	// чтобы прикладной код обращался к кнопке по смыслу (TG_BTN_SCRMAIN_BACK),
	// а не по числу. Значение = позиция в массиве (порядок отрисовки, совпадает с
	// btns_count). Это НЕ модельнее поле TG_BUTTON::button_id — оно печатается
	// в инициализации отдельно и к индексу отношения не имеет.
	// Безымянный enum, а не #define: константы видны отладчику и не подменяют
	// произвольный текст в чужих файлах. При 0 кнопок enum не печатается —
	// пустой enum в C++ недопустим.
	if (buttonCount > 0)
	{
		w.Line(_T("// Индексы кнопок в массиве tguiScr<Screen>Buttons[] (порядок отрисовки)."));
		w.Line(_T("enum"));
		w.Line(_T("{"));
		int buttonIndex = 0;
		for (size_t e = 0; e < scr.GetElementCount(); ++e)
		{
			const GuElement* elem = scr.GetElement(e);
			if (elem == NULL)
				continue;
			line.Format(_T("\t%s = %d,\t// %s (button_id = %d)"),
				(LPCTSTR)ButtonMacro(scr, *elem),
				buttonIndex,
				(LPCTSTR)elem->GetElementName(),
				(int)elem->GetButtonId());
			w.Line(line);
			++buttonIndex;
		}
		w.Line(_T("};"));
		w.Blank();
	}

	line.Format(_T("extern TG_BUTTON\t%s[];"), (LPCTSTR)ButtonsSymbol(scr));
	w.Line(line);
	line.Format(_T("extern TG_SCREEN\t%s;"), (LPCTSTR)ScreenSymbol(scr));
	w.Line(line);
	w.Blank();
	line.Format(_T("void _tgui_Generated_%sInit(void);"), (LPCTSTR)scr.GetName());
	w.Line(line);
	if (scr.HasDecor())
	{
		w.Blank();
		w.Line(_T("// Отрисовка экрана с декором: фон → примитивы декора → кнопки."));
		line.Format(_T("void %s(void *tguiobj, void *param);"), (LPCTSTR)scr.MakeDecorPaintName());
		w.Line(line);
	}
	w.Blank();
	line.Format(_T("#endif // %s"), (LPCTSTR)ScreenHeaderGuard(scr));
	w.Line(line);

	CString rel;
	rel.Format(_T("%s.h"), (LPCTSTR)ScreenFileBase(scr));
	return GuExportWriteGeneratedFile(ctx, rel, w);
}

// Таблица примитивов декора и декорная функция отрисовки экрана.
static void WriteScreenDecor(GuExportContext& ctx, const GuScreen& scr, GuExportWriter& w)
{
	CString line;
	line.Format(_T("// Примитивы фона экрана «%s» в порядке отрисовки (нижний — первым)."),
		(LPCTSTR)scr.GetName());
	w.Line(line);
	line.Format(_T("static const TguiGeneratedPrimitive %s[] ="), (LPCTSTR)DecorSymbol(scr));
	w.Line(line);
	w.Line(_T("{"));
	for (size_t p = 0; p < scr.GetPrimitiveCount(); ++p)
	{
		const GuPrimitive* prim = scr.GetPrimitive(p);
		if (prim == NULL)
			continue;
		line.Format(_T("\t{ %d, %d, %d, %d, 0x%04X, 0x%04X, %d, %d, %d, %d, %s, %s, %d, %d },"),
			(int)prim->kind, (int)prim->style,
			(int)prim->borderWidth, (int)prim->radius,
			(unsigned int)prim->colorFill, (unsigned int)prim->colorBorder,
			(int)prim->x1, (int)prim->y1, (int)prim->x2, (int)prim->y2,
			// У фигур текста нет: NULL и «не задан», чтобы строка таблицы читалась
			// единообразно, а цвета/геометрия остались на своих местах.
			(prim->kind == GuPrim_Text) ? (LPCTSTR)GuExportTextLiteral(prim->text) : _T("NULL"),
			(prim->kind == GuPrim_Text)
				? (LPCTSTR)ctx.FontMacro(ctx.ResolvePrimitiveFont(scr, *prim)) : _T("0xFF"),
			(prim->kind == GuPrim_Text) ? (int)prim->alignH : 0,
			(prim->kind == GuPrim_Text) ? (int)prim->alignV : 0);
		w.Line(line);
	}
	w.Line(_T("};"));
	w.Blank();

	line.Format(_T("// Отрисовка экрана «%s»: фон, декор, затем кнопки."), (LPCTSTR)scr.GetName());
	w.Line(line);
	w.Line(_T("// Повторяет _tgui_DefaultScreenPaint, но между фоном и кнопками печатает"));
	w.Line(_T("// примитивы фона; bgimagename до E6 не выгружается (NULL)."));
	line.Format(_T("void %s(void *tguiobj, void *param)"), (LPCTSTR)scr.MakeDecorPaintName());
	w.Line(line);
	w.Line(_T("{"));
	w.Line(_T("\tTG_SCREEN *thisscr = (TG_SCREEN*)tguiobj;"));
	w.Line(_T("\tuint16_t oldcolor;"));
	w.Line(_T("\tuint16_t oldbackcolor;"));
	w.Line(_T("\tLCDUI_FONT_TYPE oldfont;"));
	w.Line(_T("\tuint8_t i;"));
	w.Blank();
	w.Line(_T("\t(void)param;"));
	w.Blank();
	w.Line(_T("\toldcolor = devLcd.GetCurrentColor();"));
	w.Line(_T("\toldbackcolor = devLcd.GetCurrentBackColor();"));
	w.Line(_T("\toldfont = devLcd.GetCurrentFont();"));
	w.Blank();
	w.Line(_T("\t// Фон экрана: Fill* красит bgcolor, а не frcolor (как в прошивке)."));
	w.Line(_T("\tdevLcd.SetBackColor(thisscr->backcolor);"));
	w.Line(_T("\tdevLcd.FillRect(0, 0, devLcd.GetScreenWidth() - 1, devLcd.GetScreenHeight() - 1);"));
	w.Blank();
	w.Line(_T("\t// Декор — часть фона, поэтому до кнопок."));
	const CString decor = DecorSymbol(scr);
	line.Format(_T("\tTGUI_GeneratedDrawDecor(%s, (uint16_t)(sizeof(%s) / sizeof(%s[0])));"),
		(LPCTSTR)decor, (LPCTSTR)decor, (LPCTSTR)decor);
	w.Line(line);
	w.Blank();
	w.Line(_T("\tfor (i = 0; i < thisscr->btns_count; i++)"));
	w.Line(_T("\t{"));
	w.Line(_T("\t\tif (thisscr->buttons[i].funcs._call_paint != NULL)"));
	w.Line(_T("\t\t\tthisscr->buttons[i].funcs._call_paint(&(thisscr->buttons[i]), 0);"));
	w.Line(_T("\t\tthisscr->buttons[i].options.needrepaint = 0;"));
	w.Line(_T("\t}"));
	w.Blank();
	w.Line(_T("\tdevLcd.SetColor(oldcolor);"));
	w.Line(_T("\tdevLcd.SetBackColor(oldbackcolor);"));
	w.Line(_T("\tdevLcd.SetFont(oldfont);"));
	w.Line(_T("}"));
	w.Blank();

	(void)ctx;
}

// Одна кнопка: memset и присваивания 1:1 с полями TG_BUTTON.
// Позиция в массиве пишется именованной константой TG_BTN_<SCR>_<ELEM> из
// заголовка экрана — в коде сразу видно, к какому элементу идёт обращение.
static void WriteOneButton(GuExportContext& ctx, const GuScreen& scr, const GuElement& elem,
	GuExportWriter& w)
{
	CString line;
	line.Format(_T("\t// %s"), (LPCTSTR)elem.GetElementName());
	w.Line(line);
	line.Format(_T("\t{"));
	w.Line(line);
	line.Format(_T("\t\tTG_BUTTON *tgb = &%s[%s];"),
		(LPCTSTR)ButtonsSymbol(scr), (LPCTSTR)ButtonMacro(scr, elem));
	w.Line(line);
	w.Line(_T("\t\tmemset(tgb, 0, sizeof(TG_BUTTON));"));
	w.Line(_T("\t\t// bgimagename_* = NULL: изображения не выгружаются до E6 (memset)."));

	line.Format(_T("\t\ttgb->button_id = %d;"), (int)elem.GetButtonId());
	w.Line(line);
	line.Format(_T("\t\ttgb->group_id = %d;"), (int)elem.GetGroupId());
	w.Line(line);

	const GuRect& pos = elem.GetPosition();
	line.Format(_T("\t\ttgb->position.left = %d;"), (int)pos.left);
	w.Line(line);
	line.Format(_T("\t\ttgb->position.top = %d;"), (int)pos.top);
	w.Line(line);
	line.Format(_T("\t\ttgb->position.right = %d;"), (int)pos.right);
	w.Line(line);
	line.Format(_T("\t\ttgb->position.bottom = %d;"), (int)pos.bottom);
	w.Line(line);

	w.Line(_T("\t\ttgb->parentscreen = tgs;"));
	int childIndex = -1;
	const GuScreen* child = ctx.FindScreen(elem.GetChildScreenName(), childIndex);
	if (child != NULL)
	{
		line.Format(_T("\t\ttgb->childscreen = &%s;"), (LPCTSTR)ScreenSymbol(*child));
		w.Line(line);
	}
	else
	{
		w.Line(_T("\t\ttgb->childscreen = NULL;"));
	}

	line.Format(_T("\t\ttgb->text = %s;"), (LPCTSTR)GuExportTextLiteral(elem.GetTextUtf8()));
	w.Line(line);

	const GuRect text = elem.GetTextPosition();
	line.Format(_T("\t\ttgb->textposition.left = %d;"), (int)text.left);
	w.Line(line);
	line.Format(_T("\t\ttgb->textposition.top = %d;"), (int)text.top);
	w.Line(line);
	line.Format(_T("\t\ttgb->textposition.right = %d;"), (int)text.right);
	w.Line(line);
	line.Format(_T("\t\ttgb->textposition.bottom = %d;"), (int)text.bottom);
	w.Line(line);

	line.Format(_T("\t\ttgb->font = %s;"),
		(LPCTSTR)ctx.FontMacro(ctx.ResolveElementFont(scr, elem)));
	w.Line(line);
	line.Format(_T("\t\ttgb->textcolor_en = %s;"), (LPCTSTR)RgbMacro(elem.GetTextColorEn()));
	w.Line(line);
	line.Format(_T("\t\ttgb->textcolor_press = %s;"), (LPCTSTR)RgbMacro(elem.GetTextColorPress()));
	w.Line(line);
	line.Format(_T("\t\ttgb->textcolor_dis = %s;"), (LPCTSTR)RgbMacro(elem.GetTextColorDis()));
	w.Line(line);
	line.Format(_T("\t\ttgb->textcolor_act = %s;"), (LPCTSTR)RgbMacro(elem.GetTextColorAct()));
	w.Line(line);
	line.Format(_T("\t\ttgb->backcolor_en = %s;"), (LPCTSTR)RgbMacro(elem.GetBackColorEn()));
	w.Line(line);
	line.Format(_T("\t\ttgb->backcolor_press = %s;"), (LPCTSTR)RgbMacro(elem.GetBackColorPress()));
	w.Line(line);
	line.Format(_T("\t\ttgb->backcolor_dis = %s;"), (LPCTSTR)RgbMacro(elem.GetBackColorDis()));
	w.Line(line);
	line.Format(_T("\t\ttgb->backcolor_act = %s;"), (LPCTSTR)RgbMacro(elem.GetBackColorAct()));
	w.Line(line);
	line.Format(_T("\t\ttgb->btnbordercolor_en = %s;"), (LPCTSTR)RgbMacro(elem.GetBorderColorEn()));
	w.Line(line);
	line.Format(_T("\t\ttgb->btnbordercolor_press = %s;"), (LPCTSTR)RgbMacro(elem.GetBorderColorPress()));
	w.Line(line);
	line.Format(_T("\t\ttgb->btnbordercolor_dis = %s;"), (LPCTSTR)RgbMacro(elem.GetBorderColorDis()));
	w.Line(line);
	line.Format(_T("\t\ttgb->btnbordercolor_act = %s;"), (LPCTSTR)RgbMacro(elem.GetBorderColorAct()));
	w.Line(line);
	line.Format(_T("\t\ttgb->corner_radius = %d;"), (int)elem.GetCornerRadius());
	w.Line(line);
	line.Format(_T("\t\ttgb->border_width = %d;"), (int)elem.GetBorderWidth());
	w.Line(line);

	w.Line(_T("\t\t// options: active/pressed/disabled/needrepaint — состояние выполнения,"));
	w.Line(_T("\t\t// в generated не присваиваются (остаются 0 после memset)."));
	line.Format(_T("\t\ttgb->options.repaintonpress = %d;"), elem.GetRepaintOnPress() ? 1 : 0);
	w.Line(line);
	line.Format(_T("\t\ttgb->options.bgpaint = %s;"), (LPCTSTR)BgPaintMacro(elem.GetBgPaint()));
	w.Line(line);

	line.Format(_T("\t\ttgb->textoptions.textalign_h = %s;"), (LPCTSTR)AlignHMacro(elem.GetTextAlignH()));
	w.Line(line);
	line.Format(_T("\t\ttgb->textoptions.textalign_v = %s;"), (LPCTSTR)AlignVMacro(elem.GetTextAlignV()));
	w.Line(line);

	line.Format(_T("\t\ttgb->funcs._call_paint = %s;"), (LPCTSTR)ElementPaintFunc(elem));
	w.Line(line);
	line.Format(_T("\t\ttgb->funcs._call_press = %s;"),
		(LPCTSTR)ElementPressFunc(elem.GetCallPress(), elem.GetCustomCallPressName()));
	w.Line(line);
	line.Format(_T("\t\ttgb->funcs._call_longpress = %s;"),
		(LPCTSTR)ElementPressFunc(elem.GetCallLongpress(), elem.GetCustomCallLongpressName()));
	w.Line(line);
	line.Format(_T("\t\ttgb->funcs._call_process = %s;"), (LPCTSTR)ElementProcessFunc(elem));
	w.Line(line);
	w.Line(_T("\t}"));
	w.Blank();
}

// Реализация экрана: массивы, декор, _tgui_Generated_<Screen>Init().
static BOOL WriteScreenCpp(GuExportContext& ctx, const GuScreen& scr)
{
	GuExportWriter w;
	w.Line(_T("// Сгенерировано gui_construct (E5). Ручная правка будет перезаписана."));
	CString line;
	line.Format(_T("// Экран «%s»: массивы кнопок и инициализация TG_SCREEN/TG_BUTTON."),
		(LPCTSTR)scr.GetName());
	w.Line(line);
	line.Format(_T("#include \"tgui_generated_%s.h\""), (LPCTSTR)scr.GetName());
	w.Line(line);
	w.Line(_T("#include \"tgui_generated.h\""));
	w.Line(_T("#include \"tgui_defaultfuncs.h\""));
	w.Line(_T("#include <string.h>"));
	if (scr.HasDecor())
	{
		w.Line(_T("#include \"ili9341.h\""));
		w.Line(_T("// Дисплей прошивки: декор рисуется примитивами библиотеки."));
		w.Line(_T("extern LcdILI9341 devLcd;"));
	}
	w.Blank();

	line.Format(_T("// Кнопки экрана: порядок = порядок отрисовки (верхний — последним)."));
	w.Line(line);
	line.Format(_T("// При 0 кнопок размер массива 1: C++ не допускает массив нулевого размера."));
	w.Line(line);
	line.Format(_T("TG_BUTTON %s[%s > 0 ? %s : 1];"),
		(LPCTSTR)ButtonsSymbol(scr), (LPCTSTR)CountMacro(scr), (LPCTSTR)CountMacro(scr));
	w.Line(line);
	line.Format(_T("TG_SCREEN %s;"), (LPCTSTR)ScreenSymbol(scr));
	w.Line(line);
	w.Blank();

	if (scr.HasDecor())
		WriteScreenDecor(ctx, scr, w);

	// Инициализация экрана.
	line.Format(_T("// Заполнить экран «%s» значениями проекта."), (LPCTSTR)scr.GetName());
	w.Line(line);
	w.Line(_T("// Вызывается из TGUI_InitGenerated(); повторный вызов безопасен."));
	line.Format(_T("void _tgui_Generated_%sInit(void)"), (LPCTSTR)scr.GetName());
	w.Line(line);
	w.Line(_T("{"));
	line.Format(_T("\tTG_SCREEN *tgs = &%s;"), (LPCTSTR)ScreenSymbol(scr));
	w.Line(line);
	w.Blank();
	w.Line(_T("\tmemset(tgs, 0, sizeof(TG_SCREEN));"));
	w.Blank();

	// prevscreen: ссылка по имени; «висячая» ссылка даёт NULL (preflight предупредил).
	int prevIndex = -1;
	const GuScreen* prev = ctx.FindScreen(scr.GetPrevScreenName(), prevIndex);
	if (prev != NULL)
	{
		line.Format(_T("\ttgs->prevscreen = &%s;"), (LPCTSTR)ScreenSymbol(*prev));
		w.Line(line);
	}
	else
	{
		w.Line(_T("\ttgs->prevscreen = NULL;"));
	}
	line.Format(_T("\ttgs->btns_count = (uint8_t)%s;"), (LPCTSTR)CountMacro(scr));
	w.Line(line);
	line.Format(_T("\ttgs->buttons = %s;"), (LPCTSTR)ButtonsSymbol(scr));
	w.Line(line);
	line.Format(_T("\ttgs->font = %s;"),
		(LPCTSTR)ctx.FontMacro(ctx.ResolveScreenFont(scr)));
	w.Line(line);
	line.Format(_T("\ttgs->textcolor = %s;"), (LPCTSTR)RgbMacro(scr.GetTextColor()));
	w.Line(line);
	line.Format(_T("\ttgs->backcolor = %s;"), (LPCTSTR)RgbMacro(scr.GetBackColor()));
	w.Line(line);
	w.Line(_T("\t// tgs->bgimagename = NULL: изображения не выгружаются до E6 (memset)."));
	line.Format(_T("\ttgs->funcs._callpaint = %s;"), (LPCTSTR)ScreenPaintFunc(scr));
	w.Line(line);
	line.Format(_T("\ttgs->funcs._process = %s;"), (LPCTSTR)ScreenProcessFunc(scr));
	w.Line(line);
	w.Blank();

	for (size_t e = 0; e < scr.GetElementCount(); ++e)
	{
		const GuElement* elem = scr.GetElement(e);
		if (elem == NULL)
			continue;
		WriteOneButton(ctx, scr, *elem, w);
	}
	// Пустой экран: тело уже содержит memset и присваивания, блоков кнопок нет.
	w.Line(_T("}"));

	CString rel;
	rel.Format(_T("%s.cpp"), (LPCTSTR)ScreenFileBase(scr));
	return GuExportWriteGeneratedFile(ctx, rel, w);
}

// ============================================================================
// Create-once funcs-заглушки
// ============================================================================

// TRUE — файл уже существует (заглушки не перезаписываются никогда).
static BOOL FileExists(LPCTSTR path)
{
	const DWORD attr = ::GetFileAttributes(path);
	return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// Создать funcs.h/.cpp экрана, если их ещё нет. names — функции, ВПЕРВЫЕ
// встреченные на этом экране (одинаковое имя на нескольких экранах — одна заглушка).
static void WriteScreenStubs(GuExportContext& ctx, const GuScreen& scr,
	const std::vector<CString>& names)
{
	if (names.empty())
		return;

	CString base;
	base.Format(_T("tgui/tgui_generated_%sfuncs"), (LPCTSTR)scr.GetName());
	CString headerRel = base + _T(".h");
	CString cppRel = base + _T(".cpp");

	CString headerSlash(headerRel);
	headerSlash.Replace(_T('/'), _T('\\'));
	CString cppSlash(cppRel);
	cppSlash.Replace(_T('/'), _T('\\'));
	const CString headerFull = ctx.m_root + _T("\\") + headerSlash;
	const CString cppFull = ctx.m_root + _T("\\") + cppSlash;

	// Если файлы уже есть — не трогаем: там пользовательский код.
	if (FileExists(headerFull) || FileExists(cppFull))
	{
		ctx.m_report.m_keptFiles.push_back(headerRel);
		ctx.m_report.m_keptFiles.push_back(cppRel);
		CString msg;
		msg.Format(_T("Экран «%s»: funcs-файлы уже существуют и не перезаписывались (%s, %s). ")
			_T("Новые функции добавьте в них вручную."),
			(LPCTSTR)scr.GetName(), (LPCTSTR)headerRel, (LPCTSTR)cppRel);
		ctx.Warning(msg);
		return;
	}

	GuExportWriter header;
	header.Line(_T("// Сгенерировано gui_construct (E5). Файл создаётся ОДИН РАЗ:"));
	header.Line(_T("// экспорт его не перезаписывает — здесь живёт пользовательский код."));
	CString line;
	line.Format(_T("#ifndef %s"), (LPCTSTR)FuncsHeaderGuard(scr));
	header.Line(line);
	line.Format(_T("#define %s"), (LPCTSTR)FuncsHeaderGuard(scr));
	header.Line(line);
	header.Blank();
	header.Line(_T("#include \"tgui.h\""));
	// Обработчики по умолчанию (_tgui_DefaultButtonPaint и т.п.) объявлены здесь:
	// тело сгенерированной заглушки начинается с их вызова.
	header.Line(_T("#include \"tgui_defaultfuncs.h\""));
	header.Blank();
	line.Format(_T("// Обработчики экрана «%s» и его элементов."), (LPCTSTR)scr.GetName());
	header.Line(line);
	for (size_t i = 0; i < names.size(); ++i)
	{
		line.Format(_T("void %s(void *tguiobj, void *param);"), (LPCTSTR)names[i]);
		header.Line(line);
	}
	header.Blank();
	line.Format(_T("#endif // %s"), (LPCTSTR)FuncsHeaderGuard(scr));
	header.Line(line);

	GuExportWriter cpp;
	cpp.Line(_T("// Сгенерировано gui_construct (E5). Файл создаётся ОДИН РАЗ:"));
	cpp.Line(_T("// экспорт его не перезаписывает — реализуйте обработчики здесь."));
	line.Format(_T("#include \"tgui_generated_%sfuncs.h\""), (LPCTSTR)scr.GetName());
	cpp.Line(line);
	// Обработчики по умолчанию: их вызывает тело каждой заглушки, поэтому
	// include нужен и в .cpp (не полагаемся на транзитивное включение).
	cpp.Line(_T("#include \"tgui_defaultfuncs.h\""));
	cpp.Blank();
	for (size_t i = 0; i < names.size(); ++i)
	{
		line.Format(_T("void %s(void *tguiobj, void *param)"), (LPCTSTR)names[i]);
		cpp.Line(line);
		cpp.Line(_T("{"));
		cpp.Line(_T("\t(void)tguiobj;"));
		cpp.Line(_T("\t(void)param;"));
		cpp.Line(_T("\t// TODO: обработчик сгенерирован как заглушка."));

		// Вызов типового обработчика tgui: заглушка сразу повторяет поведение
		// прошивки (как если бы пользовательская функция не задавалась), а
		// собственный код можно дописать до или после вызова.
		switch (StubKindForName(scr, names[i]))
		{
		case GuStub_ButtonPaint:
			cpp.Line(_T("\t_tgui_DefaultButtonPaint(tguiobj, param);"));
			break;
		case GuStub_ButtonProcess:
			cpp.Line(_T("\t_tgui_DefaultButtonProcess(tguiobj, param);"));
			break;
		case GuStub_ScreenPaint:
			cpp.Line(_T("\t_tgui_DefaultScreenPaint(tguiobj, param);"));
			break;
		case GuStub_ScreenProcess:
			cpp.Line(_T("\t_tgui_DefaultScreenProcess(tguiobj, param);"));
			break;
		case GuStub_None:
		default:
			// У press/longpress обработчика по умолчанию нет: оставляем пусто,
			// чтобы заглушка не подменяла переход, заданный в поле функции.
			cpp.Line(_T("\t// Обработчика по умолчанию для press/longpress нет."));
			break;
		}
		cpp.Line(_T("}"));
		cpp.Blank();
	}

	// Пишем оба файла; каждый сохраняется атомарно. Это create-once файлы
	// пользователя: в манифест экспорта они не попадают (userFile = TRUE).
	if (!GuExportWriteGeneratedFile(ctx, headerRel, header, TRUE))
		return;
	GuExportWriteGeneratedFile(ctx, cppRel, cpp, TRUE);
}

// ============================================================================
// Точка входа генератора экранов
// ============================================================================

BOOL GuExportWriteScreens(GuExportContext& ctx)
{
	// 1) Пользовательские имена: общий список (для прототипов в общем заголовке)
	//    и владелец первого вхождения (для create-once заглушек).
	std::vector<CString> allCustom;
	std::vector<size_t> ownerScreen;	// индекс экрана-владельца заглушки
	for (size_t s = 0; s < ctx.m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = ctx.m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		std::vector<CString> local;
		CollectScreenCustomNames(*scr, local);
		for (size_t i = 0; i < local.size(); ++i)
		{
			if (!ListContains(allCustom, local[i]))
			{
				allCustom.push_back(local[i]);
				ownerScreen.push_back(s);
			}
		}
	}

	if (!WriteCommonHeader(ctx, allCustom))
		return FALSE;
	if (!WriteInitCpp(ctx))
		return FALSE;

	// 2) Экраны: заголовок и реализация.
	for (size_t s = 0; s < ctx.m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = ctx.m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		if (!WriteScreenHeader(ctx, *scr))
			return FALSE;
		if (!WriteScreenCpp(ctx, *scr))
			return FALSE;
	}

	// 3) Заглушки: только функции, впервые встреченные на этом экране.
	for (size_t s = 0; s < ctx.m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = ctx.m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		std::vector<CString> local;
		CollectScreenCustomNames(*scr, local);
		std::vector<CString> firstHere;
		for (size_t i = 0; i < local.size(); ++i)
		{
			for (size_t n = 0; n < allCustom.size(); ++n)
			{
				if (allCustom[n] == local[i] && ownerScreen[n] == s)
				{
					firstHere.push_back(local[i]);
					break;
				}
			}
		}
		WriteScreenStubs(ctx, *scr, firstHere);
	}

	return !ctx.m_report.HasErrors();
}
