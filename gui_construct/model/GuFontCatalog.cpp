// GuFontCatalog.cpp : разбор lcd_ui_fonts.h и файлов fnt* в каталоге прошивки.

#include "stdafx.h"
#include "GuFontCatalog.h"
#include "GuTypes.h"
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")

GuFontCatalog::GuFontCatalog()
	: m_loaded(FALSE)
{
}

void GuFontCatalog::Clear()
{
	m_entries.clear();
	m_loaded = FALSE;
}

const GuFontCatalogEntry* GuFontCatalog::GetEntry(size_t index) const
{
	if (index >= m_entries.size())
		return NULL;
	return &m_entries[index];
}

// lcd_ui_FONT_H14 → «H14» для combobox.
CString GuFontCatalog::DisplayNameFromMacro(const CString& macroName)
{
	const LPCTSTR kPrefix = _T("LCDUI_FONT_");
	if (macroName.GetLength() <= (int)_tcslen(kPrefix))
		return macroName;
	if (_tcsnicmp(macroName, kPrefix, (int)_tcslen(kPrefix)) != 0)
		return macroName;
	CString tail = macroName.Mid((int)_tcslen(kPrefix));
	if (tail.GetLength() > 0 && tail[0] == _T('H'))
		tail = tail.Mid(1);
	return tail;
}

// fnt14 → LCDUI_FONT_H14; fnt11bold → LCDUI_FONT_H11BOLD.
CString GuFontCatalog::MacroNameFromSourceStem(const CString& fileStem)
{
	if (fileStem.GetLength() < 4)
		return CString();
	if (_tcsnicmp(fileStem, _T("fnt"), 3) != 0)
		return CString();
	CString suffix = fileStem.Mid(3);
	suffix.MakeUpper();
	CString macro;
	macro.Format(_T("LCDUI_FONT_H%s"), (LPCTSTR)suffix);
	return macro;
}

// Первый пробел или таб после имени макроса (в эталоне laser_z между именем и (uint8_t) — табы).
static int FindFirstWhitespace(const CString& text)
{
	const int len = text.GetLength();
	for (int i = 0; i < len; ++i)
	{
		const TCHAR ch = text[i];
		if (ch == _T(' ') || ch == _T('\t'))
			return i;
	}
	return -1;
}

// Строка заголовка: (//#define )#define LCDUI_FONT_XXX (uint8_t)N
static BOOL ParseDefineLine(const CString& line, CString& outMacro, UINT8& outId, BOOL& outActive)
{
	CString s = line;
	s.Trim();
	if (s.IsEmpty())
		return FALSE;

	outActive = TRUE;
	if (s.GetLength() >= 2 && s[0] == _T('/') && s[1] == _T('/'))
	{
		outActive = FALSE;
		s = s.Mid(2);
		s.Trim();
	}

	const int definePos = s.Find(_T("#define"));
	if (definePos < 0)
		return FALSE;
	s = s.Mid(definePos + 7);
	s.Trim();

	const int sep = FindFirstWhitespace(s);
	if (sep < 0)
		return FALSE;
	outMacro = s.Left(sep);
	outMacro.Trim();

	CString rest = s.Mid(sep + 1);
	rest.Trim();
	rest.MakeLower();
	const int u8pos = rest.Find(_T("(uint8_t)"));
	if (u8pos < 0)
		return FALSE;
	CString numPart = rest.Mid(u8pos + 9);
	numPart.Trim();
	if (numPart.GetLength() > 0 && numPart[0] == _T('('))
		numPart = numPart.Mid(1);
	numPart.TrimRight(_T(')'));
	numPart.Trim();
	const int id = _ttoi(numPart);
	if (id < 0 || id > 255)
		return FALSE;
	outId = (UINT8)id;
	return !outMacro.IsEmpty();
}

BOOL GuFontCatalog::ParseHeaderFile(LPCTSTR headerPath, CMap<CString, LPCTSTR, UINT8, UINT8>& macroToId)
{
	macroToId.RemoveAll();
	CStdioFile file;
	if (!file.Open(headerPath, CFile::modeRead | CFile::typeText))
		return FALSE;

	CString line;
	while (file.ReadString(line))
	{
		CString macro;
		UINT8 id = 0;
		BOOL active = TRUE;
		if (!ParseDefineLine(line, macro, id, active))
			continue;
		if (macro.Find(_T("LCDUI_FONT_")) != 0)
			continue;
		macroToId.SetAt(macro, id);
	}
	file.Close();
	return macroToId.GetCount() > 0;
}

BOOL GuFontCatalog::ScanFontSourceFiles(
	LPCTSTR absoluteDir,
	const CMap<CString, LPCTSTR, UINT8, UINT8>& macroToId,
	const CMap<CString, LPCTSTR, BOOL, BOOL>& macroActive)
{
	m_entries.clear();

	CString pattern(absoluteDir);
	if (pattern.GetLength() > 0 && pattern[pattern.GetLength() - 1] != _T('\\'))
		pattern += _T('\\');
	pattern += _T("fnt*.*");

	CFileFind finder;
	BOOL ok = finder.FindFile(pattern);
	while (ok)
	{
		ok = finder.FindNextFile();
		if (finder.IsDots() || finder.IsDirectory())
			continue;

		const CString fileName = finder.GetFileName();
		int dot = fileName.ReverseFind(_T('.'));
		if (dot < 0)
			continue;
		const CString ext = fileName.Mid(dot + 1);
		if (ext.CompareNoCase(_T("cpp")) != 0 && ext.CompareNoCase(_T("c")) != 0)
			continue;

		const CString stem = fileName.Left(dot);
		const CString macro = MacroNameFromSourceStem(stem);
		if (macro.IsEmpty())
			continue;

		UINT8 id = 0;
		if (!macroToId.Lookup(macro, id))
			continue;

		BOOL activeInHeader = TRUE;
		macroActive.Lookup(macro, activeInHeader);

		GuFontCatalogEntry entry;
		entry.m_id = id;
		entry.m_macroName = macro;
		entry.m_displayName = DisplayNameFromMacro(macro);
		entry.m_sourceFileName = fileName;
		entry.m_activeInHeader = activeInHeader;
		m_entries.push_back(entry);
	}
	finder.Close();

	// Сортировка по id для combobox и поиска «ближайшего меньшего».
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		for (size_t j = i + 1; j < m_entries.size(); ++j)
		{
			if (m_entries[j].m_id < m_entries[i].m_id)
			{
				const GuFontCatalogEntry tmp = m_entries[i];
				m_entries[i] = m_entries[j];
				m_entries[j] = tmp;
			}
		}
	}
	return !m_entries.empty();
}

BOOL GuFontCatalog::LoadFromDirectory(LPCTSTR absoluteDir)
{
	Clear();
	if (absoluteDir == NULL || absoluteDir[0] == 0)
		return FALSE;

	TCHAR headerPath[MAX_PATH];
	if (PathCombine(headerPath, absoluteDir, _T("lcd_ui_fonts.h")) == NULL)
		return FALSE;
	if (GetFileAttributes(headerPath) == INVALID_FILE_ATTRIBUTES)
		return FALSE;

	CMap<CString, LPCTSTR, UINT8, UINT8> macroToId;
	if (!ParseHeaderFile(headerPath, macroToId))
		return FALSE;

	// Повторный проход: активен ли макрос в заголовке.
	CMap<CString, LPCTSTR, BOOL, BOOL> macroActive;
	{
		CStdioFile file;
		if (file.Open(headerPath, CFile::modeRead | CFile::typeText))
		{
			CString line;
			while (file.ReadString(line))
			{
				CString macro;
				UINT8 id = 0;
				BOOL active = TRUE;
				if (!ParseDefineLine(line, macro, id, active))
					continue;
				if (macro.Find(_T("LCDUI_FONT_")) != 0)
					continue;
				macroActive.SetAt(macro, active);
			}
			file.Close();
		}
	}

	if (!ScanFontSourceFiles(absoluteDir, macroToId, macroActive))
		return FALSE;

	m_loaded = TRUE;
	return TRUE;
}

BOOL GuFontCatalog::ContainsId(UINT8 fontId) const
{
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		if (m_entries[i].m_id == fontId)
			return TRUE;
	}
	return FALSE;
}

UINT8 GuFontCatalog::GetMinId() const
{
	if (m_entries.empty())
		return 0;
	return m_entries[0].m_id;
}

CString GuFontCatalog::GetDisplayName(UINT8 fontId) const
{
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		if (m_entries[i].m_id == fontId)
			return m_entries[i].m_displayName;
	}
	CString s;
	s.Format(_T("id %u"), (unsigned)fontId);
	return s;
}

CString GuFontCatalog::GetMacroName(UINT8 fontId) const
{
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		if (m_entries[i].m_id == fontId)
			return m_entries[i].m_macroName;
	}
	return CString();
}

UINT8 GuFontCatalog::RemapFontId(UINT8 fontId, BOOL isUnset) const
{
	if (!m_loaded || m_entries.empty())
		return fontId;

	if (isUnset || GuFontIsUnset(fontId))
		return GetMinId();

	if (ContainsId(fontId))
		return fontId;

	UINT8 best = GetMinId();
	BOOL found = FALSE;
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		const UINT8 id = m_entries[i].m_id;
		if (id < fontId && (!found || id > best))
		{
			best = id;
			found = TRUE;
		}
	}
	return found ? best : GetMinId();
}