// GuLcdUiFontParser.cpp : извлечение массивов width/data/height из исходников fnt*.

#include "stdafx.h"
#include "GuLcdUiFontParser.h"
#include "GuLcdUiFont.h"
#include "GuFileTrace.h"
#include <vector>
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")

#if GU_FILE_TRACE
// Только ASCII: иначе CString::Format ломается при UTF-8 исходниках без корректных L"" строк.
static void GuLcdUiParserTraceFail(LPCTSTR path, LPCTSTR stage)
{
	GuFileTraceWriteF(_T("[parser] FAIL stage=%s path=%s"), stage, path != NULL ? path : _T("?"));
}
#define GU_PARSER_FAIL(stage) \
	do { GuLcdUiParserTraceFail(absoluteSourcePath, _T(stage)); return FALSE; } while (0)
#else
#define GU_PARSER_FAIL(stage) return FALSE
#endif

namespace
{

// Пропустить пробелы и переводы строк.
static const char* SkipWs(const char* p)
{
	while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
		++p;
	return p;
}

// Пропустить //-комментарий до конца строки.
static const char* SkipLineComment(const char* p)
{
	if (p[0] == '/' && p[1] == '/')
	{
		p += 2;
		while (*p != 0 && *p != '\n')
			++p;
	}
	return p;
}

// Найти подстроку (без учёта регистра не требуется — эталон в нижнем регистре).
static const char* FindSubstr(const char* hay, const char* needle)
{
	if (hay == NULL || needle == NULL)
		return NULL;
	const size_t nlen = strlen(needle);
	if (nlen == 0)
		return hay;
	for (const char* p = hay; *p != 0; ++p)
	{
		if (strncmp(p, needle, nlen) == 0)
			return p;
	}
	return NULL;
}

// После маркера *_width[] = найти '{' и распарсить список uint16 до '}'.
static BOOL ParseUint16Array(const char* fileText, const char* marker, std::vector<UINT16>& outValues)
{
	outValues.clear();
	const char* pos = FindSubstr(fileText, marker);
	if (pos == NULL)
		return FALSE;
	const char* openBrace = strchr(pos, '{');
	if (openBrace == NULL)
		return FALSE;
	const char* p = openBrace + 1;

	while (*p != 0)
	{
		// В fnt* перед первым 0x.. часто идёт несколько строк // подряд — снимаем все.
		for (;;)
		{
			p = SkipWs(p);
			if (*p == 0)
				break;
			if (*p == '}')
				return !outValues.empty();
			if (p[0] == '/' && p[1] == '/')
				p = SkipLineComment(p);
			else
				break;
		}
		if (*p == 0)
			break;
		if (*p == '}')
			return !outValues.empty();

		char* endPtr = NULL;
		unsigned long v = strtoul(p, &endPtr, 0);
		if (endPtr == p)
			return FALSE;
		if (v > 0xFFFFUL)
			v = 0xFFFFUL;
		outValues.push_back((UINT16)v);
		p = endPtr;
		while (*p == ',' || *p == ' ' || *p == '\t')
			++p;
	}
	return FALSE;
}

static BOOL ParseUint8Array(const char* fileText, const char* marker, std::vector<UINT8>& outValues)
{
	outValues.clear();
	const char* pos = FindSubstr(fileText, marker);
	if (pos == NULL)
		return FALSE;
	const char* openBrace = strchr(pos, '{');
	if (openBrace == NULL)
		return FALSE;
	const char* p = openBrace + 1;

	while (*p != 0)
	{
		for (;;)
		{
			p = SkipWs(p);
			if (*p == 0)
				break;
			if (*p == '}')
				return !outValues.empty();
			if (p[0] == '/' && p[1] == '/')
				p = SkipLineComment(p);
			else
				break;
		}
		if (*p == 0)
			break;
		if (*p == '}')
			return !outValues.empty();

		char* endPtr = NULL;
		unsigned long v = strtoul(p, &endPtr, 0);
		if (endPtr == p)
			return FALSE;
		if (v > 0xFFUL)
			v = 0xFFUL;
		outValues.push_back((UINT8)v);
		p = endPtr;
		while (*p == ',' || *p == ' ' || *p == '\t')
			++p;
	}
	return FALSE;
}

// Из блока LCDUI_FONT font_fntNN = { width, data, height, symcount } — третье поле (height).
static BOOL ParseHeightFromFontStruct(const char* fileText, UINT8& outHeight)
{
	outHeight = 0;
	const char* pos = FindSubstr(fileText, "LCDUI_FONT font_");
	if (pos == NULL)
		return FALSE;
	const char* openBrace = strchr(pos, '{');
	if (openBrace == NULL)
		return FALSE;
	const char* p = openBrace + 1;
	int field = 0;
	while (*p != 0 && *p != '}')
	{
		p = SkipWs(p);
		p = SkipLineComment(p);
		if (*p == ',' )
		{
			++field;
			++p;
			continue;
		}
		if (field == 2)
		{
			char* endPtr = NULL;
			const unsigned long v = strtoul(p, &endPtr, 0);
			if (endPtr != p && v > 0 && v <= 255)
			{
				outHeight = (UINT8)v;
				return TRUE;
			}
			return FALSE;
		}
		while (*p != 0 && *p != ',' && *p != '}')
		{
			p = SkipLineComment(p);
			if (*p == '/' && p[1] == '/')
			{
				p = SkipLineComment(p);
				continue;
			}
			++p;
		}
		if (*p == ',')
		{
			++field;
			++p;
		}
	}
	return FALSE;
}

// Имена массивов: fnt14_width, fnt14_data (по имени файла).
static void BuildArrayMarkers(LPCTSTR absoluteSourcePath, CStringA& widthMarker, CStringA& dataMarker)
{
	widthMarker.Empty();
	dataMarker.Empty();
	const LPCTSTR fileName = PathFindFileName(absoluteSourcePath);
	if (fileName == NULL || fileName[0] == 0)
		return;
	CString stem = fileName;
	const int dot = stem.ReverseFind(_T('.'));
	if (dot >= 0)
		stem = stem.Left(dot);
	CStringA stemA(stem);
	widthMarker.Format("%s_width[]", (LPCSTR)stemA);
	dataMarker.Format("%s_data[]", (LPCSTR)stemA);
}

} // namespace

BOOL GuLcdUiFontParserLoadFile(LPCTSTR absoluteSourcePath, GuLcdUiFontBitmap& outBitmap)
{
	outBitmap.Clear();
	if (absoluteSourcePath == NULL || absoluteSourcePath[0] == 0)
		GU_PARSER_FAIL("empty_path");

	CFile file;
	if (!file.Open(absoluteSourcePath, CFile::modeRead | CFile::shareDenyNone | CFile::typeBinary))
		GU_PARSER_FAIL("open");
	const ULONGLONG fileLen = file.GetLength();
	if (fileLen == 0 || fileLen > 32 * 1024 * 1024)
		GU_PARSER_FAIL("file_size");

	std::vector<char> bytes;
	bytes.resize((size_t)fileLen + 1);
	UINT read = file.Read(bytes.data(), (UINT)fileLen);
	file.Close();
	if (read != fileLen)
		GU_PARSER_FAIL("read");

	bytes[read] = '\0';

	const char* text = bytes.data();

	CStringA widthMarker;
	CStringA dataMarker;
	BuildArrayMarkers(absoluteSourcePath, widthMarker, dataMarker);

	std::vector<UINT16> width;
	std::vector<UINT8> data;
	if (!ParseUint16Array(text, widthMarker, width))
	{
		GuFileTraceWriteF(
			_T("[parser] FAIL stage=width_array path=%s marker=%S"),
			absoluteSourcePath,
			(LPCSTR)widthMarker);
		return FALSE;
	}
	if (!ParseUint8Array(text, dataMarker, data))
	{
		GuFileTraceWriteF(
			_T("[parser] FAIL stage=data_array path=%s marker=%S"),
			absoluteSourcePath,
			(LPCSTR)dataMarker);
		return FALSE;
	}

	UINT8 height = 0;
	if (!ParseHeightFromFontStruct(text, height))
	{
		CString path = absoluteSourcePath;
		int dot = path.ReverseFind(_T('.'));
		int slash = max(path.ReverseFind(_T('\\')), path.ReverseFind(_T('/')));
		CString stem = path.Mid(slash + 1, dot - slash - 1);
		if (stem.GetLength() > 3 && _tcsnicmp(stem, _T("fnt"), 3) == 0)
			height = (UINT8)_ttoi(stem.Mid(3));
	}
	if (height == 0)
		GU_PARSER_FAIL("height");

	const UINT16 symCount = (UINT16)width.size();
#if GU_FILE_TRACE
	// Размеры запоминаем ДО Assign: он забирает векторы через swap, и после вызова
	// width/data уже пусты — журнал показывал бы widthN=0 dataBytes=0.
	const unsigned widthCount = (unsigned)width.size();
	const unsigned dataBytes = (unsigned)data.size();
#endif
	if (!outBitmap.Assign(width, data, height, symCount))
		GU_PARSER_FAIL("assign");
#if GU_FILE_TRACE
	GuFileTraceWriteF(
		_T("[parser] OK path=%s height=%u sym=%u widthN=%u dataBytes=%u"),
		absoluteSourcePath,
		(unsigned)height,
		(unsigned)symCount,
		widthCount,
		dataBytes);
#endif
	return TRUE;
}