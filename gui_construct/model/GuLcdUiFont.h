// GuLcdUiFont.h : растровый шрифт lcd_ui в памяти (аналог LCDUI_FONT на МК).
//
// Заполняется парсером из fnt*.cpp/c; метрики символов — как LcdILI9341::_getCharWidth/_getCharData.

#pragma once

#include <vector>

// Распакованный шрифт lcd_ui для предпросмотра на холсте.
class GuLcdUiFontBitmap
{
public:
	GuLcdUiFontBitmap();

	void Clear();
	BOOL IsLoaded() const { return m_loaded; }

	const std::vector<UINT16>& GetWidthTable() const { return m_width; }
	const std::vector<UINT8>& GetData() const { return m_data; }
	UINT8 GetHeight() const { return m_height; }
	UINT16 GetSymCount() const { return m_symCount; }

	// Ширина глифа в пикселях (логика ili9341.cpp::_getCharWidth).
	UINT16 GetCharWidth(UINT8 ansiCode) const;
	// Указатель на упакованные биты глифа; NULL — символ отсутствует.
	const UINT8* GetCharData(UINT8 ansiCode) const;

	// Заполнить из распарсенных массивов; symCount обычно == m_width.size().
	BOOL Assign(std::vector<UINT16>& width, std::vector<UINT8>& data, UINT8 height, UINT16 symCount);

private:
	std::vector<UINT16> m_width;
	std::vector<UINT8> m_data;
	UINT8 m_height;
	UINT16 m_symCount;
	BOOL m_loaded;
};