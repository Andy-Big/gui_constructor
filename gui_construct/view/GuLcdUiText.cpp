// GuLcdUiText.cpp : порт DrawChar/DrawText/GetTextWidth (ili9341.cpp) и _tgui_DrawStringInRect.

#include "stdafx.h"
#include "GuLcdUiText.h"
#include "GuLogicalPixelDraw.h"
#include <vector>

namespace
{

// Как unicode_utils.cpp::UTF8toANSI — один UTF-8 символ по указателю на начало.
static char Utf8ToAnsiChar(const char* utfChar)
{
	if (utfChar == NULL || utfChar[0] == 0)
		return 0;
	if ((utfChar[0] & 0x80) == 0)
		return utfChar[0];

	UINT32 t1 = ((UINT16)(UINT8)utfChar[0] << 8) | (UINT8)utfChar[1];
	UINT32 t2 = 32;
	if (t1 > 0xD08F && t1 < 0xD0C0)
		t2 = t1 - 0xCFD0;
	if (t1 > 0xD17F && t1 < 0xD190)
		t2 = t1 - 0xD090;
	return (char)t2;
}

static BOOL WideTextToUtf8Bytes(const CString& textWide, std::vector<char>& outUtf8)
{
	outUtf8.clear();
	if (textWide.IsEmpty())
	{
		outUtf8.push_back('\0');
		return TRUE;
	}
	const int wideLen = textWide.GetLength();
	const int byteLen = WideCharToMultiByte(
		CP_UTF8, 0, textWide, wideLen, NULL, 0, NULL, NULL);
	if (byteLen <= 0)
		return FALSE;
	outUtf8.resize((size_t)byteLen + 1);
	const int written = WideCharToMultiByte(
		CP_UTF8, 0, textWide, wideLen, outUtf8.data(), byteLen, NULL, NULL);
	if (written != byteLen)
		return FALSE;
	outUtf8[byteLen] = '\0';
	return TRUE;
}

struct DrawEnv
{
	CDC* pDc;
	const GuLcdUiFontBitmap* pFont;
	int deviceLeft;
	int deviceTop;
	int zoomPercent;
	int lcdWidth;
	int lcdHeight;
	COLORREF fg;
	COLORREF bg;
	short cursor_x;
	short cursor_y;
	UINT16 opt;
};

static void FillLogicalPixel(const DrawEnv& env, int lx, int ly, COLORREF color)
{
	if (env.pDc == NULL)
		return;
	GuFillLogicalPixel(
		*env.pDc,
		env.deviceLeft,
		env.deviceTop,
		env.zoomPercent,
		lx,
		ly,
		color);
}

static UINT16 GetCharWidthEnv(const DrawEnv& env, UINT8 ansiCode)
{
	if (env.pFont == NULL)
		return 0;
	return env.pFont->GetCharWidth(ansiCode);
}

static void DrawCharEnv(DrawEnv& env, UINT8 ansiCode)
{
	if (env.pFont == NULL || !env.pFont->IsLoaded())
		return;
	if (ansiCode < 32)
		return;
	if (env.cursor_x > env.lcdWidth || env.cursor_y > env.lcdHeight)
		return;

	const UINT16 cw = env.pFont->GetCharWidth(ansiCode);
	if (cw == 0)
		return;
	const UINT8* data = env.pFont->GetCharData(ansiCode);
	if (data == NULL)
		return;

	const UINT16 ch = env.pFont->GetHeight();
	UINT8 c = data[0];
	UINT8 sh = 0;
	int ptr = 1;
	UINT16 xc = (UINT16)env.cursor_x;
	UINT16 yc = (UINT16)env.cursor_y;
	const UINT16 startX = (UINT16)env.cursor_x;

	const BOOL transBack = (env.opt & GuLcdUiText_TransBack) != 0;

	for (UINT16 i = 0; i < cw * ch; ++i)
	{
		const UINT8 bit = (UINT8)((c >> sh) & 0x01);
		if (transBack)
		{
			if (bit)
				FillLogicalPixel(env, xc, yc, env.fg);
		}
		else
			FillLogicalPixel(env, xc, yc, bit ? env.fg : env.bg);

		++xc;
		if (xc == startX + cw)
		{
			xc = startX;
			++yc;
		}
		++sh;
		if (sh == 8)
		{
			c = data[ptr++];
			sh = 0;
		}
	}
	env.cursor_x = (short)(env.cursor_x + cw);
}

// Порт LcdILI9341::DrawText (без SPI / GETSIZE).
static void DrawTextUtf8(DrawEnv& env, char* str, short x1, short y1, short x2, short y2)
{
	if (str == NULL || env.pFont == NULL)
		return;
	if (x1 > env.lcdWidth - 1 || y1 > env.lcdHeight - 1)
		return;

	if (x1 < 0)
		x1 = env.cursor_x;
	if (y1 < 0)
		y1 = env.cursor_y;
	if (x2 < 0)
		x2 = (short)(env.lcdWidth - 1);
	if (y2 < 0)
		y2 = (short)(env.lcdHeight - 1);

	env.cursor_x = x1;
	env.cursor_y = y1;

	const UINT16 copt = env.opt;
	char* cp = str;
	short i = 0;
	short sp = 0;
	short cw = 0;
	short sw = 0;

	while (1)
	{
		const char c = Utf8ToAnsiChar(cp + i);
		if (c == 0 || c == ' ')
		{
			sp = i;
			sw = cw;
		}
		cw = (short)(cw + GetCharWidthEnv(env, (UINT8)c));
		if (c == '\n' || cw > x2 - x1 || c == 0)
		{
			if (cw > x2 - x1)
				cw = sw;
			if (sp == 0)
				sp = i;
			if (c == '\n')
				sp = i;

			if (env.opt & GuLcdUiText_AlignRight)
				env.cursor_x = (short)(x2 - cw);
			if (env.opt & GuLcdUiText_AlignCenter)
				env.cursor_x = (short)(x1 + (x2 - x1 - cw) / 2);

			for (short j = 0; j < sp; )
			{
				DrawCharEnv(env, (UINT8)Utf8ToAnsiChar(cp + j));
				if ((cp[j] & 0x80) == 0)
					++j;
				else
					j += 2;
			}

			cw = 0;
			sw = 0;
			cp += sp;
			i = 0;
			sp = 0;
			while (Utf8ToAnsiChar(cp) == ' ')
			{
				if ((cp[0] & 0x80) == 0)
					++cp;
				else
					cp += 2;
			}
			if (c != 0)
			{
				env.cursor_y = (short)(env.cursor_y + env.pFont->GetHeight());
				env.cursor_x = x1;
			}
			if (c == 0 || env.cursor_y + env.pFont->GetHeight() > y2)
				break;
			if (c == '\n')
				++i;
			continue;
		}
		if ((cp[i] & 0x80) == 0)
			++i;
		else
			i += 2;
		if (c == '.' || c == ',' || c == ':' || c == ';' || c == '!' || c == '?' || c == '_'
			|| c == '-' || c == '(' || c == ')' || c == '_')
		{
			sp = i;
			sw = cw;
		}
	}

	env.cursor_x = x1;
	env.cursor_y = y1;
}

} // namespace

UINT8 GuLcdUiText::GetFontHeight(const GuLcdUiFontBitmap& font)
{
	return font.GetHeight();
}

UINT32 GuLcdUiText::MeasureTextWidth(const GuLcdUiFontBitmap& font, const CString& textWide)
{
	std::vector<char> utf8;
	if (!WideTextToUtf8Bytes(textWide, utf8))
		return 0;

	UINT32 res = 0;
	const char* str = utf8.data();
	UINT32 i = 0;
	while (str[i])
	{
		const char c = Utf8ToAnsiChar(str + i);
		if (c > 31)
			res += font.GetCharWidth((UINT8)c);
		if ((str[i] & 0x80) == 0)
			++i;
		else
			i += 2;
	}
	return res;
}

void GuLcdUiText::DrawStringInRect(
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
	COLORREF background)
{
	if (!font.IsLoaded() || textWide.IsEmpty())
		return;

	std::vector<char> utf8;
	if (!WideTextToUtf8Bytes(textWide, utf8))
		return;

	const short textLeft = (short)textRectLogical.left;
	const short textTop = (short)textRectLogical.top;
	const short rectRight = (short)textRectLogical.right;
	const short rectBottom = (short)textRectLogical.bottom;
	// TG_RECT inclusive: высота/ширина области текста в логических px.
	const short rectWidth = (short)(rectRight - textLeft + 1);
	const short rectHeight = (short)(rectBottom - textTop + 1);

	short tx = textLeft;
	short ty = textTop;

	if (alignH == GuAlignH_Center)
	{
		const UINT32 tw = MeasureTextWidth(font, textWide);
		tx = (short)(textLeft + ((int)rectWidth - (int)tw) / 2);
	}
	else if (alignH == GuAlignH_Right)
	{
		const UINT32 tw = MeasureTextWidth(font, textWide);
		// Последний столбец строки — rectRight (inclusive).
		tx = (short)(rectRight - (int)tw + 1);
	}

	if (alignV == GuAlignV_Center)
	{
		// Глиф рисуется сверху вниз на font.GetHeight() строк; нижний ряд = ty + th - 1.
		const short th = (short)font.GetHeight();
		ty = (short)(textTop + (rectHeight - th) / 2);
	}
	else if (alignV == GuAlignV_Bottom)
	{
		const short th = (short)font.GetHeight();
		// Нижний ряд битмапа совпадает с rectBottom (inclusive), без сдвига th/8 из _tgui_DrawStringInRect.
		ty = (short)(rectBottom - th + 1);
	}

	DrawEnv env;
	env.pDc = &dc;
	env.pFont = &font;
	env.deviceLeft = deviceOriginLeft;
	env.deviceTop = deviceOriginTop;
	env.zoomPercent = max(1, zoomPercent);
	env.lcdWidth = displayWidth;
	env.lcdHeight = displayHeight;
	env.fg = foreground;
	env.bg = background;
	env.cursor_x = tx;
	env.cursor_y = ty;
	env.opt = drawOpt;

	DrawTextUtf8(env, utf8.data(), tx, ty, -1, -1);
}