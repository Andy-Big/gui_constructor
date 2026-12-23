// GuExport.cpp : каркас экспорта E6 — контекст, writer, preflight, каталоги и манифест.
//
// Здесь нет генерации C++-кода экранов и шрифтов (см. GuExportScreens.cpp и
// GuExportFonts.cpp): файл отвечает за порядок операций и за то, чтобы при ошибке
// на диск не попал частичный набор. Сначала preflight, затем запись.

#include "stdafx.h"
#include "GuExport.h"
#include "GuExportInternal.h"
#include "GuExportWriter.h"

#include <stdarg.h>
#include <vector>

// ============================================================================
// GuExportWriter
// ============================================================================

GuExportWriter::GuExportWriter()
	: m_lineCount(0)
{
}

void GuExportWriter::Line(LPCTSTR text)
{
	m_text += text;
	m_text += _T("\r\n");
	++m_lineCount;
}

void GuExportWriter::Format(LPCTSTR format, ...)
{
	va_list args;
	va_start(args, format);
	CString line;
	line.FormatV(format, args);
	va_end(args);
	Line(line);
}

void GuExportWriter::Blank()
{
	Line(_T(""));
}

// Записать текст в UTF-8 без BOM через временный файл и MoveFileEx.
BOOL GuExportWriter::SaveToFile(LPCTSTR path, CString& outError)
{
	// 1) UTF-16 → UTF-8 (без BOM: прошивка собирается IAR/VS, BOM не нужен).
	const int srcLen = m_text.GetLength();
	const int bytes = ::WideCharToMultiByte(CP_UTF8, 0, m_text, srcLen, NULL, 0, NULL, NULL);
	if (bytes < 0)
	{
		outError = _T("не удалось определить размер UTF-8");
		return FALSE;
	}
	std::vector<char> utf8((size_t)(bytes > 0 ? bytes : 1), 0);
	if (bytes > 0)
	{
		::WideCharToMultiByte(CP_UTF8, 0, m_text, srcLen, &utf8[0], bytes, NULL, NULL);
	}

	// 2) Временный файл рядом с целевым: MoveFileEx в пределах тома атомарен.
	CString tmpPath;
	tmpPath.Format(_T("%s.tmp"), path);

	CFile file;
	CFileException ex;
	if (!file.Open(tmpPath, CFile::modeCreate | CFile::modeWrite | CFile::shareExclusive, &ex))
	{
		TCHAR reason[256] = { 0 };
		ex.GetErrorMessage(reason, _countof(reason));
		outError.Format(_T("не удалось создать «%s»: %s"), (LPCTSTR)tmpPath, reason);
		return FALSE;
	}

	BOOL writeOk = TRUE;
	try
	{
		if (bytes > 0)
			file.Write(&utf8[0], (UINT)bytes);
		file.Close();
	}
	catch (CFileException* e)
	{
		TCHAR reason[256] = { 0 };
		e->GetErrorMessage(reason, _countof(reason));
		outError.Format(_T("ошибка записи «%s»: %s"), (LPCTSTR)tmpPath, reason);
		e->Delete();
		writeOk = FALSE;
	}

	if (!writeOk)
	{
		::DeleteFile(tmpPath);
		return FALSE;
	}

	// 3) Подмена целевого файла. MOVEFILE_REPLACE_EXISTING сохраняет прежнюю версию
	//    до момента переименования: сбой не оставляет половину файла.
	if (!::MoveFileEx(tmpPath, path, MOVEFILE_REPLACE_EXISTING))
	{
		const DWORD err = ::GetLastError();
		outError.Format(_T("не удалось заменить «%s» (код %lu)"), (LPCTSTR)path, (unsigned long)err);
		::DeleteFile(tmpPath);
		return FALSE;
	}
	return TRUE;
}

// ============================================================================
// Общие помощники
// ============================================================================

BOOL GuExportIsCIdentifier(const CString& text)
{
	if (text.IsEmpty())
		return FALSE;
	const int len = text.GetLength();
	for (int i = 0; i < len; ++i)
	{
		const TCHAR c = text[i];
		const BOOL first = (i == 0);
		const BOOL alpha = ((c >= _T('A') && c <= _T('Z'))
			|| (c >= _T('a') && c <= _T('z')));
		const BOOL digit = (c >= _T('0') && c <= _T('9'));
		if (alpha || c == _T('_'))
			continue;
		if (!first && digit)
			continue;
		return FALSE;
	}
	return TRUE;
}

// Верхний регистр по ASCII: имена шрифтов/экранов уже C-идентификаторы, поэтому
// локаль и кириллица здесь не нужны (и не должны влиять на макросы).
CString GuExportUpper(LPCTSTR text)
{
	CString out(text);
	for (int i = 0; i < out.GetLength(); ++i)
	{
		TCHAR c = out[i];
		if (c >= _T('a') && c <= _T('z'))
			out.SetAt(i, (TCHAR)(c - _T('a') + _T('A')));
	}
	return out;
}

UINT32 GuExportRgb24(UINT16 rgb565)
{
	// Биты 15..11 — красный (5), 10..5 — зелёный (6), 4..0 — синий (5).
	// Округление (255/31) и (255/63) даёт точные края 0x00 и 0xFF.
	UINT32 r = (rgb565 >> 11) & 0x1F;
	UINT32 g = (rgb565 >> 5) & 0x3F;
	UINT32 b = rgb565 & 0x1F;
	r = (r * 255 + 15) / 31;
	g = (g * 255 + 31) / 63;
	b = (b * 255 + 15) / 31;
	return (r << 16) | (g << 8) | b;
}

// UTF-8-строка модели → C-литерал для generated. Управляющие байты печатаются
// ВОСЬМЕРИЧНЫМ escape (три цифры): \x в C++ съедает все следующие hex-цифры.
CString GuExportTextLiteral(const CString& text)
{
	if (text.IsEmpty())
		return CString(_T("NULL"));

	CStringA utf8(CT2A((LPCTSTR)text, CP_UTF8));
	CStringA out;
	out += "(char*)\"";
	for (int i = 0; i < utf8.GetLength(); ++i)
	{
		const unsigned char c = (unsigned char)utf8[i];
		switch (c)
		{
		case '"':	out += "\\\""; break;
		case '\\':	out += "\\\\"; break;
		case '\n':	out += "\\n"; break;
		case '\r':	out += "\\r"; break;
		case '\t':	out += "\\t"; break;
		default:
			if (c < 0x20 || c == 0x7F)
			{
				CStringA esc;
				esc.Format("\\%03o", (unsigned int)c);
				out += esc;
			}
			else
			{
				// Байты >= 0x80 — готовый UTF-8, печатаем как есть.
				out += (char)c;
			}
			break;
		}
	}
	out += "\"";
	return CString(CA2T((LPCSTR)out, CP_UTF8));
}

// ============================================================================
// GuExportContext
// ============================================================================

GuExportContext::GuExportContext(const GuProject& project, GuExportReport& report,
	const CString& root)
	: m_project(project)
	, m_report(report)
	, m_root(root)
{
}

void GuExportContext::Error(const CString& text)
{
	m_report.m_errors.push_back(text);
}

void GuExportContext::Warning(const CString& text)
{
	m_report.m_warnings.push_back(text);
}

BOOL GuExportContext::IsValidFontIndex(GuFont font) const
{
	return font != kGuFontUnset && (size_t)font < m_project.GetResources().GetFontCount();
}

BOOL GuExportContext::BuildFontTable()
{
	m_fonts.clear();
	const GuProjectResources& res = m_project.GetResources();
	const size_t count = res.GetFontCount();
	if (count == 0)
	{
		Error(_T("В проекте нет импортированных шрифтов: generated не может ссылаться на LCDUI_FONT."));
		return FALSE;
	}
	if (count > GuProjectResources::kMaxFontCount)
	{
		CString msg;
		msg.Format(_T("Шрифтов в проекте %d, а формат ссылки — UINT8 (максимум %d)."),
			(int)count, (int)GuProjectResources::kMaxFontCount);
		Error(msg);
	}

	for (size_t i = 0; i < count; ++i)
	{
		const GuFontResource* font = res.GetFont(i);
		if (font == NULL)
			continue;

		GuExportFontInfo info;
		info.m_index = i;
		info.m_name = font->m_name;
		info.m_used = FALSE;

		if (!GuExportIsCIdentifier(info.m_name))
		{
			CString msg;
			msg.Format(_T("Имя шрифта «%s» не является идентификатором C — generated не соберётся."),
				(LPCTSTR)info.m_name);
			Error(msg);
			continue;
		}
		if (font->GetSymCount() == 0 || font->GetHeight() == 0)
		{
			CString msg;
			msg.Format(_T("Растр шрифта «%s» пуст (symCount = %d, height = %d)."),
				(LPCTSTR)info.m_name, (int)font->GetSymCount(), (int)font->GetHeight());
			Error(msg);
			continue;
		}
		const GuLcdUiFontBitmap* bmp = res.GetFontBitmap(i);
		if (bmp == NULL || bmp->GetWidthTable().size() != (size_t)font->GetSymCount())
		{
			CString msg;
			msg.Format(_T("Шрифт «%s»: число ширин не совпадает с symCount (%d)."),
				(LPCTSTR)info.m_name, (int)font->GetSymCount());
			Error(msg);
			continue;
		}

		info.m_macro = _T("GUIFNT_");
		info.m_macro += GuExportUpper(info.m_name);
		info.m_fileName.Format(_T("%s.cpp"), (LPCTSTR)info.m_name);
		m_fonts.push_back(info);
	}

	// Сортировка по имени делает набор макросов детерминированным: значение
	// GUIFNT_* = позиция в отсортированном списке, а не порядок импорта.
	for (size_t i = 0; i + 1 < m_fonts.size(); ++i)
	{
		for (size_t j = i + 1; j < m_fonts.size(); ++j)
		{
			if (m_fonts[j].m_name.Compare(m_fonts[i].m_name) < 0)
			{
				GuExportFontInfo tmp = m_fonts[i];
				m_fonts[i] = m_fonts[j];
				m_fonts[j] = tmp;
			}
		}
	}

	// Коллизии имён/макросов/файлов без учёта регистра (Windows-ФС и #define).
	for (size_t i = 0; i < m_fonts.size(); ++i)
	{
		for (size_t j = i + 1; j < m_fonts.size(); ++j)
		{
			if (m_fonts[i].m_macro.CompareNoCase(m_fonts[j].m_macro) == 0)
			{
				CString msg;
				msg.Format(_T("Шрифты «%s» и «%s» дают одинаковый макрос %s."),
					(LPCTSTR)m_fonts[i].m_name, (LPCTSTR)m_fonts[j].m_name,
					(LPCTSTR)m_fonts[i].m_macro);
				Error(msg);
			}
			if (m_fonts[i].m_fileName.CompareNoCase(m_fonts[j].m_fileName) == 0)
			{
				CString msg;
				msg.Format(_T("Шрифты «%s» и «%s» дают одинаковый файл %s."),
					(LPCTSTR)m_fonts[i].m_name, (LPCTSTR)m_fonts[j].m_name,
					(LPCTSTR)m_fonts[i].m_fileName);
				Error(msg);
			}
		}
	}

	return !m_report.HasErrors();
}

GuFont GuExportContext::ResolveScreenFont(const GuScreen& scr) const
{
	const GuTguiConfig& cfg = m_project.GetTguiConfig();
	if (IsValidFontIndex(scr.GetFont()))
		return scr.GetFont();
	if (IsValidFontIndex(cfg.m_scrFont))
		return cfg.m_scrFont;
	return 0;	// первый шрифт проекта: BuildFontTable гарантирует, что он есть
}

GuFont GuExportContext::ResolveElementFont(const GuScreen& scr, const GuElement& elem) const
{
	const GuTguiConfig& cfg = m_project.GetTguiConfig();
	if (IsValidFontIndex(elem.GetFont()))
		return elem.GetFont();
	if (IsValidFontIndex(scr.GetFont()))
		return scr.GetFont();
	if (IsValidFontIndex(cfg.m_btnFont))
		return cfg.m_btnFont;
	return 0;
}

GuFont GuExportContext::ResolvePrimitiveFont(const GuScreen& scr, const GuPrimitive& prim) const
{
	// Логика совпадает с GuProject::ResolvePrimitiveDrawFont, но здесь нужен
	// только индекс: экспорт не рисует, ему важен макрос GUIFNT_*.
	return m_project.ResolvePrimitiveDrawFont(&prim, &scr);
}

GuFont GuExportContext::ResolveConfigFont(GuFont font) const
{
	return IsValidFontIndex(font) ? font : 0;
}

void GuExportContext::MarkFontUsed(GuFont font)
{
	for (size_t i = 0; i < m_fonts.size(); ++i)
	{
		if (m_fonts[i].m_index == (size_t)font)
		{
			m_fonts[i].m_used = TRUE;
			return;
		}
	}
}

CString GuExportContext::FontMacro(GuFont font) const
{
	for (size_t i = 0; i < m_fonts.size(); ++i)
	{
		if (m_fonts[i].m_index == (size_t)font)
			return m_fonts[i].m_macro;
	}
	return CString();
}

void GuExportContext::CollectUsedFonts()
{
	const GuTguiConfig& cfg = m_project.GetTguiConfig();

	// Шрифты самой конфигурации: незаданные поля получают первый шрифт проекта.
	int configUnset = 0;
	const GuFont configFonts[4] = { cfg.m_scrFont, cfg.m_btnFont, cfg.m_mbTextFont, cfg.m_mbCaptFont };
	for (int i = 0; i < 4; ++i)
	{
		if (!IsValidFontIndex(configFonts[i]))
			++configUnset;
		MarkFontUsed(ResolveConfigFont(configFonts[i]));
	}
	if (configUnset > 0)
	{
		CString msg;
		msg.Format(_T("В «Настройках GUI» не задано шрифтов: %d — в generated подставлен первый шрифт проекта."),
			configUnset);
		Warning(msg);
	}

	// Экраны и элементы: цепочка элемент → экран → TG_CONFIG btnfont/scrfont → первый.
	int fallback = 0;
	for (size_t s = 0; s < m_project.GetScreenCount(); ++s)
	{
		const GuScreen* scr = m_project.GetScreen(s);
		if (scr == NULL)
			continue;
		if (!IsValidFontIndex(scr->GetFont()) && !IsValidFontIndex(cfg.m_scrFont))
			++fallback;
		MarkFontUsed(ResolveScreenFont(*scr));

		for (size_t e = 0; e < scr->GetElementCount(); ++e)
		{
			const GuElement* elem = scr->GetElement(e);
			if (elem == NULL)
				continue;
			if (!IsValidFontIndex(elem->GetFont())
				&& !IsValidFontIndex(scr->GetFont())
				&& !IsValidFontIndex(cfg.m_btnFont))
				++fallback;
			MarkFontUsed(ResolveElementFont(*scr, *elem));
		}

		// Текстовые примитивы декора тоже печатают надпись своим шрифтом:
		// их шрифт обязан попасть в generated, иначе fonts/<name>.cpp не
		// сгенерируется и макрос GUIFNT_* в декорной таблице останется пустым.
		for (size_t p = 0; p < scr->GetPrimitiveCount(); ++p)
		{
			const GuPrimitive* prim = scr->GetPrimitive(p);
			if (prim == NULL || prim->kind != GuPrim_Text)
				continue;
			MarkFontUsed(ResolvePrimitiveFont(*scr, *prim));
		}
	}
	if (fallback > 0)
	{
		CString msg;
		msg.Format(_T("Шрифт не задан у %d объектов (элемент → экран → «Настройки GUI») — подставлен первый шрифт проекта."),
			fallback);
		Warning(msg);
	}

	// Итоговые списки для отчёта: что уйдёт в generated и что осталось неиспользованным.
	for (size_t i = 0; i < m_fonts.size(); ++i)
	{
		if (m_fonts[i].m_used)
		{
			m_report.m_usedFonts.push_back(m_fonts[i].m_name);
		}
		else
		{
			m_report.m_unusedFonts.push_back(m_fonts[i].m_name);
		}
	}
	if (!m_report.m_unusedFonts.empty())
	{
		CString list;
		for (size_t i = 0; i < m_report.m_unusedFonts.size(); ++i)
		{
			if (!list.IsEmpty())
				list += _T(", ");
			list += m_report.m_unusedFonts[i];
		}
		CString msg;
		msg.Format(_T("Не используются и не выгружаются шрифты (%d): %s"),
			(int)m_report.m_unusedFonts.size(), (LPCTSTR)list);
		Warning(msg);
	}
}

const GuScreen* GuExportContext::FindScreen(const CString& name, int& indexOut) const
{
	indexOut = -1;
	if (name.IsEmpty())
		return NULL;
	// Имена экранов уникальны без учёта регистра (проверяется preflight'ом),
	// поэтому сравнение без регистра безопасно и соответствует поиску ссылок.
	for (size_t i = 0; i < m_project.GetScreenCount(); ++i)
	{
		const GuScreen* scr = m_project.GetScreen(i);
		if (scr != NULL && scr->GetName().CompareNoCase(name) == 0)
		{
			indexOut = (int)i;
			return scr;
		}
	}
	return NULL;
}

// ============================================================================
// Preflight, каталоги, манифест
// ============================================================================

// Создать каталог path; уже существующий каталог — не ошибка.
// Возвращает TRUE при успехе, иначе добавляет ошибку в отчёт.
static BOOL EnsureDirectory(GuExportContext& ctx, LPCTSTR path, LPCTSTR label)
{
	if (::CreateDirectory(path, NULL))
		return TRUE;
	if (::GetLastError() == ERROR_ALREADY_EXISTS)
	{
		// Одноимённый файл тоже даёт ERROR_ALREADY_EXISTS — проверяем, что это
		// действительно каталог, иначе запись внутрь провалится позже.
		const DWORD attr = ::GetFileAttributes(path);
		if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0)
			return TRUE;
	}
	CString msg;
	msg.Format(_T("Не удалось создать каталог «%s» (%s)."), label, path);
	ctx.Error(msg);
	return FALSE;
}

// Полный путь из относительного ("tgui/x.h" → root\ tgui\x.h).
static CString MakeFullPath(const CString& root, const CString& relative)
{
	CString rel(relative);
	rel.Replace(_T('/'), _T('\\'));
	CString full;
	full.Format(_T("%s\\%s"), (LPCTSTR)root, (LPCTSTR)rel);
	return full;
}

// TRUE — строка начинается с prefix без учёта регистра.
static BOOL HasPrefixNoCase(const CString& text, LPCTSTR prefix)
{
	const int len = lstrlen(prefix);
	if (text.GetLength() < len)
		return FALSE;
	return text.Left(len).CompareNoCase(prefix) == 0;
}

// Проверить пользовательское имя функции: это должен быть C-идентификатор, не
// совпадающий с generated-префиксами (иначе конфликт символов/macros в прошивке).
static void ValidateCustomFuncName(GuExportContext& ctx, LPCTSTR where, const CString& name)
{
	if (name.IsEmpty())
	{
		CString msg;
		msg.Format(_T("%s: выбран режим «Своя», но имя функции пустое."), where);
		ctx.Error(msg);
		return;
	}
	if (!GuExportIsCIdentifier(name))
	{
		CString msg;
		msg.Format(_T("%s: имя «%s» не является идентификатором C."), where, (LPCTSTR)name);
		ctx.Error(msg);
		return;
	}
	if (HasPrefixNoCase(name, _T("_tgui_"))
		|| HasPrefixNoCase(name, _T("TGUI_"))
		|| HasPrefixNoCase(name, _T("tguiScreen"))
		|| HasPrefixNoCase(name, _T("tguiScr"))
		|| HasPrefixNoCase(name, _T("TG_BTN_"))
		|| HasPrefixNoCase(name, _T("GUIFNT_")))
	{
		CString msg;
		msg.Format(_T("%s: имя «%s» использует зарезервированный generated-префикс."),
			where, (LPCTSTR)name);
		ctx.Error(msg);
	}
}

// Зарегистрировать сгенерированный идентификатор и проверить коллизию.
// names/places — накопительные списки (имя + «где»); сравнение БЕЗ учёта регистра:
// константы и макросы C/C++ регистрозависимы, но две одинаковые по смыслу записи
// (tgui_generated_init.cpp включает все per-screen заголовки) — почти всегда опечатка
// в именах экрана/элемента, и лучше остановить экспорт, чем ловить это в IAR.
static void RegisterGeneratedName(GuExportContext& ctx,
	std::vector<CString>& names, std::vector<CString>& places,
	const CString& name, const CString& place)
{
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (names[i].CompareNoCase(name) == 0)
		{
			CString msg;
			msg.Format(_T("Сгенерированная константа «%s» совпадает у объектов: %s и %s."),
				(LPCTSTR)name, (LPCTSTR)places[i], (LPCTSTR)place);
			ctx.Error(msg);
			return;
		}
	}
	names.push_back(name);
	places.push_back(place);
}

// Учесть ссылку на изображение IMAGE в preflight: увеличить счётчик ссылок и
// пометить ресурс используемым для выгрузки в cimg. Индекс вне таблицы IMAGE —
// ошибка экспорта (generated не должен молча ссылаться на отсутствующий массив).
static void PreflightImageRef(GuExportContext& ctx, UINT16 index, int& refs, LPCTSTR where)
{
	if (index == kGuImageNone)
		return;
	++refs;
	const size_t count = ctx.m_project.GetResources().GetImageCount();
	if ((size_t)index >= count)
	{
		CString msg;
		msg.Format(_T("%s: ссылка на изображение index %u вне таблицы IMAGE (записей: %d)."),
			where, (unsigned)index, (int)count);
		ctx.Error(msg);
		return;
	}
	ctx.MarkImageUsed((size_t)index);
}

// Проверить экраны/элементы перед генерацией и посчитать объекты для отчёта.
static void PreflightScreens(GuExportContext& ctx)
{
	const GuProject& project = ctx.m_project;
	const size_t screenCount = project.GetScreenCount();
	ctx.m_report.m_screenCount = (int)screenCount;

	if (screenCount == 0)
	{
		ctx.Error(_T("В проекте нет ни одного экрана."));
		return;
	}
	if (project.GetDisplayWidth() == 0 || project.GetDisplayHeight() == 0)
	{
		ctx.Error(_T("Размер дисплея не задан (ширина или высота равна 0)."));
		return;
	}

	int elementTotal = 0;
	int primitiveTotal = 0;
	int imageRefs = 0;
	int imagePaintIncomplete = 0;	// BGP_IMAGE, но часть состояний без картинки
	int imagePrimitiveUnset = 0;	// примитивы «Изображение» без выбранной картинки

	// Сгенерированные идентификаторы кнопок (enum-константы индексов и счётчики):
	// проверяются на коллизии без учёта регистра по всему проекту.
	std::vector<CString> buttonNames;
	std::vector<CString> buttonPlaces;

	for (size_t s = 0; s < screenCount; ++s)
	{
		const GuScreen* scr = project.GetScreen(s);
		if (scr == NULL)
			continue;

		if (!GuExportIsCIdentifier(scr->GetName()))
		{
			CString msg;
			msg.Format(_T("Имя экрана «%s» не является идентификатором C."), (LPCTSTR)scr->GetName());
			ctx.Error(msg);
		}

		// Счётчик кнопок экрана: TG_BTN_CNT_SCREEN_<UPPER>.
		{
			CString countName(_T("TG_BTN_CNT_SCREEN_"));
			countName += GuExportUpper(scr->GetName());
			CString place;
			place.Format(_T("счётчик кнопок экрана «%s»"), (LPCTSTR)scr->GetName());
			RegisterGeneratedName(ctx, buttonNames, buttonPlaces, countName, place);
		}
		// Имена экранов — часть символов tguiScreen*/tguiScr*Buttons и имён файлов,
		// поэтому дубликаты без учёта регистра недопустимы.
		for (size_t t = s + 1; t < screenCount; ++t)
		{
			const GuScreen* other = project.GetScreen(t);
			if (other != NULL && scr->GetName().CompareNoCase(other->GetName()) == 0)
			{
				CString msg;
				msg.Format(_T("Имена экранов «%s» и «%s» совпадают без учёта регистра."),
					(LPCTSTR)scr->GetName(), (LPCTSTR)other->GetName());
				ctx.Error(msg);
			}
		}

		// Ссылки на другие экраны: нет экрана — NULL и предупреждение (не ошибка:
		// такой проект открывается, просто навигация не сработает).
		int refIndex = -1;
		if (!scr->GetPrevScreenName().IsEmpty()
			&& ctx.FindScreen(scr->GetPrevScreenName(), refIndex) == NULL)
		{
			CString msg;
			msg.Format(_T("Экран «%s»: prevscreen «%s» не найден — в generated будет NULL."),
				(LPCTSTR)scr->GetName(), (LPCTSTR)scr->GetPrevScreenName());
			ctx.Warning(msg);
		}

		// Пользовательские функции экрана (декорное имя generated — не пользовательское).
		CString where;
		if (scr->GetCallPaintKind() == GuScreenFunc_Custom)
		{
			const CString& paintName = scr->GetCustomCallPaintName();
			const BOOL isDecor = scr->RequiresGeneratedPaint()
				&& paintName.Compare(scr->MakeDecorPaintName()) == 0;
			if (!isDecor)
			{
				where.Format(_T("Экран «%s», отрисовка"), (LPCTSTR)scr->GetName());
				ValidateCustomFuncName(ctx, where, paintName);
			}
		}
		if (scr->GetCallProcessKind() == GuScreenFunc_Custom)
		{
			where.Format(_T("Экран «%s», работа"), (LPCTSTR)scr->GetName());
			ValidateCustomFuncName(ctx, where, scr->GetCustomCallProcessName());
		}

		if (scr->GetElementCount() > 255)
		{
			CString msg;
			msg.Format(_T("Экран «%s»: элементов %d, а TG_SCREEN::btns_count — UINT8 (максимум 255)."),
				(LPCTSTR)scr->GetName(), (int)scr->GetElementCount());
			ctx.Error(msg);
		}
		elementTotal += (int)scr->GetElementCount();
		primitiveTotal += (int)scr->GetPrimitiveCount();

		// Фоновое изображение экрана: ссылка на IMAGE и пометка ресурса к выгрузке.
		if (scr->GetBgImageIndex() != kGuImageNone)
		{
			CString imgWhere;
			imgWhere.Format(_T("Экран «%s», фон"), (LPCTSTR)scr->GetName());
			PreflightImageRef(ctx, scr->GetBgImageIndex(), imageRefs, imgWhere);
		}

		// Примитивы-изображения фона (v21): ссылка на IMAGE; без картинки
		// примитив выгружается с указателем NULL (предупреждение ниже).
		for (size_t p = 0; p < scr->GetPrimitiveCount(); ++p)
		{
			const GuPrimitive* prim = scr->GetPrimitive(p);
			if (prim == NULL || prim->kind != GuPrim_Image)
				continue;
			if (prim->imageIndex == kGuImageNone)
			{
				++imagePrimitiveUnset;
				continue;
			}
			CString imgWhere;
			imgWhere.Format(_T("Экран «%s», примитив «Изображение» #%d"),
				(LPCTSTR)scr->GetName(), (int)p);
			PreflightImageRef(ctx, prim->imageIndex, imageRefs, imgWhere);
		}

		for (size_t e = 0; e < scr->GetElementCount(); ++e)
		{
			const GuElement* elem = scr->GetElement(e);
			if (elem == NULL)
				continue;

			if (!GuExportIsCIdentifier(elem->GetElementName()))
			{
				CString msg;
				msg.Format(_T("Экран «%s»: имя элемента «%s» не является идентификатором C."),
					(LPCTSTR)scr->GetName(), (LPCTSTR)elem->GetElementName());
				ctx.Error(msg);
			}
			// Имена элементов должны быть уникальны по ВСЕМУ проекту (без учёта
			// регистра): из них строятся enum-константы TGE_<NAME>_ID и TG_BTN_*.
			for (size_t os = 0; os < screenCount; ++os)
			{
				const GuScreen* otherScr = project.GetScreen(os);
				if (otherScr == NULL)
					continue;
				for (size_t oe = 0; oe < otherScr->GetElementCount(); ++oe)
				{
					if (otherScr == scr && oe == e)
						continue;
					const GuElement* other = otherScr->GetElement(oe);
					if (other != NULL
						&& elem->GetElementName().CompareNoCase(other->GetElementName()) == 0)
					{
						CString msg;
						msg.Format(_T("Имена элементов «%s» (экран «%s») и «%s» (экран «%s») ")
							_T("совпадают без учёта регистра — имена элементов должны быть ")
							_T("уникальны по всему проекту."),
							(LPCTSTR)elem->GetElementName(), (LPCTSTR)scr->GetName(),
							(LPCTSTR)other->GetElementName(), (LPCTSTR)otherScr->GetName());
						ctx.Error(msg);
					}
				}
			}

			// Константа-индекс кнопки: TG_BTN_<UPPER_SCREEN>_<UPPER_ELEMENT>.
			{
				CString buttonName(_T("TG_BTN_"));
				buttonName += GuExportUpper(scr->GetName());
				buttonName += _T("_");
				buttonName += GuExportUpper(elem->GetElementName());
				CString place;
				place.Format(_T("экран «%s», элемент «%s»"),
					(LPCTSTR)scr->GetName(), (LPCTSTR)elem->GetElementName());
				RegisterGeneratedName(ctx, buttonNames, buttonPlaces, buttonName, place);
			}

			// BGP_IMAGE: все заданные картинки состояний — ссылки на IMAGE;
			// неполный набор состояний отмечаем предупреждением (на МК состояние
			// без картинки не рисует фон: bgpaint == BGP_IMAGE, img == NULL).
			if (elem->GetBgPaint() == GuBgPaint_Image)
			{
				if (elem->GetBgImageEnIndex() == kGuImageNone
					|| elem->GetBgImagePressIndex() == kGuImageNone
					|| elem->GetBgImageDisIndex() == kGuImageNone
					|| elem->GetBgImageActIndex() == kGuImageNone)
				{
					++imagePaintIncomplete;
				}
			}
			CString imgWhere;
			imgWhere.Format(_T("Экран «%s», элемент «%s»"),
				(LPCTSTR)scr->GetName(), (LPCTSTR)elem->GetElementName());
			PreflightImageRef(ctx, elem->GetBgImageEnIndex(), imageRefs, imgWhere);
			PreflightImageRef(ctx, elem->GetBgImagePressIndex(), imageRefs, imgWhere);
			PreflightImageRef(ctx, elem->GetBgImageDisIndex(), imageRefs, imgWhere);
			PreflightImageRef(ctx, elem->GetBgImageActIndex(), imageRefs, imgWhere);

			// Пользовательские обработчики элемента.
			if (elem->GetCallPaint() == GuElementFunc_Custom)
			{
				where.Format(_T("Экран «%s», элемент «%s», отрисовка"),
					(LPCTSTR)scr->GetName(), (LPCTSTR)elem->GetElementName());
				ValidateCustomFuncName(ctx, where, elem->GetCustomCallPaintName());
			}
			if (elem->GetCallProcess() == GuElementFunc_Custom)
			{
				where.Format(_T("Экран «%s», элемент «%s», работа"),
					(LPCTSTR)scr->GetName(), (LPCTSTR)elem->GetElementName());
				ValidateCustomFuncName(ctx, where, elem->GetCustomCallProcessName());
			}
			if (elem->GetCallPress() == GuElementFunc_Custom)
			{
				where.Format(_T("Экран «%s», элемент «%s», нажатие"),
					(LPCTSTR)scr->GetName(), (LPCTSTR)elem->GetElementName());
				ValidateCustomFuncName(ctx, where, elem->GetCustomCallPressName());
			}
			if (elem->GetCallLongpress() == GuElementFunc_Custom)
			{
				where.Format(_T("Экран «%s», элемент «%s», удержание"),
					(LPCTSTR)scr->GetName(), (LPCTSTR)elem->GetElementName());
				ValidateCustomFuncName(ctx, where, elem->GetCustomCallLongpressName());
			}

			int childIndex = -1;
			if (!elem->GetChildScreenName().IsEmpty()
				&& ctx.FindScreen(elem->GetChildScreenName(), childIndex) == NULL)
			{
				CString msg;
				msg.Format(_T("Экран «%s», элемент «%s»: childscreen «%s» не найден — в generated будет NULL."),
					(LPCTSTR)scr->GetName(), (LPCTSTR)elem->GetElementName(),
					(LPCTSTR)elem->GetChildScreenName());
				ctx.Warning(msg);
			}
		}
	}

	ctx.m_report.m_elementCount = elementTotal;
	ctx.m_report.m_primitiveCount = primitiveTotal;
	ctx.m_report.m_imageRefs = imageRefs;
	if (imagePaintIncomplete > 0)
	{
		CString msg;
		msg.Format(_T("У %d элементов тип фона BGP_IMAGE, но часть состояний (en/press/dis/act) ")
			_T("без изображения: в generated bgimagename_* = NULL, и на МК в этих состояниях ")
			_T("фон не рисуется."), imagePaintIncomplete);
		ctx.Warning(msg);
	}
	if (imagePrimitiveUnset > 0)
	{
		CString msg;
		msg.Format(_T("Примитивы фона «Изображение» без выбранной картинки (%d): ")
			_T("в таблице декора указатель image = NULL, примитив не рисуется."),
			imagePrimitiveUnset);
		ctx.Warning(msg);
	}
}

// Прочитать старый манифест (относительные пути, по одному в строке).
static void ReadManifest(const CString& manifestPath, std::vector<CString>& lines)
{
	lines.clear();
	CStdioFile file;
	CFileException ex;
	if (!file.Open(manifestPath, CFile::modeRead | CFile::shareDenyWrite, &ex))
	{
		// ex — СТЕКОВЫЙ объект: Delete() здесь делать нельзя (это delete this на
		// указателе не из кучи — ассерт _CrtIsValidHeapPointer в отладочной CRT).
		// Delete() допустим только для исключений, брошенных через new (см. catch ниже).
		return;		// манифеста ещё нет (первый экспорт) или он недоступен
	}
	try
	{
		CString line;
		while (file.ReadString(line))
		{
			line.Trim();
			// Строки-комментарии манифеста («// ...») путями не считаются.
			if (line.IsEmpty() || line.Left(2) == _T("//"))
				continue;
			lines.push_back(line);
		}
	}
	catch (CFileException* e)
	{
		e->Delete();	// повреждённый/недочитанный манифест считаем пустым
	}
	file.Close();
}

// TRUE — путь из манифеста можно удалять: только сгенерированные каталоги/файлы.
static BOOL IsDeletableGeneratedPath(const CString& rel)
{
	CString path(rel);
	path.Replace(_T('\\'), _T('/'));
	if (path.Find(_T("..")) >= 0)
		return FALSE;
	// create-once funcs-файлы пользователя не удаляются никогда.
	CString lower(path);
	lower.MakeLower();
	if (lower.Find(_T("_funcs.")) >= 0)
		return FALSE;
	if (path.Left(6).Compare(_T("fonts/")) == 0)
		return TRUE;
	if (path.Left(20).Compare(_T("tgui/tgui_generated_")) == 0)
		return TRUE;
	// Глобальные списки указателей по id (tgui/tgui_elements.cpp) — генерируемый файл.
	if (path.CompareNoCase(_T("tgui/tgui_elements.cpp")) == 0)
		return TRUE;
	// E6: images/<name>.h/.cpp/.cimg и gui_images.h — тоже целиком генерируемый каталог
	// (пользовательские исходники картинок в него не кладутся).
	if (path.Left(7).Compare(_T("images/")) == 0)
		return TRUE;
	return FALSE;
}

// Удалить старые generated-файлы, которых нет в новом наборе, и записать манифест.
static void UpdateManifest(GuExportContext& ctx, const std::vector<CString>& newFiles)
{
	const CString manifestPath = MakeFullPath(ctx.m_root, _T("tgui/tgui_generated_manifest.txt"));

	// Старый набор: удаляем только пути из «своих» каталогов (защита от правки
	// манифеста вручную — иначе экспорт мог бы удалить чужой файл).
	std::vector<CString> oldLines;
	ReadManifest(manifestPath, oldLines);
	for (size_t i = 0; i < oldLines.size(); ++i)
	{
		BOOL stillGenerated = FALSE;
		for (size_t j = 0; j < newFiles.size(); ++j)
		{
			if (oldLines[i].CompareNoCase(newFiles[j]) == 0)
			{
				stillGenerated = TRUE;
				break;
			}
		}
		if (stillGenerated || !IsDeletableGeneratedPath(oldLines[i]))
			continue;
		const CString full = MakeFullPath(ctx.m_root, oldLines[i]);
		if (::DeleteFile(full))
			ctx.m_report.m_deletedFiles.push_back(oldLines[i]);
	}

	// Новый манифест пишется тем же writer'ом (атомарно, UTF-8/CRLF).
	GuExportWriter writer;
	writer.Line(_T("// Сгенерировано gui_construct (E6). Список файлов прошлого экспорта;"));
	writer.Line(_T("// удаляются только файлы tgui/tgui_generated_*, fonts/* и images/*, которых нет в новом наборе."));
	for (size_t i = 0; i < newFiles.size(); ++i)
		writer.Line(newFiles[i]);
	CString error;
	if (!writer.SaveToFile(manifestPath, error))
		ctx.Warning(_T("Манифест не записан: ") + error);
}

// Записать один generated-файл и учесть его в отчёте.
BOOL GuExportWriteGeneratedFile(GuExportContext& ctx, const CString& relativePath,
	GuExportWriter& writer, BOOL userFile)
{
	const CString full = MakeFullPath(ctx.m_root, relativePath);
	CString error;
	if (!writer.SaveToFile(full, error))
	{
		ctx.Error(CString(_T("Файл «")) + relativePath + _T("»: ") + error);
		return FALSE;
	}
	GuExportFileInfo info;
	info.m_relativePath = relativePath;
	info.m_bytes = 0;
	info.m_userFile = userFile;
	WIN32_FILE_ATTRIBUTE_DATA attr;
	if (::GetFileAttributesEx(full, GetFileExInfoStandard, &attr))
		info.m_bytes = ((SIZE_T)attr.nFileSizeHigh << 32) | (SIZE_T)attr.nFileSizeLow;
	ctx.m_report.m_files.push_back(info);
	return TRUE;
}

// Записать относительный бинарный generated-файл (images/<name>.cimg) атомарно:
// <path>.tmp + MoveFileEx(REPLACE_EXISTING), как у текстового writer'а.
BOOL GuExportWriteGeneratedBinaryFile(GuExportContext& ctx, const CString& relativePath,
	const std::vector<BYTE>& data)
{
	const CString full = MakeFullPath(ctx.m_root, relativePath);
	CString tmpPath;
	tmpPath.Format(_T("%s.tmp"), full);

	CFile file;
	CFileException ex;
	if (!file.Open(tmpPath, CFile::modeCreate | CFile::modeWrite | CFile::shareExclusive, &ex))
	{
		TCHAR reason[256] = { 0 };
		ex.GetErrorMessage(reason, _countof(reason));
		CString msg;
		msg.Format(_T("Файл «%s»: не удалось создать «%s»: %s"),
			(LPCTSTR)relativePath, (LPCTSTR)tmpPath, reason);
		ctx.Error(msg);
		return FALSE;
	}

	BOOL writeOk = TRUE;
	try
	{
		if (!data.empty())
			file.Write(&data[0], (UINT)data.size());
		file.Close();
	}
	catch (CFileException* e)
	{
		TCHAR reason[256] = { 0 };
		e->GetErrorMessage(reason, _countof(reason));
		CString msg;
		msg.Format(_T("Файл «%s»: ошибка записи «%s»: %s"),
			(LPCTSTR)relativePath, (LPCTSTR)tmpPath, reason);
		ctx.Error(msg);
		e->Delete();
		writeOk = FALSE;
	}

	if (!writeOk)
	{
		::DeleteFile(tmpPath);
		return FALSE;
	}

	if (!::MoveFileEx(tmpPath, full, MOVEFILE_REPLACE_EXISTING))
	{
		const DWORD err = ::GetLastError();
		CString msg;
		msg.Format(_T("Файл «%s»: не удалось заменить «%s» (код %lu)"),
			(LPCTSTR)relativePath, (LPCTSTR)full, (unsigned long)err);
		ctx.Error(msg);
		::DeleteFile(tmpPath);
		return FALSE;
	}

	GuExportFileInfo info;
	info.m_relativePath = relativePath;
	info.m_bytes = data.size();
	info.m_userFile = FALSE;
	ctx.m_report.m_files.push_back(info);
	return TRUE;
}

// ============================================================================
// Точка входа
// ============================================================================

BOOL GuExportProject(const GuProject& project, const CString& rootDir, GuExportReport& report)
{
	report = GuExportReport();
	report.m_rootDir = rootDir;

	// Корень без завершающих '\' и '/': все относительные пути склеиваются вручную.
	CString root(rootDir);
	root.TrimRight(_T("\\/"));
	if (root.IsEmpty())
	{
		report.m_errors.push_back(_T("Не задана папка экспорта."));
		return FALSE;
	}

	GuExportContext ctx(project, report, root);

	if (project.GetScreenCount() == 0)
		ctx.Error(_T("В проекте нет ни одного экрана."));

	if (!ctx.BuildFontTable())
		return FALSE;	// без таблицы шрифтов генерировать нечего

	ctx.CollectUsedFonts();
	PreflightScreens(ctx);
	// Изображения кодируются в preflight: ошибки декодирования/кодирования/имён
	// должны остановить экспорт до записи файлов.
	ctx.BuildImages();

	// Ошибки preflight'а останавливают экспорт ДО записи: частичного набора не бывает.
	if (report.HasErrors())
		return FALSE;

	// Каталоги: пользователь выбрал один корень, подкаталоги создаём сами.
	// Корень вида «D:» (диск целиком) уже существует — CreateDirectory на нём
	// вернула бы ошибку, поэтому его не создаём.
	const BOOL rootIsDriveRoot = (root.GetLength() == 2 && root[1] == _T(':'));
	if (!rootIsDriveRoot && !EnsureDirectory(ctx, root, _T("корень экспорта")))
		return FALSE;
	const CString tguiDir = MakeFullPath(root, _T("tgui"));
	const CString fontsDir = MakeFullPath(root, _T("fonts"));
	const CString imagesDir = MakeFullPath(root, _T("images"));
	if (!EnsureDirectory(ctx, tguiDir, _T("tgui")) 
		|| !EnsureDirectory(ctx, fontsDir, _T("fonts"))
		|| !EnsureDirectory(ctx, imagesDir, _T("images")))
		return FALSE;

	// Шрифты пишутся первыми: экраны ссылаются на макросы из lcd_ui_fonts.h.
	if (!ctx.WriteFonts())
		return FALSE;
	// Изображения: images/<name>.h/.cpp/.cimg и gui_images.h — до экранов, которые
	// ссылаются на массивы.
	if (!ctx.WriteImages())
		return FALSE;
	if (!GuExportWriteScreens(ctx))
		return FALSE;

	// Манифест — последним: он описывает уже успешно записанный набор.
	std::vector<CString> newFiles;
	for (size_t i = 0; i < report.m_files.size(); ++i)
	{
		// funcs-файлы создаются один раз и пользователь их редактирует:
		// в манифест они не попадают, иначе следующий экспорт удалил бы правки.
		if (!report.m_files[i].m_userFile)
			newFiles.push_back(report.m_files[i].m_relativePath);
	}
	UpdateManifest(ctx, newFiles);

	return !report.HasErrors();
}
