// GuElementBgBmp.cpp : декодирование растра фона элемента (GDI+) и кэш RGB565.
//
// После E4.5 изображение берётся из ВСТРОЕННОГО ресурса (байты файла в .guip), поэтому
// декодирование идёт из памяти (Bitmap::FromStream): файл на диске не открывается,
// а кэш ключуется индексом записи и ревизией таблицы ресурсов, а не путём/временем файла.

#include "stdafx.h"
#include "GuElementBgBmp.h"
#include "GuRgb565.h"
#include "GuFileTrace.h"
#include <gdiplus.h>
#include <objidl.h>
#include <vector>

#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;

namespace
{

// Предел стороны растра фона, px: защита от «бомбы» после декодирования
// (сам блоб в файле проверяется по длине при загрузке .guip).
static const UINT32 kMaxBmpDimensionPx = 4096u;

// Максимум записей в кэше (по одной на используемое изображение); лишние
// вытесняются по давности обращения — растры больших фонов стоят памяти.
static const size_t kMaxBmpCacheEntries = 32;

// Запись кэша: ключ (индекс + ревизия таблицы) и декодированные пиксели.
struct BmpCacheEntry
{
	UINT16			imageIndex;		// индекс записи в таблице IMAGE
	UINT32			revision;		// ревизия таблицы ресурсов на момент декодирования
	GuElementBgBmp	bitmap;			// растр (RGB565); при ошибке декодирования не загружен
	ULONGLONG		lastUseTick;	// GetTickCount64 последнего обращения (LRU)
};

static std::vector<BmpCacheEntry> g_bmpCache;

// 32 bpp BGRA (GDI+ LockBits) → RGB565; как в property grid (0x00RRGGBB, не COLORREF).
static UINT16 Rgb565FromGdiplusBgra(BYTE b, BYTE g, BYTE r)
{
	const UINT32 rgb24 = ((UINT32)r << 16) | ((UINT32)g << 8) | (UINT32)b;
	return GuRgb565FromColor24(rgb24);
}

// Отдать GDI+ поток над копией байтов: Bitmap::FromStream может обращаться к потоку
// при отрисовке, поэтому он живёт, пока жив Bitmap (владение переходит вызывающему).
// Возвращает NULL, если память/поток создать не удалось.
static IStream* CreateStreamFromBytes(const std::vector<BYTE>& bytes)
{
	if (bytes.empty())
		return NULL;
	HGLOBAL hMem = ::GlobalAlloc(GMEM_MOVEABLE, bytes.size());
	if (hMem == NULL)
		return NULL;
	void* dst = ::GlobalLock(hMem);
	if (dst == NULL)
	{
		::GlobalFree(hMem);
		return NULL;
	}
	memcpy(dst, &bytes[0], bytes.size());
	::GlobalUnlock(hMem);

	IStream* stream = NULL;
	if (FAILED(::CreateStreamOnHGlobal(hMem, TRUE, &stream)) || stream == NULL)
	{
		::GlobalFree(hMem);
		return NULL;
	}
	return stream;
}

// Вытеснить самую давнюю запись, если кэш вышел за предел числа записей.
// Только что добавленная запись (самая свежая) не удаляется никогда.
static void TrimCache()
{
	while (g_bmpCache.size() > kMaxBmpCacheEntries && g_bmpCache.size() > 1)
	{
		size_t oldest = 0;
		for (size_t i = 1; i < g_bmpCache.size(); ++i)
		{
			if (g_bmpCache[i].lastUseTick < g_bmpCache[oldest].lastUseTick)
				oldest = i;
		}
		g_bmpCache.erase(g_bmpCache.begin() + (ptrdiff_t)oldest);
	}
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

BOOL GuElementBgBmp::LoadFromBytes(const std::vector<BYTE>& bytes)
{
	Clear();
	if (bytes.empty())
		return FALSE;

	IStream* stream = CreateStreamFromBytes(bytes);
	if (stream == NULL)
		return FALSE;

	Bitmap* pSrc = Bitmap::FromStream(stream);
	if (pSrc == NULL || pSrc->GetLastStatus() != Ok)
	{
		delete pSrc;
		stream->Release();
#ifdef _DEBUG
		GuFileTraceWriteF(_T("[bgbmp] GDI+ FromStream failed bytes=%u"), (unsigned)bytes.size());
#endif
		return FALSE;
	}

	const UINT w = pSrc->GetWidth();
	const UINT h = pSrc->GetHeight();
	if (w == 0 || h == 0 || w > kMaxBmpDimensionPx || h > kMaxBmpDimensionPx)
	{
		delete pSrc;
		stream->Release();
		return FALSE;
	}

	// Единый формат для чтения: 32 bpp ARGB (палитра, 24/16/32 bpp и т.д. — через DrawImage).
	Bitmap flat32((INT)w, (INT)h, PixelFormat32bppARGB);
	if (flat32.GetLastStatus() != Ok)
	{
		delete pSrc;
		stream->Release();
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
	stream->Release();
	stream = NULL;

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

// Прочитать размеры изображения без конвертации пикселей: GDI+ Bitmap::FromStream
// читает заголовок и отдаёт GetWidth/GetHeight. Используется примитивом
// «Изображение» (синхронизация геометрии с размером картинки).
BOOL GuImageReadPixelSize(const std::vector<BYTE>& bytes, UINT32& outWidth, UINT32& outHeight)
{
	outWidth = 0;
	outHeight = 0;
	if (bytes.empty())
		return FALSE;

	IStream* stream = CreateStreamFromBytes(bytes);
	if (stream == NULL)
		return FALSE;

	Bitmap* pSrc = Bitmap::FromStream(stream);
	if (pSrc == NULL || pSrc->GetLastStatus() != Ok)
	{
		delete pSrc;
		stream->Release();
		return FALSE;
	}

	const UINT w = pSrc->GetWidth();
	const UINT h = pSrc->GetHeight();
	delete pSrc;
	stream->Release();

	// Те же ограничения, что при декодировании растра: «бомба» не должна
	// становиться размером примитива.
	if (w == 0 || h == 0 || w > kMaxBmpDimensionPx || h > kMaxBmpDimensionPx)
		return FALSE;
	outWidth = w;
	outHeight = h;
	return TRUE;
}

BOOL GuElementBgBmpCache::GetOrLoad(UINT16 imageIndex, const std::vector<BYTE>& bytes,
	UINT32 resourcesRevision, const GuElementBgBmp*& outBmp)
{
	outBmp = NULL;
	if (imageIndex == kGuImageNone || bytes.empty())
		return FALSE;

	// 1) Ищем запись по полному ключу «индекс + ревизия таблицы ресурсов».
	for (size_t i = 0; i < g_bmpCache.size(); ++i)
	{
		BmpCacheEntry& entry = g_bmpCache[i];
		if (entry.imageIndex != imageIndex || entry.revision != resourcesRevision)
			continue;
		entry.lastUseTick = ::GetTickCount64();
		if (entry.bitmap.IsLoaded())
		{
			outBmp = &entry.bitmap;
			return TRUE;
		}
		return FALSE;	// эту версию изображения уже пробовали декодировать
	}

	// 2) Новая запись: декодирование (неудача тоже кэшируется по ключу, иначе битый
	//    ресурс пытался бы декодироваться на каждом кадре).
	BmpCacheEntry entry;
	entry.imageIndex = imageIndex;
	entry.revision = resourcesRevision;
	entry.lastUseTick = ::GetTickCount64();
	if (!entry.bitmap.LoadFromBytes(bytes))
	{
#ifdef _DEBUG
		GuFileTraceWriteF(_T("[bgbmp] decode failed index=%u rev=%u"),
			(unsigned)imageIndex, (unsigned)resourcesRevision);
#endif
	}
	g_bmpCache.push_back(entry);
	TrimCache();

	BmpCacheEntry& stored = g_bmpCache.back();
	if (!stored.bitmap.IsLoaded())
		return FALSE;
	outBmp = &stored.bitmap;
	return TRUE;
}

void GuElementBgBmpCache::ClearCache()
{
	g_bmpCache.clear();
}
