// GuLogicalPixelDraw.h : превью геометрии элемента в логическом растре дисплея.
//
// Раньше функции принимали CDC и заливали каждый логический пиксель отдельным
// FillSolidRect (сотни тысяч вызовов GDI на кадр). Теперь они пишут в
// GuLogicalSurface — обычную память (fixes.md 2.1); масштабирование и вывод на
// экран делает ChildView при раскрытии растра в device-координаты.

#pragma once

class GuLogicalSurface;
struct GuRect;
class GuElementBgBmp;

// Способ заливки внутренней области скруглённого прямоугольника (логические px).
enum GuLogicalFillPattern
{
	GuLogicalFill_Solid = 0,				// один fillColor
	GuLogicalFill_TransparencyChecker = 1	// бело-серая шахматка (нет BMP), как в Photoshop
};

// Залить логический пиксель (lx, ly) цветом; вне границ растра — пропуск.
void GuFillLogicalPixel(
	GuLogicalSurface& surface,
	int lx,
	int ly,
	COLORREF color);

// Скруглённый TG_RECT (границы inclusive), рамка внутрь на borderWidth px;
// заливка и рамка — логические пиксели растра дисплея.
void GuDrawRoundRectFillBorderLogical(
	GuLogicalSurface& surface,
	const GuRect& outerLogical,
	int cornerRadiusLogical,
	int borderWidthLogical,
	COLORREF fillColor,
	COLORREF borderColor,
	GuLogicalFillPattern fillPattern = GuLogicalFill_Solid);

// BMP RGB565: левый верх изображения в (anchorLeft, anchorTop), как _tgui_DrawBmpImg(x, y).
// Обрезка только по границам растра (дисплея проекта); не по position элемента.
void GuDrawElementBgBmpLogical(
	GuLogicalSurface& surface,
	int anchorLeftLogical,
	int anchorTopLogical,
	const GuElementBgBmp& bmp);
