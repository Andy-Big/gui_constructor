// GuProjectSummaryDlg.cpp : диалог «Сводка по проекту».

#include "stdafx.h"
#include "GuProjectSummaryDlg.h"

// Конструктор: сохраняем сводку для заполнения полей в OnInitDialog.
GuProjectSummaryDlg::GuProjectSummaryDlg(const GuProjectMemorySummary& summary, CWnd* pParent)
	: CDialogEx(GuProjectSummaryDlg::IDD, pParent)
	, m_summary(summary)
{
}

BEGIN_MESSAGE_MAP(GuProjectSummaryDlg, CDialogEx)
END_MESSAGE_MAP()

// Создать контролы по шаблону IDD_GU_PROJECT_SUMMARY и заполнить их значениями.
BOOL GuProjectSummaryDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();
	FillSummary();
	return TRUE;
}

// Число байт в виде строки с пробелами между разрядами (например, "1 528").
CString GuProjectSummaryDlg::FormatBytes(size_t bytes)
{
	CString digits;
	digits.Format(_T("%I64u"), (unsigned long long)bytes);
	CString out;
	for (int i = 0; i < digits.GetLength(); ++i)
	{
		if (i > 0 && ((digits.GetLength() - i) % 3) == 0)
			out += _T(' ');
		out += digits[i];
	}
	return out;
}

// Заполнить одну строку таблицы: подпись и два числа (ОЗУ/ПЗУ).
void GuProjectSummaryDlg::SetRow(UINT labelId, UINT ramId, UINT flashId,
	const CString& label, const GuMemoryUsage& usage)
{
	SetDlgItemText(labelId, label);
	SetDlgItemText(ramId, FormatBytes(usage.m_ramBytes));
	SetDlgItemText(flashId, FormatBytes(usage.m_flashBytes));
}

// Заполнить все строки таблицы, итог и примечание о методике оценки.
void GuProjectSummaryDlg::FillSummary()
{
	CString label;
	label.Format(_T("Шрифты (используется: %I64u)"),
		(unsigned long long)m_summary.m_fontCount);
	SetRow(IDC_GU_SUMMARY_FONTS_LABEL, IDC_GU_SUMMARY_FONTS_RAM,
		IDC_GU_SUMMARY_FONTS_FLASH, label, m_summary.m_fonts);

	label.Format(_T("Изображения (используется: %I64u)"),
		(unsigned long long)m_summary.m_imageCount);
	SetRow(IDC_GU_SUMMARY_IMAGES_LABEL, IDC_GU_SUMMARY_IMAGES_RAM,
		IDC_GU_SUMMARY_IMAGES_FLASH, label, m_summary.m_images);

	label.Format(_T("Декор и строки (примитивов: %I64u, строк: %I64u)"),
		(unsigned long long)m_summary.m_primitiveCount,
		(unsigned long long)m_summary.m_stringCount);
	SetRow(IDC_GU_SUMMARY_DECOR_LABEL, IDC_GU_SUMMARY_DECOR_RAM,
		IDC_GU_SUMMARY_DECOR_FLASH, label, m_summary.m_decor);

	label.Format(_T("Списки tgui_elements (экранов: %I64u, элементов: %I64u)"),
		(unsigned long long)m_summary.m_screenCount,
		(unsigned long long)m_summary.m_elementCount);
	SetRow(IDC_GU_SUMMARY_LISTS_LABEL, IDC_GU_SUMMARY_LISTS_RAM,
		IDC_GU_SUMMARY_LISTS_FLASH, label, m_summary.m_lists);

	label.Format(_T("Сгенерированный код, оценка (экранов: %I64u, элементов: %I64u)"),
		(unsigned long long)m_summary.m_screenCount,
		(unsigned long long)m_summary.m_elementCount);
	SetRow(IDC_GU_SUMMARY_CODE_LABEL, IDC_GU_SUMMARY_CODE_RAM,
		IDC_GU_SUMMARY_CODE_FLASH, label, m_summary.m_code);

	SetDlgItemText(IDC_GU_SUMMARY_TOTAL_RAM, FormatBytes(m_summary.GetTotalRam()));
	SetDlgItemText(IDC_GU_SUMMARY_TOTAL_FLASH, FormatBytes(m_summary.GetTotalFlash()));

	// Примечание: что входит в строки и что не учитывается в оценке.
	CString note;
	note = _T("ОЗУ: LCDUI_FONT (12 Б/шрифт), TG_SCREEN (36 Б/экран), TG_BUTTON (104 Б/элемент), ")
		_T("списки указателей (4 Б).\n")
		_T("ПЗУ: ширины и глифы шрифтов, cimg-изображения (const), декор (32 Б/примитив), ")
		_T("строки UTF-8, код; начальные значения инициализируемых массивов.\n")
		_T("Код — оценка по счётчикам проекта (калибровка IAR Debug): ядро tgui, ")
		_T("реализация *funcs.cpp, выравнивание и сжатие инициализации не учитываются.");
	if (m_summary.m_imageEstimateFails > 0)
	{
		CString warn;
		warn.Format(_T("\nВнимание: для %I64u изображений cimg не построен — учтён размер исходного файла."),
			(unsigned long long)m_summary.m_imageEstimateFails);
		note += warn;
	}
	SetDlgItemText(IDC_GU_SUMMARY_NOTE, note);
}
