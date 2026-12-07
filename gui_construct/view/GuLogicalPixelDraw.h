// GuLogicalPixelDraw.h : один логический пиксель дисплея → device (как на TFT при зуме холста).

#pragma once

class CDC;
struct GuRect;
class GuElementBgBmp;

// Способ заливки внутренней области скруглённого прямоугольника (логические px).
enum GuLogicalFillPattern
{
	GuLogicalFill_Solid = 0,				// один fillColor
	GuLogicalFill_TransparencyChecker = 1	// бело-серая шахматка (нет BMP), как в Photoshop
};

// Залить логический пиксель (lx, ly) цветом; границы device — MulDiv как в ChildView::LogicalToDevice.
void GuFillLogicalPixel(
	CDC& dc,
	int deviceOriginLeft,
	int deviceOriginTop,
	int zoomPercent,
	int lx,
	int ly,
	COLORREF color);

// Скруглённый TG_RECT (границы inclusive), рамка внутрь на borderWidth px; заливка и рамка — логические пиксели.
void GuDrawRoundRectFillBorderLogical(
	CDC& dc,
	int deviceOriginLeft,
	int deviceOriginTop,
	int zoomPercent,
	const GuRect& outerLogical,
	int cornerRadiusLogical,
	int borderWidthLogical,
	COLORREF fillColor,
	COLORREF borderColor,
	GuLogicalFillPattern fillPattern = GuLogicalFill_Solid);

// BMP RGB565: левый верх изображения в (anchorLeft, anchorTop), как _tgui_DrawBmpImg(x, y).
// Обрезка только по границам дисплея проекта; не по position элемента.
void GuDrawElementBgBmpLogical(
	CDC& dc,
	int deviceOriginLeft,
	int deviceOriginTop,
	int zoomPercent,
	int anchorLeftLogical,
	int anchorTopLogical,
	const GuElementBgBmp& bmp,
	int displayWidthLogical,
	int displayHeightLogical);