#pragma once

// RGB565 как на МК (LCDUI); преобразования для редактора.

UINT16 GuRgb565FromColor24(UINT32 rgb24);
COLORREF GuRgb565ToColorRef(UINT16 rgb565);
CString GuRgb565FormatHex(UINT16 rgb565);