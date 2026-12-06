// GuDesignUnderlayDraw.cpp : отрисовка PNG/JPG/BMP подложки экрана (GDI+).

#include "stdafx.h"
#include "GuDesignUnderlayDraw.h"
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;

static ULONG_PTR g_gdiplusToken = 0;
static BOOL g_gdiplusOk = FALSE;

static CString g_cachedPath;
static Bitmap* g_cachedBitmap = NULL;

BOOL GuDesignUnderlayInitGdiplus()
{
	if (g_gdiplusOk)
		return TRUE;
	GdiplusStartupInput input;
	const Status st = GdiplusStartup(&g_gdiplusToken, &input, NULL);
	g_gdiplusOk = (st == Ok);
	return g_gdiplusOk;
}

void GuDesignUnderlayShutdownGdiplus()
{
	GuDesignUnderlayClearCache();
	if (g_gdiplusToken != 0)
	{
		GdiplusShutdown(g_gdiplusToken);
		g_gdiplusToken = 0;
	}
	g_gdiplusOk = FALSE;
}

void GuDesignUnderlayClearCache()
{
	if (g_cachedBitmap != NULL)
	{
		delete g_cachedBitmap;
		g_cachedBitmap = NULL;
	}
	g_cachedPath.Empty();
}

// Загрузить Bitmap из файла; при ошибке — NULL.
static Bitmap* LoadBitmapFromPath(LPCTSTR path)
{
	if (path == NULL || path[0] == 0)
		return NULL;
	return Bitmap::FromFile(CStringW(path));
}

static Bitmap* GetCachedBitmap(LPCTSTR path)
{
	if (path == NULL || path[0] == 0)
		return NULL;
	if (g_cachedBitmap != NULL && g_cachedPath == path)
		return g_cachedBitmap;

	GuDesignUnderlayClearCache();
	Bitmap* bmp = LoadBitmapFromPath(path);
	if (bmp == NULL || bmp->GetLastStatus() != Ok)
	{
		delete bmp;
		return NULL;
	}
	g_cachedPath = path;
	g_cachedBitmap = bmp;
	return g_cachedBitmap;
}

void GuDrawScreenDesignUnderlay(
	HDC hdc,
	const CRect& deviceRect,
	LPCTSTR imagePath,
	int transparencyPercent,
	BOOL disabled)
{
	if (disabled || imagePath == NULL || imagePath[0] == 0)
		return;
	if (!g_gdiplusOk)
		return;
	if (deviceRect.IsRectEmpty())
		return;

	int t = transparencyPercent;
	if (t < 0)
		t = 0;
	if (t > 100)
		t = 100;
	if (t >= 100)
		return;

	Bitmap* bmp = GetCachedBitmap(imagePath);
	if (bmp == NULL)
		return;

	// 0 % прозрачности → alpha 255; 100 % → 0.
	const REAL alpha = (REAL)(100 - t) / 100.0f;
	ColorMatrix matrix = {
		1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 0.0f, alpha, 0.0f,
		0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
	};
	ImageAttributes attrs;
	attrs.SetColorMatrix(&matrix, ColorMatrixFlagsDefault, ColorAdjustTypeBitmap);

	Graphics gfx(hdc);
	gfx.SetInterpolationMode(InterpolationModeLowQuality);
	const INT destW = deviceRect.Width();
	const INT destH = deviceRect.Height();
	const INT srcW = (INT)bmp->GetWidth();
	const INT srcH = (INT)bmp->GetHeight();
	if (srcW <= 0 || srcH <= 0)
		return;

	Rect dest(deviceRect.left, deviceRect.top, destW, destH);
	gfx.DrawImage(
		bmp, dest, 0, 0, srcW, srcH, UnitPixel, &attrs);
}