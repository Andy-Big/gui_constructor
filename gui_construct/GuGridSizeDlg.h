// GuGridSizeDlg.h : диалог «Размер сетки» (шаг сетки в пикселях).

#pragma once

#include "resource.h"

// Диалог ввода шага сетки. Значение проверяется на диапазон
// GuProject::kGridSizeMin..kGridSizeMax перед закрытием по OK.
class GuGridSizeDlg : public CDialogEx
{
public:
	// gridSize — текущий шаг сетки проекта (начальное значение поля).
	GuGridSizeDlg(UINT gridSize, CWnd* pParent = NULL);

	enum { IDD = IDD_GU_GRID_SIZE };

	UINT GetGridSize() const { return m_gridSize; }	// введённый шаг сетки, px

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual void OnOK();

	UINT m_gridSize;	// шаг сетки, px

	DECLARE_MESSAGE_MAP()
};
