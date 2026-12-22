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
// Внутренние границы переставляются местами, прямоугольник СДВИГАЕТСЯ внутрь
// с сохранением размера (уменьшается только если больше самого дисплея).
void GuRectClampToDisplay(GuRect& rc, UINT displayWidth, UINT displayHeight);

// Привязать все четыре границы к сетке с шагом gridStep (изменение размера за угол).
void GuRectSnapToGrid(GuRect& rc, int gridStep);

// Привязать к сетке левый верхний угол, сохранив текущие размеры (перемещение).
void GuRectSnapMove(GuRect& rc, int gridStep);

// Сдвинуть левый верхний угол на ближайшую линию сетки В СТОРОНУ движения,
// сохранив размеры прямоугольника (перемещение стрелками на клавиатуре).
// dirX/dirY — направление по осям: +1 — вправо/вниз, -1 — влево/вверх,
// 0 — по этой оси координата не меняется. Пример: left = 13, gridStep = 10,
// dirX = +1 → left = 20; dirX = -1 → left = 10. Элемент, уже стоящий на линии,
// уходит на следующую (20 → 30 при dirX = +1), а не остаётся на месте.
void GuRectSnapMoveDirection(GuRect& rc, int gridStep, int dirX, int dirY);

// Привязать к сетке границы, прилегающие к перетаскиваемому углу.
// cornerIndex: 0=NW, 1=NE, 2=SW, 3=SE. Якорный (противоположный) угол не меняется;
// нормализация не выполняется — ограничение по якорю делает вызывающий.
void GuRectSnapResizeCorner(GuRect& rc, int gridStep, int cornerIndex);

// Значение поля font в .guip — индекс таблицы шрифтов проекта (v17, §7.4 plan.md):
// 0..N-1 — запись секции FONT; 0xFF (kGuFontUnset) — шрифт не задан.
// Сами имена шрифтов хранятся в таблице ресурсов, поэтому отдельного enum нет.
typedef UINT8 GuFont;
static const GuFont kGuFontUnset = (GuFont)0xFF;
inline BOOL GuFontIsUnset(GuFont font) { return font == kGuFontUnset; }

// Нет ресурса в индексном поле изображения/подложки (UINT16, §7.2 plan.md).
static const UINT16 kGuImageNone = (UINT16)0xFFFF;
inline BOOL GuImageIsNone(UINT16 index) { return index == kGuImageNone; }

// Активный слой холста конструктора: определяет, кто ловит клики — элементы
// интерфейса или графические примитивы фона (plan.md §7.3).
// Это состояние ИНСТРУМЕНТА, а не данные проекта: хранится в профиле приложения
// (Settings\ActiveCanvasLayer), в .guip не пишется.
enum GuCanvasLayer
{
	GuCanvasLayer_Elements = 0,	// слой элементов интерфейса (режим по умолчанию)
	GuCanvasLayer_Background = 1	// слой фона: только графические примитивы
};

// Подпись слоя для строки состояния («Элементы» / «Фон»).
LPCTSTR GuCanvasLayerDisplayName(GuCanvasLayer layer);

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
// Хранится в .guip как «Состояние отображения» элемента: используется на холсте
// для предпросмотра и задаёт начальные options.active/pressed/disabled в export.
enum GuVisualState
{
	GuVisualState_En = 0,	// Enabled (en)
	GuVisualState_Press,	// Pressed (press)
	GuVisualState_Dis,		// Disabled (dis)
	GuVisualState_Act,		// Active (act)
	GuVisualState_Count
};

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

// Слот обработчика TG_BUTTON::funcs.* (какой именно указатель заполняется).
// Нужен для автоимени пользовательской функции: режим «Своя» у всех четырёх
// слотов одинаков, различает их только слот (см. GuElement::MakeDefaultCustomFuncName).
enum GuElementFuncSlot
{
	GuElementSlot_Paint = 0,		// funcs._call_paint
	GuElementSlot_Process,			// funcs._call_process
	GuElementSlot_Press,			// funcs._call_press
	GuElementSlot_Longpress			// funcs._call_longpress
};

// Слот обработчика экрана (funcs._callpaint / funcs._process).
enum GuScreenFuncSlot
{
	GuScreenSlot_Paint = 0,
	GuScreenSlot_Process
};

// Привязка funcs._callpaint / funcs._process экрана (только Default / Custom).
enum GuScreenFuncKind
{
	GuScreenFunc_Default = 0,
	GuScreenFunc_Custom = 1,
	GuScreenFunc_Count
};

LPCTSTR GuScreenFuncKindDisplayName(GuScreenFuncKind kind);
BOOL GuParseScreenFuncKindName(LPCTSTR name, GuScreenFuncKind& outKind);
