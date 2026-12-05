// GuPropertyGridListProperty.cpp : открытие списка по клику на всю ячейку значения.

#include "stdafx.h"
#include "GuPropertyGridListProperty.h"

IMPLEMENT_DYNAMIC(CGuPropertyGridListProperty, CMFCPropertyGridProperty)

CGuPropertyGridListProperty::CGuPropertyGridListProperty(
	const CString& strName,
	const COleVariant& varValue,
	LPCTSTR lpszDescr)
	: CMFCPropertyGridProperty(strName, varValue, lpszDescr)
{
}

// Клик по значению: для списка/BOOL — сразу выпадающий список (как по кнопке ▼).
BOOL CGuPropertyGridListProperty::OnClickValue(UINT uiMsg, CPoint point)
{
	if (uiMsg == WM_LBUTTONDOWN && HasButton() && GetOptionCount() > 0)
	{
		OnClickButton(point);
		return TRUE;
	}
	return CMFCPropertyGridProperty::OnClickValue(uiMsg, point);
}