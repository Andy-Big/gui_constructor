// GuLcdUiFontParser.cpp : разбор объявления LCDUI_FONT font_* и массивов глифов.
//
// Разбор намеренно текстовый (компилятор не нужен) и не зависит от имени файла:
//  1) комментарии вырезаются с сохранением переводов строк (в fnt*.cpp внутри
//     массивов есть комментарии с цифрами и кавычками, их нельзя принимать за код);
//  2) ищется объявление структуры: `LCDUI_FONT <идентификатор font_*>` + `= { ... }`;
//     `typedef ... LCDUI_FONT;` и `extern LCDUI_FONT font_*;` пропускаются;
//  3) инициализатор режется на поля по запятым верхнего уровня (запятые внутри
//     `sizeof(...)`, приведений типа и вложенных скобок не считаются разделителями);
//  4) имена массивов ширины и данных — последний идентификатор в 1-м и 2-м полях
//     (поле может быть с приведением: `(uint16_t*)fnt48num1_lcd_width`);
//  5) height — целое число: поле 3, если оно записано литералом, иначе единственный
//     литерал инициализатора (поле symCount записано через sizeof — это не литерал);
//  6) массивы ищутся по именам-идентификаторам, а не по стему файла.

#include "stdafx.h"
#include "GuLcdUiFontParser.h"
#include "GuFileTrace.h"
#include <vector>
#include <string>

namespace
{

// Предел размера исходника шрифта, байт: шрифт с глифами — десятки-сотни КБ,
// 64 МБ отсекают ошибочно выбранные огромные файлы до выделения памяти.
static const ULONGLONG kMaxFontSourceBytes = 64ull * 1024ull * 1024ull;

// Предел числа символов в таблице ширин (поле symCount устройства — uint16_t).
static const size_t kMaxSymCount = 0xFFFF;

// --- Лексические примитивы -------------------------------------------------

// Символ может начинать идентификатор C: буква или '_'.
static BOOL IsIdentStartChar(char c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

// Символ может продолжать идентификатор C: буква, цифра или '_'.
static BOOL IsIdentChar(char c)
{
	return IsIdentStartChar(c) || (c >= '0' && c <= '9');
}

// Пропустить пробельные символы (пробел, табуляция, переводы строк).
static void SkipSpace(const char*& p)
{
	while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
		++p;
}

// Проверить, что найденный токен не является частью другого идентификатора
// (например, "fnt14_width" внутри "afnt14_width").
static BOOL IsWholeToken(const char* textBegin, const char* at, size_t len)
{
	if (at != textBegin && IsIdentChar(at[-1]))
		return FALSE;
	if (IsIdentChar(at[len]))
		return FALSE;
	return TRUE;
}

// Удалить комментарии и содержимое строковых/символьных литералов.
//
// Почему не просто «вырезать // до конца строки»: в fnt*.cpp комментарии содержат
// кавычки и цифры (`// ""-34" width 6`), а в data-массивах — целые «картинки» глифов.
// Замена на пробелы сохраняет смещения, а переводы строк оставляются как есть.
// Параметры: src — исходный текст (с завершающим '\0'); out — результат.
static void StripComments(const std::vector<char>& src, std::vector<char>& out)
{
	out.assign(src.size(), ' ');
	enum State { stCode, stLineComment, stBlockComment, stString, stChar };
	State state = stCode;
	for (size_t i = 0; i < src.size(); ++i)
	{
		const char c = src[i];
		const char next = (i + 1 < src.size()) ? src[i + 1] : 0;
		switch (state)
		{
		case stCode:
			if (c == '/' && next == '/')
			{
				state = stLineComment;
				out[i] = ' ';
				continue;
			}
			if (c == '/' && next == '*')
			{
				state = stBlockComment;
				out[i] = ' ';
				continue;
			}
			if (c == '"')
			{
				state = stString;
				out[i] = ' ';
				continue;
			}
			if (c == '\'')
			{
				state = stChar;
				out[i] = ' ';
				continue;
			}
			out[i] = c;
			break;
		case stLineComment:
			if (c == '\n')
			{
				state = stCode;
				out[i] = '\n';
			}
			break;
		case stBlockComment:
			if (c == '*' && next == '/')
			{
				state = stCode;
				++i;	// съесть '/'
				continue;
			}
			if (c == '\n')
				out[i] = '\n';
			break;
		case stString:
			if (c == '\\' && next != 0)
			{
				++i;	// экранированный символ строки
				continue;
			}
			if (c == '"')
				state = stCode;
			break;
		case stChar:
			if (c == '\\' && next != 0)
			{
				++i;
				continue;
			}
			if (c == '\'')
				state = stCode;
			break;
		}
	}
	if (!out.empty())
		out.back() = '\0';
}

// --- Разбор инициализатора ------------------------------------------------

// Поле инициализатора в виде строки без пробелов по краям.
static std::string TrimField(const char* begin, const char* end)
{
	while (begin < end && (*begin == ' ' || *begin == '\t' || *begin == '\r' || *begin == '\n'))
		++begin;
	while (end > begin && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
		--end;
	return std::string(begin, end);
}

// Проверить, что поле — чистое целое число C (десятичное или 0x..), с суффиксом u/U/l/L.
// outValue — значение; TRUE — поле является литералом.
static BOOL ParsePureInteger(const std::string& field, unsigned long& outValue)
{
	outValue = 0;
	if (field.empty())
		return FALSE;
	size_t begin = 0;
	// Ведущий унарный '+'/'-' не ожидается (высота/размер — положительные).
	if (field[begin] == '+' || field[begin] == '-')
		return FALSE;

	int base = 10;
	size_t digitsBegin = begin;
	if (field.size() >= 2 && field[0] == '0' && (field[1] == 'x' || field[1] == 'X'))
	{
		base = 16;
		digitsBegin = 2;
	}
	size_t digitsEnd = field.size();
	// Суффиксы типа: 14U, 14UL, 0x0Eul.
	while (digitsEnd > digitsBegin)
	{
		const char c = field[digitsEnd - 1];
		if (c == 'u' || c == 'U' || c == 'l' || c == 'L')
			--digitsEnd;
		else
			break;
	}
	if (digitsEnd <= digitsBegin)
		return FALSE;

	// Все символы между началом цифр и суффиксом — допустимые цифры.
	for (size_t i = digitsBegin; i < digitsEnd; ++i)
	{
		const char c = field[i];
		const BOOL digit = (base == 16)
			? ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))
			: (c >= '0' && c <= '9');
		if (!digit)
			return FALSE;
	}

	const std::string digits = field.substr(digitsBegin, digitsEnd - digitsBegin);
	char* endPtr = NULL;
	outValue = strtoul(digits.c_str(), &endPtr, base);
	return endPtr != NULL && *endPtr == 0;
}

// Последний идентификатор поля (`(uint16_t*)name` → name, `name` → name).
// Возвращает пустую строку, если идентификаторов нет.
static std::string LastIdentifier(const std::string& field)
{
	std::string last;
	const size_t n = field.size();
	for (size_t i = 0; i < n; )
	{
		if (!IsIdentStartChar(field[i]))
		{
			++i;
			continue;
		}
		size_t j = i + 1;
		while (j < n && IsIdentChar(field[j]))
			++j;
		last.assign(field, i, j - i);
		i = j;
	}
	return last;
}

// Разрезать инициализатор { ... } на поля по запятым верхнего уровня.
// begin — первый символ после '{'; end — указатель на закрывающую '}'.
// Возвращает FALSE, если скобки не сбалансированы.
static BOOL SplitInitializerFields(const char* begin, const char* end,
	std::vector<std::string>& outFields)
{
	outFields.clear();
	int parenDepth = 0;
	int braceDepth = 0;
	const char* fieldBegin = begin;
	for (const char* p = begin; p < end; ++p)
	{
		const char c = *p;
		if (c == '(')
			++parenDepth;
		else if (c == ')')
		{
			if (parenDepth > 0)
				--parenDepth;
		}
		else if (c == '{')
			++braceDepth;
		else if (c == '}')
		{
			if (braceDepth > 0)
				--braceDepth;
		}
		else if (c == ',' && parenDepth == 0 && braceDepth == 0)
		{
			outFields.push_back(TrimField(fieldBegin, p));
			fieldBegin = p + 1;
		}
	}
	outFields.push_back(TrimField(fieldBegin, end));
	return TRUE;
}

// --- Разбор массивов ------------------------------------------------------

// Найти объявление массива `name[] = { ... }` и собрать его числовые значения.
// name — имя массива-идентификатора (из инициализатора структуры).
// outValues — значения (0..0xFFFFFFFF; диапазон проверяет вызывающий).
// Возвращает FALSE, если объявление с инициализатором не найдено.
static BOOL FindArrayValues(const char* text, const char* name,
	std::vector<unsigned long>& outValues)
{
	outValues.clear();
	if (name == NULL || name[0] == 0)
		return FALSE;
	const size_t nameLen = strlen(name);

	const char* p = text;
	while ((p = strstr(p, name)) != NULL)
	{
		const char* afterName = p + nameLen;
		const BOOL whole = IsWholeToken(text, p, nameLen);
		p = afterName;	// следующий поиск — за найденным именем
		if (!whole)
			continue;

		const char* q = afterName;
		SkipSpace(q);
		if (*q != '[')
			continue;	// не массив (например, параметр/поле)
		const char* rb = strchr(q, ']');
		if (rb == NULL)
			return FALSE;
		q = rb + 1;
		SkipSpace(q);
		if (*q != '=')
			continue;	// прототип/extern без инициализатора
		++q;
		SkipSpace(q);
		if (*q != '{')
			continue;
		++q;

		// Значения до закрывающей '}' (вложенных скобок в этих массивах нет,
		// но приведение типа `(uint16_t)0x8000` допускаем).
		for (;;)
		{
			SkipSpace(q);
			if (*q == 0)
				return FALSE;
			if (*q == '}')
				return !outValues.empty();
			if (*q == ',')
			{
				++q;
				continue;
			}
			if (*q == '(')
			{
				// Пропустить приведение типа целиком.
				const char* rp = strchr(q, ')');
				if (rp == NULL)
					return FALSE;
				q = rp + 1;
				continue;
			}
			char* endPtr = NULL;
			const unsigned long value = strtoul(q, &endPtr, 0);
			if (endPtr == q)
				return FALSE;	// не число и не скобка — файл не тот
			outValues.push_back(value);
			q = endPtr;
		}
	}
	return FALSE;
}

// --- Проверки результата ---------------------------------------------------

// Ожидаемая длина data-массива: сумма ceil(width*height/8) по глифам.
// Записи со старшим битом 0x8000 — синонимы: своих байтов не занимают
// (их биты берутся у глифа-цели, как в LcdILI9341::_getCharData).
static size_t ExpectedDataBytes(const std::vector<UINT16>& width, UINT8 height)
{
	size_t total = 0;
	for (size_t i = 0; i < width.size(); ++i)
	{
		const UINT16 w = width[i];
		if (w & 0x8000)
			continue;
		const size_t bits = (size_t)w * (size_t)height;
		total += (bits + 7u) / 8u;
	}
	return total;
}

// Записать причину отказа в errorText (если он передан) и в журнал.
static BOOL FailParse(LPCTSTR path, LPCTSTR reason, CString* errorText)
{
	if (errorText != NULL)
	{
		errorText->Format(_T("Файл «%s»: %s"), path != NULL ? path : _T("?"), reason);
	}
	GuFileTraceWriteF(_T("[fontparser] FAIL reason=%s path=%s"),
		reason != NULL ? reason : _T("?"), path != NULL ? path : _T("?"));
	return FALSE;
}

} // namespace

BOOL GuLcdUiFontParserLoadFile(LPCTSTR absoluteSourcePath, GuFontSourceData& outData,
	CString* errorText)
{
	outData.m_name.Empty();
	outData.m_bitmap.Clear();
	if (errorText != NULL)
		errorText->Empty();
	if (absoluteSourcePath == NULL || absoluteSourcePath[0] == 0)
		return FailParse(absoluteSourcePath, _T("пустой путь"), errorText);

	// 1) Файл целиком в память (бинарно: исходники могут быть в UTF-8 с BOM).
	CFile file;
	if (!file.Open(absoluteSourcePath,
		CFile::modeRead | CFile::shareDenyNone | CFile::typeBinary))
		return FailParse(absoluteSourcePath, _T("не удалось открыть файл"), errorText);
	const ULONGLONG fileLen = file.GetLength();
	if (fileLen == 0 || fileLen > kMaxFontSourceBytes)
	{
		file.Close();
		return FailParse(absoluteSourcePath, _T("файл пустой или слишком большой"), errorText);
	}
	std::vector<char> raw;
	raw.resize((size_t)fileLen + 1);
	const UINT read = file.Read(&raw[0], (UINT)fileLen);
	file.Close();
	if (read != fileLen)
		return FailParse(absoluteSourcePath, _T("не удалось прочитать файл"), errorText);
	raw[(size_t)read] = '\0';

	// 2) Комментарии и строки — в пробелы (см. комментарий к StripComments).
	std::vector<char> clean;
	StripComments(raw, clean);
	const char* text = &clean[0];

	// 3) Объявление структуры шрифта.
	const char* structNameBegin = NULL;
	const char* structNameEnd = NULL;
	const char* braceOpen = NULL;
	const char* braceClose = NULL;

	const char* scan = text;
	for (;;)
	{
		scan = strstr(scan, "LCDUI_FONT");
		if (scan == NULL)
			break;
		const char* tokenAt = scan;
		scan = tokenAt + strlen("LCDUI_FONT");
		if (!IsWholeToken(text, tokenAt, strlen("LCDUI_FONT")))
			continue;
		const char* q = scan;
		SkipSpace(q);
		// `typedef struct { ... } LCDUI_FONT;` и `;`/`,`/`)` — не объявление переменной.
		if (!IsIdentStartChar(*q))
			continue;
		const char* nameBegin = q;
		while (IsIdentChar(*q))
			++q;
		const char* nameEnd = q;
		// Имя ресурса строго `font_*` (в исходниках прошивки других LCDUI_FONT нет).
		if ((size_t)(nameEnd - nameBegin) <= 5
			|| _strnicmp(nameBegin, "font_", 5) != 0)
			continue;
		SkipSpace(q);
		if (*q != '=')
			continue;	// `extern LCDUI_FONT font_x;` — без инициализатора
		++q;
		SkipSpace(q);
		if (*q != '{')
			continue;
		// Найдено объявление: ищем парную закрывающую скобку.
		const char* close = q + 1;
		int depth = 1;
		while (*close != 0 && depth > 0)
		{
			if (*close == '{')
				++depth;
			else if (*close == '}')
				--depth;
			if (depth == 0)
				break;
			++close;
		}
		if (*close != '}')
			return FailParse(absoluteSourcePath, _T("не закрыт инициализатор LCDUI_FONT"), errorText);
		structNameBegin = nameBegin;
		structNameEnd = nameEnd;
		braceOpen = q + 1;
		braceClose = close;
		break;
	}
	if (structNameBegin == NULL)
	{
		return FailParse(absoluteSourcePath,
			_T("нет объявления LCDUI_FONT font_<name> = { ... }"), errorText);
	}

	// 4) Поля инициализатора.
	std::vector<std::string> fields;
	SplitInitializerFields(braceOpen, braceClose, fields);
	if (fields.size() < 3)
		return FailParse(absoluteSourcePath, _T("в инициализаторе меньше трёх полей"), errorText);

	const std::string widthArrayName = LastIdentifier(fields[0]);
	const std::string dataArrayName = LastIdentifier(fields[1]);
	if (widthArrayName.empty() || dataArrayName.empty())
		return FailParse(absoluteSourcePath, _T("не удалось определить имена массивов шрифта"), errorText);

	// 5) height: поле 3, если это литерал; иначе единственный литерал инициализатора.
	unsigned long heightValue = 0;
	BOOL heightFound = FALSE;
	if (fields.size() > 2 && ParsePureInteger(fields[2], heightValue))
		heightFound = TRUE;
	else
	{
		int literalCount = 0;
		unsigned long singleValue = 0;
		for (size_t i = 0; i < fields.size(); ++i)
		{
			unsigned long v = 0;
			if (ParsePureInteger(fields[i], v))
			{
				++literalCount;
				singleValue = v;
			}
		}
		if (literalCount == 1)
		{
			heightValue = singleValue;
			heightFound = TRUE;
		}
	}
	if (!heightFound || heightValue == 0 || heightValue > 255)
		return FailParse(absoluteSourcePath, _T("не удалось однозначно определить height"), errorText);

	// 6) Массивы по именам из инициализатора.
	std::vector<unsigned long> widthRaw;
	std::vector<unsigned long> dataRaw;
	if (!FindArrayValues(text, widthArrayName.c_str(), widthRaw))
	{
		CString reason;
		reason.Format(_T("не найден массив ширины «%S»"), widthArrayName.c_str());
		return FailParse(absoluteSourcePath, reason, errorText);
	}
	if (!FindArrayValues(text, dataArrayName.c_str(), dataRaw))
	{
		CString reason;
		reason.Format(_T("не найден массив данных «%S»"), dataArrayName.c_str());
		return FailParse(absoluteSourcePath, reason, errorText);
	}
	if (widthRaw.size() > kMaxSymCount)
		return FailParse(absoluteSourcePath, _T("слишком много символов в таблице ширин"), errorText);

	// 7) Проверки диапазонов и инварианта «данных не меньше, чем требует таблица ширин».
	// Требование «не меньше» защищает отрисовку глифов (DrawGlyph читает
	// ceil(w*h/8) байт по указателю из GetCharData) от чтения за концом массива.
	std::vector<UINT16> width;
	width.reserve(widthRaw.size());
	for (size_t i = 0; i < widthRaw.size(); ++i)
	{
		if (widthRaw[i] > 0xFFFFul)
			return FailParse(absoluteSourcePath, _T("ширина символа больше 0xFFFF"), errorText);
		width.push_back((UINT16)widthRaw[i]);
	}
	std::vector<UINT8> data;
	data.reserve(dataRaw.size());
	for (size_t i = 0; i < dataRaw.size(); ++i)
	{
		if (dataRaw[i] > 0xFFul)
			return FailParse(absoluteSourcePath, _T("значение глифа больше 0xFF"), errorText);
		data.push_back((UINT8)dataRaw[i]);
	}

	const UINT8 height = (UINT8)heightValue;
	const size_t expectedBytes = ExpectedDataBytes(width, height);
	if (data.size() < expectedBytes)
	{
		CString reason;
		reason.Format(
			_T("массив данных короче таблицы ширин (%u байт при ожидаемых %u)"),
			(unsigned)data.size(), (unsigned)expectedBytes);
		return FailParse(absoluteSourcePath, reason, errorText);
	}

	// 8) Число символов: поле 4, если записано литералом (обычно sizeof — не литерал),
	// но не больше фактической таблицы ширин (иначе LookupSymbolIndex вышел бы за неё).
	size_t symCount = width.size();
	if (fields.size() > 3)
	{
		unsigned long symValue = 0;
		if (ParsePureInteger(fields[3], symValue) && symValue > 0 && symValue <= width.size())
			symCount = (size_t)symValue;
	}

	// 9) Имя ресурса — имя структуры в нижнем регистре (единственный идентификатор).
	CStringA structName;
	structName.SetString(structNameBegin, (int)(structNameEnd - structNameBegin));
	structName.MakeLower();

	if (!outData.m_bitmap.Assign(width, data, height, (UINT16)symCount))
		return FailParse(absoluteSourcePath, _T("не удалось собрать растр шрифта"), errorText);
	outData.m_name = CString(structName);

	GuFileTraceWriteF(
		_T("[fontparser] OK name=%s height=%u sym=%u dataBytes=%u path=%s"),
		(LPCTSTR)outData.m_name, (unsigned)height, (unsigned)symCount,
		(unsigned)data.size(), absoluteSourcePath);
	return TRUE;
}
