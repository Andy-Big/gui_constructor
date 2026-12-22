// GuCimgEncoder.h : встроенный кодировщик изображения в cimg для экспорта (E6).
//
// Порт алгоритма bmp2cimg_conversion/bmp_comp.cpp: cimg состоит из 4-байтного
// заголовка (ширина, высота с флагом порядка строк) и RLE-потока 16-битных
// пикселей RGB565. В прошивке _tgui_DrawCimg/_tgui_DrawRawImg читают этот поток
// без отдельного поля размера. Кодировщик принимает уже декодированный растр
// RGB565 (строки сверху вниз), поэтому одинаково работает для BMP/PNG/JPEG из
// таблицы IMAGE проекта.

#pragma once

#include <vector>
#include "../../model/GuTypes.h"

// Предел стороны изображения, px: как в bmp2cimg (ширина и высота в заголовке
// cimg — 16 бит, причём старший бит высоты занят флагом порядка строк).
static const UINT kGuCimgMaxDimension = 2560;

// Предел размера закодированного cimg, байт: в _tgui_DrawRawImg позиция в потоке
// хранится в uint16_t, поэтому поток больше 65535 байт прочитать нельзя.
static const size_t kGuCimgMaxEncodedBytes = 65535;

// Закодировать растр RGB565 (width×height, строки сверху вниз) в cimg.
//
// Параметры:
//   pixels  — width*height пикселей RGB565, строка за строкой сверху вниз;
//   width   — ширина, px (1…kGuCimgMaxDimension);
//   height  — высота, px (1…kGuCimgMaxDimension);
//   out     — результат: 4-байтный заголовок + RLE-поток (little-endian);
//   outError — причина отказа при FALSE (пустая при успехе).
// Возвращает TRUE при успехе; FALSE — неверные размеры/длина растра или
// превышение предела закодированного размера.
BOOL GuCimgEncodeRgb565(const std::vector<UINT16>& pixels, UINT width, UINT height,
	std::vector<BYTE>& out, CString& outError);
