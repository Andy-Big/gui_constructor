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
	// Штатный цвет-контрол рисует справа кнопку-стрелку и открывает диалог по
	// любому месту значения. Нам нужна одна точка входа — квадратик цвета слева
	// от текста: кнопку убирает HasButton() = FALSE (см. заголовок), а текст
	// значения остаётся обычным полем ввода.
}

// Прямоугольник квадратика цвета: ячейка значения начинается после колонки
// имён, квадратик занимает её левую часть шириной в высоту строки — ровно так
// его рисует CMFCPropertyGridColorProperty::OnDrawValue.
CRect CGuPropertyGridColorProperty::GetSwatchRect() const
{
	CRect rectSwatch(0, 0, 0, 0);
	if (m_pWndList == NULL)
		return rectSwatch;

	rectSwatch = m_Rect;
	rectSwatch.left = m_pWndList->GetListRect().left + m_pWndList->GetPropertyColumnWidth();
	rectSwatch.right = rectSwatch.left + m_Rect.Height();
	return rectSwatch;
}

// Клик пришёлся на квадратик цвета (координаты — клиентские property grid).
// По высоте берётся вся строка: клик мимо строки в OnClickValue и не попадёт.
BOOL CGuPropertyGridColorProperty::IsSwatchPoint(CPoint point) const
{
	const CRect rectSwatch = GetSwatchRect();
	return rectSwatch.PtInRect(point) ? TRUE : FALSE;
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
		m_pWndList->OnPropertyChanged(this);
	}

	// Возвращаем фокус списку: диалог модальный, и без этого клавиатура после
	// закрытия осталась бы «потерянной» до следующего клика по гриду.
	m_pWndList->SetFocus();
}

// Клик по значению: квадратик цвета — диалог, текст — обычное поле ввода.
BOOL CGuPropertyGridColorProperty::OnClickValue(UINT uiMsg, CPoint point)
{
	if (uiMsg == WM_LBUTTONDOWN && m_bEnabled)
	{
		if (IsSwatchPoint(point))
		{
			// Сначала фиксируем возможную правку и закрываем in-place редактор:
			// за модальным диалогом не должно остаться активной ячейки.
			if (m_pWndList != NULL && m_bInPlaceEdit)
				m_pWndList->EndEditItem(TRUE);
			OnClickButton(point);
			return TRUE;
		}

		// Текст значения — штатное поведение MFC: фокус и каретка в поле ввода.
		// Грид создаёт in-place edit ДО вызова OnClickValue, здесь остаётся только
		// переслать ему клик (без открытия диалога).
		return CMFCPropertyGridColorProperty::OnClickValue(uiMsg, point);
	}
	return CMFCPropertyGridColorProperty::OnClickValue(uiMsg, point);
}

// Разбор введённого значения (RRGGBB). После разбора округляем цвет до RGB565,
// как диалог на OK: в модели цвет 16-битный, и строка должна показывать ровно то,
// что уйдёт на холст и МК (иначе «808080» в поле расходился бы с картинкой).
BOOL CGuPropertyGridColorProperty::OnUpdateValue()
{
	if (!CMFCPropertyGridColorProperty::OnUpdateValue())
		return FALSE;

	const COLORREF shown = GetColor();
	// (COLORREF)-1 — «автоматический» цвет MFC, у нас такой не используется.
	if (shown != (COLORREF)-1)
	{
		const UINT32 rgb24 = ((UINT32)GetRValue(shown) << 16)
			| ((UINT32)GetGValue(shown) << 8) | (UINT32)GetBValue(shown);
		const COLORREF rounded = GuRgb565ToColorRef(GuRgb565FromColor24(rgb24));
		if (rounded != shown)
		{
			// Модель уже получила значение (уведомление ушло из базового метода),
			// поэтому SetColor здесь только перерисовывает строку и текст в поле.
			SetColor(rounded);
		}
	}
	return TRUE;
}

// Геометрия in-place редактора: текст значения начинается сразу за квадратиком
// цвета (как у базового цвет-контрола), а справа тянется до края ячейки —
// кнопки-стрелки у строки нет, и место под неё оставлять незачем.
void CGuPropertyGridColorProperty::AdjustInPlaceEditRect(CRect& rectEdit, CRect& rectSpin)
{
	CMFCPropertyGridColorProperty::AdjustInPlaceEditRect(rectEdit, rectSpin);

	// Базовый метод считает правый край по прямоугольнику кнопки; здесь кнопки нет.
	m_rectButton.SetRectEmpty();
	rectEdit.right = m_Rect.right - 1;
}
