// GuPropertyGridColorProperty.cpp : свойство-цвет с диалогом S/V + оттенок.

#include "stdafx.h"
#include "GuPropertyGridColorProperty.h"
#include "GuColorPickerDlg.h"
#include "../model/GuRgb565.h"

IMPLEMENT_DYNAMIC(CGuPropertyGridColorProperty, CMFCPropertyGridColorProperty)

// Конструктор: RGB565 модели раскрывается в COLORREF — в этом виде цвет
// показывают диалог и сама строка property grid.
CGuPropertyGridColorProperty::CGuPropertyGridColorProperty(const CString& name,
	UINT16 rgb565, DWORD_PTR dwData, LPCTSTR desc)
	: CMFCPropertyGridColorProperty(name, GuRgb565ToColorRef(rgb565), NULL, desc, dwData)
{
}

// Клик по кнопке строки: вместо палитры MFC открываем свой диалог.
void CGuPropertyGridColorProperty::OnClickButton(CPoint /*point*/)
{
	if (m_pWndList == NULL)
		return;

	CGuColorPickerDlg dlg(GetColor(), m_pWndList);
	if (dlg.DoModal() == IDOK)
	{
		SetColor(dlg.GetColor());
		// То же уведомление, которое грид посылает после правки значения:
		// панель получит AFX_WM_PROPERTY_CHANGED и запишет цвет в модель.
		// При клике по кнопке грид может повторить уведомление сам (сверяет
		// FormatProperty) — повтор безвреден: цвет записывается тот же.
		m_pWndList->OnPropertyChanged(this);
	}

	// Возвращаем фокус списку: диалог модальный, и без этого клавиатура после
	// закрытия осталась бы «потерянной» до следующего клика по гриду.
	m_pWndList->SetFocus();
}

// Клик по значению: открываем тот же диалог, что и по кнопке. Иначе первый
// клик давал бы узкий masked-edit для ввода цвета по маске, а диалог с полем
// HTML всё равно умеет и ввод, и выбор мышью.
BOOL CGuPropertyGridColorProperty::OnClickValue(UINT uiMsg, CPoint point)
{
	if (uiMsg == WM_LBUTTONDOWN && m_bEnabled)
	{
		OnClickButton(point);
		// Грид открывает in-place edit ДО вызова OnClickValue: без закрытия
		// masked-edit остался бы висеть в строке после модального диалога
		// (тот же приём, что OnCloseCombo у CGuPropertyGridListProperty).
		if (m_pWndList != NULL && m_bInPlaceEdit)
			m_pWndList->EndEditItem(FALSE);
		return TRUE;
	}
	return CMFCPropertyGridColorProperty::OnClickValue(uiMsg, point);
}
