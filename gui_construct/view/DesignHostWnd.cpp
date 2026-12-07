// DesignHostWnd.cpp : раскладка «дерево проекта | холст | панель свойств» и
// перетаскивание разделителей (дерева и панели свойств).
//
// Мерцание при перетаскивании уменьшено так:
//   * на время drag у холста снят флаг redraw (SetRedraw(FALSE));
//   * перерисовывается только полоса между старым и новым положением
//     (InvalidateSplitterBand), а не весь клиент.

#include "stdafx.h"
#include "DesignHostWnd.h"
#include "../Resource.h"

IMPLEMENT_DYNAMIC(CDesignHostWnd, CWnd)

// Конструктор: ширины панелей по умолчанию, ни один разделитель не тянут.
CDesignHostWnd::CDesignHostWnd()
	: m_screenListPaneWidth(kScreenListPaneWidthDefault)
	, m_propertiesPaneWidth(kPropertiesPaneWidthDefault)
	, m_listSplitterDrag(FALSE)
	, m_listSplitterDragStartX(0)
	, m_listSplitterDragStartWidth(0)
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

// Создание окна: обязательно WS_CLIPCHILDREN.
//
// Без этого стиля область конструктора рисует свой фон (COLOR_3DFACE, светло-серый)
// по ВСЕМУ клиенту, включая места дочерних окон: при перетаскивании разделителя
// панелей кадр выглядит так — сначала светло-серая заливка поверх холста, потом
// холст перерисовывается своим тёмным фоном. WS_CLIPCHILDREN исключает области
// дочерних окон из области рисования родителя, поэтому заливка достаётся только
// полоскам разделителей, а холст и панели мигать перестают.
BOOL CDesignHostWnd::PreCreateWindow(CREATESTRUCT& cs)
{
	if (!CWnd::PreCreateWindow(cs))
		return FALSE;
	cs.style |= WS_CLIPCHILDREN;
	return TRUE;
}

// Создать три дочерних окна в порядке «дерево — холст — свойства».
int CDesignHostWnd::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CWnd::OnCreate(lpCreateStruct) == -1)
		return -1;

	if (!m_wndProjectTree.Create(
		WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS | TVS_SHOWSELALWAYS,
		CRect(0, 0, 0, 0), this, IDW_GU_SCREEN_LIST))
		return -1;
	// Двойная буферизация дерева: при перетаскивании разделителя ширина списка
	// меняется на каждом шаге мыши, без неё SysTreeView32 заметно мигает.
	m_wndProjectTree.SetExtendedStyle(TVS_EX_DOUBLEBUFFER, TVS_EX_DOUBLEBUFFER);

	if (!m_wndView.Create(NULL, NULL, AFX_WS_DEFAULT_VIEW,
		CRect(0, 0, 0, 0), this, IDW_GU_DESIGN_CANVAS, NULL))
		return -1;

	if (!m_wndProperties.Create(
		WS_CHILD | WS_VISIBLE | WS_BORDER | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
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

// Полоса-разделитель панели свойств: вертикальная полоска kSplitterGapPx слева от панели.
// Если панель слишком широка и места не остаётся — возвращаем пустой прямоугольник.
// Параметр gap — прямоугольник полосы в клиентских координатах (пустой — места нет).
void CDesignHostWnd::GetPropSplitterGapRect(CRect& gap) const
{
	gap.SetRectEmpty();
	CRect client;
	GetClientRect(&client);
	const int propsLeft = client.right - m_propertiesPaneWidth;
	const int gapLeft = propsLeft - kSplitterGapPx;
	if (gapLeft <= client.left + m_screenListPaneWidth + kSplitterGapPx)
		return;
	gap.SetRect(gapLeft, client.top, propsLeft, client.bottom);
}

// Полоса-разделитель дерева: вертикальная полоска kSplitterGapPx справа от дерева.
// Нужна, чтобы ширина списка экранов была настраиваемой (fixes.md P3.25).
void CDesignHostWnd::GetListSplitterGapRect(CRect& gap) const
{
	gap.SetRectEmpty();
	CRect client;
	GetClientRect(&client);
	const int gapLeft = client.left + m_screenListPaneWidth;
	const int gapRight = gapLeft + kSplitterGapPx;
	// Полоса не должна наезжать на панель свойств (иначе раскладка вырождена).
	if (gapRight >= client.right - m_propertiesPaneWidth - kSplitterGapPx)
		return;
	gap.SetRect(gapLeft, client.top, gapRight, client.bottom);
}

// Попадание точки в полосу-разделитель панели свойств с расширением на 2 px
// по горизонтали, чтобы курсор «захватывался» чуть легче.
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

// Попадание точки в полосу-разделитель дерева (тот же допуск ±2 px).
BOOL CDesignHostWnd::HitTestListSplitter(CPoint pt) const
{
	CRect gap;
	GetListSplitterGapRect(gap);
	if (gap.IsRectEmpty())
		return FALSE;
	CRect hit = gap;
	hit.InflateRect(2, 0);
	return hit.PtInRect(pt);
}

// Ширина панели свойств не меньше минимума и не больше, чем позволяет окно:
// всегда должны оставаться место под дерево, холст минимальной ширины
// и обе полосы-разделители.
void CDesignHostWnd::ClampPropertiesPaneWidth()
{
	CRect client;
	GetClientRect(&client);
	const int maxW = client.Width() - m_screenListPaneWidth - kCanvasMinWidth - 2 * kSplitterGapPx;
	if (maxW < kPropertiesPaneWidthMin)
		m_propertiesPaneWidth = kPropertiesPaneWidthMin;
	else if (m_propertiesPaneWidth < kPropertiesPaneWidthMin)
		m_propertiesPaneWidth = kPropertiesPaneWidthMin;
	else if (m_propertiesPaneWidth > maxW)
		m_propertiesPaneWidth = maxW;
}

// Ширина дерева в пределах kScreenListPaneWidthMin..kScreenListPaneWidthMax и не
// больше, чем позволяет окно: холст и панель свойств должны сохранить минимум.
void CDesignHostWnd::ClampScreenListPaneWidth()
{
	CRect client;
	GetClientRect(&client);
	const int maxW = client.Width() - kPropertiesPaneWidthMin - kCanvasMinWidth - 2 * kSplitterGapPx;
	int w = m_screenListPaneWidth;
	if (w < kScreenListPaneWidthMin)
		w = kScreenListPaneWidthMin;
	const int upper = (maxW < kScreenListPaneWidthMax) ? maxW : kScreenListPaneWidthMax;
	if (w > upper)
		w = upper;
	if (w < kScreenListPaneWidthMin)
		w = kScreenListPaneWidthMin;
	m_screenListPaneWidth = w;
}

// Задать новую ширину панели свойств и сразу переложить дочерние окна.
void CDesignHostWnd::SetPropertiesPaneWidth(int width)
{
	m_propertiesPaneWidth = width;
	ClampPropertiesPaneWidth();
	LayoutChildren();
}

// Задать новую ширину дерева проекта и сразу переложить дочерние окна.
void CDesignHostWnd::SetScreenListPaneWidth(int width)
{
	m_screenListPaneWidth = width;
	ClampScreenListPaneWidth();
	LayoutChildren();
}

// Перерисовать полосу, объединяющую старое и новое положения холста,
// панели свойств и обеих полос-разделителей. Так при drag не перерисовывается
// весь холст.
// Параметры: client — клиентский прямоугольник окна;
// rcCanvasBefore/rcPropsBefore/gapListBefore/gapPropBefore — положения до
// перемещения (в клиентских координатах).
void CDesignHostWnd::InvalidateSplitterBand(
	const CRect& client,
	const CRect& rcCanvasBefore,
	const CRect& rcPropsBefore,
	const CRect& gapListBefore,
	const CRect& gapPropBefore)
{
	// Текущие (после перемещения) положения дочерних окон и разделителей.
	CRect rcCanvasAfter;
	CRect rcPropsAfter;
	CRect gapListAfter;
	CRect gapPropAfter;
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
	GetListSplitterGapRect(gapListAfter);
	GetPropSplitterGapRect(gapPropAfter);

	// Объединяем все затронутые прямоугольники в одну полосу.
	CRect band = rcCanvasBefore;
	if (!rcCanvasAfter.IsRectEmpty())
		band.UnionRect(&band, &rcCanvasAfter);
	band.UnionRect(&band, &rcPropsBefore);
	if (!rcPropsAfter.IsRectEmpty())
		band.UnionRect(&band, &rcPropsAfter);
	if (!gapListBefore.IsRectEmpty())
		band.UnionRect(&band, &gapListBefore);
	if (!gapListAfter.IsRectEmpty())
		band.UnionRect(&band, &gapListAfter);
	if (!gapPropBefore.IsRectEmpty())
		band.UnionRect(&band, &gapPropBefore);
	if (!gapPropAfter.IsRectEmpty())
		band.UnionRect(&band, &gapPropAfter);
	band.InflateRect(2, 0);
	band.IntersectRect(&band, &client);
	if (!band.IsRectEmpty())
		RedrawWindow(&band, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE);
}

// Разложить дочерние окна: дерево слева, холст посередине, свойства справа.
// Между ними — полосы-разделители kSplitterGapPx.
// Во время drag холст перемещается без перерисовки (FALSE), а затем
// перерисовывается только затронутая полоса.
void CDesignHostWnd::LayoutChildren()
{
	CRect client;
	GetClientRect(&client);
	ClampScreenListPaneWidth();
	ClampPropertiesPaneWidth();

	const int listW = m_screenListPaneWidth;
	const int propW = m_propertiesPaneWidth;
	const int propsLeft = client.right - propW;
	const int propGapLeft = propsLeft - kSplitterGapPx;
	const int canvasLeft = client.left + listW + kSplitterGapPx;
	const int canvasW = propGapLeft - canvasLeft;

	// Окно слишком узкое — раскладку не трогаем, чтобы не получить отрицательных ширин.
	if (client.Width() <= listW + kPropertiesPaneWidthMin + 2 * kSplitterGapPx + kCanvasMinWidth)
		return;

	// При drag запоминаем положения «до», чтобы потом перерисовать полосу.
	CRect rcCanvasBefore;
	CRect rcPropsBefore;
	CRect gapListBefore;
	CRect gapPropBefore;
	const BOOL drag = m_propSplitterDrag || m_listSplitterDrag;
	if (drag)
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
		GetListSplitterGapRect(gapListBefore);
		GetPropSplitterGapRect(gapPropBefore);
	}

	m_wndProjectTree.MoveWindow(client.left, client.top, listW, client.Height(), TRUE);
	// Холст перерисовывается всегда: во время drag это дешёвый вывод замороженного
	// снимка (ChildView::OnPaint), иначе окно показало бы фон родителя.
	if (canvasW > 0)
		m_wndView.MoveWindow(canvasLeft, client.top, canvasW, client.Height(), TRUE);
	m_wndProperties.MoveWindow(propsLeft, client.top, propW, client.Height(), TRUE);

	// Перерисовка: при drag — только полоса, иначе — полоски разделителей.
	if (drag)
		InvalidateSplitterBand(client, rcCanvasBefore, rcPropsBefore, gapListBefore, gapPropBefore);
	else
	{
		CRect gap;
		GetListSplitterGapRect(gap);
		if (!gap.IsRectEmpty())
			InvalidateRect(&gap, FALSE);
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

// Фон заливается системным цветом, обе полосы-разделители рисуются утопленной рамкой.
// Клип-бокс ограничен, чтобы при частичной перерисовке не мигало всё окно.
BOOL CDesignHostWnd::OnEraseBkgnd(CDC* pDC)
{
	CRect clip;
	pDC->GetClipBox(&clip);
	pDC->FillSolidRect(&clip, ::GetSysColor(COLOR_3DFACE));

	CRect gap;
	GetListSplitterGapRect(gap);
	if (!gap.IsRectEmpty())
	{
		CRect gapDraw;
		if (gapDraw.IntersectRect(&gap, &clip))
			pDC->DrawEdge(&gapDraw, EDGE_ETCHED, BF_RECT);
	}
	GetPropSplitterGapRect(gap);
	if (!gap.IsRectEmpty())
	{
		CRect gapDraw;
		if (gapDraw.IntersectRect(&gap, &clip))
			pDC->DrawEdge(&gapDraw, EDGE_ETCHED, BF_RECT);
	}

	return TRUE;
}

// Нажатие на разделителе — начинаем перетаскивание соответствующей панели.
// На время drag холст показывает замороженный снимок (BeginSplitterFreeze):
// SetRedraw(FALSE) не годится — незакрытые пиксели показывали бы светло-серый
// фон родителя, и холст «пропадал» до конца перетаскивания.
void CDesignHostWnd::OnLButtonDown(UINT nFlags, CPoint point)
{
	// Сначала разделитель дерева: он левее и его полоса не пересекается с другой.
	if (HitTestListSplitter(point))
	{
		m_listSplitterDrag = TRUE;
		m_listSplitterDragStartX = point.x;
		m_listSplitterDragStartWidth = m_screenListPaneWidth;
		if (m_wndView.GetSafeHwnd())
			m_wndView.BeginSplitterFreeze();
		SetCapture();
		SetFocus();
		return;
	}
	if (HitTestPropSplitter(point))
	{
		m_propSplitterDrag = TRUE;
		m_propSplitterDragStartX = point.x;
		m_propSplitterDragStartWidth = m_propertiesPaneWidth;
		if (m_wndView.GetSafeHwnd())
			m_wndView.BeginSplitterFreeze();
		SetCapture();
		SetFocus();
		return;
	}
	CWnd::OnLButtonDown(nFlags, point);
}

// Завершить перетаскивание разделителя: снять захват, снять заморозку кадра.
void CDesignHostWnd::EndSplitterDrag()
{
	if (!m_propSplitterDrag && !m_listSplitterDrag)
		return;
	m_propSplitterDrag = FALSE;
	m_listSplitterDrag = FALSE;
	if (GetCapture() == this)
		ReleaseCapture();
	LayoutChildren();
	// EndSplitterFreeze сам перерисует холст полным кадром (Invalidate + UpdateWindow).
	if (m_wndView.GetSafeHwnd())
		m_wndView.EndSplitterFreeze();
}

// Отпускание кнопки — завершаем перетаскивание, возвращаем холсту перерисовку
// и один раз перерисовываем его целиком.
void CDesignHostWnd::OnLButtonUp(UINT nFlags, CPoint point)
{
	EndSplitterDrag();
	CWnd::OnLButtonUp(nFlags, point);
}

// Перетаскивание: панель свойств расширяется влево при движении курсора влево,
// дерево — вправо при движении курсора вправо.
void CDesignHostWnd::OnMouseMove(UINT nFlags, CPoint point)
{
	if (m_propSplitterDrag && (nFlags & MK_LBUTTON))
	{
		const int delta = m_propSplitterDragStartX - point.x;
		SetPropertiesPaneWidth(m_propSplitterDragStartWidth + delta);
		return;
	}
	if (m_listSplitterDrag && (nFlags & MK_LBUTTON))
	{
		// Ширина дерева = стартовая + смещение курсора вправо (знак не инвертируется:
		// растягиваем не «влево от панели», а сам список экранов).
		const int delta = point.x - m_listSplitterDragStartX;
		SetScreenListPaneWidth(m_listSplitterDragStartWidth + delta);
		return;
	}
	CWnd::OnMouseMove(nFlags, point);
}

// Курсор над любым разделителем — горизонтальные стрелки (IDC_SIZEWE).
BOOL CDesignHostWnd::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	if (nHitTest == HTCLIENT && pWnd == this)
	{
		DWORD pos = GetMessagePos();
		CPoint pt(GET_X_LPARAM(pos), GET_Y_LPARAM(pos));
		ScreenToClient(&pt);
		if (HitTestListSplitter(pt) || HitTestPropSplitter(pt))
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

// Фокус в дереве проекта или в его дочернем окне (in-place редактирование подписи).
// Нужно в CMainFrame::PreTranslateMessage: Del в дереве обрабатывает само дерево
// (GuProjectTreeCtrl::OnKeyDown), а не акселератор «Удалить элемент» с холста
// (fixes.md P2.14).
BOOL CDesignHostWnd::IsFocusInProjectTreeSubtree() const
{
	const HWND hFocus = ::GetFocus();
	if (hFocus == NULL || !m_wndProjectTree.GetSafeHwnd())
		return FALSE;
	const HWND hTreeRoot = m_wndProjectTree.GetSafeHwnd();
	if (hFocus == hTreeRoot)
		return TRUE;
	return ::IsChild(hTreeRoot, hFocus) != FALSE;
}
