// GuExportResultDlg.h : диалог результата экспорта проекта.
//
// Показывает итог экспорта (счётчики, ошибки, предупреждения, список файлов)
// в прокручиваемой области: окно имеет фиксированный размер, а длинный отчёт
// прокручивается вертикальной полосой, не увеличивая диалог за пределы экрана.

#pragma once

#include "../resource.h"

// Модальный информационный диалог с прокручиваемым текстом отчёта.
class GuExportResultDlg : public CDialogEx
{
public:
	// text — готовый текст отчёта (строки разделяются '\n' или "\r\n");
	// pParent — окно-владелец модального диалога (рамка главного окна).
	GuExportResultDlg(const CString& text, CWnd* pParent = NULL);

	enum { IDD = IDD_GU_EXPORT_RESULT };

protected:
	// Поместить текст отчёта в поле только для чтения (прокрутка — штатная).
	virtual BOOL OnInitDialog();

	DECLARE_MESSAGE_MAP()

private:
	// Привести переводы строк к CRLF: многострочный EDIT показывает строки
	// только с парами CRLF, одиночный '\n' склеивает отчёт в одну строку.
	// text — исходный текст отчёта; возвращает текст с CRLF.
	static CString NormalizeLineBreaks(const CString& text);

	CString m_text;	// текст отчёта в виде для многострочного поля (CRLF)
};
