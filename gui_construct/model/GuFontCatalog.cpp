// GuFontCatalog.cpp : разбор lcd_ui_fonts.h и файлов fnt* в каталоге прошивки.

#include "stdafx.h"
#include "GuFontCatalog.h"
#include "GuLcdUiFontParser.h"
#include "GuFileTrace.h"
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
	m_lastAbsoluteDir.Empty();
	m_loaded = FALSE;
}

const GuFontCatalogEntry* GuFontCatalog::GetEntry(size_t index) const
{
	if (index >= m_entries.size())
		return NULL;
	return &m_entries[index];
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
		// Подпись в combobox — stem исходника (fnt14.cpp → fnt14), как на диске в каталоге прошивки.
		entry.m_displayName = stem;
		entry.m_sourceFileName = fileName;
		entry.m_activeInHeader = activeInHeader;
		entry.m_bitmapParseFailed = FALSE;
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
	{
		GuFileTraceWriteF(_T("[catalog] LoadFromDirectory: empty absoluteDir"));
		return FALSE;
	}

	m_lastAbsoluteDir = absoluteDir;
	GuFileTraceWriteF(_T("[catalog] LoadFromDirectory: %s"), absoluteDir);

	TCHAR headerPath[MAX_PATH];
	if (PathCombine(headerPath, absoluteDir, _T("lcd_ui_fonts.h")) == NULL)
	{
		GuFileTraceWriteF(_T("[catalog] PathCombine lcd_ui_fonts.h failed"));
		return FALSE;
	}
	if (GetFileAttributes(headerPath) == INVALID_FILE_ATTRIBUTES)
	{
		GuFileTraceWriteF(_T("[catalog] header missing: %s"), headerPath);
		return FALSE;
	}

	CMap<CString, LPCTSTR, UINT8, UINT8> macroToId;
	if (!ParseHeaderFile(headerPath, macroToId))
	{
		GuFileTraceWriteF(_T("[catalog] ParseHeaderFile: no LCDUI_FONT_* in %s"), headerPath);
		return FALSE;
	}
	GuFileTraceWriteF(_T("[catalog] header macros: %d"), macroToId.GetCount());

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
	{
		GuFileTraceWriteF(_T("[catalog] ScanFontSourceFiles: no fnt*.cpp/c matched"));
		return FALSE;
	}
	GuFileTraceWriteF(_T("[catalog] fnt* entries: %u"), (unsigned)m_entries.size());

	CString dir(absoluteDir);
	if (dir.GetLength() > 0 && dir[dir.GetLength() - 1] != _T('\\'))
		dir += _T('\\');
	unsigned loadedBitmaps = 0;
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		CString sourcePath = dir + m_entries[i].m_sourceFileName;
		m_entries[i].m_bitmap.Clear();
		m_entries[i].m_bitmapParseFailed = FALSE;
		if (GuLcdUiFontParserLoadFile(sourcePath, m_entries[i].m_bitmap))
			++loadedBitmaps;
		else
			m_entries[i].m_bitmapParseFailed = TRUE;
		GuFileTraceWriteF(
			_T("[catalog] id=%u name=%s file=%s bitmap=%s"),
			(unsigned)m_entries[i].m_id,
			(LPCTSTR)m_entries[i].m_displayName,
			(LPCTSTR)m_entries[i].m_sourceFileName,
			m_entries[i].m_bitmap.IsLoaded() ? _T("yes") : _T("no"));
	}

	m_loaded = TRUE;
	GuFileTraceWriteF(
		_T("[catalog] done m_loaded=TRUE bitmaps_loaded=%u / %u"),
		loadedBitmaps,
		(unsigned)m_entries.size());
	return TRUE;
}

const GuLcdUiFontBitmap* GuFontCatalog::EnsureAndGetBitmap(UINT8 fontId)
{
	if (!m_loaded)
	{
		static BOOL s_loggedCatalogOff = FALSE;
		if (!s_loggedCatalogOff)
		{
			s_loggedCatalogOff = TRUE;
			GuFileTraceWriteF(_T("[EnsureBitmap] id=%u: catalog not loaded"), (unsigned)fontId);
		}
		return NULL;
	}
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		if (m_entries[i].m_id != fontId)
			continue;
		if (!m_entries[i].m_bitmap.IsLoaded()
			&& !m_entries[i].m_bitmapParseFailed
			&& !m_lastAbsoluteDir.IsEmpty())
		{
			CString sourcePath = m_lastAbsoluteDir;
			if (sourcePath[sourcePath.GetLength() - 1] != _T('\\'))
				sourcePath += _T('\\');
			sourcePath += m_entries[i].m_sourceFileName;
			GuFileTraceWriteF(_T("[EnsureBitmap] id=%u reload %s"), (unsigned)fontId, (LPCTSTR)sourcePath);
			if (!GuLcdUiFontParserLoadFile(sourcePath, m_entries[i].m_bitmap))
				m_entries[i].m_bitmapParseFailed = TRUE;
		}
		if (m_entries[i].m_bitmap.IsLoaded())
			return &m_entries[i].m_bitmap;
		{
			static BOOL s_loggedMissing[256];
			if (!s_loggedMissing[fontId])
			{
				s_loggedMissing[fontId] = TRUE;
				GuFileTraceWriteF(
					_T("[EnsureBitmap] id=%u file=%s bitmap missing"),
					(unsigned)fontId,
					(LPCTSTR)m_entries[i].m_sourceFileName);
			}
		}
		return NULL;
	}
	{
		static BOOL s_loggedUnknown[256];
		if (!s_loggedUnknown[fontId])
		{
			s_loggedUnknown[fontId] = TRUE;
			GuFileTraceWriteF(_T("[EnsureBitmap] id=%u not in catalog"), (unsigned)fontId);
		}
	}
	return NULL;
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