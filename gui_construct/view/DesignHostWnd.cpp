#include "stdafx.h"
#include "DesignHostWnd.h"
#include "../Resource.h"

CDesignHostWnd::CDesignHostWnd()
	: m_propertiesPaneWidth(kPropertiesPaneWidthDefault)
	, m_propSplitterDrag(FALSE)
	, m_propSplitterDragStartX(0)
	, m_propSplitterDragStartWidth(0)
{
}

BEGIN_MESSAGE_MAP(CDesignHostWnd, CWnd)
	ON_WM_CREATE()
	ON_WM_SIZE()
	ON_WM_ERASEBKGND()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_SETCURSOR()
END_MESSAGE_MAP()

int CDesignHostWnd::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CWnd::OnCreate(lpCreateStruct) == -1)
		return -1;

	if (!m_wndScreenList.Create(
		WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_TABSTOP,
		CRect(0, 0, 0, 0), this, IDW_GU_SCREEN_LIST))
		return -1;

	if (!m_wndView.Create(NULL, NULL, AFX_WS_DEFAULT_VIEW,
		CRect(0, 0, 0, 0), this, IDW_GU_DESIGN_CANVAS, NULL))
		return -1;

	if (!m_wndProperties.Create(
		WS_CHILD | WS_VISIBLE | WS_BORDER | WS_CLIPSIBLINGS,
		CRect(0, 0, 0, 0), this, IDW_GU_PROPERTIES_GRID))
		return -1;

	RefreshScreenList();
	return 0;
}

void CDesignHostWnd::RefreshScreenList()
{
	if (m_wndScreenList.GetSafeHwnd())
		m_wndScreenList.RefreshFromProject();
}

void CDesignHostWnd::GetPropSplitterGapRect(CRect& gap) const
{
	gap.SetRectEmpty();
	CRect client;
	GetClientRect(&client);
	const int propsLeft = client.right - m_propertiesPaneWidth;
	const int gapLeft = propsLeft - kPropSplitterGapPx;
	if (gapLeft <= client.left + kScreenListPaneWidth)
		return;
	gap.SetRect(gapLeft, client.top, propsLeft, client.bottom);
}

BOOL CDesignHostWnd::HitTestPropSplitter(CPoint pt) const
{
	CRect gap;
	GetPropSplitterGapRect(gap);
	if (gap.IsRectEmpty())
		return FALSE;
	CRect hit = gap;
	hit.InflateRect(2, 0);
	return hit.PtInRect(pt);
}

void CDesignHostWnd::ClampPropertiesPaneWidth()
{
	CRect client;
	GetClientRect(&client);
	const int maxW = client.Width() - kScreenListPaneWidth - kCanvasMinWidth - kPropSplitterGapPx;
	if (maxW < kPropertiesPaneWidthMin)
		m_propertiesPaneWidth = kPropertiesPaneWidthMin;
	else if (m_propertiesPaneWidth < kPropertiesPaneWidthMin)
		m_propertiesPaneWidth = kPropertiesPaneWidthMin;
	else if (m_propertiesPaneWidth > maxW)
		m_propertiesPaneWidth = maxW;
}

void CDesignHostWnd::SetPropertiesPaneWidth(int width)
{
	m_propertiesPaneWidth = width;
	ClampPropertiesPaneWidth();
	LayoutChildren();
}

void CDesignHostWnd::InvalidatePropSplitterBand(
	const CRect& client,
	const CRect& rcCanvasBefore,
	const CRect& rcPropsBefore,
	const CRect& gapBefore)
{
	CRect rcCanvasAfter;
	CRect rcPropsAfter;
	CRect gapAfter;
	if (m_wndView.GetSafeHwnd())
	{
		m_wndView.GetWindowRect(&rcCanvasAfter);
		ScreenToClient(&rcCanvasAfter);
	}
	if (m_wndProperties.GetSafeHwnd())
	{
		m_wndProperties.GetWindowRect(&rcPropsAfter);
		ScreenToClient(&rcPropsAfter);
	}
	GetPropSplitterGapRect(gapAfter);

	CRect band = rcCanvasBefore;
	if (!rcCanvasAfter.IsRectEmpty())
		band.UnionRect(&band, &rcCanvasAfter);
	band.UnionRect(&band, &rcPropsBefore);
	if (!rcPropsAfter.IsRectEmpty())
		band.UnionRect(&band, &rcPropsAfter);
	band.UnionRect(&band, &gapBefore);
	band.UnionRect(&band, &gapAfter);
	band.InflateRect(2, 0);
	band.IntersectRect(&band, &client);
	if (!band.IsRectEmpty())
		RedrawWindow(&band, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE);
}

void CDesignHostWnd::LayoutChildren()
{
	CRect client;
	GetClientRect(&client);
	ClampPropertiesPaneWidth();

	const int listW = kScreenListPaneWidth;
	const int propW = m_propertiesPaneWidth;
	const int propsLeft = client.right - propW;
	const int gapLeft = propsLeft - kPropSplitterGapPx;
	const int canvasLeft = client.left + listW;
	const int canvasW = gapLeft - canvasLeft;

	if (client.Width() <= listW + kPropertiesPaneWidthMin + kPropSplitterGapPx + kCanvasMinWidth)
		return;

	CRect rcCanvasBefore;
	CRect rcPropsBefore;
	CRect gapBefore;
	if (m_propSplitterDrag)
	{
		if (m_wndView.GetSafeHwnd())
		{
			m_wndView.GetWindowRect(&rcCanvasBefore);
			ScreenToClient(&rcCanvasBefore);
		}
		if (m_wndProperties.GetSafeHwnd())
		{
			m_wndProperties.GetWindowRect(&rcPropsBefore);
			ScreenToClient(&rcPropsBefore);
		}
		GetPropSplitterGapRect(gapBefore);
	}

	const BOOL drag = m_propSplitterDrag;

	m_wndScreenList.MoveWindow(client.left, client.top, listW, client.Height(), TRUE);
	if (canvasW > 0)
		m_wndView.MoveWindow(canvasLeft, client.top, canvasW, client.Height(), !drag);
	m_wndProperties.MoveWindow(propsLeft, client.top, propW, client.Height(), TRUE);

	if (drag)
		InvalidatePropSplitterBand(client, rcCanvasBefore, rcPropsBefore, gapBefore);
	else
	{
		CRect gap;
		GetPropSplitterGapRect(gap);
		if (!gap.IsRectEmpty())
			InvalidateRect(&gap, FALSE);
	}
}

void CDesignHostWnd::RefreshPropertiesPane()
{
	if (m_wndProperties.GetSafeHwnd())
		m_wndProperties.RefreshFromSelection();
}

void CDesignHostWnd::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	LayoutChildren();
}

BOOL CDesignHostWnd::OnEraseBkgnd(CDC* pDC)
{
	CRect clip;
	pDC->GetClipBox(&clip);
	pDC->FillSolidRect(&clip, ::GetSysColor(COLOR_3DFACE));

	CRect gap;
	GetPropSplitterGapRect(gap);
	if (!gap.IsRectEmpty())
	{
		CRect gapDraw;
		if (gapDraw.IntersectRect(&gap, &clip))
			pDC->DrawEdge(&gapDraw, EDGE_ETCHED, BF_RECT);
	}

	return TRUE;
}

void CDesignHostWnd::OnLButtonDown(UINT nFlags, CPoint point)
{
	if (HitTestPropSplitter(point))
	{
		m_propSplitterDrag = TRUE;
		m_propSplitterDragStartX = point.x;
		m_propSplitterDragStartWidth = m_propertiesPaneWidth;
		if (m_wndView.GetSafeHwnd())
			m_wndView.SetRedraw(FALSE);
		SetCapture();
		SetFocus();
		return;
	}
	CWnd::OnLButtonDown(nFlags, point);
}

void CDesignHostWnd::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (m_propSplitterDrag)
	{
		m_propSplitterDrag = FALSE;
		if (GetCapture() == this)
			ReleaseCapture();
		LayoutChildren();
		if (m_wndView.GetSafeHwnd())
		{
			m_wndView.SetRedraw(TRUE);
			m_wndView.RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE);
		}
	}
	CWnd::OnLButtonUp(nFlags, point);
}

void CDesignHostWnd::OnMouseMove(UINT nFlags, CPoint point)
{
	if (m_propSplitterDrag && (nFlags & MK_LBUTTON))
	{
		const int delta = m_propSplitterDragStartX - point.x;
		SetPropertiesPaneWidth(m_propSplitterDragStartWidth + delta);
		return;
	}
	CWnd::OnMouseMove(nFlags, point);
}

BOOL CDesignHostWnd::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	if (nHitTest == HTCLIENT && pWnd == this)
	{
		DWORD pos = GetMessagePos();
		CPoint pt(GET_X_LPARAM(pos), GET_Y_LPARAM(pos));
		ScreenToClient(&pt);
		if (HitTestPropSplitter(pt))
		{
			::SetCursor(::LoadCursor(NULL, IDC_SIZEWE));
			return TRUE;
		}
	}
	return CWnd::OnSetCursor(pWnd, nHitTest, message);
}