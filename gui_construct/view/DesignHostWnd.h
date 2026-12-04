#pragma once

#include "GuScreenListBox.h"
#include "GuPropertiesPane.h"
#include "../ChildView.h"

// Клиентская область рамки: список экранов + холст (AFX_IDW_PANE_FIRST).

class CDesignHostWnd : public CWnd
{
public:
	CDesignHostWnd();

	CChildView& GetChildView() { return m_wndView; }
	GuScreenListBox& GetScreenList() { return m_wndScreenList; }

	void RefreshScreenList();
	void RefreshPropertiesPane();

	BOOL IsPropSplitterDragging() const { return m_propSplitterDrag; }

	static const int kScreenListPaneWidth = 200;
	static const int kPropertiesPaneWidthDefault = 260;
	static const int kPropertiesPaneWidthMin = 260;
	static const int kCanvasMinWidth = 40;
	static const int kPropSplitterGapPx = 4;

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	DECLARE_MESSAGE_MAP()

private:
	void LayoutChildren();
	void GetPropSplitterGapRect(CRect& gap) const;
	BOOL HitTestPropSplitter(CPoint pt) const;
	void ClampPropertiesPaneWidth();
	void SetPropertiesPaneWidth(int width);
	void InvalidatePropSplitterBand(const CRect& client, const CRect& rcCanvasBefore, const CRect& rcPropsBefore, const CRect& gapBefore);

	int  m_propertiesPaneWidth;
	BOOL m_propSplitterDrag;
	int  m_propSplitterDragStartX;
	int  m_propSplitterDragStartWidth;

	GuScreenListBox   m_wndScreenList;
	CChildView        m_wndView;
	CGuPropertiesPane m_wndProperties;
};