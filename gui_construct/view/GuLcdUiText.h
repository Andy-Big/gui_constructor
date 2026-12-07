// GuLcdUiText.h : отрисовка текста lcd_ui на холсте (порт ili9341 + tgui_defaultfuncs).
//
// UTF-8 (как на МК) → UTF8toANSI; переносы и выравнивание — как LcdILI9341::DrawText и _tgui_DrawStringInRect.
//
// fixes.md 2.5: строка декодируется, измеряется и раскладывается один раз и кэшируется
// (view/GuLcdUiText.cpp, GuTextCache); отрисовка и MeasureDrawnRect используют одну и ту
// же готовую раскладку, поэтому дорисованное и инвалидированное всегда совпадают.

#pragma once

#include "../model/GuLcdUiFont.h"
#include "../model/GuTypes.h"

class GuLogicalSurface;

// Как LCDUI_TEXT_* в ili9341.h (младшие биты opt).
enum GuLcdUiTextOpt : UINT16
{
	GuLcdUiText_Regular = 0,
	GuLcdUiText_AlignRight = 1 << 0,
	GuLcdUiText_AlignCenter = 1 << 1,
	GuLcdUiText_TransBack = 1 << 4,
};

// Нарисовать строку UTF-16 из модели как UTF-8-байты на МК.
class GuLcdUiText
{
public:
	// Прямоугольник TG_RECT (inclusive), выравнивание как TG_TEXTOPTIONS / HTA / VTA.
	//
	// Рисование идёт в логический растр дисплея (fixes.md 2.1): координаты —
	// логические пиксели, границы дисплея — размер растра. Масштаб/панораму
	// учитывает вывод растра на холст, а не эта функция.
	static void DrawStringInRect(
		GuLogicalSurface& surface,
		const GuLcdUiFontBitmap& font,
		const CString& textWide,
		const GuRect& textRectLogical,
		GuTextAlignH alignH,
		GuTextAlignV alignV,
		UINT16 drawOpt,
		COLORREF foreground,
		COLORREF background);

	// Ширина строки в логических пикселях (GetTextWidth). Кэшируется по (шрифт, текст),
	// поэтому повторные вызовы на кадр (выравнивание + инвалидация) не пересчитывают сумму.
	static UINT32 MeasureTextWidth(const GuLcdUiFontBitmap& font, const CString& textWide);
	static UINT8 GetFontHeight(const GuLcdUiFontBitmap& font);

	// Прямоугольник, который глифы РЕАЛЬНО займут при отрисовке (TG_RECT inclusive).
	//
	// Зачем: при выравнивании Center/Right надпись может выйти за область текста
	// (DrawStringInRect центрирует её по полной измеренной ширине, не урезая до
	// rectWidth), а при переносе — за нижнюю границу. Такой прямоугольник нужен
	// для частичной инвалидации холста: иначе после перетаскивания от «вылезшей»
	// части надписи остаются следы на прежнем месте.
	//
	// Параметры и возвращаемое значение — как у DrawStringInRect; outRect
	// заполняется только при TRUE (иначе рисовать нечего и трогать outRect нельзя).
	// Раскладка берётся из того же кэша, что и отрисовка (fixes.md 2.5), поэтому
	// границы совпадают с нарисованными глифами без повторного прохода по пикселям.
	static BOOL MeasureDrawnRect(
		const GuLcdUiFontBitmap& font,
		const CString& textWide,
		const GuRect& textRectLogical,
		GuTextAlignH alignH,
		GuTextAlignV alignV,
		UINT16 drawOpt,
		int displayWidth,
		int displayHeight,
		GuRect& outRect);
};