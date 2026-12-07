// GuElementBgBmp.h : BMP (и другие растровые форматы GDI+) для фона элемента.
//
// На диске — любая глубина цвета; в кэше — RGB565 (как на TFT), конвертация при загрузке.

#pragma once

#include <vector>

// Растр фона кнопки после загрузки (строки сверху вниз, пиксели RGB565).
class GuElementBgBmp
{
public:
	GuElementBgBmp();

	BOOL IsLoaded() const { return m_loaded; }
	UINT32 GetWidth() const { return m_width; }
	UINT32 GetHeight() const { return m_height; }
	// Пиксель (x, y), y=0 — верх изображения; вне диапазона — 0.
	UINT16 GetPixel(UINT32 x, UINT32 y) const;

	// Прочитать файл с диска (абсолютный путь), привести пиксели к RGB565.
	// При ошибке Clear() и FALSE.
	BOOL LoadFromFile(LPCTSTR path);
	void Clear();

private:
	UINT32 m_width;					// ширина, px
	UINT32 m_height;				// высота, px
	std::vector<UINT16> m_pixels;	// row-major, RGB565 (целевой формат дисплея)
	BOOL m_loaded;
};

// Кэш по абсолютному пути (перезагрузка при смене ftLastWriteTime файла).
class GuElementBgBmpCache
{
public:
	// Найти в кэше или загрузить; outBmp — NULL при ошибке.
	static BOOL GetOrLoad(LPCTSTR absolutePath, const GuElementBgBmp*& outBmp);
	static void ClearCache();
};