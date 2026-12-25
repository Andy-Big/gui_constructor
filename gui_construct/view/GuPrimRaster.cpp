// GuPrimRaster.cpp : 1:1 порт растеризаторов ili9341 (plan.md §7.5.1).
//
// Исходник для сверки: D:\Projects\laser_z\PRG\laser_z_v1\src\tft\ili9341.cpp.
// Порт намеренно повторяет структуру оригинала (включая имена и порядок
// вызовов), чтобы расхождение с МК ловилось сравнением текста, а не тестов.
// Библиотечные поля frcolor/bgcolor заменены параметром color.

#include "stdafx.h"
#include "GuPrimRaster.h"
#include "GuLogicalSurface.h"
#include "../model/GuRgb565.h"
#include <vector>

namespace
{

// Обмен двух целых (аналог LcdILI9341::_swap).
void SwapInt(int& a, int& b)
{
	const int t = a;
	a = b;
	b = t;
}

// Один пиксель логического растра (аналог _drawPixel).
// Растр сам отбрасывает координаты вне границ, но проверка оставлена явной:
// так видно, что отрицательные координаты (после x0 - r у круга) не пишутся.
void Pixel(GuLogicalSurface& surface, int x, int y, COLORREF color)
{
	if (x < 0 || y < 0 || x >= surface.GetWidth() || y >= surface.GetHeight())
		return;
	surface.FillPixel(x, y, color);
}

// Горизонтальная полоса толщиной width с центром на строке y (аналог
// _drawFastHLine). Для нечётной width y — центральная строка, для чётной
// полоса сдвинута на 0.5 px вверх: строки y-half .. y+half-1.
// Клиппинг повторяет библиотечный (SetWindow принимает uint16).
void HLineBand(GuLogicalSurface& surface, int x1, int y, int x2, int width,
	COLORREF color)
{
	if (width == 0)
		return;
	if (x1 > x2)
		SwapInt(x1, x2);

	const int half = width / 2;
	int yb = y - half;
	int yt = yb + width - 1;

	if (x1 < 0)
		x1 = 0;
	if (x2 > surface.GetWidth() - 1)
		x2 = surface.GetWidth() - 1;
	if (yb < 0)
		yb = 0;
	if (yt > surface.GetHeight() - 1)
		yt = surface.GetHeight() - 1;

	if (x1 > x2 || yb > yt)
		return;

	// Библиотека заливает окно (x2-x1+1) × (yt-yb+1); здесь — те же пробеги.
	for (int yy = yb; yy <= yt; ++yy)
		surface.FillRun(x1, yy, x2 - x1 + 1, color);
}

// Вертикальная полоса толщиной width с центром на столбце x (аналог
// _drawFastVLine). Для чётной width полоса сдвинута на 0.5 px влево.
void VLineBand(GuLogicalSurface& surface, int x, int y1, int y2, int width,
	COLORREF color)
{
	if (width == 0)
		return;
	if (y1 > y2)
		SwapInt(y1, y2);

	const int half = width / 2;
	int xl = x - half;
	int xr = xl + width - 1;

	if (y1 < 0)
		y1 = 0;
	if (y2 > surface.GetHeight() - 1)
		y2 = surface.GetHeight() - 1;
	if (xl < 0)
		xl = 0;
	if (xr > surface.GetWidth() - 1)
		xr = surface.GetWidth() - 1;

	if (y1 > y2 || xl > xr)
		return;

	for (int yy = y1; yy <= y2; ++yy)
		surface.FillRun(xl, yy, xr - xl + 1, color);
}

// Отрезок по Брезенхему цветом color (аналог _BresenhamLine).
// Координаты знаковые: DrawLine сдвигает параллельные линии на отрицательные
// смещения. Точки вне экрана отбрасываются в Pixel.
void Bresenham(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	COLORREF color)
{
	int deltaX = abs(x2 - x1);
	int deltaY = abs(y2 - y1);
	const int signX = (x1 < x2) ? 1 : -1;
	const int signY = (y1 < y2) ? 1 : -1;
	int error = deltaX - deltaY;

	for (;;)
	{
		Pixel(surface, x1, y1, color);
		if (x1 == x2 && y1 == y2)
			break;

		const int error2 = error * 2;
		if (error2 > -deltaY)
		{
			error -= deltaY;
			x1 += signX;
		}
		if (error2 < deltaX)
		{
			error += deltaX;
			y1 += signY;
		}
	}
}

// Углы скруглённого контура (аналог _DrawCircle_helper). cornername —
// маска квадрантов: 0x1 — левый верхний, 0x2 — правый верхний,
// 0x4 — правый нижний, 0x8 — левый нижний.
//
// Инициализация f = 1 - r — обязательна. Это стандартный алгоритм средней
// точки (Adafruit/TFT_eSPI); при f = r первый же шаг уменьшает y, точка (1, r)
// теряется, и для малых радиусов от дуги остаются 1–2 точки на диагонали:
// угол радиусом 3–5 px выглядит прямым срезом под 45°, а не скруглением
// (заметно только на больших радиусах, где шаг 1 px относительно дуги мельче).
// Цикл тоже канонический: условие x < y проверяется до инкремента, иначе
// теряется последняя точка дуги (расхождение при r = 4).
void DrawCircleHelper(GuLogicalSurface& surface, int x0, int y0, int r,
	UINT8 corner, COLORREF color)
{
	int f = 1 - r;
	int ddF_x = 1;
	int ddF_y = -2 * r;
	int x = 0;
	int y = r;

	while (x < y)
	{
		if (f >= 0)
		{
			y--;
			ddF_y += 2;
			f += ddF_y;
		}
		++x;
		ddF_x += 2;
		f += ddF_x;

		if (corner & 0x4)
		{
			Pixel(surface, x0 + x, y0 + y, color);
			Pixel(surface, x0 + y, y0 + x, color);
		}
		if (corner & 0x2)
		{
			Pixel(surface, x0 + x, y0 - y, color);
			Pixel(surface, x0 + y, y0 - x, color);
		}
		if (corner & 0x8)
		{
			Pixel(surface, x0 - y, y0 + x, color);
			Pixel(surface, x0 - x, y0 + y, color);
		}
		if (corner & 0x1)
		{
			Pixel(surface, x0 - y, y0 - x, color);
			Pixel(surface, x0 - x, y0 - y, color);
		}
	}
}

// Заливка квадрантов окружности вертикальными линиями (аналог
// _FillCircle_helper). delta растягивает полосы на высоту прямоугольника:
// конец линии y0 + y + delta, начало y0 - y (левая половина зеркальна правой).
// Инициализация и форма цикла — канонические (f = 1 - r, y = r, x++ внутри
// тела): при f = r и y = r + 1 столбцы заливки не совпадают с границей кольца,
// и заливка расходится с идеальным диском заметнее всего на малых радиусах
// (проверка по маске круга: до 24 px против 0–16 px у канонического варианта).
void FillCircleHelper(GuLogicalSurface& surface, int x0, int y0, int r,
	UINT8 corner, int delta, COLORREF color)
{
	int f = 1 - r;
	int ddF_x = 1;
	int ddF_y = -2 * r;
	int x = 0;
	int y = r;

	while (x < y)
	{
		if (f >= 0)
		{
			y--;
			ddF_y += 2;
			f += ddF_y;
		}
		++x;
		ddF_x += 2;
		f += ddF_x;

		if (corner & 0x1)
		{
			VLineBand(surface, x0 + x, y0 - y, y0 + y + delta, 1, color);
			VLineBand(surface, x0 + y, y0 - x, y0 + x + delta, 1, color);
		}
		if (corner & 0x2)
		{
			VLineBand(surface, x0 - x, y0 - y, y0 + y + delta, 1, color);
			VLineBand(surface, x0 - y, y0 - x, y0 + x + delta, 1, color);
		}
	}
}

// Полуширины заливки диска радиуса r: ext[d] — максимальное |dx| в строке
// dy = ±d (индекс 0..r). Значения получаются тем же циклом средней точки, что
// и FillCircleHelper, поэтому кольцо, построенное по этим полуширинам, совпадает
// с разностью двух заливок (диск r минус диск r - width) — без пикселей-
// «перемычек», которые остаются между вложенными кольцами Брезенхема.
//
// Параметры:
//   r   — радиус диска в пикселях; при r <= 0 массив остаётся пустым;
//   ext — приёмник значений, размер r + 1 (при r <= 0 — пустой).
void BuildDiscExtents(int r, std::vector<int>& ext)
{
	ext.assign((r > 0) ? (r + 1) : 0, 0);
	if (r <= 0)
		return;

	int f = 1 - r;
	int ddF_x = 1;
	int ddF_y = -2 * r;
	int x = 0;
	int y = r;

	while (x < y)
	{
		if (f >= 0)
		{
			y--;
			ddF_y += 2;
			f += ddF_y;
		}
		++x;
		ddF_x += 2;
		f += ddF_x;

		// Столбец x0 + x покрывает строки -y..y, столбец x0 + y — строки
		// -x..x. Так как x <= y, второй диапазон короче. Именно так
		// раскладывает заливку FillCircleHelper.
		for (int d = 0; d <= y; ++d)
		{
			if (ext[d] < x)
				ext[d] = x;
		}
		for (int d = 0; d <= x; ++d)
		{
			if (ext[d] < y)
				ext[d] = y;
		}
	}
}

}	// namespace

// Заливка прямоугольника (FillRect): нормализация и клиппинг по обеим сторонам.
void GuPrimFillRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	COLORREF color)
{
	if (x1 > x2)
		SwapInt(x1, x2);
	if (y1 > y2)
		SwapInt(y1, y2);

	if (x1 < 0)
		x1 = 0;
	if (y1 < 0)
		y1 = 0;
	if (x2 > surface.GetWidth() - 1)
		x2 = surface.GetWidth() - 1;
	if (y2 > surface.GetHeight() - 1)
		y2 = surface.GetHeight() - 1;
	if (x1 > x2 || y1 > y2)
		return;

	for (int yy = y1; yy <= y2; ++yy)
		surface.FillRun(x1, yy, x2 - x1 + 1, color);
}

// Контур прямоугольника внутрь (DrawRect). Толщина реализована вложенными
// прямоугольниками: каждая итерация рисует стороны и сжимает рамку на 1 px.
void GuPrimDrawRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int width, COLORREF color)
{
	if (width == 0)
		return;
	if (x1 > x2)
		SwapInt(x1, x2);
	if (y1 > y2)
		SwapInt(y1, y2);

	while (width > 0 && x2 > x1 && y2 > y1)
	{
		HLineBand(surface, x1, y1, x2, 1, color);	// верх
		HLineBand(surface, x1, y2, x2, 1, color);	// низ
		VLineBand(surface, x1, y1, y2, 1, color);	// лево
		VLineBand(surface, x2, y1, y2, 1, color);	// право
		x1++;
		x2--;
		y1++;
		y2--;
		width--;
	}
}

// Контур + заливка (DrawFillRect): сначала рамка, затем внутренность, если
// между сторонами остался хотя бы 1 px (иначе FillRect затёр бы рамку).
void GuPrimDrawFillRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int width, COLORREF fillColor, COLORREF borderColor)
{
	if (x1 > x2)
		SwapInt(x1, x2);
	if (y1 > y2)
		SwapInt(y1, y2);

	GuPrimDrawRect(surface, x1, y1, x2, y2, width, borderColor);
	if (x1 + width <= x2 - width && y1 + width <= y2 - width)
		GuPrimFillRect(surface, x1 + width, y1 + width, x2 - width, y2 - width,
			fillColor);
}

// Заливка скруглённого прямоугольника (FillRoundRect): средняя полоса
// x1+r .. x2-r на всю высоту плюс две угловые окружности, растянутые на
// delta = (y2 - y1) - 2r. Радиус ограничен половиной меньшей стороны —
// при большем delta становится отрицательным и заливка углов ломается.
void GuPrimFillRoundRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int r, COLORREF color)
{
	if (x1 > x2)
		SwapInt(x1, x2);
	if (y1 > y2)
		SwapInt(y1, y2);

	const int sizex = (x2 - x1) / 2;
	const int sizey = (y2 - y1) / 2;
	const int rmax = (sizex < sizey) ? sizex : sizey;
	if (r > rmax)
		r = rmax;
	if (r < 0)
		r = 0;

	GuPrimFillRect(surface, x1 + r, y1, x2 - r, y2, color);
	FillCircleHelper(surface, x2 - r, y1 + r, r, 0x1, (y2 - y1) - 2 * r, color);
	FillCircleHelper(surface, x1 + r, y1 + r, r, 0x2, (y2 - y1) - 2 * r, color);
}

// Контур скруглённого прямоугольника (DrawRoundRect).
//
// Толщина 1: четыре прямые стороны между углами и четыре дуги (библиотечный
// цикл; он же нужен для сдвига рамки на 1 px при каждой итерации).
//
// Толщина >= 2: вложенные кольца оставляют на диагоналях непокрашенные
// пиксели, поэтому контур строится по строкам как разность силуэта и
// внутреннего прямоугольника (вписанного на width, радиус max(r - width, 0)).
// Полуширины углов берутся из BuildDiscExtents — из тех же заливок, что в
// GuPrimFillRoundRect, поэтому границы совпадают с заливкой пиксель в пиксель.
void GuPrimDrawRoundRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int r, int width, COLORREF color)
{
	if (x1 > x2)
		SwapInt(x1, x2);
	if (y1 > y2)
		SwapInt(y1, y2);

	const int sizex = (x2 - x1) / 2;
	const int sizey = (y2 - y1) / 2;
	const int rmax = (sizex < sizey) ? sizex : sizey;
	if (r > rmax)
		r = rmax;
	if (r < 0)
		r = 0;

	if (width <= 0)
		return;

	// Прямые углы — обычный прямоугольник (вложенные стороны дырок не дают).
	if (r == 0)
	{
		GuPrimDrawRect(surface, x1, y1, x2, y2, width, color);
		return;
	}

	// Одно кольцо — ровно библиотечный цикл.
	if (width == 1)
	{
		HLineBand(surface, x1 + r, y1, x2 - r, 1, color);	// верх
		HLineBand(surface, x1 + r, y2, x2 - r, 1, color);	// низ
		VLineBand(surface, x1, y1 + r, y2 - r, 1, color);	// лево
		VLineBand(surface, x2, y1 + r, y2 - r, 1, color);	// право
		DrawCircleHelper(surface, x1 + r, y1 + r, r, 0x1, color);	// левый верх
		DrawCircleHelper(surface, x2 - r, y1 + r, r, 0x2, color);	// правый верх
		DrawCircleHelper(surface, x2 - r, y2 - r, r, 0x4, color);	// правый низ
		DrawCircleHelper(surface, x1 + r, y2 - r, r, 0x8, color);	// левый низ
		return;
	}

	// --- Толщина >= 2: кольцо по строкам ---
	const int h = y2 - y1 + 1;					// высота силуэта, px
	const int innerW = (x2 - x1 + 1) - 2 * width;	// ширина внутреннего, px
	const int innerH = h - 2 * width;			// высота внутреннего, px
	const bool hasInner = (innerW > 0 && innerH > 0);

	// Внутренний радиус ограничен и толщиной, и половиной меньшей стороны
	// внутреннего прямоугольника — так же, как его ограничивает
	// GuPrimFillRoundRect.
	int innerR = (r > width) ? (r - width) : 0;
	if (hasInner)
	{
		const int limW = (innerW - 1) / 2;
		const int limH = (innerH - 1) / 2;
		const int lim = (limW < limH) ? limW : limH;
		if (innerR > lim)
			innerR = lim;
	}
	else
	{
		innerR = 0;
	}

	std::vector<int> outer;
	std::vector<int> inner;
	BuildDiscExtents(r, outer);
	if (innerR > 0)
		BuildDiscExtents(innerR, inner);

	for (int t = 0; t < h; ++t)
	{
		const int y = y1 + t;

		// Границы силуэта на строке: полоса угла (t < r сверху,
		// t > h-1-r снизу) или прямая кромка между ними.
		int lo, ro;
		if (t < r)
		{
			const int e = outer[r - t];
			lo = x1 + r - e;
			ro = x2 - r + e;
		}
		else if (t > h - 1 - r)
		{
			const int e = outer[t - (h - 1 - r)];
			lo = x1 + r - e;
			ro = x2 - r + e;
		}
		else
		{
			lo = x1;
			ro = x2;
		}

		// Строка вне внутреннего прямоугольника — весь отрезок контуром.
		if (!hasInner || t < width || t > h - 1 - width)
		{
			HLineBand(surface, lo, y, ro, 1, color);
			continue;
		}

		// Границы внутреннего прямоугольника. Радиус внутренности ограничен
		// ещё и половиной его меньшей стороны, поэтому центр дуги берётся
		// явно — он совпадает с центром силуэта только при innerR == r - width.
		const int ti = t - width;
		const int cxL = x1 + width + innerR;	// центр левой угловой дуги (X)
		const int cxR = x2 - width - innerR;	// центр правой угловой дуги (X)
		int li, ri;
		if (innerR > 0 && ti < innerR)
		{
			const int e = inner[innerR - ti];
			li = cxL - e;
			ri = cxR + e;
		}
		else if (innerR > 0 && ti > innerH - 1 - innerR)
		{
			const int e = inner[ti - (innerH - 1 - innerR)];
			li = cxL - e;
			ri = cxR + e;
		}
		else
		{
			li = x1 + width;
			ri = x2 - width;
		}

		if (lo < li)
			HLineBand(surface, lo, y, li - 1, 1, color);
		if (ri < ro)
			HLineBand(surface, ri + 1, y, ro, 1, color);
	}
}

// Контур + заливка скруглённого прямоугольника (DrawFillRoundRect).
// Однопроходная построчная отрисовка, как в библиотеке (ili9341.cpp):
// для каждой строки считается внешний отрезок силуэта [lo..ro] и, если
// строка попадает во внутренний прямоугольник (вписан на width, радиус
// innerR = r - width), внутренний [li..ri]. Строка сразу рисуется сегментами
// контур | заливка | контур. Это ровно разность силуэта и внутренней фигуры,
// поэтому результат пиксель в пиксель совпадает с прежней двухпроходной
// схемой (заливка силуэта контуром, затем внутренности фоном), но каждый
// пиксель пишется один раз и промежуточного состояния «весь элемент цветом
// рамки» нет (на МК оно давало мерцание).
//
// Геометрия строк совпадает с GuPrimDrawRoundRect при width >= 2: полуширины
// берутся из BuildDiscExtents (тот же цикл средней точки, что у заливки),
// центры угловых дуг внутреннего прямоугольника считаются явно — при
// ограничении innerR они совпадают с центрами силуэта только при
// innerR == r - width.
void GuPrimDrawFillRoundRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int r, int width, COLORREF fillColor, COLORREF borderColor)
{
	if (x1 > x2)
		SwapInt(x1, x2);
	if (y1 > y2)
		SwapInt(y1, y2);

	// Без толщины это обычная заливка (style = Fill): один проход, без рамки.
	if (width <= 0)
	{
		GuPrimFillRoundRect(surface, x1, y1, x2, y2, r, fillColor);
		return;
	}

	// Радиус ограничен половиной меньшей стороны — как в FillRoundRect и
	// библиотечном DrawFillRoundRect.
	const int sizex = (x2 - x1) / 2;
	const int sizey = (y2 - y1) / 2;
	const int rmax = (sizex < sizey) ? sizex : sizey;
	if (r > rmax)
		r = rmax;
	if (r < 0)
		r = 0;

	const int h = y2 - y1 + 1;					// высота силуэта, px
	const int innerW = (x2 - x1 + 1) - 2 * width;	// ширина внутреннего, px
	const int innerH = h - 2 * width;			// высота внутреннего, px
	const bool hasInner = (innerW > 0 && innerH > 0);

	// Внутренний радиус ограничен и толщиной, и половиной меньшей стороны
	// внутреннего прямоугольника — так же, как его ограничивает
	// GuPrimFillRoundRect.
	int innerR = (r > width) ? (r - width) : 0;
	if (hasInner)
	{
		const int limW = (innerW - 1) / 2;
		const int limH = (innerH - 1) / 2;
		const int lim = (limW < limH) ? limW : limH;
		if (innerR > lim)
			innerR = lim;
	}
	else
	{
		innerR = 0;
	}

	std::vector<int> outer;
	std::vector<int> inner;
	BuildDiscExtents(r, outer);
	if (innerR > 0)
		BuildDiscExtents(innerR, inner);

	for (int t = 0; t < h; ++t)
	{
		const int y = y1 + t;

		// Границы силуэта на строке: полоса угла сверху/снизу либо прямая
		// кромка между ними (полуширины — из той же раскладки, что у заливки).
		int lo, ro;
		if (t < r)
		{
			const int e = outer[r - t];
			lo = x1 + r - e;
			ro = x2 - r + e;
		}
		else if (t > h - 1 - r)
		{
			const int e = outer[t - (h - 1 - r)];
			lo = x1 + r - e;
			ro = x2 - r + e;
		}
		else
		{
			lo = x1;
			ro = x2;
		}

		// Строка целиком вне внутреннего прямоугольника — вся контуром.
		if (!hasInner || t < width || t > h - 1 - width)
		{
			HLineBand(surface, lo, y, ro, 1, borderColor);
			continue;
		}

		// Границы внутреннего прямоугольника на этой строке.
		const int ti = t - width;
		const int cxL = x1 + width + innerR;	// центр левой угловой дуги (X)
		const int cxR = x2 - width - innerR;	// центр правой угловой дуги (X)
		int li, ri;
		if (innerR > 0 && ti < innerR)
		{
			const int e = inner[innerR - ti];
			li = cxL - e;
			ri = cxR + e;
		}
		else if (innerR > 0 && ti > innerH - 1 - innerR)
		{
			const int e = inner[ti - (innerH - 1 - innerR)];
			li = cxL - e;
			ri = cxR + e;
		}
		else
		{
			li = x1 + width;
			ri = x2 - width;
		}

		// Контур, заливка, контур — без перекрытия: каждый пиксель строки
		// получает окончательный цвет за один проход.
		if (lo < li)
			HLineBand(surface, lo, y, li - 1, 1, borderColor);
		if (li <= ri)
			HLineBand(surface, li, y, ri, 1, fillColor);
		if (ri < ro)
			HLineBand(surface, ri + 1, y, ro, 1, borderColor);
	}
}

// Заливка круга (FillCircle): центральный столбец на 2r+1 строк плюс квадранты.
void GuPrimFillCircle(GuLogicalSurface& surface, int x0, int y0, int r,
	COLORREF color)
{
	VLineBand(surface, x0, y0 - r, y0 + r, 1, color);
	FillCircleHelper(surface, x0, y0, r, 0x3, 0, color);
}

// Контур круга (DrawCircle). Толщина 1 — то же кольцо, что в библиотеке:
// состояние Брезенхэма своё для каждого кольца (с общим состоянием после
// первого кольца x и y уже у середины дуги, и на следующих остались бы только
// 4 точки на осях). Инициализация f = 1 - r и цикл x < y — канонические
// (как в DrawCircleHelper): с f = r теряется первая точка дуги, и малые круги
// выходят гранёными.
//
// Толщина >= 2 рисуется ПО СТРОКАМ между внешним и внутренним диском.
// Вложенные кольца при такой толщине оставляют на диагоналях непокрашенные
// пиксели (соседние кольца соприкасаются только по диагонали) — кольцо
// получается «продырявленным». Полуширины берутся из BuildDiscExtents, то есть
// из тех же заливок, что в GuPrimFillCircle, поэтому результат совпадает с
// разностью силуэта и внутреннего диска.
void GuPrimDrawCircle(GuLogicalSurface& surface, int x0, int y0, int r,
	int width, COLORREF color)
{
	if (width <= 0 || r <= 0)
		return;

	// Одно кольцо: ровно библиотечный цикл (между кольцами дырок не бывает).
	if (width == 1)
	{
		int f = 1 - r;
		int ddF_x = 1;
		int ddF_y = -2 * r;
		int x = 0;
		int y = r;

		Pixel(surface, x0 - r, y0, color);
		Pixel(surface, x0, y0 + r, color);
		Pixel(surface, x0, y0 - r, color);
		Pixel(surface, x0 + r, y0, color);

		while (x < y)
		{
			if (f >= 0)
			{
				y--;
				ddF_y += 2;
				f += ddF_y;
			}
			++x;
			ddF_x += 2;
			f += ddF_x;

			Pixel(surface, x0 + x, y0 + y, color);
			Pixel(surface, x0 - x, y0 + y, color);
			Pixel(surface, x0 + x, y0 - y, color);
			Pixel(surface, x0 - x, y0 - y, color);
			Pixel(surface, x0 + y, y0 + x, color);
			Pixel(surface, x0 - y, y0 + x, color);
			Pixel(surface, x0 + y, y0 - x, color);
			Pixel(surface, x0 - y, y0 - x, color);
		}
		return;
	}

	// Места под внутренний диск нет — кольцо вырождается в сплошной круг.
	if (width >= r)
	{
		GuPrimFillCircle(surface, x0, y0, r, color);
		return;
	}

	std::vector<int> outer;
	std::vector<int> inner;
	BuildDiscExtents(r, outer);
	BuildDiscExtents(r - width, inner);

	const int innerR = r - width;
	for (int d = -r; d <= r; ++d)
	{
		const int ad = abs(d);								// расстояние до центра по Y
		const int ox = outer[ad];							// внешняя полуширина
		const int ix = (ad <= innerR) ? inner[ad] : -1;		// внутренняя (-1 — нет)
		const int y = y0 + d;

		if (ix < 0)
		{
			HLineBand(surface, x0 - ox, y, x0 + ox, 1, color);
		}
		else if (ix < ox)
		{
			HLineBand(surface, x0 - ox, y, x0 - ix - 1, 1, color);
			HLineBand(surface, x0 + ix + 1, y, x0 + ox, 1, color);
		}
	}
}

// Контур + заливка круга (DrawFillCircle). Однопроходная построчная отрисовка,
// как в библиотеке (ili9341.cpp): для каждой строки диска берётся внешняя
// полуширина ox из BuildDiscExtents(r), а при наличии внутреннего диска
// (радиус innerR = r - width) — внутренняя ix; строка рисуется сегментами
// контур | заливка | контур. Это разность диска r и диска innerR, поэтому
// результат пиксель в пиксель совпадает с прежней двухпроходной схемой
// (силуэт цветом контура, затем внутренний диск фоном), но каждый пиксель
// пишется один раз и промежуточного состояния «весь круг цветом рамки» нет
// (на МК оно давало мерцание).
//
// Вложенные кольца (DrawCircle) здесь не годятся: при width >= 2 соседние
// кольца соприкасаются только по диагонали, и между ними остаются
// незакрашенные пиксели — визуально дырки между контуром и заливкой (замер:
// до 24 px при r = 4..16, width = 2..3).
void GuPrimDrawFillCircle(GuLogicalSurface& surface, int x0, int y0, int r,
	int width, COLORREF fillColor, COLORREF borderColor)
{
	// Без толщины это обычная заливка (style = Fill): один проход.
	if (width <= 0)
	{
		GuPrimFillCircle(surface, x0, y0, r, fillColor);
		return;
	}
	if (r < 0)
		return;
	// r == 0: внутреннего диска нет; GuPrimFillCircle(0) даёт центральный
	// пиксель — рисуем его цветом контура, как прежний код (силуэт первым).
	if (r == 0)
	{
		HLineBand(surface, x0, y0, x0, 1, borderColor);
		return;
	}

	const int innerR = (r > width) ? (r - width) : 0;
	const bool hasFill = (r > width);	// при r <= width весь круг — контур

	std::vector<int> outer;
	std::vector<int> inner;
	BuildDiscExtents(r, outer);
	if (hasFill)
		BuildDiscExtents(innerR, inner);

	for (int d = -r; d <= r; ++d)
	{
		const int ad = abs(d);				// расстояние до центра по Y
		const int ox = outer[ad];			// внешняя полуширина строки
		const int y = y0 + d;

		// Строка вне внутреннего диска — целиком цветом контура.
		if (!hasFill || ad > innerR)
		{
			HLineBand(surface, x0 - ox, y, x0 + ox, 1, borderColor);
			continue;
		}

		const int ix = inner[ad];			// внутренняя полуширина строки
		// Внешний диск строго шире внутреннего; при ix < ox по краям строки
		// остаются сегменты контура, середина — заливка. При ix == ox
		// (бывает на строках у полюсов) боковых сегментов нет.
		if (ix < ox)
		{
			HLineBand(surface, x0 - ox, y, x0 - ix - 1, 1, borderColor);
			HLineBand(surface, x0 + ix + 1, y, x0 + ox, 1, borderColor);
		}
		HLineBand(surface, x0 - ix, y, x0 + ix, 1, fillColor);
	}
}

// Отрезок (DrawLine): горизонтальный/вертикальный — полоса с толщиной,
// наклонный — пучок параллельных Брезенхемов. Смещения half/last повторяют
// библиотеку: для нечётной ширины центральная линия одна, для чётной полоса
// сдвинута на 0.5 px.
void GuPrimDrawLine(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int width, COLORREF color)
{
	if (width == 0)
		return;

	if (x1 == x2)
	{
		VLineBand(surface, x1, y1, y2, width, color);
		return;
	}
	if (y1 == y2)
	{
		HLineBand(surface, x1, y1, x2, width, color);
		return;
	}

	const int half = width / 2;
	const int last = (width - 1) - half;
	const int dx = abs(x2 - x1);
	const int dy = abs(y2 - y1);

	for (int off = -half; off <= last; ++off)
	{
		if (dx >= dy)
			Bresenham(surface, x1, y1 + off, x2, y2 + off, color);
		else
			Bresenham(surface, x1 + off, y1, x2 + off, y2, color);
	}
}

// Диспетчер по виду и style (таблица §2.12). У прямоугольника без скругления
// контур рисуется первым, затем внутренность (как библиотечный DrawFillRect).
// У круга и скруглённого прямоугольника наоборот: контур — это разность
// силуэта и внутренней фигуры (две заливки), иначе вложенные кольца оставляют
// дырки между контуром и заливкой при толщине >= 2.
void GuPrimDrawPrimitive(GuLogicalSurface& surface, const GuPrimitive& prim)
{
	// Цвета — RGB565 модели, развёрнутые в COLORREF так же, как у элементов.
	const COLORREF fillColor = GuRgb565ToColorRef(prim.colorFill);
	const COLORREF borderColor = GuRgb565ToColorRef(prim.colorBorder);

	const BOOL hasFill = (prim.style & GuPrimStyle_Fill) != 0;
	const BOOL hasBorder = (prim.style & GuPrimStyle_Border) != 0;
	const int width = (int)prim.borderWidth;	// толщина контура/линии, px

	switch (prim.kind)
	{
	case GuPrim_Rect:
	{
		const GuRect rc = prim.GetBoundsRect();
		const int x1 = (int)rc.left;
		const int y1 = (int)rc.top;
		const int x2 = (int)rc.right;
		const int y2 = (int)rc.bottom;
		const int r = (int)prim.radius;

		if (r > 0)
		{
			// Скруглённый прямоугольник — это Rect с radius > 0 (§2.1).
			if (hasFill && hasBorder)
				GuPrimDrawFillRoundRect(surface, x1, y1, x2, y2, r, width,
					fillColor, borderColor);
			else if (hasBorder)
				GuPrimDrawRoundRect(surface, x1, y1, x2, y2, r, width, borderColor);
			else
				GuPrimFillRoundRect(surface, x1, y1, x2, y2, r, fillColor);
		}
		else
		{
			if (hasFill && hasBorder)
				GuPrimDrawFillRect(surface, x1, y1, x2, y2, width,
					fillColor, borderColor);
			else if (hasBorder)
				GuPrimDrawRect(surface, x1, y1, x2, y2, width, borderColor);
			else
				GuPrimFillRect(surface, x1, y1, x2, y2, fillColor);
		}
		break;
	}
	case GuPrim_Circle:
	{
		const int cx = (int)prim.x1;
		const int cy = (int)prim.y1;
		const int r = (int)prim.radius;

		if (hasFill && hasBorder)
			GuPrimDrawFillCircle(surface, cx, cy, r, width, fillColor, borderColor);
		else if (hasBorder)
			GuPrimDrawCircle(surface, cx, cy, r, width, borderColor);
		else
			GuPrimFillCircle(surface, cx, cy, r, fillColor);
		break;
	}
	case GuPrim_Line:
		// У линии заливки нет: валидация принудительно ставит style = Border.
		GuPrimDrawLine(surface, (int)prim.x1, (int)prim.y1,
			(int)prim.x2, (int)prim.y2, width, borderColor);
		break;
	case GuPrim_Text:
		// Текст растеризаторами не печатается: ему нужен растр шрифта из
		// таблицы ресурсов проекта, которой у этой функции нет. Заливку региона
		// и надпись рисует CChildView::DrawPrimitives через GuLcdUiText
		// (порт _tgui_DrawStringInRect), export — самой библиотечной функцией.
		break;
	case GuPrim_Image:
		// Изображение рисуется не фигурой, а пикселями ресурса IMAGE: их берёт
		// CChildView::DrawPrimitives через GuElementBgBmpCache и выводит
		// GuDrawElementBgBmpLogical (как фон-BMP элемента).
		break;
	default:
		// Неизвестный вид в модель не попадает (валидация при загрузке),
		// но отрисовка не должна зависеть от этого инварианта.
		break;
	}
}
