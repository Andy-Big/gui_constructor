// GuRgb565.h : преобразования цвета RGB565 (формат прошивки) <-> COLORREF (GDI).
//
// На МК цвет хранится как RGB565: 5 бит красного, 6 бит зелёного, 5 бит синего.
// В редакторе же нужен COLORREF (0x00BBGGRR) для GDI и панели свойств.

#pragma once

// RGB565 как на МК (LCDUI); преобразования для редактора.

// Упаковать 24-битный цвет 0x00RRGGBB в RGB565 (как в GuPropertiesPane: R<<16|G<<8|B).
// Не путать с макросом RGB() / COLORREF (0x00BBGGRR) — для COLORREF сначала разобрать GetR/G/BValue.
// Возвращает 16-битный RGB565.
UINT16 GuRgb565FromColor24(UINT32 rgb24);

// Распаковать RGB565 в COLORREF для отрисовки на холсте и в диалоге выбора цвета.
// rgb565 — цвет из модели элемента.
COLORREF GuRgb565ToColorRef(UINT16 rgb565);

// Текстовая форма RGB565 ("0x7BEF") — для отображения и отладки.
CString GuRgb565FormatHex(UINT16 rgb565);
