// GuFileTrace.cpp : реализация файлового журнала (только при GU_FILE_TRACE).

#include "stdafx.h"
#include "GuFileTrace.h"
#include "GuProjectPath.h"
#include "GuLcdUiFontParser.h"
#include "GuLcdUiFont.h"

#if GU_FILE_TRACE

namespace
{
CStdioFile g_traceFile;
BOOL g_traceOpen = FALSE;
CCriticalSection g_traceLock;

// Записать одну строку (без перевода строки в конце — добавляем сами).
static void TraceWriteLineRaw(const CString& line)
{
	if (!g_traceOpen)
		return;
	CSingleLock lock(&g_traceLock, TRUE);
	try
	{
		g_traceFile.WriteString(line);
		g_traceFile.WriteString(_T("\r\n"));
		g_traceFile.Flush();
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
		if (!g_traceFile.Open(logPath, CFile::modeCreate | CFile::modeWrite | CFile::typeText))
			return;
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
	GuFileTraceFontParserSmokeTest();
}

void GuFileTraceFontParserSmokeTest()
{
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
	GuLcdUiFontBitmap bm;
	const BOOL ok = GuLcdUiFontParserLoadFile(full, bm);
	GuFileTraceWriteF(
		_T("[smoke] fnt14 ok=%d loaded=%d height=%u"),
		(int)ok,
		(int)bm.IsLoaded(),
		(unsigned)bm.GetHeight());
}

void GuFileTraceShutdown()
{
	if (!g_traceOpen)
		return;
	GuFileTraceWriteF(_T("=== shutdown ==="));
	try
	{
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