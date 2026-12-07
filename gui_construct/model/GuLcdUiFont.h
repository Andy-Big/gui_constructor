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

	// Версия содержимого растра: меняется при каждом Clear/Assign.
	// Нужна кэшу раскладки текста (view/GuLcdUiText.cpp, fixes.md 2.5): по ней видно,
	// что растр переразобран заново, и старые раскладки с теми же ключами не годятся.
	// Счётчик глобальный, поэтому версия уникальна среди всех когда-либо созданных
	// экземпляров — адрес объекта в ключе кэша не требуется.
	UINT32 GetRevision() const { return m_revision; }

	const std::vector<UINT16>& GetWidthTable() const { return m_width; }
	const std::vector<UINT8>& GetData() const { return m_data; }
	UINT8 GetHeight() const { return m_height; }
	UINT16 GetSymCount() const { return m_symCount; }

	// Ширина глифа в пикселях (логика ili9341.cpp::_getCharWidth).
	UINT16 GetCharWidth(UINT8 ansiCode) const;
	// Указатель на упакованные биты глифа; NULL — символ отсутствует.
	// Смещение берётся из таблицы m_glyphOffset (построена в Assign), поэтому вызов O(1).
	const UINT8* GetCharData(UINT8 ansiCode) const;

	// Заполнить из распарсенных массивов; symCount обычно == m_width.size().
	BOOL Assign(std::vector<UINT16>& width, std::vector<UINT8>& data, UINT8 height, UINT16 symCount);

private:
	// Номер символа в таблице ширин: 32 → 0, …, 126 → 94, 127+ → код − 97 (как на МК).
	// Возвращает -1, если символ вне таблицы (управляющие коды, c >= symCount).
	int LookupSymbolIndex(UINT8 ansiCode) const;

	std::vector<UINT16> m_width;
	std::vector<UINT8> m_data;
	// m_glyphOffset[i] — байтовое смещение глифа i в m_data (i = 0 .. symCount−1).
	// Для символов-синонимов (width с флагом 0x8000) смещение не суммируется: глиф
	// ссылается на другой индекс, его смещение берётся из записи цели.
	std::vector<UINT32> m_glyphOffset;
	UINT8 m_height;
	UINT16 m_symCount;
	BOOL m_loaded;
	UINT32 m_revision;	// версия содержимого (см. GetRevision), 0 до первого Clear/Assign
};