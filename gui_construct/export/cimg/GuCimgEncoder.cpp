// GuCimgEncoder.cpp : кодирование RGB565 → cimg (порт bmp_comp.cpp, E6).
//
// Формат cimg (см. _tgui_DrawCimg/_tgui_DrawRawImg в прошивке):
//   байты 0..1 — ширина, px (uint16 little-endian);
//   байты 2..3 — высота, px: младшие 15 бит высота, бит 0x8000 — «стандартный
//                порядок строк» (строки сверху вниз, без FlipVertical);
//   далее — поток 16-битных пикселей RGB565:
//     байт c (0x00..0x7F): c+1 следующих 16-битных слов идут как есть (literal);
//     байт c (0x80..0xFF): (c & 0x7F)+1 повторений одного 16-битного слова (RLE).
// Кодировщик всегда пишет top-down растр, поэтому бит 0x8000 в заголовке
// выставлен всегда (как bmp2cimg для BMP с отрицательной высотой).

#include "stdafx.h"
#include "GuCimgEncoder.h"

namespace
{

// Дописать один 16-битный пиксель в little-endian (младший байт первым).
// out — выходной поток cimg; value — значение пикселя RGB565.
void AppendWord(std::vector<BYTE>& out, UINT16 value)
{
	out.push_back((BYTE)(value & 0xFF));
	out.push_back((BYTE)((value >> 8) & 0xFF));
}

// Дописать пакет несжатых пикселей (literal): 1…128 слов.
// out — выходной поток; pixels — исходный растр; start — индекс первого
// пикселя пакета; count — число пикселей (1…128).
void AppendLiteral(std::vector<BYTE>& out, const std::vector<UINT16>& pixels,
	size_t start, size_t count)
{
	out.push_back((BYTE)(count - 1));	// длина-1 в диапазоне 0..127
	for (size_t i = 0; i < count; ++i)
		AppendWord(out, pixels[start + i]);
}

// Дописать RLE-пакет из одного повторяющегося пикселя (3…128 повторов).
// out — выходной поток; value — повторяемый пиксель; count — число повторов.
void AppendRun(std::vector<BYTE>& out, UINT16 value, size_t count)
{
	out.push_back((BYTE)(0x80 | (count - 1)));	// 0x82..0xFF
	AppendWord(out, value);
}

} // namespace

BOOL GuCimgEncodeRgb565(const std::vector<UINT16>& pixels, UINT width, UINT height,
	std::vector<BYTE>& out, CString& outError)
{
	out.clear();
	outError.Empty();

	if (width == 0 || height == 0)
	{
		outError = _T("нулевой размер изображения");
		return FALSE;
	}
	if (width > kGuCimgMaxDimension || height > kGuCimgMaxDimension)
	{
		outError.Format(_T("сторона %u×%u больше предела cimg %u px"),
			(unsigned)width, (unsigned)height, (unsigned)kGuCimgMaxDimension);
		return FALSE;
	}
	const size_t total = (size_t)width * (size_t)height;
	if (pixels.size() != total)
	{
		outError.Format(_T("размер растра %u не совпадает с %u×%u"),
			(unsigned)pixels.size(), (unsigned)width, (unsigned)height);
		return FALSE;
	}

	// Заголовок: ширина и высота с битом стандартного порядка строк (top-down).
	out.reserve(total * 2 + 4);
	AppendWord(out, (UINT16)(width & 0xFFFF));
	AppendWord(out, (UINT16)((height & 0x7FFF) | 0x8000));

	// Жадное RLE-кодирование, побитово эквивалентное bmp_comp.cpp:
	// серия из 3+ одинаковых пикселей (до 128) — RLE-пакет, иначе пиксели
	// копятся в literal-пакете до 128 штук и сбрасываются при встрече серии/конце.
	size_t litStart = 0;	// начало накопленного literal-пакета
	size_t i = 0;
	while (i < total)
	{
		// Длина серии одинаковых пикселей от позиции i, максимум 128.
		size_t run = 1;
		while (run < 128 && i + run < total && pixels[i + run] == pixels[i])
			++run;

		if (run >= 3)
		{
			// Перед серией сбросить накопленные несжатые пиксели (частями по 128).
			while (i > litStart)
			{
				size_t chunk = i - litStart;
				if (chunk > 128)
					chunk = 128;
				AppendLiteral(out, pixels, litStart, chunk);
				litStart += chunk;
			}
			AppendRun(out, pixels[i], run);
			i += run;
			litStart = i;
		}
		else
		{
			// Серии нет: пиксель остаётся в literal-буфере; при 128 словах — сброс.
			++i;
			if (i - litStart == 128)
			{
				AppendLiteral(out, pixels, litStart, 128);
				litStart = i;
			}
		}
	}
	// Остаток literal-буфера в конце растра (1…127 слов: пакет 128 слов уже
	// сбрасывается сразу при накоплении; while оставлен для единообразия).
	while (litStart < total)
	{
		size_t chunk = total - litStart;
		if (chunk > 128)
			chunk = 128;
		AppendLiteral(out, pixels, litStart, chunk);
		litStart += chunk;
	}

	if (out.size() > kGuCimgMaxEncodedBytes)
	{
		outError.Format(_T("cimg %u байт больше предела прошивки %u байт (uint16_t image_pos)"),
			(unsigned)out.size(), (unsigned)kGuCimgMaxEncodedBytes);
		out.clear();
		return FALSE;
	}
	return TRUE;
}
