// GuExportScreens.cpp : генерация tgui-кода экранов (E6, docs/plan_export.md).
//
// На каждый экран пишутся <screen>.h/<screen>.cpp: массивы TG_BUTTON, сам TG_SCREEN,
// функция _tgui_Generated_<Screen>Init() и (при примитивах фона или фон-картинке)
// собственная отрисовка _tgui_<Screen>ScreenPaint(): фон/декор, затем кнопки.
// Пользовательские обработчики — в отдельных funcs-файлах, которые создаются ОДИН
// РАЗ: существующий пользовательский код экспорт не перезаписывает, но дописывает
// в них прототипы и заглушки новых обработчиков (аддитивное дополнение).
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

// Константа id экрана в enum TGSE_SCREENS: TGS_<UPPER_SCREEN>_ID.
static CString ScreenIdMacro(const GuScreen& scr)
{
	return CString(_T("TGS_")) + GuExportUpper(scr.GetName()) + _T("_ID");
}

// Константа id элемента в enum TGSE_ELEMENTS: TGE_<UPPER_ELEMENT>_ID.
static CString ElementIdMacro(const GuElement& elem)
{
	return CString(_T("TGE_")) + GuExportUpper(elem.GetElementName()) + _T("_ID");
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

// funcs._callpaint экрана: фон/декор → производное имя, Custom → имя, иначе Default.
static CString ScreenPaintFunc(const GuScreen& scr)
{
	if (scr.RequiresGeneratedPaint())
		return scr.MakeDecorPaintName();
	if (scr.GetCallPaintKind() == GuScreenFunc_Custom)
		return scr.GetCustomCallPaintName();
	return CString(_T("_tgui_DefaultScreenPaint"));
}

// funcs._process экрана: Default → _tgui_DefaultScreenProcess, Custom → имя.
static CString ScreenProcessFunc(const GuScreen& scr)
{
	if (scr.GetCallProcessKind() == GuScreenFunc_Custom)
		return scr.GetCustomCallProcessName();
	return CString(_T("_tgui_DefaultScreenProcess"));
}

// options.bgpaint: BGP_IMAGE выгружается как есть — прошивка рисует
// bgimagename_<state> через _tgui_DrawCimg (сигнатура без размера, E6).
static CString BgPaintMacro(GuBgPaint paint)
{
	switch (paint)
	{
	case GuBgPaint_None:	return CString(_T("BGP_NONE"));
	case GuBgPaint_Screen:	return CString(_T("BGP_SCREEN"));
	case GuBgPaint_Image:	return CString(_T("BGP_IMAGE"));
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
	if (scr.GetCallPaintKind() == GuScreenFunc_Custom && !scr.RequiresGeneratedPaint())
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

// Вид пользовательской функции: определяет сигнатуру заглушки (process —
// bool (void*, void*, bool), остальные — void (void*, void*)) и действие тела:
// вызов типового обработчика и, для press/longpress кнопок, выставление события.
enum GuExportStubKind
{
	GuStub_None = 0,		// не определён (заглушка без тела)
	GuStub_ButtonPaint,		// элемент: _tgui_DefaultButtonPaint
	GuStub_ButtonProcess,	// элемент: _tgui_DefaultButtonProcess
	GuStub_ButtonPress,		// элемент: событие RELEASE + _tgui_DefaultButtonPress
	GuStub_ButtonLongpress,	// элемент: событие LONGPRESS + _tgui_DefaultButtonLongpress
	GuStub_ScreenPaint,		// экран: _tgui_DefaultScreenPaint
	GuStub_ScreenProcess	// экран: _tgui_DefaultScreenProcess
};

// TRUE — вид заглушки использует сигнатуру processfunc (bool, третий аргумент).
static BOOL StubKindIsProcess(GuExportStubKind kind)
{
	return kind == GuStub_ButtonProcess || kind == GuStub_ScreenProcess;
}

// Строка прототипа функции для заголовков (tgui_generated.h / funcs.h).
// process-обработчики в tgui.h имеют тип processfunc — bool (void*, void*, bool);
// остальные (paint/press/longpress) — void (void*, void*).
static CString FuncPrototypeLine(const CString& name, GuExportStubKind kind)
{
	CString line;
	if (StubKindIsProcess(kind))
		line.Format(_T("bool %s(void *tguiobj, void *param, bool processed);"), (LPCTSTR)name);
	else
		line.Format(_T("void %s(void *tguiobj, void *param);"), (LPCTSTR)name);
	return line;
}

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

	if (scr.GetCallPaintKind() == GuScreenFunc_Custom && !scr.RequiresGeneratedPaint()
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
		if (elem->GetCallPress() == GuElementFunc_Custom
			&& elem->GetCustomCallPressName() == name)
			return GuStub_ButtonPress;
		if (elem->GetCallLongpress() == GuElementFunc_Custom
			&& elem->GetCustomCallLongpressName() == name)
			return GuStub_ButtonLongpress;
	}
	return GuStub_None;
}

// ============================================================================
// Общий заголовок tgui_generated.h
// ============================================================================

static BOOL WriteCommonHeader(GuExportContext& ctx, const std::vector<CString>& customNames,
	const std::vector<GuExportStubKind>& customKinds)
{
	GuExportWriter w;
	w.Line(_T("// tgui_generated.h : сгенерировано gui_construct (E6)."));
	w.Line(_T("// Ручная правка будет перезаписана при следующем экспорте."));
	w.Line(_T("// Общие объявления generated-набора tgui: экраны, декор, изображения и инициализация."));
	w.Line(_T("#ifndef GUI_GENERATED_TGUI_H"));
	w.Line(_T("#define GUI_GENERATED_TGUI_H"));
	w.Blank();
	w.Line(_T("#include <stdint.h>"));
	w.Line(_T("#include \"tgui.h\""));
	w.Blank();

	// Тип примитива декора. Порядок и смысл полей — как у GuPrimitive (модель),
	// поэтому массив декора заполняется значениями из .guip без преобразований.
	w.Line(_T("// Примитив фона экрана в сгенерированном виде (декоративный слой)."));
	w.Line(_T("// kind: 0 — прямоугольник, 1 — круг, 2 — линия, 3 — текст, 4 — изображение;"));
	w.Line(_T("// style: бит 0 — заливка, бит 1 — контур; цвета — RGB565."));
	w.Line(_T("// Текст: text — UTF-8 надпись (NULL у фигур), font — GUIFNT_*, alignH/alignV"));
	w.Line(_T("// соответствуют HTA_*/VTA_* и передаются в _tgui_DrawStringInRect."));
	w.Line(_T("// Изображение: image — массив cimg из images/<name>.cpp (NULL у остальных видов),"));
	w.Line(_T("// (x1, y1) — левый верхний угол; рисуется через _tgui_DrawCimg."));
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
	w.Line(_T("\tconst char *text;\t// надпись текста (kind 3), UTF-8; у прочих NULL"));
	w.Line(_T("\tuint8_t\tfont;\t\t// индекс шрифта (GUIFNT_*), 0xFF — не задан"));
	w.Line(_T("\tuint8_t\talignH;\t\t// HTA_LEFT/HTA_CENTER/HTA_RIGHT"));
	w.Line(_T("\tuint8_t\talignV;\t\t// VTA_TOP/VTA_CENTER/VTA_BOTTOM"));
	w.Line(_T("\tconst uint8_t *image;\t// байты cimg (kind 4), у прочих NULL"));
	w.Line(_T("} TguiGeneratedPrimitive;"));
	w.Blank();

	// Используемые изображения проекта: массивы cimg из images/<name>.cpp.
	// Объявления здесь, чтобы per-screen файлы видели символы без лишних include.
	if (!ctx.m_images.empty())
	{
		w.Line(_T("// Изображения проекта (cimg-массивы из images/<name>.cpp)."));
		w.Line(_T("// extern \"C\": определения в .cpp дают символы с C-линковкой."));
		w.Line(_T("// const: сами массивы в images/<name>.cpp лежат во FLASH, не в RAM;"));
		w.Line(_T("// поля tgui (char*/uint8_t*) получают их через явное приведение const."));
		w.Line(_T("extern \"C\" {"));
		for (size_t i = 0; i < ctx.m_images.size(); ++i)
		{
			CString line;
			// const-объявление обязано совпадать с определением images/<name>.cpp,
			// иначе символ не слинкуется; массив только читается отрисовкой.
			line.Format(_T("extern const unsigned char\t%s[%u];"),
				(LPCTSTR)ctx.m_images[i].m_name, (unsigned)ctx.m_images[i].m_cimg.size());
			w.Line(line);
		}
		w.Line(_T("}"));
		w.Blank();
	}

	// --- Идентификаторы экранов и элементов (сквозная нумерация без пропусков) ---
	// id экрана = индекс в списке экранов проекта; id элемента = сквозной индекс
	// при обходе экранов (в порядке проекта) и элементов внутри экрана.
	// Значения совпадают с индексами в глобальных списках tgui_screenlist[] /
	// tgui_elementlist[] (определены в tgui/tgui_elements.cpp).
	{
		const size_t screenCount = ctx.m_project.GetScreenCount();
		w.Line(_T("// Идентификаторы экранов (id = индекс в tgui_screenlist[])."));
		if (screenCount > 0)
		{
			w.Line(_T("enum TGSE_SCREENS"));
			w.Line(_T("{"));
			for (size_t s = 0; s < screenCount; ++s)
			{
				const GuScreen* scr = ctx.m_project.GetScreen(s);
				CString line;
				line.Format(_T("\tTGS_%s_ID = %d,\t// экран «%s»"),
					(LPCTSTR)GuExportUpper(scr->GetName()), (int)s, (LPCTSTR)scr->GetName());
				w.Line(line);
			}
			w.Line(_T("};"));
		}
		CString line;
		line.Format(_T("#define TG_SE_SCREENS_COUNT %d"), (int)screenCount);
		w.Line(line);
		w.Blank();

		const size_t elemTotal = ctx.m_project.GetElementCountTotal();
		w.Line(_T("// Идентификаторы элементов всех экранов (сквозная нумерация по проекту)."));
		if (elemTotal > 0)
		{
			w.Line(_T("enum TGSE_ELEMENTS"));
			w.Line(_T("{"));
			for (size_t s = 0; s < screenCount; ++s)
			{
				const GuScreen* scr = ctx.m_project.GetScreen(s);
				for (size_t e = 0; e < scr->GetElementCount(); ++e)
				{
					const GuElement* elem = scr->GetElement(e);
					if (elem == NULL)
						continue;
					const int id = ctx.m_project.GetElementId(scr, e);
					line.Format(_T("\tTGE_%s_ID = %d,\t// экран «%s», элемент «%s»"),
						(LPCTSTR)GuExportUpper(elem->GetElementName()), id,
						(LPCTSTR)scr->GetName(), (LPCTSTR)elem->GetElementName());
					w.Line(line);
				}
			}
			w.Line(_T("};"));
		}
		line.Format(_T("#define TG_SE_ELEMENTS_COUNT %d"), (int)elemTotal);
		w.Line(line);
		w.Blank();

		// Списки — const-указатели (сам массив в FLASH), адресаты остаются в RAM.
		w.Line(_T("// Глобальные списки указателей на канонические экраны и кнопки"));
		w.Line(_T("// (определены в tgui/tgui_elements.cpp); индекс = id из TGSE_*."));
		w.Line(_T("// Массив — const-указатели: сам список размещается во FLASH."));
		w.Line(_T("extern TG_SCREEN * const tgui_screenlist[TG_SE_SCREENS_COUNT > 0 ? TG_SE_SCREENS_COUNT : 1];"));
		w.Line(_T("extern TG_BUTTON * const tgui_elementlist[TG_SE_ELEMENTS_COUNT > 0 ? TG_SE_ELEMENTS_COUNT : 1];"));
		w.Blank();
	}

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
			const GuExportStubKind kind = (i < customKinds.size()) ? customKinds[i] : GuStub_None;
			w.Line(FuncPrototypeLine(customNames[i], kind));
		}
		w.Blank();
	}

	w.Line(_T("#endif // GUI_GENERATED_TGUI_H"));
	return GuExportWriteGeneratedFile(ctx, _T("tgui/tgui_generated.h"), w);
}

// ============================================================================
// tgui/tgui_elements.cpp: глобальные списки указателей по id
// ============================================================================

// Записать tgui/tgui_elements.cpp: два массива указателей на канонические
// объекты generated-экранов — tgui_screenlist[] (порядок экранов проекта) и
// tgui_elementlist[] (сквозной порядок элементов: экраны в порядке проекта,
// элементы внутри экрана в порядке отрисовки). Индекс массива совпадает с id
// (TGS_*_ID / TGE_*_ID из tgui_generated.h). Массивы не копируют структуры:
// указатели ведут на те же tguiScreen<Screen>/tguiScr<Screen>Buttons[], что
// использует прошивка, поэтому состояние кнопок и экранов единое.
// Указатели объявлены const: сам массив попадает в .rodata/FLASH, а объекты
// по адресам остаются в RAM и по-прежнему изменяемы.
static BOOL WriteElementsCpp(GuExportContext& ctx)
{
	GuExportWriter w;
	w.Line(_T("// tgui_elements.cpp : сгенерировано gui_construct (E6)."));
	w.Line(_T("// Ручная правка будет перезаписана при следующем экспорте."));
	w.Line(_T("// Глобальные списки указателей: индекс = id из enum TGSE_SCREENS/TGSE_ELEMENTS."));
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
	w.Blank();

	// Список экранов: порядок = порядок проекта (id экрана = индекс).
	w.Line(_T("// Указатели на экраны в порядке id (TGS_<SCREEN>_ID)."));
	w.Line(_T("// const: сам массив в FLASH, экраны по адресам — в RAM."));
	w.Line(_T("TG_SCREEN * const tgui_screenlist[TG_SE_SCREENS_COUNT > 0 ? TG_SE_SCREENS_COUNT : 1] ="));
	w.Line(_T("{"));
	for (size_t s = 0; s < ctx.m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = ctx.m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		CString line;
		line.Format(_T("\t&%s,\t// TGS_%s_ID = %d"),
			(LPCTSTR)ScreenSymbol(*scr), (LPCTSTR)GuExportUpper(scr->GetName()), (int)s);
		w.Line(line);
	}
	w.Line(_T("};"));
	w.Blank();

	// Список элементов: сквозной обход «экран → элементы экрана».
	w.Line(_T("// Указатели на кнопки в порядке сквозного id (TGE_<ELEMENT>_ID)."));
	w.Line(_T("// const: сам массив в FLASH, кнопки по адресам — в RAM."));
	w.Line(_T("TG_BUTTON * const tgui_elementlist[TG_SE_ELEMENTS_COUNT > 0 ? TG_SE_ELEMENTS_COUNT : 1] ="));
	w.Line(_T("{"));
	for (size_t s = 0; s < ctx.m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = ctx.m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		for (size_t e = 0; e < scr->GetElementCount(); ++e)
		{
			const GuElement* elem = scr->GetElement(e);
			if (elem == NULL)
				continue;
			const int id = ctx.m_project.GetElementId(scr, e);
			CString line;
			line.Format(_T("\t&%s[%s],\t// TGE_%s_ID = %d"),
				(LPCTSTR)ButtonsSymbol(*scr), (LPCTSTR)ButtonMacro(*scr, *elem),
				(LPCTSTR)GuExportUpper(elem->GetElementName()), id);
			w.Line(line);
		}
	}
	if (ctx.m_project.GetElementCountTotal() == 0)
		w.Line(_T("\t(TG_BUTTON*)0\t// в проекте нет элементов"));
	w.Line(_T("};"));
	return GuExportWriteGeneratedFile(ctx, _T("tgui/tgui_elements.cpp"), w);
}

// ============================================================================
// tgui_generated_init.cpp: TG_CONFIG, инициализация экранов и печать декора
// ============================================================================

static BOOL WriteInitCpp(GuExportContext& ctx)
{
	const GuTguiConfig& cfg = ctx.m_project.GetTguiConfig();

	GuExportWriter w;
	w.Line(_T("// tgui_generated_init.cpp : сгенерировано gui_construct (E6)."));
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
	w.Line(_T("\t\tcase 4:\t// изображение: массив cimg, (x1, y1) — левый верхний угол"));
	w.Line(_T("\t\t\t_tgui_DrawCimg((uint8_t*)p->image, p->x1, p->y1);"));
	w.Line(_T("\t\t\tbreak;"));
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
	w.Line(_T("// Сгенерировано gui_construct (E6). Ручная правка будет перезаписана."));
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
	// btns_count). Это НЕ TG_BUTTON::button_id — он теперь сквозной id элемента
	// (TGE_<ELEMENT>_ID) и печатается в инициализации отдельно.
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
			line.Format(_T("\t%s = %d,\t// %s (id = %d)"),
				(LPCTSTR)ButtonMacro(scr, *elem),
				buttonIndex,
				(LPCTSTR)elem->GetElementName(),
				ctx.m_project.GetElementId(&scr, e));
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
	if (scr.RequiresGeneratedPaint())
	{
		w.Blank();
		w.Line(_T("// Отрисовка экрана: фон (цвет или cimg) → примитивы декора → кнопки."));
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

// Таблица примитивов декора экрана (только если примитивы есть).
static void WriteScreenDecorTable(GuExportContext& ctx, const GuScreen& scr, GuExportWriter& w)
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

		// У вида «Изображение» — указатель на массив cimg из images/<name>.cpp;
		// без выбранной картинки (или при ошибке preflight) — NULL.
		CString imageExpr(_T("NULL"));
		if (prim->kind == GuPrim_Image)
		{
			const CString sym = ctx.ImageSymbol(prim->imageIndex);
			if (!sym.IsEmpty())
				imageExpr.Format(_T("(const uint8_t*)%s"), (LPCTSTR)sym);
		}

		line.Format(_T("\t{ %d, %d, %d, %d, 0x%04X, 0x%04X, %d, %d, %d, %d, %s, %s, %d, %d, %s },"),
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
			(prim->kind == GuPrim_Text) ? (int)prim->alignV : 0,
			(LPCTSTR)imageExpr);
		w.Line(line);
	}
	w.Line(_T("};"));
	w.Blank();
}

// Собственная отрисовка экрана: фон (backcolor или cimg bgimagename), декор, кнопки.
// Нужна экранам с примитивами фона или фон-картинкой: штатный
// _tgui_DefaultScreenPaint прошивки вызывает закомментированную
// _tgui_DrawCimgBackground, поэтому фон-картинку печатаем через _tgui_DrawCimg.
static void WriteScreenPaint(const GuScreen& scr, GuExportWriter& w)
{
	CString line;
	line.Format(_T("// Отрисовка экрана «%s»: фон, декор, затем кнопки."), (LPCTSTR)scr.GetName());
	w.Line(line);
	w.Line(_T("// Повторяет _tgui_DefaultScreenPaint, но фон-картинка рисуется через"));
	w.Line(_T("// _tgui_DrawCimg((uint8_t*)thisscr->header.bgimagename, 0, 0), а декор — до кнопок."));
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
	w.Line(_T("\tif (thisscr->header.bgimagename != NULL)"));
	w.Line(_T("\t{"));
	w.Line(_T("\t\t// Фон-картинка: cimg-массив из images/<name>.cpp, от (0, 0), без заливки."));
	w.Line(_T("\t\t_tgui_DrawCimg((uint8_t*)thisscr->header.bgimagename, 0, 0);"));
	w.Line(_T("\t}"));
	w.Line(_T("\telse"));
	w.Line(_T("\t{"));
	w.Line(_T("\t\t// Фон экрана: Fill* красит bgcolor, а не frcolor (как в прошивке)."));
	w.Line(_T("\t\tdevLcd.SetBackColor(thisscr->backcolor);"));
	w.Line(_T("\t\tdevLcd.FillRect(0, 0, devLcd.GetScreenWidth() - 1, devLcd.GetScreenHeight() - 1);"));
	w.Line(_T("\t}"));
	w.Blank();
	if (scr.HasDecor())
	{
		w.Line(_T("\t// Декор — часть фона, поэтому до кнопок."));
		const CString decor = DecorSymbol(scr);
		line.Format(_T("\tTGUI_GeneratedDrawDecor(%s, (uint16_t)(sizeof(%s) / sizeof(%s[0])));"),
			(LPCTSTR)decor, (LPCTSTR)decor, (LPCTSTR)decor);
		w.Line(line);
		w.Blank();
	}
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
}

// Начальные флаги TG_BUTTON::options.active/pressed/disabled по «Состоянию
// отображения» элемента (GuVisualState из .guip v6). Состояния взаимоисключающие,
// поэтому 1 получает только бит выбранного состояния, остальные — 0:
//   Enabled → все три 0; Pressed → pressed = 1; Disabled → disabled = 1;
//   Active → active = 1.
// needrepaint сюда не входит: это служебный флаг выполнения (после memset = 0).
static void ButtonInitialOptions(GuVisualState state, int& active, int& pressed, int& disabled)
{
	active = (state == GuVisualState_Act) ? 1 : 0;
	pressed = (state == GuVisualState_Press) ? 1 : 0;
	disabled = (state == GuVisualState_Dis) ? 1 : 0;
}

// Одна кнопка: memset и присваивания 1:1 с полями TG_BUTTON.
// Позиция в массиве пишется именованной константой TG_BTN_<SCR>_<ELEM> из
// заголовка экрана — в коде сразу видно, к какому элементу идёт обращение.
// state — «Состояние отображения» элемента: им инициализируются
// options.active/pressed/disabled, чтобы на МК кнопка стартовала в том же виде.
static void WriteOneButton(GuExportContext& ctx, const GuScreen& scr, const GuElement& elem,
	size_t elemIndex, GuVisualState state, GuExportWriter& w)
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

	// Фоны кнопки по состояниям: указатели на массивы cimg (images/<name>.cpp).
	// Пустая строка символа (kGuImageNone/ресурс не выбран) — NULL.
	const UINT16 stateImages[4] = {
		elem.GetBgImageEnIndex(), elem.GetBgImagePressIndex(),
		elem.GetBgImageDisIndex(), elem.GetBgImageActIndex()
	};
	const LPCTSTR stateSuffix[4] = { _T("en"), _T("press"), _T("dis"), _T("act") };
	for (int st = 0; st < 4; ++st)
	{
		const CString sym = ctx.ImageSymbol(stateImages[st]);
		if (!sym.IsEmpty())
			line.Format(_T("\t\ttgb->bgimagename_%s = (char*)%s;"), stateSuffix[st], (LPCTSTR)sym);
		else
			line.Format(_T("\t\ttgb->bgimagename_%s = NULL;"), stateSuffix[st]);
		w.Line(line);
	}

	// button_id — сквозной id элемента (индекс в tgui_elementlist[]); group_id
	// упразднён в библиотеке и в generated не печатается.
	line.Format(_T("\t\ttgb->button_id = %s;\t// id элемента = %d"),
		(LPCTSTR)ElementIdMacro(elem), ctx.m_project.GetElementId(&scr, elemIndex));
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
	line.Format(_T("\t\ttgb->parentscreen_id = %s;\t// id экрана-владельца"),
		(LPCTSTR)ScreenIdMacro(scr));
	w.Line(line);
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

	int optActive = 0;
	int optPressed = 0;
	int optDisabled = 0;
	ButtonInitialOptions(state, optActive, optPressed, optDisabled);
	w.Line(_T("\t\t// options.active/pressed/disabled — начальное состояние из свойства"));
	w.Line(_T("\t\t// «Состояние отображения» элемента (взаимоисключающие значения 0/1)."));
	line.Format(_T("\t\ttgb->options.active = %d;"), optActive);
	w.Line(line);
	line.Format(_T("\t\ttgb->options.pressed = %d;"), optPressed);
	w.Line(line);
	line.Format(_T("\t\ttgb->options.disabled = %d;"), optDisabled);
	w.Line(line);
	w.Line(_T("\t\t// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset."));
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
	w.Line(_T("// Сгенерировано gui_construct (E6). Ручная правка будет перезаписана."));
	CString line;
	line.Format(_T("// Экран «%s»: массивы кнопок и инициализация TG_SCREEN/TG_BUTTON."),
		(LPCTSTR)scr.GetName());
	w.Line(line);
	line.Format(_T("#include \"tgui_generated_%s.h\""), (LPCTSTR)scr.GetName());
	w.Line(line);
	w.Line(_T("#include \"tgui_generated.h\""));
	w.Line(_T("#include \"tgui_defaultfuncs.h\""));
	w.Line(_T("#include <string.h>"));
	if (scr.RequiresGeneratedPaint())
	{
		w.Line(_T("#include \"ili9341.h\""));
		w.Line(_T("// Дисплей прошивки: фон/декор рисуется примитивами библиотеки."));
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
		WriteScreenDecorTable(ctx, scr, w);
	if (scr.RequiresGeneratedPaint())
		WriteScreenPaint(scr, w);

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
	// header.screen_id — id экрана (индекс в tgui_screenlist[]).
	line.Format(_T("\ttgs->header.screen_id = %s;\t// id экрана = %d"),
		(LPCTSTR)ScreenIdMacro(scr), ctx.m_project.GetScreenId(&scr));
	w.Line(line);
	if (prev != NULL)
	{
		line.Format(_T("\ttgs->header.prevscreen = &%s;"), (LPCTSTR)ScreenSymbol(*prev));
		w.Line(line);
	}
	else
	{
		w.Line(_T("\ttgs->header.prevscreen = NULL;"));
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
	// Фон экрана — указатель на массив cimg (images/<name>.cpp) или NULL.
	{
		const CString bgSym = ctx.ImageSymbol(scr.GetBgImageIndex());
		if (!bgSym.IsEmpty())
			line.Format(_T("\ttgs->header.bgimagename = (char*)%s;"), (LPCTSTR)bgSym);
		else
			line = _T("\ttgs->header.bgimagename = NULL;");
		w.Line(line);
	}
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
		WriteOneButton(ctx, scr, *elem, e, scr.GetElementDesignPreviewState(e), w);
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

// TRUE — файл уже существует.
static BOOL FileExists(LPCTSTR path)
{
	const DWORD attr = ::GetFileAttributes(path);
	return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// Содержимое существующего funcs-файла, прочитанное для аддитивного дополнения.
struct GuFuncsTextFile
{
	CString	m_text;		// текст файла в UTF-16 (UTF-8 BOM отрезан)
	BOOL	m_hasBom;	// TRUE — исходный файл начинался с UTF-8 BOM (сохраняем)
	CString	m_eol;		// перевод строки файла: "\r\n" или "\n"
};

// Полный путь к файлу экспорта из относительного пути ("tgui/x.h" → root\x.h).
static CString FuncsFullPath(const CString& root, const CString& relativePath)
{
	CString rel(relativePath);
	rel.Replace(_T('/'), _T('\\'));
	return root + _T("\\") + rel;
}

// TRUE — символ может входить в C-идентификатор (ASCII буква, цифра, '_').
static BOOL IsFuncsIdentChar(TCHAR ch)
{
	return (ch >= _T('a') && ch <= _T('z'))
		|| (ch >= _T('A') && ch <= _T('Z'))
		|| (ch >= _T('0') && ch <= _T('9'))
		|| ch == _T('_');
}

// TRUE — имя name встречается в text как отдельный C-идентификатор вне
// комментариев и строковых/символьных литералов. Нужно, чтобы не добавлять
// повторно уже вписанные пользователем прототип или реализацию.
static BOOL ContainsIdentifierOutsideComments(const CString& text, const CString& name)
{
	const int len = text.GetLength();
	const int nameLen = name.GetLength();
	int i = 0;
	while (i < len)
	{
		const TCHAR c = text[i];
		// Строчный комментарий: до конца строки.
		if (c == _T('/') && i + 1 < len && text[i + 1] == _T('/'))
		{
			i += 2;
			while (i < len && text[i] != _T('\n'))
				++i;
			continue;
		}
		// Блочный комментарий: до "*/", незакрытый — до конца текста.
		if (c == _T('/') && i + 1 < len && text[i + 1] == _T('*'))
		{
			i += 2;
			while (i + 1 < len && !(text[i] == _T('*') && text[i + 1] == _T('/')))
				++i;
			i = (i + 1 < len) ? i + 2 : len;
			continue;
		}
		// Строковый или символьный литерал: пропускаем с учётом ESC.
		if (c == _T('"') || c == _T('\''))
		{
			const TCHAR quote = c;
			++i;
			while (i < len && text[i] != quote)
			{
				if (text[i] == _T('\\') && i + 1 < len)
					++i;
				++i;
			}
			if (i < len)
				++i;
			continue;
		}
		// Идентификатор: сравниваем целиком, а не подстроку (name1 ≠ name10).
		if (IsFuncsIdentChar(c) && !(c >= _T('0') && c <= _T('9')))
		{
			const int start = i;
			while (i < len && IsFuncsIdentChar(text[i]))
				++i;
			if (i - start == nameLen && text.Mid(start, nameLen) == name)
				return TRUE;
			continue;
		}
		++i;
	}
	return FALSE;
}

// Заменить CRLF на eol (поддерживаются только "CRLF" и "LF").
static CString FuncsWithEol(CString text, const CString& eol)
{
	if (eol == _T("\n"))
		text.Replace(_T("\r\n"), _T("\n"));
	return text;
}

// Текст объявлений функций names для вставки в funcs-заголовок (CRLF).
// scr нужен, чтобы определить вид функции (process — bool, остальные — void).
static CString BuildFuncsDeclarations(const GuScreen& scr, const std::vector<CString>& names,
	const CString& eol)
{
	CString out;
	CString line;
	out += _T("// Добавлено экспортом: прототипы новых обработчиков.\r\n");
	for (size_t i = 0; i < names.size(); ++i)
	{
		line = FuncPrototypeLine(names[i], StubKindForName(scr, names[i]));
		line += _T("\r\n");
		out += line;
	}
	return FuncsWithEol(out, eol);
}

// Текст одной заглушки (определение функции) с переводами строк CRLF.
// scr — экран-владелец (по нему определяется вид заглушки: сигнатура и действие).
// Тело: вызов типового обработчика tgui; для press/longpress кнопки —
// дополнительно событие через TGUI_SetAction (пользователь может удалить его,
// если обрабатывает действие через колбэк, а не через опрос TGUI_GetAction).
static CString StubDefinition(const GuScreen& scr, const CString& name)
{
	CString out;
	CString line;
	const GuExportStubKind kind = StubKindForName(scr, name);
	const bool isProcess = (StubKindIsProcess(kind) != 0);

	if (isProcess)
		line.Format(_T("bool %s(void *tguiobj, void *param, bool processed)\r\n"), (LPCTSTR)name);
	else
		line.Format(_T("void %s(void *tguiobj, void *param)\r\n"), (LPCTSTR)name);
	out += line;
	out += _T("{\r\n");
	if (kind == GuStub_ButtonPress || kind == GuStub_ButtonLongpress)
		out += _T("\tTG_BUTTON *thisbtn = (TG_BUTTON*)tguiobj;\r\n");
	out += _T("\t// TODO: обработчик сгенерирован как заглушка.\r\n");

	// Вызов типового обработчика tgui: заглушка сразу повторяет поведение
	// прошивки (как если бы пользовательская функция не задавалась), а
	// собственный код можно дописать до или после вызова.
	switch (kind)
	{
	case GuStub_ButtonPaint:
		out += _T("\t_tgui_DefaultButtonPaint(tguiobj, param);\r\n");
		break;
	case GuStub_ButtonProcess:
		out += _T("\treturn _tgui_DefaultButtonProcess(tguiobj, param, processed);\r\n");
		break;
	case GuStub_ButtonPress:
		// Событие отпускания после короткого нажатия (библиотека его не ставит,
		// когда _call_press — колбэк) + типовой пустой обработчик press.
		out += _T("\tTGUI_SetAction(TG_EACTION_RELEASE, thisbtn->button_id);\r\n");
		out += _T("\t_tgui_DefaultButtonPress(tguiobj, param);\r\n");
		break;
	case GuStub_ButtonLongpress:
		// Событие долгого нажатия + типовой пустой обработчик longpress.
		out += _T("\tTGUI_SetAction(TG_EACTION_LONGPRESS, thisbtn->button_id);\r\n");
		out += _T("\t_tgui_DefaultButtonLongpress(tguiobj, param);\r\n");
		break;
	case GuStub_ScreenPaint:
		out += _T("\t_tgui_DefaultScreenPaint(tguiobj, param);\r\n");
		break;
	case GuStub_ScreenProcess:
		out += _T("\treturn _tgui_DefaultScreenProcess(tguiobj, param, processed);\r\n");
		break;
	case GuStub_None:
	default:
		// Вид не определён (имя встретилось только у press/longpress на экране,
		// который не является владельцем): оставляем пустое тело без вызовов.
		out += _T("\t(void)tguiobj;\r\n");
		out += _T("\t(void)param;\r\n");
		break;
	}
	out += _T("}\r\n");
	return out;
}

// Собрать содержимое нового funcs-заголовка экрана (UTF-16, CRLF).
static CString BuildFuncsHeader(const GuScreen& scr, const std::vector<CString>& names)
{
	CString out;
	CString line;
	out += _T("// Сгенерировано gui_construct (E6). Файл создаётся ОДИН РАЗ и не перезаписывается:\r\n");
	out += _T("// экспорт лишь дописывает прототипы новых обработчиков.\r\n");
	line.Format(_T("#ifndef %s\r\n"), (LPCTSTR)FuncsHeaderGuard(scr));
	out += line;
	line.Format(_T("#define %s\r\n\r\n"), (LPCTSTR)FuncsHeaderGuard(scr));
	out += line;
	out += _T("#include \"tgui.h\"\r\n");
	// Обработчики по умолчанию (_tgui_DefaultButtonPaint и т.п.) объявлены здесь:
	// тело сгенерированной заглушки начинается с их вызова.
	out += _T("#include \"tgui_defaultfuncs.h\"\r\n\r\n");
	line.Format(_T("// Обработчики экрана «%s» и его элементов.\r\n"), (LPCTSTR)scr.GetName());
	out += line;
	for (size_t i = 0; i < names.size(); ++i)
	{
		line = FuncPrototypeLine(names[i], StubKindForName(scr, names[i]));
		line += _T("\r\n");
		out += line;
	}
	out += _T("\r\n");
	line.Format(_T("#endif // %s\r\n"), (LPCTSTR)FuncsHeaderGuard(scr));
	out += line;
	return out;
}

// Собрать содержимое нового funcs-.cpp экрана (UTF-16, CRLF).
static CString BuildFuncsCpp(const GuScreen& scr, const std::vector<CString>& names)
{
	CString out;
	CString line;
	out += _T("// Сгенерировано gui_construct (E6). Файл создаётся ОДИН РАЗ и не перезаписывается:\r\n");
	out += _T("// реализуйте обработчики здесь; заглушки новых обработчиков дописываются экспортом.\r\n");
	// Заголовник экрана: там объявлены TG_BUTTON/TG_SCREEN, константы кнопок и
	// extern-массивы экрана, которые обычно нужны в реализациях обработчиков.
	line.Format(_T("#include \"tgui_generated_%s.h\"\r\n"), (LPCTSTR)scr.GetName());
	out += line;
	line.Format(_T("#include \"tgui_generated_%sfuncs.h\"\r\n"), (LPCTSTR)scr.GetName());
	out += line;
	// Обработчики по умолчанию: их вызывает тело каждой заглушки, поэтому
	// include нужен и в .cpp (не полагаемся на транзитивное включение).
	out += _T("#include \"tgui_defaultfuncs.h\"\r\n\r\n");
	for (size_t i = 0; i < names.size(); ++i)
	{
		out += StubDefinition(scr, names[i]);
		if (i + 1 < names.size())
			out += _T("\r\n");
	}
	return out;
}

// Найти начало последней строки с директивой #endif (с учётом отступов).
// Возвращает индекс первого символа строки или -1, если #endif не найден.
static int FindLastEndifLine(const CString& text)
{
	int result = -1;
	const int len = text.GetLength();
	int lineStart = 0;
	while (lineStart <= len)
	{
		int lineEnd = lineStart;
		while (lineEnd < len && text[lineEnd] != _T('\n'))
			++lineEnd;
		int contentEnd = lineEnd;
		if (contentEnd > lineStart && text[contentEnd - 1] == _T('\r'))
			--contentEnd;
		int p = lineStart;
		while (p < contentEnd && (text[p] == _T(' ') || text[p] == _T('\t')))
			++p;
		if (p + 6 <= contentEnd && text.Mid(p, 6) == _T("#endif"))
		{
			// После #endif допустимы конец строки, пробел или комментарий;
			// буква/цифра/'_' означали бы другой идентификатор.
			const int after = p + 6;
			if (after >= contentEnd || !IsFuncsIdentChar(text[after]))
				result = lineStart;
		}
		if (lineEnd >= len)
			break;
		lineStart = lineEnd + 1;
	}
	return result;
}

// Вставить объявления новых обработчиков в существующий заголовок перед
// последним #endif, не меняя остальной текст. FALSE — строки #endif нет
// (нестандартный файл не трогаем).
static BOOL AppendFuncsDeclarations(const GuScreen& scr, CString& text,
	const std::vector<CString>& names, const CString& eol)
{
	if (names.empty())
		return TRUE;
	const int pos = FindLastEndifLine(text);
	if (pos < 0)
		return FALSE;
	CString block = BuildFuncsDeclarations(scr, names, eol);
	CString before = text.Left(pos);
	if (!before.IsEmpty() && before[before.GetLength() - 1] != _T('\n'))
		before += eol;
	if (!before.IsEmpty())
		before += eol;	// пустая строка перед добавленным блоком
	text = before + block + eol + text.Mid(pos);
	return TRUE;
}

// Дописать определения новых обработчиков в конец существующего .cpp.
static void AppendFuncsDefinitions(CString& text, const GuScreen& scr,
	const std::vector<CString>& names, const CString& eol)
{
	if (names.empty())
		return;
	if (!text.IsEmpty())
	{
		if (text[text.GetLength() - 1] != _T('\n'))
			text += eol;
		text += eol;	// пустая строка перед новым блоком
	}
	for (size_t i = 0; i < names.size(); ++i)
	{
		text += FuncsWithEol(StubDefinition(scr, names[i]), eol);
		if (i + 1 < names.size())
			text += eol;
	}
}

// Прочитать существующий funcs-файл как UTF-8 (BOM допускается). FALSE —
// файл недоступен, не UTF-8, содержит встроенный нуль или слишком велик:
// такой файл аддитивно не трогаем (предупреждение в отчёте).
static BOOL ReadFuncsTextFile(LPCTSTR path, GuFuncsTextFile& out)
{
	out.m_text.Empty();
	out.m_hasBom = FALSE;
	out.m_eol = _T("\r\n");

	CFile file;
	CFileException ex;
	if (!file.Open(path, CFile::modeRead | CFile::shareDenyNone | CFile::typeBinary, &ex))
		return FALSE;

	BOOL ok = FALSE;
	try
	{
		// Предел 16 МБ: funcs-файл — небольшой исходник, а не произвольный блоб.
		const ULONGLONG length = file.GetLength();
		if (length <= (ULONGLONG)(16 * 1024 * 1024))
		{
			std::vector<BYTE> raw((size_t)length);
			if (length == 0 || file.Read(&raw[0], (UINT)length) == (UINT)length)
			{
				// BOM исходного файла запоминаем и при записи восстанавливаем.
				size_t offset = 0;
				BOOL hasBom = FALSE;
				if (raw.size() >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF)
				{
					hasBom = TRUE;
					offset = 3;
				}
				const char* data = (raw.size() > offset) ? (const char*)&raw[offset] : "";
				const int byteLen = (int)(raw.size() - offset);
				if (byteLen == 0)
				{
					out.m_hasBom = hasBom;
					ok = TRUE;
				}
				else
				{
					const int wideLen = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
						data, byteLen, NULL, 0);
					if (wideLen > 0)
					{
						std::vector<WCHAR> wide((size_t)wideLen);
						const int converted = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
							data, byteLen, &wide[0], wideLen);
						if (converted == wideLen)
						{
							// Встроенный нуль означает, что это не текстовый исходник.
							BOOL hasZero = FALSE;
							for (int i = 0; i < wideLen; ++i)
							{
								if (wide[i] == 0)
									hasZero = TRUE;
							}
							if (!hasZero)
							{
								out.m_text = CString(&wide[0], wideLen);
								out.m_hasBom = hasBom;
								ok = TRUE;
							}
						}
					}
				}
			}
		}
		file.Close();
	}
	catch (CFileException* e)
	{
		e->Delete();	// файл считается нечитаемым — его не трогаем
	}
	if (!ok)
		return FALSE;
	// Дописывать в том же стиле переводов строк, что уже принят в файле.
	if (out.m_text.Find(_T("\r\n")) < 0 && out.m_text.Find(_T('\n')) >= 0)
		out.m_eol = _T("\n");
	return TRUE;
}

// Записать funcs-файл целиком (UTF-8; BOM — если он был в исходном файле)
// атомарно: <path>.tmp + MoveFileEx(REPLACE_EXISTING). Учитывает файл в отчёте
// как пользовательский (в манифест экспорта не попадает). FALSE — ошибка
// записи добавлена в отчёт.
static BOOL WriteFuncsFile(GuExportContext& ctx, const CString& relativePath,
	const CString& text, BOOL withBom)
{
	const int srcLen = text.GetLength();
	const int utf8Len = ::WideCharToMultiByte(CP_UTF8, 0, text, srcLen, NULL, 0, NULL, NULL);
	if (utf8Len < 0)
	{
		ctx.Error(CString(_T("Файл «")) + relativePath + _T("»: не удалось подготовить UTF-8."));
		return FALSE;
	}
	std::vector<BYTE> bytes;
	const size_t bomLen = withBom ? 3 : 0;
	bytes.resize(bomLen + (size_t)(utf8Len > 0 ? utf8Len : 0));
	if (withBom)
	{
		bytes[0] = 0xEF;
		bytes[1] = 0xBB;
		bytes[2] = 0xBF;
	}
	if (utf8Len > 0)
	{
		::WideCharToMultiByte(CP_UTF8, 0, text, srcLen, (char*)&bytes[bomLen], utf8Len, NULL, NULL);
	}

	const CString full = FuncsFullPath(ctx.m_root, relativePath);
	CString tmpPath;
	tmpPath.Format(_T("%s.tmp"), (LPCTSTR)full);

	CFile file;
	CFileException ex;
	if (!file.Open(tmpPath, CFile::modeCreate | CFile::modeWrite | CFile::shareExclusive | CFile::typeBinary, &ex))
	{
		TCHAR reason[256] = { 0 };
		ex.GetErrorMessage(reason, _countof(reason));
		CString msg;
		msg.Format(_T("Файл «%s»: не удалось создать «%s»: %s"),
			(LPCTSTR)relativePath, (LPCTSTR)tmpPath, reason);
		ctx.Error(msg);
		return FALSE;
	}
	BOOL writeOk = TRUE;
	try
	{
		if (!bytes.empty())
			file.Write(&bytes[0], (UINT)bytes.size());
		file.Close();
	}
	catch (CFileException* e)
	{
		TCHAR reason[256] = { 0 };
		e->GetErrorMessage(reason, _countof(reason));
		CString msg;
		msg.Format(_T("Файл «%s»: ошибка записи «%s»: %s"),
			(LPCTSTR)relativePath, (LPCTSTR)tmpPath, reason);
		ctx.Error(msg);
		e->Delete();
		writeOk = FALSE;
	}
	if (!writeOk)
	{
		::DeleteFile(tmpPath);
		return FALSE;
	}
	if (!::MoveFileEx(tmpPath, full, MOVEFILE_REPLACE_EXISTING))
	{
		const DWORD err = ::GetLastError();
		CString msg;
		msg.Format(_T("Файл «%s»: не удалось заменить «%s» (код %lu)"),
			(LPCTSTR)relativePath, (LPCTSTR)full, (unsigned long)err);
		ctx.Error(msg);
		::DeleteFile(tmpPath);
		return FALSE;
	}

	// Учёт в отчёте: userFile = TRUE — в манифест не попадает и не удаляется.
	GuExportFileInfo info;
	info.m_relativePath = relativePath;
	info.m_bytes = bytes.size();
	info.m_userFile = TRUE;
	ctx.m_report.m_files.push_back(info);
	return TRUE;
}

// Список имён через запятую (для текста предупреждения).
static CString FuncNamesList(const std::vector<CString>& names)
{
	CString out;
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (i > 0)
			out += _T(", ");
		out += names[i];
	}
	return out;
}

// Создать funcs.h/.cpp экрана или аддитивно дополнить существующие: в них
// дописываются только отсутствующие прототипы и заглушки, пользовательский
// текст не перезаписывается и не удаляется. names — функции, ВПЕРВЫЕ
// встреченные на этом экране (одинаковое имя на нескольких экранах — одна заглушка).
static void WriteScreenStubs(GuExportContext& ctx, const GuScreen& scr,
	const std::vector<CString>& names)
{
	if (names.empty())
		return;

	CString base;
	base.Format(_T("tgui/tgui_generated_%sfuncs"), (LPCTSTR)scr.GetName());
	const CString headerRel = base + _T(".h");
	const CString cppRel = base + _T(".cpp");
	const CString headerFull = FuncsFullPath(ctx.m_root, headerRel);
	const CString cppFull = FuncsFullPath(ctx.m_root, cppRel);

	const BOOL existsHeader = FileExists(headerFull);
	const BOOL existsCpp = FileExists(cppFull);

	// Существующие funcs-файлы — пользовательские: читаем как UTF-8 и далее
	// только дописываем недостающее. Нечитаемый файл не трогаем и предупреждаем.
	GuFuncsTextFile headerFile;
	GuFuncsTextFile cppFile;
	BOOL readOk = TRUE;
	if (existsHeader && !ReadFuncsTextFile(headerFull, headerFile))
		readOk = FALSE;
	if (readOk && existsCpp && !ReadFuncsTextFile(cppFull, cppFile))
		readOk = FALSE;
	if (!readOk)
	{
		if (existsHeader)
			ctx.m_report.m_keptFiles.push_back(headerRel);
		if (existsCpp)
			ctx.m_report.m_keptFiles.push_back(cppRel);
		CString msg;
		msg.Format(_T("Экран «%s»: существующие funcs-файлы не изменены (%s, %s) — ")
			_T("не удалось прочитать их как UTF-8. Новые функции (%s) добавьте вручную."),
			(LPCTSTR)scr.GetName(), (LPCTSTR)headerRel, (LPCTSTR)cppRel,
			(LPCTSTR)FuncNamesList(names));
		ctx.Warning(msg);
		return;
	}

	// Какие имена ещё не объявлены в .h и не определены в .cpp. Наличие
	// проверяется по всему файлу вне комментариев/строк: уже вписанный
	// пользователем прототип или реализация не дублируются.
	std::vector<CString> headerMissing;
	std::vector<CString> cppMissing;
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (!existsHeader || !ContainsIdentifierOutsideComments(headerFile.m_text, names[i]))
			headerMissing.push_back(names[i]);
		if (!existsCpp || !ContainsIdentifierOutsideComments(cppFile.m_text, names[i]))
			cppMissing.push_back(names[i]);
	}

	// Собираем текст обоих файлов ДО записи: нестандартный заголовок (нет
	// #endif) не должен привести к частичному изменению пары файлов.
	CString newHeader;
	CString newCpp;
	const BOOL headerChanged = !existsHeader || !headerMissing.empty();
	const BOOL cppChanged = !existsCpp || !cppMissing.empty();

	if (!existsHeader)
	{
		newHeader = BuildFuncsHeader(scr, names);
	}
	else if (!headerMissing.empty())
	{
		newHeader = headerFile.m_text;
		if (!AppendFuncsDeclarations(scr, newHeader, headerMissing, headerFile.m_eol))
		{
			ctx.m_report.m_keptFiles.push_back(headerRel);
			if (existsCpp)
				ctx.m_report.m_keptFiles.push_back(cppRel);
			CString msg;
			msg.Format(_T("Экран «%s»: в %s не найдена строка #endif — файлы не изменены. ")
				_T("Добавьте вручную прототипы и заглушки: %s."),
				(LPCTSTR)scr.GetName(), (LPCTSTR)headerRel, (LPCTSTR)FuncNamesList(names));
			ctx.Warning(msg);
			return;
		}
	}

	if (!existsCpp)
	{
		newCpp = BuildFuncsCpp(scr, names);
	}
	else if (!cppMissing.empty())
	{
		newCpp = cppFile.m_text;
		AppendFuncsDefinitions(newCpp, scr, cppMissing, cppFile.m_eol);
	}

	// Изменённые файлы пишутся атомарно; неизменённые попадают в отчёт как
	// сохранённые. Кодировку и BOM существующего файла сохраняем.
	if (headerChanged)
	{
		if (!WriteFuncsFile(ctx, headerRel, newHeader, existsHeader ? headerFile.m_hasBom : FALSE))
			return;
	}
	else
	{
		ctx.m_report.m_keptFiles.push_back(headerRel);
	}
	if (cppChanged)
	{
		WriteFuncsFile(ctx, cppRel, newCpp, existsCpp ? cppFile.m_hasBom : FALSE);
	}
	else
	{
		ctx.m_report.m_keptFiles.push_back(cppRel);
	}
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

	// Вид каждой пользовательской функции (для прототипов в общем заголовке):
	// определяется по экрану-владельцу, как и при генерации заглушки.
	std::vector<GuExportStubKind> customKinds;
	customKinds.reserve(allCustom.size());
	for (size_t i = 0; i < allCustom.size(); ++i)
	{
		const GuScreen* owner = ctx.m_project.GetScreen(ownerScreen[i]);
		customKinds.push_back((owner != NULL) ? StubKindForName(*owner, allCustom[i]) : GuStub_None);
	}

	if (!WriteCommonHeader(ctx, allCustom, customKinds))
		return FALSE;
	if (!WriteInitCpp(ctx))
		return FALSE;
	if (!WriteElementsCpp(ctx))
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
