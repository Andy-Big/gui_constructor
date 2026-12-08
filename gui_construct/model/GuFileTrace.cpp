// GuFileTrace.cpp : реализация файлового журнала (только при GU_FILE_TRACE).

#include "stdafx.h"
#include "GuFileTrace.h"
#include "GuProjectPath.h"
#include "GuLcdUiFontParser.h"
#include "GuLcdUiFont.h"
#include <vector>	// буфер под UTF-8 байты одной строки

#if GU_FILE_TRACE

namespace
{
CFile g_traceFile;			// журнал: бинарный файл, внутри — UTF-8 (см. TraceWriteLineRaw)
BOOL g_traceOpen = FALSE;
CCriticalSection g_traceLock;

// Записать одну строку в журнал: UTF-8 + CRLF.
//
// Почему не CStdioFile::WriteString: в Unicode-сборке MFC передаёт строку в fputws,
// а поток открыт как ANSI («wt»), поэтому первый же символ, который нельзя свести к
// текущей локали (любая кириллица), обрывает запись — остаток строки молча терялся
// («[catalog-scan] skip fnt48num_lcd.cpp: » и всё). Пишем байты UTF-8 напрямую.
//
// Почему здесь НЕ вызывается CFile::Flush(): MFC CFile::Flush — это ::FlushFileBuffers,
// синхронная команда «сбрось на физический носитель». На каждый вызов ОС ждёт
// завершения записи — десятки миллисекунд, а на загруженном диске (очередь записи,
// антивирус, вращающийся носитель) до секунд. Именно этот вызов на каждую строку
// вешал открытие проекта на 2+ секунды: ~40 строк × 30 мс плюс пауза 1.2 с, когда
// очередь записи была забита. CFile не буферизован: Write сразу отдаёт байты
// файловому кэшу Windows — строка видна в файле немедленно, физическая запись идёт
// фоном, без ожидания в потоке UI.
//
// Параметры: line — строка без перевода строки (он добавляется здесь).
static void TraceWriteLineRaw(const CString& line)
{
	if (!g_traceOpen)
		return;
	CSingleLock lock(&g_traceLock, TRUE);
	try
	{
		CString withEol = line;
		withEol += _T("\r\n");
		const int wideLen = withEol.GetLength();
		if (wideLen <= 0)
			return;

		// Запас под UTF-8: до 4 байт на каждый UTF-16 символ.
		std::vector<char> utf8((size_t)wideLen * 4 + 1);
		const int bytes = WideCharToMultiByte(
			CP_UTF8, 0, withEol, wideLen, utf8.data(), (int)utf8.size(), NULL, NULL);
		if (bytes <= 0)
			return;
		g_traceFile.Write(utf8.data(), (UINT)bytes);
	}
	catch (CFileException*)
	{
		g_traceOpen = FALSE;
	}
}
} // namespace

void GuFileTraceInit()
{
	g_traceOpen = FALSE;
	const CString exeDir = GuPathGetExecutableDirectory();
	if (exeDir.IsEmpty())
		return;

	CString logPath = exeDir;
	if (logPath[logPath.GetLength() - 1] != _T('\\'))
		logPath += _T('\\');
	logPath += _T("gui_construct_trace.log");

	try
	{
		// Бинарный режим: кодировку задаём сами (UTF-8), перевод строки — в TraceWriteLineRaw.
		if (!g_traceFile.Open(logPath, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary))
			return;
		// BOM, чтобы Notepad/VS открыли журнал как UTF-8, а не как ANSI-кракозябры.
		const char kBom[3] = { '\xEF', '\xBB', '\xBF' };
		g_traceFile.Write(kBom, 3);
	}
	catch (CFileException*)
	{
		return;
	}

	g_traceOpen = TRUE;

	SYSTEMTIME st;
	GetLocalTime(&st);
	CString header;
	header.Format(
		_T("=== gui_construct trace %04u-%02u-%02u %02u:%02u:%02u ==="),
		(unsigned)st.wYear, (unsigned)st.wMonth, (unsigned)st.wDay,
		(unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond);
	TraceWriteLineRaw(header);
	GuFileTraceWriteF(_T("log path: %s"), (LPCTSTR)logPath);
#if GU_FONT_PARSER_SMOKE_TEST
	GuFileTraceFontParserSmokeTest();
#endif
}

// Диагностика парсера lcd_ui: разбирает конкретный fnt14.cpp.
// Выполняется только при GU_FONT_PARSER_SMOKE_TEST=1 (см. GuFileTrace.h):
// путь жёстко задан и в обычном запуске приложения смысла не имеет (fixes.md P3.25).
void GuFileTraceFontParserSmokeTest()
{
#if GU_FONT_PARSER_SMOKE_TEST
	const CString exeDir = GuPathGetExecutableDirectory();
	if (exeDir.IsEmpty())
		return;
	CString rel = exeDir;
	if (rel[rel.GetLength() - 1] != _T('\\'))
		rel += _T('\\');
	rel += _T("..\\..\\EXAMPLE_PROJECT\\fonts\\fnt14.cpp");
	TCHAR full[MAX_PATH];
	if (GetFullPathName(rel, MAX_PATH, full, NULL) == 0)
		return;
	// Импорт шрифта: результат — имя ресурса и растр (см. GuLcdUiFontParser.h).
	GuFontSourceData source;
	const BOOL ok = GuLcdUiFontParserLoadFile(full, source);
	GuFileTraceWriteF(
		_T("[smoke] ok=%d name=%s loaded=%d height=%u"),
		(int)ok,
		(LPCTSTR)source.m_name,
		(int)source.m_bitmap.IsLoaded(),
		(unsigned)source.m_bitmap.GetHeight());
#endif
}

void GuFileTraceShutdown()
{
	if (!g_traceOpen)
		return;
	GuFileTraceWriteF(_T("=== shutdown ==="));
	try
	{
		// Принудительный Flush() не нужен и вреден (см. TraceWriteLineRaw): Close()
		// сам сбрасывает файловый кэш, а FlushFileBuffers на каждую строку тормозил.
		g_traceFile.Close();
	}
	catch (CFileException*)
	{
	}
	g_traceOpen = FALSE;
}

void GuFileTraceWriteF(LPCTSTR fmt, ...)
{
	if (!g_traceOpen || fmt == NULL)
		return;

	va_list args;
	va_start(args, fmt);
	CString body;
	body.FormatV(fmt, args);
	va_end(args);

	SYSTEMTIME st;
	GetLocalTime(&st);
	CString line;
	line.Format(
		_T("%02u:%02u:%02u.%03u  %s"),
		(unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond,
		(unsigned)st.wMilliseconds,
		(LPCTSTR)body);
	TraceWriteLineRaw(line);
}

#endif // GU_FILE_TRACE
