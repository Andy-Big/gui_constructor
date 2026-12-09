// GuExportWriter.h : построитель текста generated-файла (E5, plan_export.md).
//
// Требования к файлам прошивки: UTF-8 БЕЗ BOM и переводы строк CRLF (IAR/VS). Поэтому
// текст копится в CString (UTF-16), а при сохранении конвертируется в UTF-8 целиком.
// Запись атомарная: сначала <путь>.tmp, затем MoveFileEx с заменой существующего
// файла — при сбое на диске остаётся прежняя версия, а не половина новой.

#pragma once

class GuExportWriter
{
public:
	GuExportWriter();

	// Добавить строку и CRLF. Пустая строка даёт пустую строку файла.
	void Line(LPCTSTR text);
	// Добавить форматированную строку (как CString::Format) и CRLF.
	void Format(LPCTSTR format, ...);
	// Добавить пустую строку (то же, что Line(_T(""))).
	void Blank();

	// Текст, накопленный построителем (UTF-16, без финального перевода строки в конце
	// смысла не имеет: каждая Line уже добавила CRLF).
	const CString& GetText() const { return m_text; }
	// Число добавленных строк (для отчёта/диагностики).
	int GetLineCount() const { return m_lineCount; }

	// Записать накопленный текст в path атомарно: path.tmp + MoveFileEx.
	// path — полный путь в файловой системе.
	// outError — текст ошибки (путь и код) при FALSE.
	// Возвращает TRUE при успехе.
	BOOL SaveToFile(LPCTSTR path, CString& outError);

private:
	CString	m_text;			// накопленный текст (UTF-16)
	int		m_lineCount;	// число строк, добавленных через Line/Format
};
