// GuElementBgBmp.h : BMP/PNG/JPEG (GDI+) для фона элемента.
//
// На диске — любая глубина цвета; в кэше — RGB565 (как на TFT), конвертация при загрузке.
// После E4.5 источник растра — байты ВСТРОЕННОГО ресурса (таблица IMAGE проекта),
// файл на диске в пути отрисовки не участвует.

#pragma once

#include <vector>
#include "GuTypes.h"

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
	// Весь растр RGB565 (width*height, строки сверху вниз) — для экспорта в cimg.
	// Ссылка действительна до Clear()/перезагрузки растра.
	const std::vector<UINT16>& GetPixels() const { return m_pixels; }

	// Разобрать изображение из памяти (байты исходного файла PNG/BMP/JPG, без перекодирования),
	// привести пиксели к RGB565. При ошибке Clear() и FALSE.
	BOOL LoadFromBytes(const std::vector<BYTE>& bytes);
	void Clear();

private:
	UINT32 m_width;					// ширина, px
	UINT32 m_height;				// высота, px
	std::vector<UINT16> m_pixels;	// row-major, RGB565 (целевой формат дисплея)
	BOOL m_loaded;
};

// Прочитать только пиксельные размеры изображения из байт ресурса IMAGE
// (PNG/BMP/JPG «как есть», без полного декодирования в RGB565 и без кэша).
// outWidth/outHeight — ширина и высота в пикселях (0 при ошибке); сторона
// ограничена тем же пределом kMaxBmpDimensionPx, что и у растра фона элемента.
// Возвращает TRUE, если размеры получены.
BOOL GuImageReadPixelSize(const std::vector<BYTE>& bytes, UINT32& outWidth, UINT32& outHeight);

// Кэш декодированных фонов элементов.
//
// Ключ — «индекс записи в таблице IMAGE + ревизия таблицы ресурсов» (§7.4 plan.md):
// путь и ftLastWriteTime из ключа ушли вместе с внешними файлами, а повторный импорт
// того же имени выдаёт новую ревизию, поэтому старый растр не переиспользуется.
class GuElementBgBmpCache
{
public:
	// Найти в кэше или декодировать изображение imageIndex.
	// bytes — байты ресурса (0xFFFF/пусто — «картинки нет»);
	// resourcesRevision — GuProject::GetResourcesRevision(); outBmp — NULL при ошибке.
	static BOOL GetOrLoad(UINT16 imageIndex, const std::vector<BYTE>& bytes,
		UINT32 resourcesRevision, const GuElementBgBmp*& outBmp);
	static void ClearCache();
};
