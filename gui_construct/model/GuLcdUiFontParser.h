// GuLcdUiFontParser.h : разбор fnt*.cpp / fnt*.c из каталога lcd_ui без компиляции.

#pragma once

class GuLcdUiFontBitmap;

// Прочитать файл шрифта прошивки и заполнить bitmap (width[], data[], height).
// path — абсолютный путь к fnt14.cpp и т.п.; FALSE при ошибке чтения/разбора.
BOOL GuLcdUiFontParserLoadFile(LPCTSTR absoluteSourcePath, GuLcdUiFontBitmap& outBitmap);