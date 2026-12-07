// GuLogicalSurface.cpp : 32-битный DIB логического размера дисплея (fixes.md 2.1).

#include "stdafx.h"
#include "GuLogicalSurface.h"

// Конструктор: растр не создан (DIB выделяется в EnsureSize).
GuLogicalSurface::GuLogicalSurface()
	: m_bitmap(NULL)
	, m_bits(NULL)
	, m_width(0)
	, m_height(0)
{
}

GuLogicalSurface::~GuLogicalSurface()
{
	Release();
}

// Освободить DIB-секцию. Указатель на пиксели после DeleteObject недействителен.
void GuLogicalSurface::Release()
{
	if (m_bitmap != NULL)
	{
		::DeleteObject(m_bitmap);
		m_bitmap = NULL;
	}
	m_bits = NULL;
	m_width = 0;
	m_height = 0;
}

// Создать top-down 32-битный DIB (BI_RGB) размера width × height.
//
// Почему top-down (biHeight < 0): первая строка в памяти должна быть верхней,
// тогда GetRow(ly) — простая арифметика m_bits + ly * width без переворота Y.
// DIB нужен вместо обычного буфера, чтобы растр можно было отдать GDI/сохранить
// на диск без копирования (E6 — превью BMP→cimg, миниатюры экранов).
BOOL GuLogicalSurface::EnsureSize(int width, int height)
{
	if (width <= 0 || height <= 0)
	{
		Release();
		return FALSE;
	}

	// Тот же размер — пересоздавать нечего (самый частый случай в отрисовке).
	if (m_bitmap != NULL && m_width == width && m_height == height)
		return TRUE;

	Release();

	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height;	// top-down: первая строка — верхняя
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void* bits = NULL;
	// hdc = NULL: палитра для BI_RGB не нужна, DIB создаётся как обычный растр.
	HBITMAP hbm = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (hbm == NULL || bits == NULL)
	{
		if (hbm != NULL)
			::DeleteObject(hbm);
		return FALSE;
	}

	m_bitmap = hbm;
	m_bits = reinterpret_cast<DWORD*>(bits);
	m_width = width;
	m_height = height;
	Clear();
	return TRUE;
}

// Все пиксели — «не нарисовано»: старший байт (alpha) равен нулю.
void GuLogicalSurface::Clear()
{
	if (m_bits == NULL || m_width <= 0 || m_height <= 0)
		return;
	memset(m_bits, 0, (size_t)m_width * (size_t)m_height * sizeof(DWORD));
}

// COLORREF GDI хранит цвет как 0x00BBGGRR, а пиксель DIB 32 bpp — как
// 0x00RRGGBB (байты в памяти: B, G, R, 0). Поэтому каналы R и B меняются местами.
// Старший байт 0xFF — признак «пиксель нарисован» (см. заголовок файла).
DWORD GuLogicalSurface::MakePixel(COLORREF color)
{
	return 0xFF000000u
		| ((DWORD)GetRValue(color) << 16)
		| ((DWORD)GetGValue(color) << 8)
		| (DWORD)GetBValue(color);
}

// Запись пикселя без GDI: обычная запись DWORD в строку растра.
void GuLogicalSurface::FillPixel(int lx, int ly, COLORREF color)
{
	if (m_bits == NULL)
		return;
	if (lx < 0 || ly < 0 || lx >= m_width || ly >= m_height)
		return;
	m_bits[(size_t)ly * (size_t)m_width + (size_t)lx] = MakePixel(color);
}

// Горизонтальный пробег одним цветом: одна проверка границ на весь пробег,
// затем плотная запись DWORD подряд (быстрее, чем вызов FillPixel на пиксель).
void GuLogicalSurface::FillRun(int lx, int ly, int count, COLORREF color)
{
	if (m_bits == NULL || count <= 0)
		return;
	if (ly < 0 || ly >= m_height)
		return;

	int x0 = lx;
	int x1 = lx + count;
	if (x0 < 0)
		x0 = 0;
	if (x1 > m_width)
		x1 = m_width;
	if (x1 <= x0)
		return;

	const DWORD px = MakePixel(color);
	DWORD* row = m_bits + (size_t)ly * (size_t)m_width;
	for (int x = x0; x < x1; ++x)
		row[x] = px;
}

const DWORD* GuLogicalSurface::GetRow(int ly) const
{
	if (m_bits == NULL || ly < 0 || ly >= m_height)
		return NULL;
	return m_bits + (size_t)ly * (size_t)m_width;
}
