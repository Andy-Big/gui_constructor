#include "stdafx.h"
#include "GuDisplaySettingsDlg.h"
#include "model/GuProject.h"

GuDisplaySettingsDlg::GuDisplaySettingsDlg(UINT width, UINT height, CWnd* pParent)
	: CDialogEx(GuDisplaySettingsDlg::IDD, pParent)
	, m_width(width)
	, m_height(height)
{
}

void GuDisplaySettingsDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	CString w, h;
	if (!pDX->m_bSaveAndValidate)
	{
		w.Format(_T("%u"), m_width);
		h.Format(_T("%u"), m_height);
	}
	DDX_Text(pDX, IDC_GU_EDIT_WIDTH, w);
	DDX_Text(pDX, IDC_GU_EDIT_HEIGHT, h);
	if (pDX->m_bSaveAndValidate)
	{
		m_width = (UINT)_ttoi(w);
		m_height = (UINT)_ttoi(h);
	}
}

BOOL GuDisplaySettingsDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();
	return TRUE;
}

void GuDisplaySettingsDlg::OnOK()
{
	if (!UpdateData(TRUE))
		return;
	if (m_width < GuProject::kDisplaySizeMin || m_width > GuProject::kDisplaySizeMax ||
		m_height < GuProject::kDisplaySizeMin || m_height > GuProject::kDisplaySizeMax)
	{
		CString msg;
		msg.Format(_T("Размер дисплея: от %u до %u пикселей."),
			GuProject::kDisplaySizeMin, GuProject::kDisplaySizeMax);
		AfxMessageBox(msg, MB_ICONWARNING);
		return;
	}
	CDialogEx::OnOK();
}

BEGIN_MESSAGE_MAP(GuDisplaySettingsDlg, CDialogEx)
END_MESSAGE_MAP()