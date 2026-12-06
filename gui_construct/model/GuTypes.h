// GuTypes.h : базовые типы конструктора (геометрия, шрифты, выравнивание).
//
// Геометрия повторяет tgui: TG_RECT — включительные (inclusive) границы,
// то есть ширина = right - left + 1, высота = bottom - top + 1.

#pragma once

// Геометрия как в tgui (TG_RECT / TGUI_PointInRect).
//
// ВАЖНО: right/bottom ВКЛЮЧИТЕЛЬНЫЕ, в отличие от GDI CRect.
// Поэтому пиксель (right, bottom) принадлежит прямоугольнику.
struct GuRect
{
	INT16 left;		// X левой границы (включительно), логические пиксели дисплея
	INT16 top;		// Y верхней границы (включительно)
	INT16 right;	// X правой границы (включительно)
	INT16 bottom;	// Y нижней границы (включительно)

	// Пустой прямоугольник в точке (0,0).
	GuRect()
		: left(0), top(0), right(0), bottom(0)
	{
	}

	// Прямоугольник по четырём включительным границам.
	GuRect(INT16 l, INT16 t, INT16 r, INT16 b)
		: left(l), top(t), right(r), bottom(b)
	{
	}

	// Пустой ли прямоугольник (нулевая или отрицательная площадь).
	BOOL IsEmpty() const
	{
		return right <= left || bottom <= top;
	}

	// Разница границ (без +1): у включительного TG_RECT ширина = Width() + 1.
	int Width() const
	{
		return (int)right - (int)left;
	}

	// Разница границ (без +1): высота = Height() + 1.
	int Height() const
	{
		return (int)bottom - (int)top;
	}
};

// Аналог TGUI_PointInRect: точка (x, y) внутри прямоугольника (границы включительно).
// Возвращает TRUE, если точка принадлежит прямоугольнику.
inline BOOL GuPointInRect(int x, int y, const GuRect& rc)
{
	if (x >= (int)rc.left && x <= (int)rc.right)
	{
		if (y >= (int)rc.top && y <= (int)rc.bottom)
			return TRUE;
	}
	return FALSE;
}

// Поменять местами перепутанные (перетаскивание «за угол») границы.
void GuRectNormalize(GuRect& rc);

// Ограничить прямоугольник рамками дисплея displayWidth × displayHeight (в px).
// Гарантирует неотрицательные координаты и минимальную площадь.
void GuRectClampToDisplay(GuRect& rc, UINT displayWidth, UINT displayHeight);

// Привязать все четыре границы к сетке с шагом gridStep (изменение размера за угол).
void GuRectSnapToGrid(GuRect& rc, int gridStep);

// Привязать к сетке левый верхний угол, сохранив текущие размеры (перемещение).
void GuRectSnapMove(GuRect& rc, int gridStep);

// Привязать к сетке границы, прилегающие к перетаскиваемому углу.
// cornerIndex: 0=NW, 1=NE, 2=SW, 3=SE.
void GuRectSnapResizeCorner(GuRect& rc, int gridStep, int cornerIndex);

// Соответствует LCDUI_FONT_TYPE (lcd_ui.h) и BGPAINT_TYPE / TEXT_ALIGN_* (tgui.h).
// Порядок значений обязан совпадать с прошивкой: индексы попадают в .guip и в кодоген.
enum GuFont
{
	GuFont_H11 = 0,		// H11
	GuFont_H11BOLD,		// H11 Bold
	GuFont_H12,			// H12
	GuFont_H12BOLD,		// H12 Bold
	GuFont_H14,			// H14 — шрифт по умолчанию
	GuFont_H14BOLD,		// H14 Bold
	GuFont_H18,			// H18
	GuFont_H18BOLD,		// H18 Bold
	GuFont_H24,			// H24
	GuFont_H24BOLD,		// H24 Bold
	GuFont_H36,			// H36
	GuFont_H36NUM,		// H36 Num (цифры)
	GuFont_H170NUM_LCD,	// H170 Num LCD (крупное табло)
	GuFont_Count		// количество шрифтов (не значение в файле)
};

// Способ заливки фона элемента — BGPAINT_TYPE прошивки.
enum GuBgPaint
{
	GuBgPaint_None = 0,		// без заливки (прозрачно — виден экран)
	GuBgPaint_Screen = 1,	// фон экрана
	GuBgPaint_Fill = 2,		// сплошной цвет backcolor_*
	GuBgPaint_Image = 3		// BMP-изображение
};

// Горизонтальное выравнивание текста — TEXT_ALIGN_H.
enum GuTextAlignH
{
	GuAlignH_Left = 0,		// по левому краю области текста
	GuAlignH_Center = 1,	// по центру
	GuAlignH_Right = 2		// по правому краю
};

// Вертикальное выравнивание текста — TEXT_ALIGN_V.
enum GuTextAlignV
{
	GuAlignV_Top = 0,		// по верхнему краю
	GuAlignV_Center = 1,	// по центру
	GuAlignV_Bottom = 2		// по нижнему краю
};

// Визуальное состояние виджета tgui (пары textcolor_* / backcolor_* / BMP).
// Используется на холсте для предпросмотра; не сериализуется в .guip и не экспортируется.
enum GuVisualState
{
	GuVisualState_En = 0,	// Enabled (en)
	GuVisualState_Press,	// Pressed (press)
	GuVisualState_Dis,		// Disabled (dis)
	GuVisualState_Act,		// Active (act)
	GuVisualState_Count
};

// Отображаемое имя шрифта для панели свойств (например, "H14 Bold").
// Для недопустимого индекса возвращает "H14".
LPCTSTR GuFontDisplayName(GuFont font);

// Разобрать отображаемое имя шрифта из панели свойств.
// outFont — результат разбора при успехе (не меняется при ошибке).
// Возвращает TRUE, если имя распознано.
BOOL GuParseFontName(LPCTSTR name, GuFont& outFont);

// Имя состояния для комбобокса «Состояние отображения» (группа «Дизайн»).
LPCTSTR GuVisualStateDisplayName(GuVisualState state);

// Разобрать имя состояния из панели свойств; при успехе заполняет outState.
BOOL GuParseVisualStateName(LPCTSTR name, GuVisualState& outState);

// Привязка обработчика TG_BUTTON::funcs.* в редакторе (значения пишутся в .guip v11).
enum GuElementFuncKind
{
	GuElementFunc_None = 0,			// NULL в прошивке
	GuElementFunc_Default,			// _tgui_DefaultButtonPaint / _tgui_DefaultButtonProcess
	GuElementFunc_NextScreen,		// (pressfunc)BTNA_GOCHILDSCR
	GuElementFunc_PrevScreen,		// (pressfunc)BTNA_GOPREVSCR
	GuElementFunc_Custom,			// имя функции в tgui_*screenfuncs (UTF-8 в .guip)
	GuElementFunc_Count
};

// Подпись пункта выпадающего списка «Функции» (навигация — только press/longpress).
LPCTSTR GuElementFuncKindDisplayName(GuElementFuncKind kind, BOOL includeNavigation);

// Разобрать выбор из списка; includeNavigation=FALSE отвергает «След./Пред. экран».
BOOL GuParseElementFuncKindName(LPCTSTR name, BOOL includeNavigation, GuElementFuncKind& outKind);

// Привязка funcs._callpaint / funcs._process экрана (только Default / Custom).
enum GuScreenFuncKind
{
	GuScreenFunc_Default = 0,
	GuScreenFunc_Custom = 1,
	GuScreenFunc_Count
};

LPCTSTR GuScreenFuncKindDisplayName(GuScreenFuncKind kind);
BOOL GuParseScreenFuncKindName(LPCTSTR name, GuScreenFuncKind& outKind);
