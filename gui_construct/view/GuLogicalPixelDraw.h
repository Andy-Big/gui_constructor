// GuLogicalPixelDraw.h : служебные заливки в логическом растре дисплея.
//
// Раньше функции принимали CDC и заливали каждый логический пиксель отдельным
// FillSolidRect (сотни тысяч вызовов GDI на кадр). Теперь они пишут в
// GuLogicalSurface — обычную память (fixes.md 2.1); масштабирование и вывод на
// экран делает ChildView при раскрытии растра в device-координаты.
//
// ВАЖНО: геометрию элемента (заливку и рамку) рисует НЕ этот файл, а порт
// растеризаторов МК `view/GuPrimRaster.*` — теми же GuPrimFillRect/
// GuPrimDrawFillRect/GuPrimFillRoundRect/GuPrimDrawFillRoundRect, которыми
// tgui рисует кнопку. Здесь осталась только шахматка «прозрачности» —
// редакторская заглушка для незагруженного фона-BMP, которой на МК нет.

#pragma once

class GuLogicalSurface;
struct GuRect;
class GuElementBgBmp;

// Способ заливки внутренней области скруглённого прямоугольника (логические px).
enum GuLogicalFillPattern
{
	GuLogicalFill_Solid = 0,				// один fillColor
	GuLogicalFill_TransparencyChecker = 1	// бело-серая полупрозрачная (alpha ≈ 30 %) шахматка (нет BMP), как в Photoshop
};

// Залить логический пиксель (lx, ly) цветом; вне границ растра — пропуск.
void GuFillLogicalPixel(
	GuLogicalSurface& surface,
	int lx,
	int ly,
	COLORREF color);

// Скруглённый TG_RECT (границы inclusive), рамка внутрь на borderWidth px;
// заливка и рамка — логические пиксели растра дисплея.
//
// Используется только для шахматки «прозрачности» (GuLogicalFill_TransparencyChecker):
// сплошную геометрию элемента рисует порт растеризаторов МК (view/GuPrimRaster.*),
// иначе превью расходилось бы с DrawFillRect/DrawFillRoundRect в прошивке.
void GuDrawRoundRectFillBorderLogical(
	GuLogicalSurface& surface,
	const GuRect& outerLogical,
	int cornerRadiusLogical,
	int borderWidthLogical,
	COLORREF fillColor,
	COLORREF borderColor,
	GuLogicalFillPattern fillPattern = GuLogicalFill_Solid);

// BMP RGB565: левый верх изображения в (anchorLeft, anchorTop), как _tgui_DrawBmpImg(x, y).
// Обрезка только по границам растра (дисплея проекта); не по position элемента.
void GuDrawElementBgBmpLogical(
	GuLogicalSurface& surface,
	int anchorLeftLogical,
	int anchorTopLogical,
	const GuElementBgBmp& bmp);
