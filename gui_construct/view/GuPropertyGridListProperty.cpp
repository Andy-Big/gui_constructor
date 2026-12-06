// GuPropertyGridListProperty.cpp : открытие списка по клику на всю ячейку значения.
//
// После выбора пункта MFC оставляет in-place edit активным: повторный клик
// уходит в CEdit, а не в OnClickValue. Закрытие комбобокса завершает edit;
// read-only in-place по LMB снова открывает список.

#include "stdafx.h"
#include "GuPropertyGridListProperty.h"

IMPLEMENT_DYNAMIC(CGuPropertyGridListProperty, CMFCPropertyGridProperty)

// In-place CEdit для list-свойства: клик по read-only полю = выпадающий список.
class CGuPropGridInPlaceEdit : public CEdit
{
public:
	CGuPropGridInPlaceEdit()
		: m_pOwnerProp(NULL)
	{
	}

	CGuPropertyGridListProperty* m_pOwnerProp;

protected:
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);

	DECLARE_MESSAGE_MAP()
};

BEGIN_MESSAGE_MAP(CGuPropGridInPlaceEdit, CEdit)
	ON_WM_LBUTTONDOWN()
END_MESSAGE_MAP()

void CGuPropGridInPlaceEdit::OnLButtonDown(UINT nFlags, CPoint point)
{
	if (m_pOwnerProp != NULL && m_pOwnerProp->GetOptionCount() > 0)
	{
		m_pOwnerProp->OpenDropDownList();
		return;
	}
	CEdit::OnLButtonDown(nFlags, point);
}

CGuPropertyGridListProperty::CGuPropertyGridListProperty(
	const CString& strName,
	const COleVariant& varValue,
	LPCTSTR lpszDescr)
	: CMFCPropertyGridProperty(strName, varValue, lpszDescr)
{
}

// Создать read-only edit с перехватом LMB (см. CGuPropGridInPlaceEdit).
CWnd* CGuPropertyGridListProperty::CreateInPlaceEdit(CRect rectEdit, BOOL& bDefaultFormat)
{
	CGuPropGridInPlaceEdit* pEdit = new CGuPropGridInPlaceEdit();
	pEdit->m_pOwnerProp = this;

	DWORD dwStyle = WS_VISIBLE | WS_CHILD | ES_AUTOHSCROLL | ES_LEFT;
	if (!m_bAllowEdit)
		dwStyle |= ES_READONLY;

	if (!pEdit->Create(dwStyle, rectEdit, m_pWndList, AFX_PROPLIST_ID_INPLACE))
	{
		delete pEdit;
		return NULL;
	}

	bDefaultFormat = TRUE;
	return pEdit;
}

// Раскрыть список: нужен активный m_pWndCombo (после OnEdit).
void CGuPropertyGridListProperty::OpenDropDownList()
{
	if (m_pWndCombo != NULL && ::IsWindow(m_pWndCombo->GetSafeHwnd()))
	{
		OnClickButton(CPoint(-1, -1));
		return;
	}
	if (m_pWndList != NULL)
	{
		m_pWndList->EditItem(this, NULL);
		if (m_pWndCombo != NULL)
			OnClickButton(CPoint(-1, -1));
	}
}

// Клик по значению вне режима in-place (первая активация строки).
BOOL CGuPropertyGridListProperty::OnClickValue(UINT uiMsg, CPoint point)
{
	if (uiMsg == WM_LBUTTONDOWN && GetOptionCount() > 0)
	{
		OpenDropDownList();
		return TRUE;
	}
	return CMFCPropertyGridProperty::OnClickValue(uiMsg, point);
}

// После закрытия списка выйти из in-place edit — иначе повторное открытие ломается.
void CGuPropertyGridListProperty::OnCloseCombo()
{
	CMFCPropertyGridProperty::OnCloseCombo();

	if (m_pWndList != NULL && m_bInPlaceEdit)
		m_pWndList->EndEditItem(FALSE);
}