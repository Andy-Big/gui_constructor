// GuFontCatalog.cpp : разбор lcd_ui_fonts.h и файлов fnt* в каталоге прошивки.

#include "stdafx.h"
#include "GuFontCatalog.h"
#include "GuLcdUiFontParser.h"
#include "GuFileTrace.h"
#include "GuTypes.h"
#include <algorithm>	// std::sort — сортировка записей каталога по id
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")

GuFontCatalog::GuFontCatalog()
	: m_loaded(FALSE)
{
}

void GuFontCatalog::Clear()
{
	m_entries.clear();
	m_idToIndex.clear();
	m_lastAbsoluteDir.Empty();
	m_loaded = FALSE;
}

const GuFontCatalogEntry* GuFontCatalog::GetEntry(size_t index) const
{
	if (index >= m_entries.size())
		return NULL;
	return &m_entries[index];
}

// Позиция записи по id шрифта. Таблица m_idToIndex заполняется в RebuildIdIndex,
// поэтому поиск не зависит от числа шрифтов (раньше — линейный проход по m_entries
// на каждый вызов, в том числе на каждый кадр из EnsureAndGetBitmap).
int GuFontCatalog::IndexOfId(UINT8 fontId) const
{
	if (m_idToIndex.size() != 256)
		return -1;
	return m_idToIndex[fontId];
}

// Пересобрать таблицу «id → позиция в m_entries». Вызывать после любой пересортировки
// и после заполнения m_entries.
void GuFontCatalog::RebuildIdIndex()
{
	m_idToIndex.assign(256, -1);
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		const UINT8 id = m_entries[i].m_id;
		if (m_idToIndex[id] >= 0)
		{
			// Два разных файла с одинаковым id: в таблице останется последний, а при
			// отрисовке шрифт будет взят из одной записи. Факт — в журнал, чтобы
			// дубликат в заголовке не искали наугад.
			GuFileTraceWriteF(
				_T("[catalog] duplicate font id=%u: %s и %s (используется последний)"),
				(unsigned)id,
				(LPCTSTR)m_entries[(size_t)m_idToIndex[id]].m_sourceFileName,
				(LPCTSTR)m_entries[i].m_sourceFileName);
		}
		m_idToIndex[id] = (int)i;
	}
}

// Разобрать исходник fnt* записи index. Вызывается при загрузке каталога (один
// «проверочный» шрифт) и лениво — из EnsureAndGetBitmap, когда шрифт впервые нужен.
// При неудаче запись помечается m_bitmapParseFailed, чтобы не читать диск на каждом кадре.
BOOL GuFontCatalog::LoadEntryBitmap(size_t index)
{
	if (index >= m_entries.size())
		return FALSE;
	GuFontCatalogEntry& entry = m_entries[index];
	entry.m_bitmap.Clear();
	if (m_lastAbsoluteDir.IsEmpty())
		return FALSE;

	CString sourcePath = m_lastAbsoluteDir;
	if (sourcePath[sourcePath.GetLength() - 1] != _T('\\'))
		sourcePath += _T('\\');
	sourcePath += entry.m_sourceFileName;
	if (GuLcdUiFontParserLoadFile(sourcePath, entry.m_bitmap))
	{
		entry.m_bitmapParseFailed = FALSE;
		return TRUE;
	}
	entry.m_bitmapParseFailed = TRUE;
	return FALSE;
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

// Критерий сортировки записей каталога: по возрастанию id шрифта (LCDUI_FONT_TYPE).
// Используется std::sort в ScanFontSourceFiles.
static bool GuFontCatalogEntryIdLess(const GuFontCatalogEntry& a, const GuFontCatalogEntry& b)
{
	return a.m_id < b.m_id;
}

// Строка заголовка: (//#define )#define LCDUI_FONT_XXX (uint8_t)N
//
// Тип результата разбора одной строки lcd_ui_fonts.h (см. ParseDefineLine).
enum GuFontHeaderLineKind
{
	kGuFontHeaderIgnore = 0,	// не объявление LCDUI_FONT_* (include, typedef, extern, #ifdef …)
	kGuFontHeaderMacro,			// корректный #define LCDUI_FONT_XXX (uint8_t)N
	kGuFontHeaderInvalid		// LCDUI_FONT_* объявлен, но значение не вида (uint8_t)N
};

// Разобрать одну строку lcd_ui_fonts.h.
//
// Параметры:
//   line         — строка заголовка как её вернул CStdioFile::ReadString;
//   outMacro     — имя макроса LCDUI_FONT_* (пусто для kGuFontHeaderIgnore);
//   outId        — значение LCDUI_FONT_TYPE (0..255) для kGuFontHeaderMacro;
//   outActive    — FALSE, если строка закомментирована «//#define …» (макрос отключён,
//                  но номер за ним закреплён — так делают в эталоне laser_z);
//   outValueText — текст значения после имени макроса (для журнала диагностики).
//
// Возвращает одно из значений GuFontHeaderLineKind.
//
// Каст «(uint8_t)» обязателен: запись «#define LCDUI_FONT_H14 14» считается НЕвалидной
// (kGuFontHeaderInvalid) — иначе значение читалось бы по-разному в C и в редакторе, и
// ошибку в заголовке прошивки было бы трудно заметить.
static GuFontHeaderLineKind ParseDefineLine(
	const CString& line, CString& outMacro, UINT8& outId, BOOL& outActive, CString& outValueText)
{
	outMacro.Empty();
	outValueText.Empty();
	outActive = TRUE;

	CString s = line;
	s.Trim();
	if (s.IsEmpty())
		return kGuFontHeaderIgnore;

	// Закомментированное объявление разбирается наравне с активным, но помечается
	// outActive = FALSE: шрифт остаётся в списке (id закреплён), просто отключён в заголовке.
	if (s.GetLength() >= 2 && s[0] == _T('/') && s[1] == _T('/'))
	{
		outActive = FALSE;
		s = s.Mid(2);
		s.Trim();
	}

	const int definePos = s.Find(_T("#define"));
	if (definePos < 0)
		return kGuFontHeaderIgnore;
	s = s.Mid(definePos + 7);	// 7 — длина строки «#define»
	s.Trim();

	// Имя макроса — до первого пробела/таба (в эталоне между именем и «(uint8_t)» табы).
	const int sep = FindFirstWhitespace(s);
	if (sep < 0)
		return kGuFontHeaderIgnore;	// «#define NAME» без значения — не наш случай
	CString macro = s.Left(sep);
	macro.Trim();

	// Диагностируем только макросы LCDUI_FONT_*: остальные (#include, чужие define) — фон.
	if (macro.Find(_T("LCDUI_FONT_")) != 0)
		return kGuFontHeaderIgnore;
	outMacro = macro;

	CString rest = s.Mid(sep + 1);
	rest.Trim();
	outValueText = rest;

	// Обязательный каст (uint8_t) — см. описание функции.
	CString lowered = rest;
	lowered.MakeLower();
	const int u8pos = lowered.Find(_T("(uint8_t)"));
	if (u8pos < 0)
		return kGuFontHeaderInvalid;

	CString numPart = rest.Mid(u8pos + 9);	// 9 — длина строки «(uint8_t)»
	// Хвостовой комментарий строки не должен попадать в число: «(uint8_t)4 // 14px»
	// остаётся валидным объявлением.
	const int lineComment = numPart.Find(_T("//"));
	if (lineComment >= 0)
		numPart = numPart.Left(lineComment);
	const int blockComment = numPart.Find(_T("/*"));
	if (blockComment >= 0)
		numPart = numPart.Left(blockComment);
	numPart.Trim();
	if (numPart.GetLength() > 0 && numPart[0] == _T('('))
		numPart = numPart.Mid(1);
	numPart.TrimRight(_T(')'));
	numPart.Trim();

	// Только десятичное число: «(uint8_t)abc»/«(uint8_t)0x0C» невалидны (раньше _ttoi молча
	// давал 0 и макрос получал чужой id).
	if (numPart.IsEmpty() || numPart.SpanIncluding(_T("0123456789")) != numPart)
		return kGuFontHeaderInvalid;
	const int id = _ttoi(numPart);
	if (id < 0 || id > 255)
		return kGuFontHeaderInvalid;	// LCDUI_FONT_TYPE — uint8_t
	outId = (UINT8)id;
	return kGuFontHeaderMacro;
}

BOOL GuFontCatalog::ParseHeaderFile(
	LPCTSTR headerPath,
	CMap<CString, LPCTSTR, UINT8, UINT8>& macroToId,
	CMap<CString, LPCTSTR, BOOL, BOOL>& macroActive)
{
	macroToId.RemoveAll();
	macroActive.RemoveAll();

	CStdioFile file;
	if (!file.Open(headerPath, CFile::modeRead | CFile::typeText))
	{
		GuFileTraceWriteF(_T("[catalog-header] open failed: %s"), headerPath);
		return FALSE;
	}

	// Один проход по файлу: id и «активность» собираются вместе (раньше файл читался дважды).
	int lineNo = 0;				// номер строки для сообщений журнала
	int invalidDefines = 0;		// #define LCDUI_FONT_* без допустимого (uint8_t)N
	int duplicateDefines = 0;	// повторные объявления одного макроса

	CString line;
	while (file.ReadString(line))
	{
		++lineNo;
		CString macro;
		CString valueText;
		UINT8 id = 0;
		BOOL active = TRUE;
		const GuFontHeaderLineKind kind = ParseDefineLine(line, macro, id, active, valueText);
		if (kind == kGuFontHeaderIgnore)
			continue;

		// Невалидное значение: макрос не попадает в карту — иначе шрифт молча исчез бы
		// из списка без единого следа. Пишем причину в журнал диагностики.
		if (kind == kGuFontHeaderInvalid)
		{
			++invalidDefines;
			GuFileTraceWriteF(
				_T("[catalog-header] line %d: %s %s skipped: значение '%s' не вида (uint8_t)N"),
				lineNo,
				active ? _T("#define") : _T("//#define"),
				(LPCTSTR)macro,
				(LPCTSTR)valueText);
			continue;
		}

		// Дубликат имени макроса. Порядок определён: выигрывает последняя строка файла
		// (так исторически и было — второй проход перезаписывал активность). Теперь факт
		// дубликата виден в журнале, чтобы опечатку в id было легче найти.
		UINT8 previousId = 0;
		if (macroToId.Lookup(macro, previousId))
		{
			++duplicateDefines;
			GuFileTraceWriteF(
				_T("[catalog-header] line %d: %s объявлен повторно (id %u → %u), выигрывает последняя строка"),
				lineNo,
				(LPCTSTR)macro,
				(unsigned)previousId,
				(unsigned)id);
		}
		macroToId.SetAt(macro, id);
		macroActive.SetAt(macro, active);
	}
	file.Close();

	GuFileTraceWriteF(
		_T("[catalog-header] %s: macros=%d invalid_defines=%d duplicate_defines=%d"),
		headerPath,
		(int)macroToId.GetCount(),
		invalidDefines,
		duplicateDefines);
	return macroToId.GetCount() > 0;
}

BOOL GuFontCatalog::ScanFontSourceFiles(
	LPCTSTR absoluteDir,
	const CMap<CString, LPCTSTR, UINT8, UINT8>& macroToId,
	const CMap<CString, LPCTSTR, BOOL, BOOL>& macroActive)
{
	m_entries.clear();
	int skippedByMacro = 0;		// fnt* файлы, для которых макрос не объявлен в заголовке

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
			continue;	// имя файла не по шаблону fnt<…> — молча пропускаем (не наш файл)

		UINT8 id = 0;
		if (!macroToId.Lookup(macro, id))
		{
			// Имя макроса выводится из имени файла механически (fnt48num_lcd →
			// LCDUI_FONT_H48NUM_LCD). Если в заголовке макрос назван иначе, шрифт не
			// попадёт в список — раньше это было незаметно, теперь причина в журнале.
			++skippedByMacro;
			GuFileTraceWriteF(
				_T("[catalog-scan] skip %s: в lcd_ui_fonts.h нет макроса %s (имя выводится из имени файла)"),
				(LPCTSTR)fileName,
				(LPCTSTR)macro);
			continue;
		}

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

	if (skippedByMacro > 0)
		GuFileTraceWriteF(
			_T("[catalog-scan] fnt* without macro in header: %d (проверьте имена макросов в lcd_ui_fonts.h)"),
			skippedByMacro);

	// Сортировка по id: нужна для combobox (порядок шрифтов) и GetMinId().
	// Раньше здесь была сортировка вставками O(n²); std::sort с тем же критерием.
	std::sort(m_entries.begin(), m_entries.end(), GuFontCatalogEntryIdLess);
	RebuildIdIndex();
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
	CMap<CString, LPCTSTR, BOOL, BOOL> macroActive;
	if (!ParseHeaderFile(headerPath, macroToId, macroActive))
	{
		GuFileTraceWriteF(_T("[catalog] ParseHeaderFile: no LCDUI_FONT_* in %s"), headerPath);
		return FALSE;
	}

	if (!ScanFontSourceFiles(absoluteDir, macroToId, macroActive))
	{
		GuFileTraceWriteF(_T("[catalog] ScanFontSourceFiles: no fnt*.cpp/c matched"));
		return FALSE;
	}
	GuFileTraceWriteF(_T("[catalog] fnt* entries: %u"), (unsigned)m_entries.size());

	// Растры читаются ЛЕНИВО: при открытии проекта разбирается только один шрифт —
	// проверка, что парсер вообще работает с этим каталогом (без неё каталог нельзя
	// считать загруженным, иначе combobox шрифтов активен, а рисовать нечем). Остальные
	// подгружаются в EnsureAndGetBitmap, когда шрифт впервые нужен на кадре, и кэшируются
	// в записи. Так открытие проекта не тратит время и память на все 15–20 исходников.
	size_t probedIndex = (size_t)-1;	// запись, разобранная при загрузке (для журнала)
	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		if (!LoadEntryBitmap(i))
			continue;
		probedIndex = i;
		break;
	}

	for (size_t i = 0; i < m_entries.size(); ++i)
	{
		const TCHAR* state = _T("no");
		if (m_entries[i].m_bitmap.IsLoaded())
			state = _T("yes");
		else if (!m_entries[i].m_bitmapParseFailed)
			state = _T("lazy");
		GuFileTraceWriteF(
			_T("[catalog] id=%u name=%s file=%s bitmap=%s"),
			(unsigned)m_entries[i].m_id,
			(LPCTSTR)m_entries[i].m_displayName,
			(LPCTSTR)m_entries[i].m_sourceFileName,
			state);
	}

	m_loaded = (probedIndex != (size_t)-1);
	if (!m_loaded)
	{
		// Ни один растр не разобран: список есть, но рисовать нечем. Каталог считаем
		// незагруженным (combobox шрифтов отключается, id в проекте сохраняются), иначе
		// каждый элемент списка молча падал бы в GDI-fallback.
		GuFileTraceWriteF(
			_T("[catalog] bitmaps parsed 0 / %u — каталог не загружен (проверьте исходники fnt*)"),
			(unsigned)m_entries.size());
		return FALSE;
	}
	GuFileTraceWriteF(
		_T("[catalog] done m_loaded=TRUE probed id=%u, lazy %u / %u"),
		(unsigned)m_entries[probedIndex].m_id,
		(unsigned)(m_entries.size() - 1),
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

	// Поиск записи по таблице id (O(1)): функция вызывается на каждый элемент каждый кадр.
	const int index = IndexOfId(fontId);
	if (index < 0)
	{
		static BOOL s_loggedUnknown[256];
		if (!s_loggedUnknown[fontId])
		{
			s_loggedUnknown[fontId] = TRUE;
			GuFileTraceWriteF(_T("[EnsureBitmap] id=%u not in catalog"), (unsigned)fontId);
		}
		return NULL;
	}

	// Ленивая догрузка: растр этого шрифта ещё не читался (см. LoadFromDirectory).
	if (!m_entries[(size_t)index].m_bitmap.IsLoaded()
		&& !m_entries[(size_t)index].m_bitmapParseFailed)
	{
		GuFileTraceWriteF(
			_T("[EnsureBitmap] id=%u lazy load %s"),
			(unsigned)fontId,
			(LPCTSTR)m_entries[(size_t)index].m_sourceFileName);
		LoadEntryBitmap((size_t)index);
	}

	if (m_entries[(size_t)index].m_bitmap.IsLoaded())
		return &m_entries[(size_t)index].m_bitmap;

	static BOOL s_loggedMissing[256];
	if (!s_loggedMissing[fontId])
	{
		s_loggedMissing[fontId] = TRUE;
		GuFileTraceWriteF(
			_T("[EnsureBitmap] id=%u file=%s bitmap missing"),
			(unsigned)fontId,
			(LPCTSTR)m_entries[(size_t)index].m_sourceFileName);
	}
	return NULL;
}

BOOL GuFontCatalog::ContainsId(UINT8 fontId) const
{
	return IndexOfId(fontId) >= 0;
}

UINT8 GuFontCatalog::GetMinId() const
{
	// m_entries отсортирован по id (см. ScanFontSourceFiles), минимальный — первый.
	if (m_entries.empty())
		return 0;
	return m_entries[0].m_id;
}

CString GuFontCatalog::GetDisplayName(UINT8 fontId) const
{
	const int index = IndexOfId(fontId);
	if (index >= 0)
		return m_entries[(size_t)index].m_displayName;
	CString s;
	s.Format(_T("id %u"), (unsigned)fontId);
	return s;
}

CString GuFontCatalog::GetMacroName(UINT8 fontId) const
{
	const int index = IndexOfId(fontId);
	if (index >= 0)
		return m_entries[(size_t)index].m_macroName;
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