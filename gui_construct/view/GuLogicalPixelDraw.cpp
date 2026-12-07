// GuLogicalPixelDraw.cpp : превью геометрии элемента попиксельно в координатах дисплея проекта.

#include "stdafx.h"
#include "GuLogicalPixelDraw.h"
#include "../model/GuTypes.h"
#include "../model/GuElementBgBmp.h"
#include "../model/GuRgb565.h"

namespace
{

// Точка внутри скруглённого прямоугольника TG_RECT (границы inclusive, px).
static BOOL PointInRoundRectInclusive(
	int x, int y,
	int left, int top, int right, int bottom,
	int radius)
{
	if (x < left || x > right || y < top || y > bottom)
		return FALSE;
	if (radius <= 0)
		return TRUE;

	const int w = right - left + 1;
	const int h = bottom - top + 1;
	int maxR = w / 2;
	if (h / 2 < maxR)
		maxR = h / 2;
	if (radius > maxR)
		radius = maxR;

	if (x >= left + radius && x <= right - radius)
		return TRUE;
	if (y >= top + radius && y <= bottom - radius)
		return TRUE;

	int cx = (x < left + radius) ? (left + radius) : (right - radius);
	int cy = (y < top + radius) ? (top + radius) : (bottom - radius);
	const int dx = x - cx;
	const int dy = y - cy;
	return (dx * dx + dy * dy) <= radius * radius;
}

// Внутренний контур заливки при рамке внутрь (как DrawElementFillAndBorder на GDI).
static void ComputeInnerRoundRect(
	const GuRect& outer, int cornerRadius, int borderWidth, GuRect& outInner, int& outInnerRadius)
{
	outInner = outer;
	outInnerRadius = 0;
	if (borderWidth <= 0)
		return;

	outInner.left = (INT16)((int)outInner.left + borderWidth);
	outInner.top = (INT16)((int)outInner.top + borderWidth);
	outInner.right = (INT16)((int)outInner.right - borderWidth);
	outInner.bottom = (INT16)((int)outInner.bottom - borderWidth);

	int innerR = cornerRadius - borderWidth;
	if (innerR < 0)
		innerR = 0;
	if (cornerRadius > 0 && borderWidth > 0 && innerR == 0)
		innerR = 1;
	outInnerRadius = innerR;
}

// Цвет клетки шахматки «прозрачности» в логических координатах дисплея (как в Photoshop).
static COLORREF TransparencyCheckerColorAt(int lx, int ly)
{
	const int cellLogicalPx = 4;
	const int cx = lx / cellLogicalPx;
	const int cy = ly / cellLogicalPx;
	const BOOL lightSquare = (((cx + cy) & 1) == 0);
	return lightSquare ? RGB(255, 255, 255) : RGB(192, 192, 192);
}

} // namespace

void GuFillLogicalPixel(
	CDC& dc,
	int deviceOriginLeft,
	int deviceOriginTop,
	int zoomPercent,
	int lx,
	int ly,
	COLORREF color)
{
	if (zoomPercent < 1)
		zoomPercent = 1;
	const int x0 = deviceOriginLeft + MulDiv(lx, zoomPercent, 100);
	const int y0 = deviceOriginTop + MulDiv(ly, zoomPercent, 100);
	const int x1 = deviceOriginLeft + MulDiv(lx + 1, zoomPercent, 100);
	const int y1 = deviceOriginTop + MulDiv(ly + 1, zoomPercent, 100);
	const int w = x1 - x0;
	const int h = y1 - y0;
	if (w <= 0 || h <= 0)
		return;
	dc.FillSolidRect(x0, y0, w, h, color);
}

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
	GuLogicalFillPattern fillPattern)
{
	if (cornerRadiusLogical < 0)
		cornerRadiusLogical = 0;
	if (borderWidthLogical < 0)
		borderWidthLogical = 0;

	const int left = (int)outerLogical.left;
	const int top = (int)outerLogical.top;
	const int right = (int)outerLogical.right;
	const int bottom = (int)outerLogical.bottom;
	if (right < left || bottom < top)
		return;

	GuRect inner;
	int innerRadius = 0;
	ComputeInnerRoundRect(outerLogical, cornerRadiusLogical, borderWidthLogical, inner, innerRadius);
	const BOOL hasInner = (borderWidthLogical > 0)
		&& ((int)inner.right >= (int)inner.left)
		&& ((int)inner.bottom >= (int)inner.top);

	for (int y = top; y <= bottom; ++y)
	{
		for (int x = left; x <= right; ++x)
		{
			if (!PointInRoundRectInclusive(x, y, left, top, right, bottom, cornerRadiusLogical))
				continue;

			COLORREF cr = fillColor;
			if (borderWidthLogical > 0)
			{
				if (hasInner && PointInRoundRectInclusive(
					x, y,
					(int)inner.left, (int)inner.top, (int)inner.right, (int)inner.bottom,
					innerRadius))
				{
					if (fillPattern == GuLogicalFill_TransparencyChecker)
						cr = TransparencyCheckerColorAt(x, y);
					else
						cr = fillColor;
				}
				else
					cr = borderColor;
			}
			else if (fillPattern == GuLogicalFill_TransparencyChecker)
				cr = TransparencyCheckerColorAt(x, y);

			GuFillLogicalPixel(dc, deviceOriginLeft, deviceOriginTop, zoomPercent, x, y, cr);
		}
	}
}

void GuDrawElementBgBmpLogical(
	CDC& dc,
	int deviceOriginLeft,
	int deviceOriginTop,
	int zoomPercent,
	int anchorLeftLogical,
	int anchorTopLogical,
	const GuElementBgBmp& bmp,
	int displayWidthLogical,
	int displayHeightLogical)
{
	if (!bmp.IsLoaded())
		return;
	if (displayWidthLogical < 1 || displayHeightLogical < 1)
		return;

	const UINT32 imgW = bmp.GetWidth();
	const UINT32 imgH = bmp.GetHeight();
	for (UINT32 y = 0; y < imgH; ++y)
	{
		const int ly = anchorTopLogical + (int)y;
		if (ly < 0 || ly >= displayHeightLogical)
			continue;
		for (UINT32 x = 0; x < imgW; ++x)
		{
			const int lx = anchorLeftLogical + (int)x;
			if (lx < 0 || lx >= displayWidthLogical)
				continue;
			const UINT16 rgb565 = bmp.GetPixel(x, y);
			const COLORREF cr = GuRgb565ToColorRef(rgb565);
			GuFillLogicalPixel(dc, deviceOriginLeft, deviceOriginTop, zoomPercent, lx, ly, cr);
		}
	}
}