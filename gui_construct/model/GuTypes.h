#pragma once

// Геометрия как в tgui (TG_RECT / TGUI_PointInRect).

struct GuRect
{
	INT16 left;
	INT16 top;
	INT16 right;
	INT16 bottom;

	GuRect()
		: left(0), top(0), right(0), bottom(0)
	{
	}

	GuRect(INT16 l, INT16 t, INT16 r, INT16 b)
		: left(l), top(t), right(r), bottom(b)
	{
	}

	BOOL IsEmpty() const
	{
		return right <= left || bottom <= top;
	}

	int Width() const
	{
		return (int)right - (int)left;
	}

	int Height() const
	{
		return (int)bottom - (int)top;
	}
};

inline BOOL GuPointInRect(int x, int y, const GuRect& rc)
{
	if (x >= (int)rc.left && x <= (int)rc.right)
	{
		if (y >= (int)rc.top && y <= (int)rc.bottom)
			return TRUE;
	}
	return FALSE;
}

void GuRectNormalize(GuRect& rc);
void GuRectClampToDisplay(GuRect& rc, UINT displayWidth, UINT displayHeight);
void GuRectSnapToGrid(GuRect& rc, int gridStep);
void GuRectSnapMove(GuRect& rc, int gridStep);
void GuRectSnapResizeCorner(GuRect& rc, int gridStep, int cornerIndex);

// Соответствует LCDUI_FONT_TYPE (lcd_ui.h) и BGPAINT_TYPE / TEXT_ALIGN_* (tgui.h).
enum GuFont
{
	GuFont_H11 = 0,
	GuFont_H11BOLD,
	GuFont_H12,
	GuFont_H12BOLD,
	GuFont_H14,
	GuFont_H14BOLD,
	GuFont_H18,
	GuFont_H18BOLD,
	GuFont_H24,
	GuFont_H24BOLD,
	GuFont_H36,
	GuFont_H36NUM,
	GuFont_H170NUM_LCD,
	GuFont_Count
};

enum GuBgPaint
{
	GuBgPaint_None = 0,
	GuBgPaint_Screen = 1,
	GuBgPaint_Fill = 2,
	GuBgPaint_Image = 3
};

enum GuTextAlignH
{
	GuAlignH_Left = 0,
	GuAlignH_Center = 1,
	GuAlignH_Right = 2
};

enum GuTextAlignV
{
	GuAlignV_Top = 0,
	GuAlignV_Center = 1,
	GuAlignV_Bottom = 2
};

LPCTSTR GuFontDisplayName(GuFont font);
BOOL GuParseFontName(LPCTSTR name, GuFont& outFont);