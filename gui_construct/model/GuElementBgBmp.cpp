// GuElementBgBmp.cpp : загрузка растра (GDI+) и кэш RGB565 для превью фона элемента.

#include "stdafx.h"
#include "GuElementBgBmp.h"
#include "GuRgb565.h"
#include "GuFileTrace.h"
#include <gdiplus.h>
#include <vector>

#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;

namespace
{

static const UINT32 kMaxBmpDimensionPx = 4096u;

struct BmpCacheEntry
{
	CString path;
	FILETIME writeTime;
	GuElementBgBmp bitmap;
};

static std::vector<BmpCacheEntry> g_bmpCache;

static BOOL GetFileLastWriteTime(LPCTSTR path, FILETIME& outTime)
{
	WIN32_FILE_ATTRIBUTE_DATA fad;
	if (path == NULL || path[0] == 0)
		return FALSE;
	if (!GetFileAttributesEx(path, GetFileExInfoStandard, &fad))
		return FALSE;
	outTime = fad.ftLastWriteTime;
	return TRUE;
}

static BOOL FileTimeEqual(const FILETIME& a, const FILETIME& b)
{
	return (a.dwLowDateTime == b.dwLowDateTime && a.dwHighDateTime == b.dwHighDateTime);
}

// 32 bpp BGRA (GDI+ LockBits) → RGB565; как в property grid (0x00RRGGBB, не COLORREF).
static UINT16 Rgb565FromGdiplusBgra(BYTE b, BYTE g, BYTE r)
{
	const UINT32 rgb24 = ((UINT32)r << 16) | ((UINT32)g << 8) | (UINT32)b;
	return GuRgb565FromColor24(rgb24);
}

} // namespace

GuElementBgBmp::GuElementBgBmp()
	: m_width(0)
	, m_height(0)
	, m_loaded(FALSE)
{
}

void GuElementBgBmp::Clear()
{
	m_width = 0;
	m_height = 0;
	m_pixels.clear();
	m_loaded = FALSE;
}

UINT16 GuElementBgBmp::GetPixel(UINT32 x, UINT32 y) const
{
	if (!m_loaded || x >= m_width || y >= m_height)
		return 0;
	return m_pixels[(size_t)y * (size_t)m_width + (size_t)x];
}

BOOL GuElementBgBmp::LoadFromFile(LPCTSTR path)
{
	Clear();
	if (path == NULL || path[0] == 0)
		return FALSE;

	const CStringW pathW(path);
	Bitmap* pSrc = Bitmap::FromFile(pathW);
	if (pSrc == NULL || pSrc->GetLastStatus() != Ok)
	{
		delete pSrc;
#ifdef _DEBUG
		GuFileTraceWriteF(_T("[bgbmp] GDI+ FromFile failed path=%s"), path);
#endif
		return FALSE;
	}

	const UINT w = pSrc->GetWidth();
	const UINT h = pSrc->GetHeight();
	if (w == 0 || h == 0 || w > kMaxBmpDimensionPx || h > kMaxBmpDimensionPx)
	{
		delete pSrc;
		return FALSE;
	}

	// Единый формат для чтения: 32 bpp ARGB (палитра, 24/16/32 bpp и т.д. — через DrawImage).
	Bitmap flat32((INT)w, (INT)h, PixelFormat32bppARGB);
	if (flat32.GetLastStatus() != Ok)
	{
		delete pSrc;
		return FALSE;
	}
	{
		Graphics gfx(&flat32);
		gfx.SetInterpolationMode(InterpolationModeNearestNeighbor);
		gfx.SetPixelOffsetMode(PixelOffsetModeHalf);
		gfx.DrawImage(pSrc, 0, 0, (INT)w, (INT)h);
	}
	delete pSrc;
	pSrc = NULL;

	BitmapData bits;
	Rect lockRc(0, 0, (INT)w, (INT)h);
	if (flat32.LockBits(&lockRc, ImageLockModeRead, PixelFormat32bppARGB, &bits) != Ok)
		return FALSE;

	m_width = w;
	m_height = h;
	m_pixels.resize((size_t)w * (size_t)h);

	for (UINT y = 0; y < h; ++y)
	{
		const BYTE* row = (const BYTE*)bits.Scan0 + (size_t)y * (size_t)bits.Stride;
		for (UINT x = 0; x < w; ++x)
		{
			const BYTE* px = row + (size_t)x * 4u;
			const BYTE b = px[0];
			const BYTE g = px[1];
			const BYTE r = px[2];
			m_pixels[(size_t)y * (size_t)w + (size_t)x] = Rgb565FromGdiplusBgra(b, g, r);
		}
	}

	flat32.UnlockBits(&bits);
	m_loaded = TRUE;
	return TRUE;
}

BOOL GuElementBgBmpCache::GetOrLoad(LPCTSTR absolutePath, const GuElementBgBmp*& outBmp)
{
	outBmp = NULL;
	if (absolutePath == NULL || absolutePath[0] == 0)
		return FALSE;

	FILETIME ft;
	if (!GetFileLastWriteTime(absolutePath, ft))
		return FALSE;

	for (size_t i = 0; i < g_bmpCache.size(); ++i)
	{
		BmpCacheEntry& e = g_bmpCache[i];
		if (e.path.CompareNoCase(absolutePath) == 0 && FileTimeEqual(e.writeTime, ft))
		{
			if (e.bitmap.IsLoaded())
			{
				outBmp = &e.bitmap;
				return TRUE;
			}
			g_bmpCache.erase(g_bmpCache.begin() + (ptrdiff_t)i);
			break;
		}
	}

	BmpCacheEntry entry;
	entry.path = absolutePath;
	entry.writeTime = ft;
	if (!entry.bitmap.LoadFromFile(absolutePath))
	{
#ifdef _DEBUG
		GuFileTraceWriteF(_T("[bgbmp] load failed path=%s"), absolutePath);
#endif
		return FALSE;
	}

	g_bmpCache.push_back(entry);
	outBmp = &g_bmpCache.back().bitmap;
	return TRUE;
}

void GuElementBgBmpCache::ClearCache()
{
	g_bmpCache.clear();
}