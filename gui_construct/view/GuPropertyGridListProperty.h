// GuPropertyGridListProperty.h : свойство со списком — клик по всей ячейке значения открывает список.
//
// Базовый CMFCPropertyGridProperty открывает выпадающий список только по кнопке справа.

#pragma once

// Свойство с AddOption / VT_BOOL: клик в любом месте поля значения — ShowDropDown.
class CGuPropertyGridListProperty : public CMFCPropertyGridProperty
{
	DECLARE_DYNAMIC(CGuPropertyGridListProperty)

public:
	CGuPropertyGridListProperty(
		const CString& strName,
		const COleVariant& varValue,
		LPCTSTR lpszDescr = NULL);

	virtual BOOL OnClickValue(UINT uiMsg, CPoint point);
	virtual void OnCloseCombo();
	virtual CWnd* CreateInPlaceEdit(CRect rectEdit, BOOL& bDefaultFormat);

	// Показать выпадающий список (из ячейки значения или in-place edit).
	void OpenDropDownList();
};