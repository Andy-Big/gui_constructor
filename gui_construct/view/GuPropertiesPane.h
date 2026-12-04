#pragma once

// Панель CMFCPropertyGridCtrl для выбранного элемента (E4).

class CGuPropertiesPane : public CWnd
{
public:
	CGuPropertiesPane();

	BOOL Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID);
	void RefreshFromSelection();

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg LRESULT OnPropertyChanged(WPARAM wParam, LPARAM lParam);
	DECLARE_MESSAGE_MAP()

private:
	enum GuPropId
	{
		PropPosLeft = 1,
		PropPosTop,
		PropPosRight,
		PropPosBottom,
		PropTextUtf8,
		PropTextPosLeft,
		PropTextPosTop,
		PropTextPosRight,
		PropTextPosBottom,
		PropFont,
		PropBgPaint,
		PropAlignH,
		PropAlignV,
		PropButtonId,
		PropGroupId,
		PropTextColorEn,
		PropTextColorPress,
		PropTextColorDis,
		PropTextColorAct,
		PropBackColorEn,
		PropBackColorPress,
		PropBackColorDis,
		PropBackColorAct,
		PropBgImageEn,
		PropBgImagePress,
		PropBgImageDis,
		PropBgImageAct,
	};

	void RebuildGrid();
	BOOL ApplyPropertyChange(CMFCPropertyGridProperty* pProp);
	static CMFCPropertyGridProperty* AddColorProp(LPCTSTR name, UINT16 rgb565, GuPropId id);
	static CMFCPropertyGridProperty* AddIntProp(LPCTSTR name, int value, GuPropId id);
	static void AddComboOption(CMFCPropertyGridProperty* p, LPCTSTR option);

	CMFCPropertyGridCtrl m_wndPropGrid;
	BOOL m_refreshing;
};