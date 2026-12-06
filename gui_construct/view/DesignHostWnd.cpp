// DesignHostWnd.cpp : раскладка «список экранов | холст | панель свойств» и
// перетаскивание разделителя панели свойств.
//
// Мерцание при перетаскивании уменьшено так:
//   * на время drag у холста снят флаг redraw (SetRedraw(FALSE));
//   * перерисовывается только полоса между старым и новым положением
//     (InvalidatePropSplitterBand), а не весь клиент.

#include "stdafx.h"
#include "DesignHostWnd.h"
#include "../Resource.h"

// Конструктор: ширина панели свойств по умолчанию, разделитель не тянут.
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

// Создать три дочерних окна в порядке «список — холст — свойства».
int CDesignHostWnd::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CWnd::OnCreate(lpCreateStruct) == -1)
		return -1;

	if (!m_wndProjectTree.Create(
		WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS | TVS_SHOWSELALWAYS,
		CRect(0, 0, 0, 0), this, IDW_GU_SCREEN_LIST))
		return -1;

	if (!m_wndView.Create(NULL, NULL, AFX_WS_DEFAULT_VIEW,
		CRect(0, 0, 0, 0), this, IDW_GU_DESIGN_CANVAS, NULL))
		return -1;

	if (!m_wndProperties.Create(
		WS_CHILD | WS_VISIBLE | WS_BORDER | WS_CLIPSIBLINGS,
		CRect(0, 0, 0, 0), this, IDW_GU_PROPERTIES_GRID))
		return -1;

	RebuildProjectTreeFromModel();
	return 0;
}

void CDesignHostWnd::RebuildProjectTreeFromModel()
{
	if (m_wndProjectTree.GetSafeHwnd())
		m_wndProjectTree.RebuildFromProject();
}

void CDesignHostWnd::NotifyScreenAdded(size_t screenIndex)
{
	if (m_wndProjectTree.GetSafeHwnd())
		m_wndProjectTree.OnScreenAdded(screenIndex);
}

void CDesignHostWnd::NotifyScreenRemoved(size_t removedScreenIndex)
{
	if (m_wndProjectTree.GetSafeHwnd())
		m_wndProjectTree.OnScreenRemoved(removedScreenIndex);
}

void CDesignHostWnd::NotifyScreenRenamed(size_t screenIndex)
{
	if (m_wndProjectTree.GetSafeHwnd())
		m_wndProjectTree.OnScreenRenamed(screenIndex);
}

void CDesignHostWnd::NotifyElementAdded(size_t screenIndex, size_t elementIndex)
{
	if (m_wndProjectTree.GetSafeHwnd())
		m_wndProjectTree.OnElementAdded(screenIndex, elementIndex);
}

void CDesignHostWnd::NotifyElementRemoved(size_t screenIndex, size_t removedElementIndex)
{
	if (m_wndProjectTree.GetSafeHwnd())
		m_wndProjectTree.OnElementRemoved(screenIndex, removedElementIndex);
}

void CDesignHostWnd::NotifyElementRenamed(size_t screenIndex, size_t elementIndex)
{
	if (m_wndProjectTree.GetSafeHwnd())
		m_wndProjectTree.OnElementRenamed(screenIndex, elementIndex);
}

// Полоса-разделитель: вертикальная полоска kPropSplitterGapPx слева от панели свойств.
// Если панель слишком широка и места не остаётся — возвращаем пустой прямоугольник.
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

// Попадание точки в полосу-разделитель с расширением на 2 px по горизонтали,
// чтобы курсор «захватывался» чуть легче.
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

// Ширина панели свойств не меньше минимума и не больше, чем позволяет окно:
// всегда должны оставаться место под список экранов, холст минимальной ширины
// и сама полоса-разделитель.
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

// Задать новую ширину панели свойств и сразу переложить дочерние окна.
void CDesignHostWnd::SetPropertiesPaneWidth(int width)
{
	m_propertiesPaneWidth = width;
	ClampPropertiesPaneWidth();
	LayoutChildren();
}

// Перерисовать полосу, объединяющую старое и новое положения холста,
// панели свойств и разделителя. Так при drag не перерисовывается весь холст.
// Параметры: client — клиентский прямоугольник окна;
// rcCanvasBefore/rcPropsBefore/gapBefore — положения до перемещения (в клиентских координатах).
void CDesignHostWnd::InvalidatePropSplitterBand(
	const CRect& client,
	const CRect& rcCanvasBefore,
	const CRect& rcPropsBefore,
	const CRect& gapBefore)
{
	// Текущие (после перемещения) положения дочерних окон.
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

	// Объединяем все затронутые прямоугольники в одну полосу.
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

// Разложить дочерние окна: список слева, холст посередине, свойства справа.
// Во время drag холст перемещается без перерисовки (FALSE), а затем
// перерисовывается только затронутая полоса.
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

	// Окно слишком узкое — раскладку не трогаем, чтобы не получить отрицательных ширин.
	if (client.Width() <= listW + kPropertiesPaneWidthMin + kPropSplitterGapPx + kCanvasMinWidth)
		return;

	// При drag запоминаем положения «до», чтобы потом перерисовать полосу.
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

	m_wndProjectTree.MoveWindow(client.left, client.top, listW, client.Height(), TRUE);
	if (canvasW > 0)
		m_wndView.MoveWindow(canvasLeft, client.top, canvasW, client.Height(), !drag);
	m_wndProperties.MoveWindow(propsLeft, client.top, propW, client.Height(), TRUE);

	// Перерисовка: при drag — только полоса, иначе — полоска разделителя.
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

// Обновить панель свойств (после смены выделения или загрузки проекта).
void CDesignHostWnd::RefreshPropertiesPane()
{
	if (m_wndProjectTree.GetSafeHwnd())
		m_wndProjectTree.SyncSelectionFromProject();
	if (m_wndProperties.GetSafeHwnd())
		m_wndProperties.RefreshFromSelection();
}

// Только координаты/размеры в property grid (после drag на холсте).
void CDesignHostWnd::SyncPropertiesPaneGeometry()
{
	if (m_wndProperties.GetSafeHwnd())
		m_wndProperties.SyncGridGeometryFromElement();
}

// При изменении размера окна перекладываем дочерние элементы.
void CDesignHostWnd::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	LayoutChildren();
}

// Фон заливается системным цветом, разделитель рисуется утопленной рамкой.
// Клип-бокс ограничен, чтобы при частичной перерисовке не мигало всё окно.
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

// Нажатие на разделителе — начинаем перетаскивание панели свойств.
// На время drag холст перестаёт перерисовываться (SetRedraw(FALSE)).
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

// Отпускание кнопки — завершаем перетаскивание, возвращаем холсту перерисовку
// и один раз перерисовываем его целиком.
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

// Перетаскивание: панель свойств расширяется влево при движении курсора влево.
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

// Курсор над разделителем — горизонтальные стрелки (IDC_SIZEWE).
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

// Фокус в окне панели свойств или в любом его дочернем (Edit для in-place редактирования).
BOOL CDesignHostWnd::IsFocusInPropertiesSubtree() const
{
	const HWND hFocus = ::GetFocus();
	if (hFocus == NULL || !m_wndProperties.GetSafeHwnd())
		return FALSE;
	const HWND hPropRoot = m_wndProperties.GetSafeHwnd();
	if (hFocus == hPropRoot)
		return TRUE;
	return ::IsChild(hPropRoot, hFocus) != FALSE;
}
