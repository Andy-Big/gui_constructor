// GuPropertyGridColorProperty.h : свойство-цвет панели с диалогом выбора цвета.
//
// Штатное CMFCPropertyGridColorProperty открывает по кнопке палитру
// CMFCColorPopupMenu (60 готовых цветов) и системный диалог: произвольный
// оттенок с точной насыщенностью и яркостью там не задать. Здесь вместо палитры
// открывается CGuColorPickerDlg (S/V-квадрат + полоса оттенка).

#pragma once

// Свойство-цвет: кнопка справа открывает диалог выбора цвета вместо палитры MFC.
class CGuPropertyGridColorProperty : public CMFCPropertyGridColorProperty
{
	DECLARE_DYNAMIC(CGuPropertyGridColorProperty)

public:
	// name — подпись строки в property grid; rgb565 — цвет из модели (RGB565,
	// как на МК, показывается в диалоге как COLORREF); dwData — GuPropId;
	// desc — описание строки (у цветовых свойств панели пустое).
	CGuPropertyGridColorProperty(const CString& name, UINT16 rgb565,
		DWORD_PTR dwData = 0, LPCTSTR desc = _T(""));

	// Клик по кнопке: модальный диалог, затем запись цвета в свойство.
	virtual void OnClickButton(CPoint point);

	// Клик по самому значению тоже открывает диалог: кнопка справа узкая, а
	// штатный in-place ввод маски занимал ту же роль — его заменило поле HTML.
	virtual BOOL OnClickValue(UINT uiMsg, CPoint point);
};
