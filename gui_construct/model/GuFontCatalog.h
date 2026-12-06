// GuFontCatalog.h : каталог шрифтов lcd_ui из каталога прошивки (lcd_ui_fonts.h + fnt*).

#pragma once

#include <vector>

// Один шрифт, доступный в UI (есть исходник fnt* и id в lcd_ui_fonts.h).
struct GuFontCatalogEntry
{
	UINT8   m_id;				// LCDUI_FONT_TYPE, значение (uint8_t)N из заголовка
	CString m_macroName;		// LCDUI_FONT_H14
	CString m_displayName;		// подпись в combobox (например H14)
	CString m_sourceFileName;	// fnt14.cpp
	BOOL    m_activeInHeader;	// #define не закомментирован в исходном lcd_ui_fonts.h
};

// Разбор каталога шрифтов на диске; не хранит путь к проекту.
class GuFontCatalog
{
public:
	GuFontCatalog();

	void Clear();
	BOOL IsLoaded() const { return m_loaded; }
	size_t GetEntryCount() const { return m_entries.size(); }
	const GuFontCatalogEntry* GetEntry(size_t index) const;

	// Загрузить из абсолютного каталога (должен содержать lcd_ui_fonts.h).
	// Возвращает TRUE, если список непустой и заголовок прочитан.
	BOOL LoadFromDirectory(LPCTSTR absoluteDir);

	BOOL ContainsId(UINT8 fontId) const;
	// Минимальный id среди записей каталога; 0, если каталог пуст.
	UINT8 GetMinId() const;
	// Подпись для id; при отсутствии — строка «id N».
	CString GetDisplayName(UINT8 fontId) const;
	// Макрос для кодогена; пусто, если id не найден.
	CString GetMacroName(UINT8 fontId) const;

	// Правила смены каталога: unset → min; иначе при отсутствии id — ближайший меньший.
	UINT8 RemapFontId(UINT8 fontId, BOOL isUnset) const;

private:
	BOOL ParseHeaderFile(LPCTSTR headerPath, CMap<CString, LPCTSTR, UINT8, UINT8>& macroToId);
	BOOL ScanFontSourceFiles(
		LPCTSTR absoluteDir,
		const CMap<CString, LPCTSTR, UINT8, UINT8>& macroToId,
		const CMap<CString, LPCTSTR, BOOL, BOOL>& macroActive);
	static CString MacroNameFromSourceStem(const CString& fileStem);
	static CString DisplayNameFromMacro(const CString& macroName);

	std::vector<GuFontCatalogEntry> m_entries;
	BOOL m_loaded;
};