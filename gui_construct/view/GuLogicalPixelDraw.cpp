// GuLogicalPixelDraw.cpp : служебные заливки в логическом растре дисплея.
//
// Геометрию элемента (сплошная заливка + рамка) рисует порт растеризаторов МК
// (view/GuPrimRaster.*) — здесь осталась только шахматка «прозрачности» для
// незагруженного фона-BMP, которой на МК нет.

#include "stdafx.h"
#include "GuLogicalPixelDraw.h"
#include "GuLogicalSurface.h"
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
// Нужен только шахматке «прозрачности»: сплошную геометрию элемента считает порт
// растеризаторов МК (view/GuPrimRaster.*) теми же вызовами, что и tgui.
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

// Непрозрачность шахматки «прозрачности»: 30 % (77/255 ≈ 0.30), т.е. поле
// прозрачно примерно на 70 % — сквозь него видны всё, что лежит ниже: фон
// экрана, примитивы, подложка «Дизайн», сетка и элементы, нарисованные раньше.
// Смешение делает GuLogicalSurface (FillRunBlend для уже нарисованных пикселей
// растра) и FlushLogicalSurface (для пикселей кадра под растр).
static const BYTE kTransparencyCheckerAlpha = 77;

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
	GuLogicalSurface& surface,
	int lx,
	int ly,
	COLORREF color)
{
	// Растр сам отсекает пиксели за пределами дисплея: на TFT их физически нет,
	// поэтому в кадр они попадать не должны (как и раньше — заливка вне клипа).
	surface.FillPixel(lx, ly, color);
}

void GuDrawRoundRectFillBorderLogical(
	GuLogicalSurface& surface,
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

	// Пиксели строки объединяются в горизонтальные пробеги одинакового цвета:
	// у заливки/рамки это один-два длинных пробега, у шахматки — по 4 px.
	// Условие попадания в скругление (PointInRoundRectInclusive) остаётся
	// попиксельным, поэтому внешний вид совпадает с прежней GDI-версией 1:1.
	for (int y = top; y <= bottom; ++y)
	{
		int runLeft = 0;			// начало текущего пробега (логический X)
		COLORREF runColor = 0;		// цвет текущего пробега
		BYTE runAlpha = 0xFF;		// alpha текущего пробега (у шахматки — kTransparencyCheckerAlpha)
		BOOL runActive = FALSE;		// TRUE — пробег начат

		for (int x = left; x <= right; ++x)
		{
			if (!PointInRoundRectInclusive(x, y, left, top, right, bottom, cornerRadiusLogical))
			{
				// Скругление вырезало пиксель — текущий пробег заканчивается.
				if (runActive)
				{
					if (runAlpha != 0xFF)
						surface.FillRunBlend(runLeft, y, x - runLeft, runColor, runAlpha);
					else
						surface.FillRun(runLeft, y, x - runLeft, runColor);
					runActive = FALSE;
				}
				continue;
			}

			COLORREF cr = fillColor;
			BYTE crAlpha = 0xFF;
			if (borderWidthLogical > 0)
			{
				if (hasInner && PointInRoundRectInclusive(
					x, y,
					(int)inner.left, (int)inner.top, (int)inner.right, (int)inner.bottom,
					innerRadius))
				{
					if (fillPattern == GuLogicalFill_TransparencyChecker)
					{
						cr = TransparencyCheckerColorAt(x, y);
						crAlpha = kTransparencyCheckerAlpha;
					}
					else
						cr = fillColor;
				}
				else
					cr = borderColor;
			}
			else if (fillPattern == GuLogicalFill_TransparencyChecker)
			{
				cr = TransparencyCheckerColorAt(x, y);
				crAlpha = kTransparencyCheckerAlpha;
			}

			if (!runActive)
			{
				runLeft = x;
				runColor = cr;
				runAlpha = crAlpha;
				runActive = TRUE;
			}
			else if (cr != runColor || crAlpha != runAlpha)
			{
				if (runAlpha != 0xFF)
					surface.FillRunBlend(runLeft, y, x - runLeft, runColor, runAlpha);
				else
					surface.FillRun(runLeft, y, x - runLeft, runColor);
				runLeft = x;
				runColor = cr;
				runAlpha = crAlpha;
			}
		}

		if (runActive)
		{
			if (runAlpha != 0xFF)
				surface.FillRunBlend(runLeft, y, right - runLeft + 1, runColor, runAlpha);
			else
				surface.FillRun(runLeft, y, right - runLeft + 1, runColor);
		}
	}
}

void GuDrawElementBgBmpLogical(
	GuLogicalSurface& surface,
	int anchorLeftLogical,
	int anchorTopLogical,
	const GuElementBgBmp& bmp)
{
	if (!bmp.IsLoaded())
		return;

	const int displayWidthLogical = surface.GetWidth();
	const int displayHeightLogical = surface.GetHeight();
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
			surface.FillPixel(lx, ly, cr);
		}
	}
}
