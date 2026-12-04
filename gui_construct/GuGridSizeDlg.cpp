// GuGridSizeDlg.cpp : диалог шага сетки.

#include "stdafx.h"
#include "GuGridSizeDlg.h"
#include "model/GuProject.h"

// Конструктор: текущий шаг сетки как начальное значение поля.
GuGridSizeDlg::GuGridSizeDlg(UINT gridSize, CWnd* pParent)
	: CDialogEx(GuGridSizeDlg::IDD, pParent)
	, m_gridSize(gridSize)
{
}

// Обмен данными с полем ввода: в диалог — строка, из диалога — число.
void GuGridSizeDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	CString text;
	if (!pDX->m_bSaveAndValidate)
		text.Format(_T("%u"), m_gridSize);
	DDX_Text(pDX, IDC_GU_EDIT_GRID_SIZE, text);
	if (pDX->m_bSaveAndValidate)
		m_gridSize = (UINT)_ttoi(text);
}

// Проверить шаг сетки; при выходе за диапазон показываем предупреждение
// и оставляем диалог открытым.
void GuGridSizeDlg::OnOK()
{
	if (!UpdateData(TRUE))
		return;
	if (m_gridSize < GuProject::kGridSizeMin || m_gridSize > GuProject::kGridSizeMax)
	{
		CString msg;
		msg.Format(_T("Размер сетки: от %u до %u пикселей."),
			GuProject::kGridSizeMin, GuProject::kGridSizeMax);
		AfxMessageBox(msg, MB_ICONWARNING);
		return;
	}
	CDialogEx::OnOK();
}

BEGIN_MESSAGE_MAP(GuGridSizeDlg, CDialogEx)
END_MESSAGE_MAP()
