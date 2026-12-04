// GuDisplaySettingsDlg.h : диалог «Параметры дисплея» (ширина/высота экрана проекта).

#pragma once

#include "resource.h"

// Диалог ввода размера дисплея. Значения проверяются на диапазон
// GuProject::kDisplaySizeMin..kDisplaySizeMax перед закрытием по OK.
class GuDisplaySettingsDlg : public CDialogEx
{
public:
	// width/height — текущие размеры дисплея проекта (начальные значения полей).
	GuDisplaySettingsDlg(UINT width, UINT height, CWnd* pParent = NULL);

	enum { IDD = IDD_GU_DISPLAY_SETTINGS };

	UINT GetDisplayWidth() const { return m_width; }	// введённая ширина, px
	UINT GetDisplayHeight() const { return m_height; }	// введённая высота, px

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual void OnOK();

	DECLARE_MESSAGE_MAP()

private:
	UINT m_width;	// ширина дисплея, px
	UINT m_height;	// высота дисплея, px
};
