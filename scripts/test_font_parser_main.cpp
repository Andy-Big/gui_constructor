#include "../gui_construct/stdafx.h"
#include "../gui_construct/model/GuLcdUiFontParser.h"
#include "../gui_construct/model/GuLcdUiFont.h"
#include <stdio.h>

int main()
{
	GuLcdUiFontBitmap bm;
	const TCHAR* path = _T("D:\\Projects\\bmp2image\\gui_construct\\EXAMPLE_PROJECT\\fonts\\fnt14.cpp");
	const BOOL ok = GuLcdUiFontParserLoadFile(path, bm);
	_tprintf(_T("load=%d loaded=%d h=%u wtab=%u data=%u\n"),
		ok, bm.IsLoaded(), (unsigned)bm.GetHeight(),
		(unsigned)bm.GetWidthTable().size(),
		(unsigned)bm.GetData().size());
	return ok ? 0 : 1;
}