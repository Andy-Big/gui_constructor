// GuProjectSummaryDlg.h : диалог «Сводка по проекту» (оценка памяти МК).
//
// Показывает по разделам ОЗУ и ПЗУ, которые займёт generated-набор текущего
// проекта в микроконтроллере. Расчёт — GuComputeProjectMemory (export), без
// экспорта и без компиляции; ядро библиотеки tgui не учитывается.

#pragma once

#include "../resource.h"
#include "../export/GuProjectMemory.h"

// Модальный информационный диалог со сводкой памяти МК.
class GuProjectSummaryDlg : public CDialogEx
{
public:
	// summary — заранее посчитанная сводка; копируется в диалог для показа.
	// pParent — окно-владелец модального диалога (рамка главного окна).
	GuProjectSummaryDlg(const GuProjectMemorySummary& summary, CWnd* pParent = NULL);

	enum { IDD = IDD_GU_PROJECT_SUMMARY };

protected:
	// Заполнить статические поля значениями сводки и примечанием.
	virtual BOOL OnInitDialog();

	DECLARE_MESSAGE_MAP()

private:
	// Число байт с разделителями разрядов (например, "1 528") для правой колонки.
	// bytes — значение в байтах; возвращает строку для показа.
	static CString FormatBytes(size_t bytes);
	// Заполнить одну строку таблицы: подпись слева и два числа (ОЗУ/ПЗУ) справа.
	// labelId/ramId/flashId — id статических контролов строки;
	// label — подпись с количественными сведениями; usage — байты раздела.
	void SetRow(UINT labelId, UINT ramId, UINT flashId, const CString& label,
		const GuMemoryUsage& usage);
	// Заполнить все строки таблицы, итог и примечание.
	void FillSummary();

	GuProjectMemorySummary m_summary;	// отображаемая сводка (байты, 32-битный МК)
};
