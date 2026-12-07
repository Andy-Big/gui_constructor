// GuLogicalSurface.h : растр логического дисплея проекта (fixes.md 2.1).
//
// Логический экран (пиксели дисплея проекта) рисуется в память, а на холст
// выводится раскрытием видимых пикселей в device-координаты. Раньше каждый
// логический пиксель заливался отдельным GDI-вызовом (FillSolidRect), из-за
// чего кадр 320x240 при zoom 200% стоил порядка 150-200 тысяч вызовов GDI.
//
// Пиксель хранится как 0xAARRGGBB в 32-битном DIB (BI_RGB, top-down):
//   * R — биты 16..23, G — 8..15, B — 0..7 (как требует DIB, не COLORREF!);
//   * A = 0xFF — пиксель нарисован;
//   * A = 0x00 — пиксель не рисовался («прозрачный»). Это нужно, чтобы элементы
//     с прозрачным фоном (GuBgPaint_Screen, TransBack) не закрывали подложку и
//     сетку, которые рисуются на кадре до элементов в device-координатах.

#pragma once

class GuLogicalSurface
{
public:
	// Пустой растр: ничего не выделено, EnsureSize создаст DIB.
	GuLogicalSurface();
	~GuLogicalSurface();

	// Создать/пересоздать растр под размер дисплея (логические px, > 0).
	// Повторный вызов с тем же размером ничего не делает.
	// Возвращает TRUE — растр готов; FALSE — не хватило памяти/нет размера.
	BOOL EnsureSize(int width, int height);
	// Освободить DIB (деструктор, смена размера дисплея).
	void Release();

	int GetWidth() const { return m_width; }	// ширина растра, логические px
	int GetHeight() const { return m_height; }	// высота растра, логические px

	// Сбросить все пиксели в «не нарисовано» (alpha = 0).
	void Clear();

	// Залить один логический пиксель; вне растра — пропуск.
	// color — COLORREF (0x00BBGGRR), преобразуется в пиксель DIB.
	void FillPixel(int lx, int ly, COLORREF color);

	// Залить горизонтальный пробег [lx, lx + count) в строке ly одним цветом.
	// Пробег обрезается границами растра; count <= 0 или пустое пересечение — пропуск.
	void FillRun(int lx, int ly, int count, COLORREF color);

	// Строка растра: GetWidth() пикселей в формате 0xAARRGGBB.
	// Возвращает NULL, если растр не создан или ly вне диапазона.
	const DWORD* GetRow(int ly) const;

	// COLORREF (GDI) → пиксель растра/DIB (0xAARRGGBB, alpha = 0xFF).
	static DWORD MakePixel(COLORREF color);

private:
	HBITMAP m_bitmap;	// DIB-секция (владеем)
	DWORD*  m_bits;		// пиксели top-down: m_width * m_height DWORD
	int     m_width;	// ширина растра (дисплей проекта), логические px
	int     m_height;	// высота растра (дисплей проекта), логические px
};
