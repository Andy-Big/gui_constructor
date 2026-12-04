#include "stdafx.h"
#include "GuTypes.h"

void GuRectNormalize(GuRect& rc)
{
	if (rc.left > rc.right)
	{
		const INT16 t = rc.left;
		rc.left = rc.right;
		rc.right = t;
	}
	if (rc.top > rc.bottom)
	{
		const INT16 t = rc.top;
		rc.top = rc.bottom;
		rc.bottom = t;
	}
}

void GuRectClampToDisplay(GuRect& rc, UINT displayWidth, UINT displayHeight)
{
	GuRectNormalize(rc);
	const int maxX = (displayWidth > 0) ? (int)displayWidth - 1 : 0;
	const int maxY = (displayHeight > 0) ? (int)displayHeight - 1 : 0;

	if ((int)rc.left < 0)
		rc.left = 0;
	if ((int)rc.top < 0)
		rc.top = 0;
	if ((int)rc.right > maxX)
		rc.right = (INT16)maxX;
	if ((int)rc.bottom > maxY)
		rc.bottom = (INT16)maxY;

	if (rc.right <= rc.left)
		rc.right = (INT16)min(maxX, (int)rc.left + 1);
	if (rc.bottom <= rc.top)
		rc.bottom = (INT16)min(maxY, (int)rc.top + 1);
}

static int SnapCoord(int v, int gridStep)
{
	if (gridStep <= 1)
		return v;
	const int half = gridStep / 2;
	if (v >= 0)
		return ((v + half) / gridStep) * gridStep;
	return -(((-v) + half) / gridStep) * gridStep;
}

void GuRectSnapToGrid(GuRect& rc, int gridStep)
{
	GuRectNormalize(rc);
	const INT16 l = (INT16)SnapCoord((int)rc.left, gridStep);
	const INT16 t = (INT16)SnapCoord((int)rc.top, gridStep);
	const INT16 r = (INT16)SnapCoord((int)rc.right, gridStep);
	const INT16 b = (INT16)SnapCoord((int)rc.bottom, gridStep);
	rc.left = l;
	rc.top = t;
	rc.right = (r > l) ? r : (INT16)(l + gridStep);
	rc.bottom = (b > t) ? b : (INT16)(t + gridStep);
}

void GuRectSnapMove(GuRect& rc, int gridStep)
{
	if (gridStep <= 1)
		return;
	GuRectNormalize(rc);
	const int w = rc.Width();
	const int h = rc.Height();
	const int l = SnapCoord((int)rc.left, gridStep);
	const int t = SnapCoord((int)rc.top, gridStep);
	rc.left = (INT16)l;
	rc.top = (INT16)t;
	rc.right = (INT16)(l + w);
	rc.bottom = (INT16)(t + h);
}

// cornerIndex: 0=NW, 1=NE, 2=SW, 3=SE
void GuRectSnapResizeCorner(GuRect& rc, int gridStep, int cornerIndex)
{
	if (gridStep <= 1)
		return;
	GuRectNormalize(rc);
	switch (cornerIndex)
	{
	case 0:
		rc.left = (INT16)SnapCoord((int)rc.left, gridStep);
		rc.top = (INT16)SnapCoord((int)rc.top, gridStep);
		break;
	case 1:
		rc.right = (INT16)SnapCoord((int)rc.right, gridStep);
		rc.top = (INT16)SnapCoord((int)rc.top, gridStep);
		break;
	case 2:
		rc.left = (INT16)SnapCoord((int)rc.left, gridStep);
		rc.bottom = (INT16)SnapCoord((int)rc.bottom, gridStep);
		break;
	case 3:
	default:
		rc.right = (INT16)SnapCoord((int)rc.right, gridStep);
		rc.bottom = (INT16)SnapCoord((int)rc.bottom, gridStep);
		break;
	}
	GuRectNormalize(rc);
}

LPCTSTR GuFontDisplayName(GuFont font)
{
	static const LPCTSTR kNames[] = {
		_T("H11"),
		_T("H11 Bold"),
		_T("H12"),
		_T("H12 Bold"),
		_T("H14"),
		_T("H14 Bold"),
		_T("H18"),
		_T("H18 Bold"),
		_T("H24"),
		_T("H24 Bold"),
		_T("H36"),
		_T("H36 Num"),
		_T("H170 Num LCD"),
	};
	if (font < 0 || font >= GuFont_Count)
		return _T("H14");
	return kNames[font];
}

BOOL GuParseFontName(LPCTSTR name, GuFont& outFont)
{
	if (name == NULL)
		return FALSE;
	for (int i = 0; i < GuFont_Count; ++i)
	{
		if (_tcscmp(name, GuFontDisplayName((GuFont)i)) == 0)
		{
			outFont = (GuFont)i;
			return TRUE;
		}
	}
	return FALSE;
}