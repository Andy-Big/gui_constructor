// GuPrimRaster.h : растеризаторы примитивов фона — 1:1 порт ili9341.
//
// Зачем порт, а не GDI: превью обязано повторять геометрию МК пиксель в пиксель
// (plan.md §7.5.1). GDI/GDI+ дают «ту же фигуру» с другими краями,
// а для фоновой панели разница в 1–2 px видна глазом и обесценивает WYSIWYG.
//
// Порт механический: те же имена, тот же порядок заливки, те же смещения
// +1/-1 и тот же целочисленный Брезенхем, что в
// D:\Projects\laser_z\PRG\laser_z_v1\src\tft\ili9341.cpp. Отличие одно:
// у библиотеки цвет берётся из полей frcolor/bgcolor, здесь он передаётся
// параметром, поэтому одна и та же функция годится и для контура, и для заливки.
//
// Единицы: координаты — логические пиксели дисплея (включительные границы,
// как TG_RECT/FillRect), width/r — пиксели, color — COLORREF (RGB565 элемента,
// развёрнутый в 24 бита GuRgb565ToColorRef).

#pragma once

#include "../model/GuPrimitive.h"

class GuLogicalSurface;

// Залить прямоугольник (x1,y1)-(x2,y2) включительно. Порядок углов любой.
void GuPrimFillRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	COLORREF color);

// Контур прямоугольника толщиной width внутрь (DrawRect в библиотеке).
void GuPrimDrawRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int width, COLORREF color);

// Контур + заливка прямоугольника (DrawFillRect): сначала контур, затем
// внутренняя область, если контур оставил под неё место.
void GuPrimDrawFillRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int width, COLORREF fillColor, COLORREF borderColor);

// Заливка скруглённого прямоугольника радиусом r (FillRoundRect: средняя
// полоса + две угловые окружности через _FillCircle_helper).
void GuPrimFillRoundRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int r, COLORREF color);

// Контур скруглённого прямоугольника (DrawRoundRect).
void GuPrimDrawRoundRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int r, int width, COLORREF color);

// Контур + заливка скруглённого прямоугольника (DrawFillRoundRect).
void GuPrimDrawFillRoundRect(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int r, int width, COLORREF fillColor, COLORREF borderColor);

// Залить круг с центром (x0,y0) и радиусом r (FillCircle).
void GuPrimFillCircle(GuLogicalSurface& surface, int x0, int y0, int r,
	COLORREF color);

// Контур круга толщиной width внутрь (DrawCircle: кольца r, r-1, …).
void GuPrimDrawCircle(GuLogicalSurface& surface, int x0, int y0, int r,
	int width, COLORREF color);

// Контур + заливка круга (DrawFillCircle): в текущей библиотеке ширина контура
// входит в тот же вызов, отдельного DrawCircle не нужно.
void GuPrimDrawFillCircle(GuLogicalSurface& surface, int x0, int y0, int r,
	int width, COLORREF fillColor, COLORREF borderColor);

// Отрезок толщиной width (DrawLine): строго горизонтальный/вертикальный —
// полоса, наклонный — пучок параллельных Брезенхемов со сдвигом
// -width/2 … width-1-width/2 по меньшей оси разброса.
void GuPrimDrawLine(GuLogicalSurface& surface, int x1, int y1, int x2, int y2,
	int width, COLORREF color);

// Отрисовать примитив по его виду и style (таблица plan.md §10.1):
//   Rect:   radius = 0 → FillRect/DrawRect/DrawFillRect,
//           radius > 0 → *RoundRect;
//   Circle: FillCircle/DrawCircle/DrawFillCircle;
//   Line:   DrawLine (заливки у линии нет);
//   Text:   ничего — надпись печатается не растеризатором, а портом
//           _tgui_DrawStringInRect (нужен шрифт таблицы проекта).
// Поверхность уже приведена к размеру дисплея; модель читается только на чтение.
void GuPrimDrawPrimitive(GuLogicalSurface& surface, const GuPrimitive& prim);
