#pragma once

#include "resource.h"

class GuGridSizeDlg : public CDialogEx
{
public:
	GuGridSizeDlg(UINT gridSize, CWnd* pParent = NULL);

	enum { IDD = IDD_GU_GRID_SIZE };

	UINT GetGridSize() const { return m_gridSize; }

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual void OnOK();

	UINT m_gridSize;

	DECLARE_MESSAGE_MAP()
};