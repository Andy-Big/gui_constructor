// GuElement.cpp : реализация элемента экрана (геометрия, область текста, стиль).

#include "stdafx.h"
#include "GuElement.h"
#include "GuRgb565.h"

// Конструктор: элемент 20×20 в (0,0), флаг «Весь элемент» включён,
// затем стиль по умолчанию (шрифт H14, выравнивание по центру, цвета tgui).
GuElement::GuElement()
	: m_textFullElement(TRUE)
{
	m_position = GuRect(0, 0, 19, 19);
	m_textOffsetX = 0;
	m_textOffsetY = 0;
	m_textWidth = 20;
	m_textHeight = 20;
	ApplyDefaultStyle();
}

// Значения по умолчанию, аналогичные Main Screen из tgui.cpp:
// H14, заливка цветом, текст по центру, серо-голубая палитра состояний.
// Это БАЗОВЫЙ стиль (нужен и при загрузке старых .guip, где поля не записаны);
// для нового элемента проекта цвета/шрифт/границу перекрывает GuProject
// значениями из «Настроек GUI» (TG_CONFIG), как _tgui_*ScreenInit в прошивке.
void GuElement::ApplyDefaultStyle()
{
	m_textUtf8.Empty();
	m_font = kGuFontUnset;
	m_bgPaint = GuBgPaint_Fill;
	m_alignH = GuAlignH_Center;
	m_alignV = GuAlignV_Center;
	m_buttonId = 0;
	m_groupId = 0;
	// Дефолт редактора — press-индикация включена (пользователь задаёт отдельные
	// press-цвета и ожидает их увидеть). На МК обнулённый TG_BUTTON даёт 0, но
	// generated-код E5 пишет бит явно, поэтому расхождения нет.
	m_repaintOnPress = TRUE;

	m_textColorEn = GuRgb565FromColor24(0x00272E);
	m_textColorPress = GuRgb565FromColor24(0x8080FF);
	m_textColorDis = GuRgb565FromColor24(0x404040);
	m_textColorAct = GuRgb565FromColor24(0x8080FF);
	m_backColorEn = GuRgb565FromColor24(0xA6BFCB);
	m_backColorPress = GuRgb565FromColor24(0xA6BFCB);
	m_backColorDis = GuRgb565FromColor24(0xCBCBCB);
	m_backColorAct = GuRgb565FromColor24(0xA6BFCB);
	SyncBorderColorsFromBack();
	m_cornerRadius = 3;		// как DrawRoundRect(..., 3) в tgui_defaultfuncs
	m_borderWidth = 1;

	m_bgImageEn = kGuImageNone;
	m_bgImagePress = kGuImageNone;
	m_bgImageDis = kGuImageNone;
	m_bgImageAct = kGuImageNone;

	// Как типичная инициализация кнопки в tgui_*ScreenInit: paint/process — defaultfuncs.
	ResetCallbacksToDefaults();
	m_childScreenName.Empty();
}

// Сбросить обработчики funcs.* к дефолтам нового элемента (см. GuElement.h).
// Общий путь для ApplyDefaultStyle, дублирования (GuProject::DuplicateElement)
// и буфера элемента (GuProject::CopyElement): колбэки в новый элемент не переносятся.
void GuElement::ResetCallbacksToDefaults()
{
	m_callPaint = GuElementFunc_Default;
	m_callProcess = GuElementFunc_Default;
	m_callPress = GuElementFunc_None;
	m_callLongpress = GuElementFunc_None;
	m_customCallPaintName.Empty();
	m_customCallProcessName.Empty();
	m_customCallPressName.Empty();
	m_customCallLongpressName.Empty();
}

// Нормализовать режим paint/process: навигация по экранам только у press/longpress.
static GuElementFuncKind GuSanitizePaintProcessFuncKind(GuElementFuncKind kind)
{
	if (kind == GuElementFunc_NextScreen || kind == GuElementFunc_PrevScreen)
		return GuElementFunc_None;
	if (kind < GuElementFunc_None || kind >= GuElementFunc_Count)
		return GuElementFunc_None;
	return kind;
}

void GuElement::SetCallPaint(GuElementFuncKind kind)
{
	m_callPaint = GuSanitizePaintProcessFuncKind(kind);
}

void GuElement::SetCallProcess(GuElementFuncKind kind)
{
	m_callProcess = GuSanitizePaintProcessFuncKind(kind);
}

void GuElement::SetCallPress(GuElementFuncKind kind)
{
	if (kind < GuElementFunc_None || kind >= GuElementFunc_Count)
		kind = GuElementFunc_None;
	m_callPress = kind;
}

void GuElement::SetCallLongpress(GuElementFuncKind kind)
{
	if (kind < GuElementFunc_None || kind >= GuElementFunc_Count)
		kind = GuElementFunc_None;
	m_callLongpress = kind;
}

// Сдвинуть элемент по X, сохранив ширину: правая граница пересчитывается.
// При флаге «Весь элемент» область текста растягивается следом.
void GuElement::SetX(int x)
{
	const int w = GetWidth();	// запоминаем ширину до сдвига
	m_position.left = (INT16)x;
	m_position.right = (INT16)(x + w - 1);	// -1: границы включительные
	if (m_textFullElement)
		SyncFullTextRect();
}

// Сдвинуть элемент по Y, сохранив высоту.
void GuElement::SetY(int y)
{
	const int h = GetHeight();
	m_position.top = (INT16)y;
	m_position.bottom = (INT16)(y + h - 1);
	if (m_textFullElement)
		SyncFullTextRect();
}

// Изменить ширину элемента; вырожденные значения поднимаем до 1 px.
void GuElement::SetWidth(int width)
{
	if (width < 1)
		width = 1;
	m_position.right = (INT16)((int)m_position.left + width - 1);
	if (m_textFullElement)
		SyncFullTextRect();
}

// Изменить высоту элемента; вырожденные значения поднимаем до 1 px.
void GuElement::SetHeight(int height)
{
	if (height < 1)
		height = 1;
	m_position.bottom = (INT16)((int)m_position.top + height - 1);
	if (m_textFullElement)
		SyncFullTextRect();
}

// Задать прямоугольник элемента целиком (например, после drag/resize на холсте).
void GuElement::SetPosition(const GuRect& rc)
{
	m_position = rc;
	if (m_textFullElement)
		SyncFullTextRect();
}

// Включить/выключить режим «Весь элемент».
// При включении область текста немедленно подгоняется под элемент.
void GuElement::SetTextFullElement(BOOL full)
{
	m_textFullElement = full;
	if (m_textFullElement)
		SyncFullTextRect();
}

// Область текста = элемент: смещение от левого верхнего угла нулевое,
// размеры берутся из текущих размеров элемента.
void GuElement::SyncFullTextRect()
{
	m_textOffsetX = 0;
	m_textOffsetY = 0;
	m_textWidth = (INT16)GetWidth();
	m_textHeight = (INT16)GetHeight();
}

// Правка X области текста означает независимую область — снимаем «Весь элемент».
void GuElement::SetTextX(int x)
{
	m_textFullElement = FALSE;
	m_textOffsetX = (INT16)x;
}

// Правка Y области текста снимает флаг «Весь элемент».
void GuElement::SetTextY(int y)
{
	m_textFullElement = FALSE;
	m_textOffsetY = (INT16)y;
}

// Изменить только ширину области текста (X/Y/высота сохраняются).
void GuElement::SetTextWidth(int width)
{
	SetTextRect(GetTextX(), GetTextY(), width, GetTextHeight());
}

// Изменить только высоту области текста (X/Y/ширина сохраняются).
void GuElement::SetTextHeight(int height)
{
	SetTextRect(GetTextX(), GetTextY(), GetTextWidth(), height);
}

// Задать область текста целиком: смещение от угла элемента + размеры.
// Ручное задание области всегда снимает флаг «Весь элемент»; размеры не меньше 1 px.
void GuElement::SetTextRect(int x, int y, int width, int height)
{
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	m_textFullElement = FALSE;
	m_textOffsetX = (INT16)x;
	m_textOffsetY = (INT16)y;
	m_textWidth = (INT16)width;
	m_textHeight = (INT16)height;
}

// Абсолютный прямоугольник текста на дисплее.
// При «Весь элемент» — сам прямоугольник элемента, иначе сумма смещения и размеров.
GuRect GuElement::GetTextPosition() const
{
	if (m_textFullElement)
		return m_position;
	GuRect rc;
	rc.left = (INT16)((int)m_position.left + (int)m_textOffsetX);
	rc.top = (INT16)((int)m_position.top + (int)m_textOffsetY);
	rc.right = (INT16)((int)rc.left + (int)m_textWidth - 1);	// -1: включительные границы
	rc.bottom = (INT16)((int)rc.top + (int)m_textHeight - 1);
	return rc;
}

// Задать область текста абсолютными координатами дисплея:
// переводим их в смещение относительно левого верхнего угла элемента.
void GuElement::SetTextPositionAbs(const GuRect& rect)
{
	GuRect rc = rect;
	GuRectNormalize(rc);
	// Флаг «Весь элемент» выставляет вызывающая сторона (при загрузке — из файла).
	m_textOffsetX = (INT16)((int)rc.left - (int)m_position.left);
	m_textOffsetY = (INT16)((int)rc.top - (int)m_position.top);
	m_textWidth = (INT16)((int)rc.right - (int)rc.left + 1);
	m_textHeight = (INT16)((int)rc.bottom - (int)rc.top + 1);
}

// Заменить текст элемента (UTF-16 в памяти, на МК уйдёт как UTF-8).
void GuElement::SetTextUtf8(const CString& text)
{
	m_textUtf8 = text;
}

// Установить шрифт элемента.
//
// Параметр font — индекс таблицы шрифтов проекта (.guip v17, §7.4): 0..254 — запись
// секции FONT; kGuFontUnset (255) — «не задан, наследовать у экрана / TG_CONFIG».
//
// Почему здесь нет проверки «есть ли такой индекс в таблице»: таблица принадлежит
// проекту, а элемент о проекте не знает (fixes.md P3.25). Реальная проверка — при
// отрисовке и в UI:
//   * GuProject::ResolveElementDrawFont подбирает первый существующий шрифт;
//   * GuProject::GetFontDisplayName помечает битый индекс («id N (нет в таблице)»),
//     так что мусор из старого .guip виден пользователю.
void GuElement::SetFont(GuFont font)
{
	m_font = font;
}

// Установить способ заливки фона с проверкой диапазона enum GuBgPaint.
void GuElement::SetBgPaint(GuBgPaint mode)
{
	if (mode >= GuBgPaint_None && mode <= GuBgPaint_Image)
		m_bgPaint = mode;
}

// Установить горизонтальное выравнивание текста с проверкой диапазона.
void GuElement::SetTextAlignH(GuTextAlignH align)
{
	if (align >= GuAlignH_Left && align <= GuAlignH_Right)
		m_alignH = align;
}

// Установить вертикальное выравнивание текста с проверкой диапазона.
void GuElement::SetTextAlignV(GuTextAlignV align)
{
	if (align >= GuAlignV_Top && align <= GuAlignV_Bottom)
		m_alignV = align;
}

// Идентификатор кнопки tgui (связь элемента с обработчиком нажатия).
void GuElement::SetButtonId(UINT8 id)
{
	m_buttonId = id;
}

// Идентификатор радиогруппы tgui (0 — элемент вне группы).
void GuElement::SetGroupId(INT8 id)
{
	m_groupId = id;
}

// Имя пользовательской функции по умолчанию: <имя элемента>_<Paint|Process|Press|Longpress>Func.
// slot — какой именно обработчик заполняется (GuElementFuncSlot), а не режим:
// режим «Своя» у всех четырёх слотов одинаков, различает их только слот.
// Имя элемента — C-идентификатор (GuIdentifierSanitize), поэтому результат тоже
// C-идентификатор и годится в generated без переименования.
CString GuElement::MakeDefaultCustomFuncName(GuElementFuncSlot slot) const
{
	LPCTSTR suffix;
	switch (slot)
	{
	case GuElementSlot_Process:	suffix = _T("Process");	break;
	case GuElementSlot_Press:	suffix = _T("Press");	break;
	case GuElementSlot_Longpress:	suffix = _T("Longpress");	break;
	case GuElementSlot_Paint:
	default:					suffix = _T("Paint");	break;
	}
	CString name;
	name.Format(_T("%s_%sFunc"), (LPCTSTR)m_elementName, suffix);
	return name;
}

// Вызывается после того, как новому элементу задали позицию и размер:
// включает «Весь элемент» (текст растягивается на весь элемент)
// и применяет базовый стиль tgui. Стиль из «Настроек GUI» (TG_CONFIG)
// накладывается поверх в GuProject::InsertElementOnScreen.
void GuElement::SyncAfterNewPlacement()
{
	m_textFullElement = TRUE;
	SyncFullTextRect();
	ApplyDefaultStyle();
}

// Состояние, которое реально увидит МК: _tgui_DefaultButtonPaint берёт press-цвета
// только при options.repaintonpress, иначе остаётся Enabled/Active. Active — тоже
// состояние выполнения (switched-кнопки), в редакторе выбирается вручную, поэтому
// «Pressed без флага» откатывается именно в Enabled.
GuVisualState GuElement::GetPreviewVisualState(GuVisualState state) const
{
	if (state == GuVisualState_Press && !m_repaintOnPress)
		return GuVisualState_En;
	return state;
}

// Цвет текста для выбранного визуального состояния (RGB565).
UINT16 GuElement::GetTextColorForVisualState(GuVisualState state) const
{
	switch (state)
	{
	case GuVisualState_Press: return m_textColorPress;
	case GuVisualState_Dis:   return m_textColorDis;
	case GuVisualState_Act:   return m_textColorAct;
	case GuVisualState_En:
	default:                  return m_textColorEn;
	}
}

// Рамка по умолчанию совпадает с фоном (как при Init кнопки из TG_CONFIG в tgui).
void GuElement::SyncBorderColorsFromBack()
{
	m_borderColorEn = m_backColorEn;
	m_borderColorPress = m_backColorPress;
	m_borderColorDis = m_backColorDis;
	m_borderColorAct = m_backColorAct;
}

// Цвет рамки для выбранного визуального состояния (RGB565).
UINT16 GuElement::GetBorderColorForVisualState(GuVisualState state) const
{
	switch (state)
	{
	case GuVisualState_Press: return m_borderColorPress;
	case GuVisualState_Dis:   return m_borderColorDis;
	case GuVisualState_Act:   return m_borderColorAct;
	case GuVisualState_En:
	default:                  return m_borderColorEn;
	}
}

// Цвет фона для выбранного визуального состояния (RGB565).
UINT16 GuElement::GetBackColorForVisualState(GuVisualState state) const
{
	switch (state)
	{
	case GuVisualState_Press: return m_backColorPress;
	case GuVisualState_Dis:   return m_backColorDis;
	case GuVisualState_Act:   return m_backColorAct;
	case GuVisualState_En:
	default:                  return m_backColorEn;
	}
}

// Индекс изображения фона для состояния (в .guip v17 — индекс таблицы IMAGE).
UINT16 GuElement::GetBgImageIndexForVisualState(GuVisualState state) const
{
	switch (state)
	{
	case GuVisualState_Press: return m_bgImagePress;
	case GuVisualState_Dis:   return m_bgImageDis;
	case GuVisualState_Act:   return m_bgImageAct;
	case GuVisualState_En:
	default:                  return m_bgImageEn;
	}
}
