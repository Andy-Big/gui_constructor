// GuLcdUiText.h : отрисовка текста lcd_ui на холсте (порт ili9341 + tgui_defaultfuncs).
//
// UTF-8 (как на МК) → UTF8toANSI; переносы и выравнивание — как LcdILI9341::DrawText и _tgui_DrawStringInRect.

#pragma once

#include "../model/GuLcdUiFont.h"
#include "../model/GuTypes.h"

class CDC;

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
	static void DrawStringInRect(
		CDC& dc,
		const GuLcdUiFontBitmap& font,
		const CString& textWide,
		const GuRect& textRectLogical,
		GuTextAlignH alignH,
		GuTextAlignV alignV,
		UINT16 drawOpt,
		int deviceOriginLeft,
		int deviceOriginTop,
		int zoomPercent,
		int displayWidth,
		int displayHeight,
		COLORREF foreground,
		COLORREF background);

	// Ширина строки в логических пикселях (GetTextWidth).
	static UINT32 MeasureTextWidth(const GuLcdUiFontBitmap& font, const CString& textWide);
	static UINT8 GetFontHeight(const GuLcdUiFontBitmap& font);
};