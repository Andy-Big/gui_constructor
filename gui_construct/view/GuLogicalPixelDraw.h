// GuLogicalPixelDraw.h : один логический пиксель дисплея → device (как на TFT при зуме холста).

#pragma once

class CDC;
struct GuRect;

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
	COLORREF borderColor);