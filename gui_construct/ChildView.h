
// ChildView.h : ????????? ?????? CChildView (????? ????????????)
//

#pragma once

#include "model/GuTypes.h"

class CChildView : public CWnd
{
public:
	CChildView();

public:
	int GetZoomPercent() const { return m_zoomPercent; }
	void SetZoomPercent(int percent);
	void RefreshDesignStatusBar();
	void NotifyElementGeometryChanged();
	BOOL GetCanvasCursor(int& logicalX, int& logicalY) const;

protected:
	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);

public:
	virtual ~CChildView();

protected:
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnMButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg void OnKeyDown(UINT nKey, UINT nRepCnt, UINT nFlags);
	afx_msg UINT OnGetDlgCode();
	afx_msg void OnProjectAddElement();
	afx_msg void OnProjectAddScreen();
	afx_msg void OnProjectPrevScreen();
	afx_msg void OnProjectNextScreen();
	afx_msg void OnProjectDeleteElement();
	afx_msg void OnUpdateProjectDeleteElement(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectPrevScreen(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectNextScreen(CCmdUI* pCmdUI);
	DECLARE_MESSAGE_MAP()

private:
	enum DragMode
	{
		DragNone = 0,
		DragMove,
		DragResizeCorner
	};

	static const int kCornerNW = 0;
	static const int kCornerNE = 1;
	static const int kCornerSW = 2;
	static const int kCornerSE = 3;

	void GetDeviceRect(CRect& rectDevice) const;
	BOOL ClientToLogical(const CPoint& clientPt, int& lx, int& ly) const;
	// TG_RECT inclusive ? CRect ??? GDI (right/bottom exclusive).
	void LogicalToDevice(const GuRect& logical, CRect& deviceRc) const;
	void LogicalToDevicePoint(int logicalX, int logicalY, int& deviceX, int& deviceY) const;

	void DrawDesignCanvas(CDC& dc);
	void DrawElements(CDC& dc, const CRect& device);
	void DrawSelection(CDC& dc, const GuRect& logical);
	void DrawHandle(CDC& dc, int cx, int cy) const;

	int HitTestElement(int lx, int ly) const;
	int HitTestResizeHandle(const CPoint& clientPt, const GuRect& logical) const;

	void BeginDrag(DragMode mode, int elementIndex, int cornerIndex, const CPoint& clientPt);
	void UpdateDrag(const CPoint& clientPt);
	void EndDrag(const CPoint& clientPt);

	int m_zoomPercent;
	static const int kZoomMinPercent = 25;
	static const int kZoomMaxPercent = 800;
	static const int kHandleSizePx = 6;
	static const int kPanEdgeMarginPx = 50;
	static const int kPanWheelStepPx = 40;

	void LogicalToDeviceCornerPoints(const GuRect& logical, int corners[4][2]) const;
	void AddPan(int deltaX, int deltaY);
	void ClampPan();
	void GetDeviceSize(int& devW, int& devH) const;

	DragMode m_dragMode;
	int m_dragElementIndex;
	int m_dragResizeCorner;
	GuRect m_dragStartRect;
	GuRect m_dragStartTextRect;
	CPoint m_dragStartClient;

	BOOL m_canvasCursorValid;
	int  m_canvasCursorX;
	int  m_canvasCursorY;

	void UpdateCanvasCursorFromPoint(CPoint clientPt);
	void EnableMouseLeaveTracking();
	void UpdateHoverResizeHandle(CPoint clientPt);

	int      m_hoverResizeCorner;
	HCURSOR  m_hCursorArrow;
	HCURSOR  m_hCursorNWSE;
	HCURSOR  m_hCursorNESW;
	HCURSOR  m_hCursorPan;

	int   m_panX;
	int   m_panY;
	BOOL  m_middlePanActive;
	CPoint m_middlePanStartClient;
	int   m_middlePanStartOffsetX;
	int   m_middlePanStartOffsetY;
};