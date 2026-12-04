#pragma once

#include "resource.h"

class GuDisplaySettingsDlg : public CDialogEx
{
public:
	GuDisplaySettingsDlg(UINT width, UINT height, CWnd* pParent = NULL);

	enum { IDD = IDD_GU_DISPLAY_SETTINGS };

	UINT GetDisplayWidth() const { return m_width; }
	UINT GetDisplayHeight() const { return m_height; }

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual void OnOK();

	DECLARE_MESSAGE_MAP()

private:
	UINT m_width;
	UINT m_height;
};