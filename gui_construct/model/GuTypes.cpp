// GuTypes.cpp : геометрия (сетка, привязка, клэмп) и имена шрифтов.

#include "stdafx.h"
#include "GuTypes.h"

// Привести прямоугольник к нормальному виду: left <= right, top <= bottom.
// Нужно после перетаскивания «за угол», когда границы могут поменяться местами.
void GuRectNormalize(GuRect& rc)
{
	// Меняем стороны местами, если пользователь «вывернул» прямоугольник по X.
	if (rc.left > rc.right)
	{
		const INT16 t = rc.left;
		rc.left = rc.right;
		rc.right = t;
	}
	// То же по Y.
	if (rc.top > rc.bottom)
	{
		const INT16 t = rc.top;
		rc.top = rc.bottom;
		rc.bottom = t;
	}
}

// Вписать прямоугольник в дисплей displayWidth × displayHeight (px).
// Сначала нормализуем, затем СДВИГАЕМ прямоугольник внутрь дисплея, сохраняя
// его размер (обрезка только если элемент сам больше дисплея).
//
// Почему сдвиг, а не обрезка одной стороны: при обрезке right/bottom по краю
// прямоугольник с left > maxX после нормализации оставался с отрицательной
// шириной (right < left) — элемент переставал рисоваться, а в .guip уходила
// мусорная геометрия. Поэтому size фиксируем, а затем прижимаем левый/верхний
// угол в допустимый диапазон: 0 .. maxX-w+1 / 0 .. maxY-h+1.
void GuRectClampToDisplay(GuRect& rc, UINT displayWidth, UINT displayHeight)
{
	GuRectNormalize(rc);
	// Максимальные допустимые включительные координаты (правый/нижний пиксель).
	const int maxX = (displayWidth > 0) ? (int)displayWidth - 1 : 0;
	const int maxY = (displayHeight > 0) ? (int)displayHeight - 1 : 0;

	// Размер в логических px: у включительного TG_RECT добавляем 1 к разнице границ.
	int w = rc.Width() + 1;
	int h = rc.Height() + 1;
	if (w < 1)
		w = 1;
	if (h < 1)
		h = 1;
	// Элемент шире/выше дисплея — только тогда уменьшаем до размера дисплея.
	if (w > maxX + 1)
		w = maxX + 1;
	if (h > maxY + 1)
		h = maxY + 1;

	// Прижимаем левый/верхний угол в диапазон, где весь прямоугольник влезает.
	if ((int)rc.left < 0)
		rc.left = 0;
	if ((int)rc.left > maxX - w + 1)
		rc.left = (INT16)(maxX - w + 1);
	if ((int)rc.top < 0)
		rc.top = 0;
	if ((int)rc.top > maxY - h + 1)
		rc.top = (INT16)(maxY - h + 1);

	// Правый/нижний край восстанавливаем от угла и сохранённого размера.
	rc.right = (INT16)((int)rc.left + w - 1);
	rc.bottom = (INT16)((int)rc.top + h - 1);
}

// Привязать одну координату к сетке с шагом gridStep (округление к ближайшему узлу).
// Отрицательные значения округляются симметрично, чтобы сетка не «съезжала» от нуля.
static int SnapCoord(int v, int gridStep)
{
	if (gridStep <= 1)
		return v;
	const int half = gridStep / 2;
	if (v >= 0)
		return ((v + half) / gridStep) * gridStep;
	return -(((-v) + half) / gridStep) * gridStep;
}

// Привязать все четыре границы к сетке (используется при изменении размера).
// Если после привязки размер выродился, растягиваем на один шаг сетки.
void GuRectSnapToGrid(GuRect& rc, int gridStep)
{
	GuRectNormalize(rc);
	const INT16 l = (INT16)SnapCoord((int)rc.left, gridStep);
	const INT16 t = (INT16)SnapCoord((int)rc.top, gridStep);
	const INT16 r = (INT16)SnapCoord((int)rc.right, gridStep);
	const INT16 b = (INT16)SnapCoord((int)rc.bottom, gridStep);
	rc.left = l;
	rc.top = t;
	rc.right = (r > l) ? r : (INT16)(l + gridStep);
	rc.bottom = (b > t) ? b : (INT16)(t + gridStep);
}

// Перемещение с привязкой к сетке: двигаем только левый верхний угол,
// ширину/высоту оставляем неизменными (иначе прямоугольник «дышал» бы).
void GuRectSnapMove(GuRect& rc, int gridStep)
{
	if (gridStep <= 1)
		return;
	GuRectNormalize(rc);
	const int w = rc.Width();
	const int h = rc.Height();
	const int l = SnapCoord((int)rc.left, gridStep);
	const int t = SnapCoord((int)rc.top, gridStep);
	rc.left = (INT16)l;
	rc.top = (INT16)t;
	rc.right = (INT16)(l + w);
	rc.bottom = (INT16)(t + h);
}

// Ближайшая линия сетки СТРОГО правее v (или ниже, если это Y).
// v может быть и на линии (тогда уходим на следующий узел), и вне её.
static int SnapCoordNext(int v, int gridStep)
{
	// Остаток C++ для отрицательных усекается к нулю, поэтому base = v - v%step
	// всегда даёт ближайший узел СЛЕВА от v (или сам v, если он на линии).
	const int base = v - (v % gridStep);
	return (base > v) ? base : base + gridStep;
}

// Ближайшая линия сетки СТРОГО левее v (или выше для Y).
static int SnapCoordPrev(int v, int gridStep)
{
	const int base = v - (v % gridStep);
	return (base < v) ? base : base - gridStep;
}

// Перемещение стрелками с привязкой к сетке: левый верхний угол встаёт на
// ближайшую линию в СТОРОНУ движения, размеры не меняются.
//
// Почему не SnapCoord (округление к ближайшему): при шаге 10 элемент на left = 13
// округлением уходил бы на 10 при нажатии ЛЮБОЙ стрелки, то есть стрелка вправо
// двигала бы элемент влево. Здесь направление учитывается явно: вправо → 20.
void GuRectSnapMoveDirection(GuRect& rc, int gridStep, int dirX, int dirY)
{
	if (gridStep <= 1)
		return;
	// Направление по обеим осям нулевое — двигать некуда (у стрелок так не бывает,
	// но функцию можно вызвать и снаружи).
	if (dirX == 0 && dirY == 0)
		return;
	GuRectNormalize(rc);
	const int w = rc.Width();
	const int h = rc.Height();
	int l = (int)rc.left;
	int t = (int)rc.top;
	// Ось с нулевым направлением не трогаем: элемент, стоящий вне сетки по X,
	// при нажатии стрелки вверх не должен «подтягиваться» по X к линии сетки.
	if (dirX > 0)
		l = SnapCoordNext(l, gridStep);
	else if (dirX < 0)
		l = SnapCoordPrev(l, gridStep);
	if (dirY > 0)
		t = SnapCoordNext(t, gridStep);
	else if (dirY < 0)
		t = SnapCoordPrev(t, gridStep);
	rc.left = (INT16)l;
	rc.top = (INT16)t;
	rc.right = (INT16)(l + w);
	rc.bottom = (INT16)(t + h);
}

// Привязать к сетке только те две границы, которые сходятся в перетаскиваемом угле.
// cornerIndex: 0=NW, 1=NE, 2=SW, 3=SE. Противоположный (якорный) угол не меняется.
//
// ВАЖНО: нормализация здесь НЕ выполняется. При привязке подвижная граница может
// «перескочить» якорь, и нормализация (обмен границ местами) превратила бы элемент
// в зеркальный. Ограничение относительно якоря и минимального размера выполняет
// вызывающий (CChildView::UpdateDrag) после привязки.
//
// Левая/верхняя граница — это координата ПЕРВОГО пикселя, поэтому её привязываем к
// узлу сетки напрямую (left = k*gridStep).
// Правая/нижняя граница — координата ПОСЛЕДНЕГО ВКЛЮЧИТЕЛЬНОГО пикселя (TG_RECT),
// поэтому к узлу сетки привязывается внешняя граница right+1: right = k*gridStep-1.
// Без этого -1 размер получался бы на 1 px больше шага сетки (11, 21, 31 …):
// при left = 0 и сетке 10 элемент должен занимать пиксели 0..9, а не 0..10.
void GuRectSnapResizeCorner(GuRect& rc, int gridStep, int cornerIndex)
{
	if (gridStep <= 1)
		return;
	switch (cornerIndex)
	{
	case 0:
		// Северо-западный угол: двигаются left и top.
		rc.left = (INT16)SnapCoord((int)rc.left, gridStep);
		rc.top = (INT16)SnapCoord((int)rc.top, gridStep);
		break;
	case 1:
		// Северо-восточный угол: right (внешняя граница) и top.
		rc.right = (INT16)(SnapCoord((int)rc.right + 1, gridStep) - 1);
		rc.top = (INT16)SnapCoord((int)rc.top, gridStep);
		break;
	case 2:
		// Юго-западный угол: left и bottom (внешняя граница).
		rc.left = (INT16)SnapCoord((int)rc.left, gridStep);
		rc.bottom = (INT16)(SnapCoord((int)rc.bottom + 1, gridStep) - 1);
		break;
	case 3:
	default:
		// Юго-восточный угол (и всё неизвестное): right и bottom (внешние границы).
		rc.right = (INT16)(SnapCoord((int)rc.right + 1, gridStep) - 1);
		rc.bottom = (INT16)(SnapCoord((int)rc.bottom + 1, gridStep) - 1);
		break;
	}
}

// Подпись активного слоя холста для строки состояния.
LPCTSTR GuCanvasLayerDisplayName(GuCanvasLayer layer)
{
	return (layer == GuCanvasLayer_Background) ? _T("Фон") : _T("Элементы");
}

// Таблица подписей состояний отображения (порядок = GuVisualState).
LPCTSTR GuVisualStateDisplayName(GuVisualState state)
{
	static const LPCTSTR kNames[] = {
		_T("Enabled"),
		_T("Pressed"),
		_T("Disabled"),
		_T("Active"),
	};
	if (state < 0 || state >= GuVisualState_Count)
		return kNames[GuVisualState_En];
	return kNames[state];
}

// Разбор выбора «Состояния отображения» → GuVisualState.
BOOL GuParseVisualStateName(LPCTSTR name, GuVisualState& outState)
{
	if (name == NULL)
		return FALSE;
	for (int i = 0; i < GuVisualState_Count; ++i)
	{
		if (_tcscmp(name, GuVisualStateDisplayName((GuVisualState)i)) == 0)
		{
			outState = (GuVisualState)i;
			return TRUE;
		}
	}
	return FALSE;
}

// Подписи способа привязки funcs.* (порядок совпадает с enum GuElementFuncKind).
static LPCTSTR GuElementFuncKindBaseName(GuElementFuncKind kind)
{
	switch (kind)
	{
	case GuElementFunc_None:
		return _T("Нет");
	case GuElementFunc_Default:
		return _T("По умолчанию");
	case GuElementFunc_NextScreen:
		return _T("След. экран");
	case GuElementFunc_PrevScreen:
		return _T("Пред. экран");
	case GuElementFunc_Custom:
		return _T("Своя");
	default:
		return _T("Нет");
	}
}

LPCTSTR GuElementFuncKindDisplayName(GuElementFuncKind kind, BOOL includeNavigation)
{
	if (!includeNavigation
		&& (kind == GuElementFunc_NextScreen || kind == GuElementFunc_PrevScreen))
		return GuElementFuncKindBaseName(GuElementFunc_None);
	if (kind < 0 || kind >= GuElementFunc_Count)
		return GuElementFuncKindBaseName(GuElementFunc_None);
	return GuElementFuncKindBaseName(kind);
}

BOOL GuParseElementFuncKindName(LPCTSTR name, BOOL includeNavigation, GuElementFuncKind& outKind)
{
	if (name == NULL)
		return FALSE;
	for (int i = 0; i < GuElementFunc_Count; ++i)
	{
		const GuElementFuncKind k = (GuElementFuncKind)i;
		if (!includeNavigation
			&& (k == GuElementFunc_NextScreen || k == GuElementFunc_PrevScreen))
			continue;
		if (_tcscmp(name, GuElementFuncKindBaseName(k)) == 0)
		{
			outKind = k;
			return TRUE;
		}
	}
	return FALSE;
}

LPCTSTR GuScreenFuncKindDisplayName(GuScreenFuncKind kind)
{
	switch (kind)
	{
	case GuScreenFunc_Default:
		return _T("По умолчанию");
	case GuScreenFunc_Custom:
		return _T("Своя");
	default:
		return _T("По умолчанию");
	}
}

BOOL GuParseScreenFuncKindName(LPCTSTR name, GuScreenFuncKind& outKind)
{
	if (name == NULL)
		return FALSE;
	for (int i = 0; i < GuScreenFunc_Count; ++i)
	{
		const GuScreenFuncKind k = (GuScreenFuncKind)i;
		if (_tcscmp(name, GuScreenFuncKindDisplayName(k)) == 0)
		{
			outKind = k;
			return TRUE;
		}
	}
	return FALSE;
}
