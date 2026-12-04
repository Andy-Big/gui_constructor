#include "stdafx.h"
#include "GuRgb565.h"

UINT16 GuRgb565FromColor24(UINT32 rgb24)
{
	const UINT16 r = (UINT16)(((rgb24 >> 19) & 0x1f) << 11);
	const UINT16 g = (UINT16)(((rgb24 >> 10) & 0x3f) << 5);
	const UINT16 b = (UINT16)((rgb24 >> 3) & 0x1f);
	return (UINT16)(r | g | b);
}

COLORREF GuRgb565ToColorRef(UINT16 rgb565)
{
	const int r = ((rgb565 >> 11) & 0x1f) * 255 / 31;
	const int g = ((rgb565 >> 5) & 0x3f) * 255 / 63;
	const int b = (rgb565 & 0x1f) * 255 / 31;
	return RGB(r, g, b);
}

CString GuRgb565FormatHex(UINT16 rgb565)
{
	CString s;
	s.Format(_T("0x%04X"), (unsigned)rgb565);
	return s;
}