// GuLogicalPixelDraw.cpp : превью геометрии элемента попиксельно в координатах дисплея проекта.

#include "stdafx.h"
#include "GuLogicalPixelDraw.h"
#include "../model/GuTypes.h"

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
	COLORREF borderColor)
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
					cr = fillColor;
				else
					cr = borderColor;
			}

			GuFillLogicalPixel(dc, deviceOriginLeft, deviceOriginTop, zoomPercent, x, y, cr);
		}
	}
}