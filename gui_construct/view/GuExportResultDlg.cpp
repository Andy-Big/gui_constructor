// GuExportResultDlg.cpp : диалог результата экспорта проекта.

#include "stdafx.h"
#include "GuExportResultDlg.h"

// Конструктор: сохраняем отчёт и нормализуем переводы строк заранее, чтобы
// OnInitDialog только записал готовый текст в поле.
GuExportResultDlg::GuExportResultDlg(const CString& text, CWnd* pParent)
	: CDialogEx(GuExportResultDlg::IDD, pParent)
	, m_text(NormalizeLineBreaks(text))
{
}

BEGIN_MESSAGE_MAP(GuExportResultDlg, CDialogEx)
END_MESSAGE_MAP()

// Привести переводы строк к CRLF. Стандартный многострочный EDIT понимает
// только "\r\n"; одиночные '\n' из CString.Format склеили бы весь отчёт в одну
// строку. Сначала сводим все варианты к '\n', затем разворачиваем в "\r\n".
// text — исходный текст отчёта; возвращает текст с парами CRLF.
CString GuExportResultDlg::NormalizeLineBreaks(const CString& text)
{
	CString out(text);
	out.Replace(_T("\r\n"), _T("\n"));
	out.Replace(_T("\r"), _T("\n"));
	out.Replace(_T("\n"), _T("\r\n"));
	return out;
}

// Создать контролы по шаблону IDD_GU_EXPORT_RESULT и заполнить поле отчётом.
BOOL GuExportResultDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();
	SetDlgItemText(IDC_GU_EXPORT_RESULT_TEXT, m_text);

	// Показываем начало отчёта: при заполнении поле может оставить курсор в
	// конце, а итог и ошибки находятся в начале текста.
	CEdit* pEdit = static_cast<CEdit*>(GetDlgItem(IDC_GU_EXPORT_RESULT_TEXT));
	if (pEdit != NULL)
		pEdit->SetSel(0, 0);
	return TRUE;
}
