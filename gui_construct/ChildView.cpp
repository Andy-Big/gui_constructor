// ChildView.cpp : холст конструктора (размер = дисплей проекта, сетка, zoom).
//
// Система координат:
//   * логические координаты — пиксели дисплея проекта (0..width-1, 0..height-1);
//   * экранные (device) координаты — пиксели клиентской области холста с учётом зума.
// Связь: device = origin + MulDiv(logical, zoom, 100), где origin — левый верхний
// угол дисплея на клиенте (центр + панорама).

#include "stdafx.h"
#include "gui_construct.h"
#include "ChildView.h"
#include "view/GuLcdUiText.h"
#include "MainFrm.h"
#include "view/DesignHostWnd.h"
#include "Resource.h"
#include "model/GuProject.h"
#include "view/GuDesignUnderlayDraw.h"
#include "model/GuElement.h"
#include "model/GuScreen.h"
#include "model/GuRgb565.h"
#include "model/GuFileTrace.h"
#include "view/GuLogicalPixelDraw.h"
#include "model/GuElementBgBmp.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// Конструктор: стартовый зум 200 %, ничего не тащим, панорама в нуле.
CChildView::CChildView()
	: m_zoomPercent(200)
	, m_dragMode(DragNone)
	, m_dragElementIndex(-1)
	, m_dragResizeCorner(-1)
	, m_canvasCursorValid(FALSE)
	, m_canvasCursorX(0)
	, m_canvasCursorY(0)
	, m_hoverResizeCorner(-1)
	, m_hCursorArrow(::LoadCursor(NULL, IDC_ARROW))
	, m_hCursorNWSE(::LoadCursor(NULL, IDC_SIZENWSE))
	, m_hCursorNESW(::LoadCursor(NULL, IDC_SIZENESW))
	, m_hCursorPan(::LoadCursor(NULL, IDC_SIZEALL))
	, m_panX(0)
	, m_panY(0)
	, m_middlePanActive(FALSE)
{
}

CChildView::~CChildView()
{
}


BEGIN_MESSAGE_MAP(CChildView, CWnd)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_SIZE()
	ON_WM_MOUSEWHEEL()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_MBUTTONDOWN()
	ON_WM_MBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_MOUSELEAVE()
	ON_WM_SETCURSOR()
	ON_WM_KEYDOWN()
	ON_WM_GETDLGCODE()
	ON_COMMAND(ID_PROJECT_ADD_ELEMENT, &CChildView::OnProjectAddElement)
	ON_COMMAND(ID_PROJECT_ADD_SCREEN, &CChildView::OnProjectAddScreen)
	ON_COMMAND(ID_PROJECT_DELETE_SCREEN, &CChildView::OnProjectDeleteScreen)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_DELETE_SCREEN, &CChildView::OnUpdateProjectDeleteScreen)
	ON_COMMAND(ID_PROJECT_PREV_SCREEN, &CChildView::OnProjectPrevScreen)
	ON_COMMAND(ID_PROJECT_NEXT_SCREEN, &CChildView::OnProjectNextScreen)
	ON_COMMAND(ID_PROJECT_DELETE_ELEMENT, &CChildView::OnProjectDeleteElement)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_DELETE_ELEMENT, &CChildView::OnUpdateProjectDeleteElement)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_PREV_SCREEN, &CChildView::OnUpdateProjectPrevScreen)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_NEXT_SCREEN, &CChildView::OnUpdateProjectNextScreen)
END_MESSAGE_MAP()


// Регистрация класса окна холста: двойные клики и собственная перерисовка по размеру.
BOOL CChildView::PreCreateWindow(CREATESTRUCT& cs)
{
	if (!CWnd::PreCreateWindow(cs))
		return FALSE;

	cs.dwExStyle |= WS_EX_CLIENTEDGE;
	cs.style &= ~WS_BORDER;
	cs.lpszClass = AfxRegisterWndClass(CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS,
		::LoadCursor(NULL, IDC_ARROW), reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1), NULL);

	return TRUE;
}

// Холст сам хочет получать стрелки и символьный ввод (Delete и т.п.).
UINT CChildView::OnGetDlgCode()
{
	return DLGC_WANTARROWS | DLGC_WANTCHARS | CWnd::OnGetDlgCode();
}

// Задать масштаб холста с ограничением kZoomMinPercent..kZoomMaxPercent.
// Перерисовка выполняется целиком, панорама пересчитывается под новый размер.
void CChildView::SetZoomPercent(int percent)
{
	if (percent < kZoomMinPercent)
		percent = kZoomMinPercent;
	if (percent > kZoomMaxPercent)
		percent = kZoomMaxPercent;
	if (m_zoomPercent == percent)
		return;
	m_zoomPercent = percent;
	ClampPan();
	Invalidate(FALSE);
	RefreshDesignStatusBar();
}

// Попросить главное окно обновить панели строки состояния.
void CChildView::RefreshDesignStatusBar()
{
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->UpdateDesignStatusBar();
}

// После изменения геометрии элемента обновляем статусбар и панель свойств
// (панель показывает X/Y/Ш/В, они могли измениться при drag).
void CChildView::NotifyElementGeometryChanged()
{
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->UpdateDesignStatusBar();
		pFrame->SyncPropertiesPaneGeometry();
	}
}

// Логические координаты курсора для статусбара.
// Возвращает FALSE, если курсор ушёл за пределы дисплея (или данных нет).
BOOL CChildView::GetCanvasCursor(int& logicalX, int& logicalY) const
{
	if (!m_canvasCursorValid)
		return FALSE;
	logicalX = m_canvasCursorX;
	logicalY = m_canvasCursorY;
	return TRUE;
}

// Определить угол выделенного элемента под курсором (для формы курсора).
// При активном изменении размера фиксируем угол, за который взялись.
void CChildView::UpdateHoverResizeHandle(CPoint clientPt)
{
	int hot = -1;
	if (m_dragMode == DragResizeCorner)
		hot = m_dragResizeCorner;
	else
	{
		const GuProject& project = GuGetProject();
		const int sel = project.GetSelectedElementIndex();
		const GuScreen* scr = project.GetActiveScreen();
		if (sel >= 0 && scr != NULL)
		{
			const GuElement* elem = scr->GetElement((size_t)sel);
			if (elem != NULL && !scr->GetElementDesignLocked((size_t)sel))
				hot = HitTestResizeHandle(clientPt, elem->GetPosition());
		}
	}
	m_hoverResizeCorner = hot;
}

// Включить уведомление WM_MOUSELEAVE: без него холст не узнает,
// что курсор ушёл, и в статусбаре останутся старые координаты.
void CChildView::EnableMouseLeaveTracking()
{
	TRACKMOUSEEVENT tme;
	memset(&tme, 0, sizeof(tme));
	tme.cbSize = sizeof(tme);
	tme.dwFlags = TME_LEAVE;
	tme.hwndTrack = m_hWnd;
	TrackMouseEvent(&tme);
}

// Пересчитать логические координаты курсора по точке клиента.
// Вне дисплея координаты помечаются недействительными.
void CChildView::UpdateCanvasCursorFromPoint(CPoint clientPt)
{
	int lx = 0;
	int ly = 0;
	if (ClientToLogical(clientPt, lx, ly))
	{
		m_canvasCursorValid = TRUE;
		m_canvasCursorX = lx;
		m_canvasCursorY = ly;
	}
	else
		m_canvasCursorValid = FALSE;
}

// Размер дисплея на экране в пикселях при текущем масштабе.
void CChildView::GetDeviceSize(int& devW, int& devH) const
{
	const GuProject& project = GuGetProject();
	devW = MulDiv((int)project.GetDisplayWidth(), m_zoomPercent, 100);
	devH = MulDiv((int)project.GetDisplayHeight(), m_zoomPercent, 100);
}

// Ограничить панораму так, чтобы холст не уезжал из клиентской области.
// Если холст меньше клиента — он центрируется (пан = 0).
void CChildView::ClampPan()
{
	CRect client;
	GetClientRect(&client);
	int devW = 0;
	int devH = 0;
	GetDeviceSize(devW, devH);

	// Положение левого верхнего угла дисплея при нулевой панораме.
	const int dx0 = client.left + (client.Width() - devW) / 2;
	const int dy0 = client.top + (client.Height() - devH) / 2;
	const int m = kPanEdgeMarginPx;
	const int clientW = client.Width();
	const int clientH = client.Height();

	// Холст + m с каждой стороны целиком в клиенте — только центр, без пана
	if (devW + 2 * m <= clientW)
		m_panX = 0;
	else
	{
		// Противоположная стороне сдвига граница останавливает пан на зазоре m
		const int dxLo = client.left + m;
		const int dxHi = client.right - devW - m;
		const int dxClampLo = (dxLo < dxHi) ? dxLo : dxHi;
		const int dxClampHi = (dxLo < dxHi) ? dxHi : dxLo;
		int dx = dx0 + m_panX;
		if (dx < dxClampLo)
			dx = dxClampLo;
		else if (dx > dxClampHi)
			dx = dxClampHi;
		m_panX = dx - dx0;
	}

	// То же по вертикали.
	if (devH + 2 * m <= clientH)
		m_panY = 0;
	else
	{
		const int dyLo = client.top + m;
		const int dyHi = client.bottom - devH - m;
		const int dyClampLo = (dyLo < dyHi) ? dyLo : dyHi;
		const int dyClampHi = (dyLo < dyHi) ? dyHi : dyLo;
		int dy = dy0 + m_panY;
		if (dy < dyClampLo)
			dy = dyClampLo;
		else if (dy > dyClampHi)
			dy = dyClampHi;
		m_panY = dy - dy0;
	}
}

// Сдвинуть панораму на (deltaX, deltaY) пикселей клиента и перерисовать.
void CChildView::AddPan(int deltaX, int deltaY)
{
	m_panX += deltaX;
	m_panY += deltaY;
	ClampPan();
	Invalidate(FALSE);
}

// Прямоугольник дисплея на клиенте: центрируется и смещается панорамой.
void CChildView::GetDeviceRect(CRect& rectDevice) const
{
	CRect client;
	GetClientRect(&client);

	int devW = 0;
	int devH = 0;
	GetDeviceSize(devW, devH);

	const int x = client.left + (client.Width() - devW) / 2 + m_panX;
	const int y = client.top + (client.Height() - devH) / 2 + m_panY;
	rectDevice.SetRect(x, y, x + devW, y + devH);
}

// Точка клиента → логические координаты дисплея.
// Возвращает FALSE, если точка вне дисплея проекта.
BOOL CChildView::ClientToLogical(const CPoint& clientPt, int& lx, int& ly) const
{
	CRect device;
	GetDeviceRect(device);
	if (!device.PtInRect(clientPt))
		return FALSE;
	// Обратное к LogicalToDevicePoint преобразование: делим на зум.
	lx = MulDiv(clientPt.x - device.left, 100, m_zoomPercent);
	ly = MulDiv(clientPt.y - device.top, 100, m_zoomPercent);
	const GuProject& project = GuGetProject();
	if (lx < 0 || ly < 0)
		return FALSE;
	if (lx >= (int)project.GetDisplayWidth() || ly >= (int)project.GetDisplayHeight())
		return FALSE;
	return TRUE;
}

// Логическая точка → экранная точка клиента.
void CChildView::LogicalToDevicePoint(int logicalX, int logicalY, int& deviceX, int& deviceY) const
{
	CRect device;
	GetDeviceRect(device);
	deviceX = device.left + MulDiv(logicalX, m_zoomPercent, 100);
	deviceY = device.top + MulDiv(logicalY, m_zoomPercent, 100);
}

// Логический прямоугольник (TG_RECT inclusive) → CRect для GDI.
// Правая/нижняя границы в CRect исключительные, поэтому добавляем +1 пиксель.
void CChildView::LogicalToDevice(const GuRect& logical, CRect& deviceRc) const
{
	int l = 0;
	int t = 0;
	LogicalToDevicePoint((int)logical.left, (int)logical.top, l, t);
	CRect device;
	GetDeviceRect(device);
	// TG_RECT inclusive; GDI Rectangle — right/bottom exclusive.
	const int r = device.left + MulDiv((int)logical.right + 1, m_zoomPercent, 100);
	const int b = device.top + MulDiv((int)logical.bottom + 1, m_zoomPercent, 100);
	deviceRc.SetRect(l, t, r, b);
}

// Элемент под логической точкой: перебор от последнего к первому,
// чтобы верхние (нарисованные позже) элементы имели приоритет.
// Возвращает индекс элемента или -1.
int CChildView::HitTestElement(int lx, int ly) const
{
	const GuScreen* scr = GuGetProject().GetActiveScreen();
	if (scr == NULL)
		return -1;
	for (int i = (int)scr->GetElementCount() - 1; i >= 0; --i)
	{
		const GuElement* elem = scr->GetElement((size_t)i);
		if (elem == NULL)
			continue;
		// Проверка как TGUI_PointInRect (границы включительные).
		if (GuPointInRect(lx, ly, elem->GetPosition()))
			return i;
	}
	return -1;
}

// Экранные координаты четырёх углов прямоугольника (для ручек и рамки).
// Ручки ставятся по внутренним пикселям, чтобы не выходить за границу холста.
void CChildView::LogicalToDeviceCornerPoints(const GuRect& logical, int corners[4][2]) const
{
	CRect rc;
	LogicalToDevice(logical, rc);
	const int r = max(rc.left, rc.right - 1);
	const int b = max(rc.top, rc.bottom - 1);
	corners[0][0] = rc.left;
	corners[0][1] = rc.top;
	corners[1][0] = r;
	corners[1][1] = rc.top;
	corners[2][0] = rc.left;
	corners[2][1] = b;
	corners[3][0] = r;
	corners[3][1] = b;
}

// Какая угловая ручка под точкой клиента; -1 — ни одна.
// Ручка — квадрат kHandleSizePx вокруг угла.
int CChildView::HitTestResizeHandle(const CPoint& clientPt, const GuRect& logical) const
{
	int corners[4][2];
	LogicalToDeviceCornerPoints(logical, corners);
	const int half = kHandleSizePx / 2;
	for (int i = 0; i < 4; ++i)
	{
		CRect handle(
			corners[i][0] - half, corners[i][1] - half,
			corners[i][0] - half + kHandleSizePx, corners[i][1] - half + kHandleSizePx);
		if (handle.PtInRect(clientPt))
			return i;
	}
	return -1;
}

// Нарисовать одну квадратную ручку с центром (cx, cy) и заданным цветом заливки.
void CChildView::DrawHandle(CDC& dc, int cx, int cy, COLORREF color) const
{
	const int half = kHandleSizePx / 2;
	dc.FillSolidRect(cx - half, cy - half, kHandleSizePx, kHandleSizePx, color);
}

// Заливка и рамка в логических px position; на холсте — те же блоки device, что у lcd_ui-текста.
void CChildView::DrawElementFillAndBorder(CDC& dc, const CRect& devicePanel, const GuRect& logicalOuter,
	int cornerRadiusLogical, int borderWidthLogical, COLORREF fillCr, COLORREF borderCr,
	GuLogicalFillPattern fillPattern) const
{
	GuDrawRoundRectFillBorderLogical(
		dc,
		devicePanel.left,
		devicePanel.top,
		m_zoomPercent,
		logicalOuter,
		cornerRadiusLogical,
		borderWidthLogical,
		fillCr,
		borderCr,
		fillPattern);
}

// Нарисовать элементы активного экрана с учётом designPreviewState каждого;
// выделенный элемент дополнительно обводится пунктиром.
void CChildView::DrawElements(CDC& dc, const CRect& device)
{
	const GuScreen* scr = GuGetProject().GetActiveScreen();
	if (scr == NULL)
		return;

	const int sel = GuGetProject().GetSelectedElementIndex();

	for (size_t i = 0; i < scr->GetElementCount(); ++i)
	{
		const GuElement* elem = scr->GetElement(i);
		if (elem == NULL)
			continue;
		// Состояние предпросмотра из группы «Дизайн» хранится у каждого элемента.
		const GuVisualState vis = scr->GetElementDesignPreviewState(i);
		// Заливка без обводки (рамка только у выделенного — DrawSelection).
		const GuBgPaint bgPaint = elem->GetBgPaint();
		if (bgPaint == GuBgPaint_Fill)
		{
			const COLORREF fillCr = GuRgb565ToColorRef(elem->GetBackColorForVisualState(vis));
			const COLORREF borderCr = GuRgb565ToColorRef(elem->GetBorderColorForVisualState(vis));
			DrawElementFillAndBorder(dc, device, elem->GetPosition(),
				(int)elem->GetCornerRadius(), (int)elem->GetBorderWidth(),
				fillCr, borderCr, GuLogicalFill_Solid);
		}
		else if (bgPaint == GuBgPaint_Image)
		{
			// Как BGP_IMAGE на МК: BMP от левого верхнего угла position, без рамки и скругления.
			GuProject& project = GuGetProject();
			const CString& stored = elem->GetBgImageForVisualState(vis);
			const GuElementBgBmp* pBgBmp = NULL;
			if (!stored.IsEmpty())
			{
				const CString absPath = project.ResolveAssetPath(stored);
				if (!absPath.IsEmpty())
					GuElementBgBmpCache::GetOrLoad(absPath, pBgBmp);
			}
			if (pBgBmp != NULL && pBgBmp->IsLoaded())
			{
				const GuRect& pos = elem->GetPosition();
				GuDrawElementBgBmpLogical(
					dc,
					device.left,
					device.top,
					m_zoomPercent,
					(int)pos.left,
					(int)pos.top,
					*pBgBmp,
					(int)project.GetDisplayWidth(),
					(int)project.GetDisplayHeight());
			}
			else
			{
				const COLORREF fillCr = GuRgb565ToColorRef(elem->GetBackColorForVisualState(vis));
				const COLORREF borderCr = GuRgb565ToColorRef(elem->GetBorderColorForVisualState(vis));
				DrawElementFillAndBorder(dc, device, elem->GetPosition(),
					(int)elem->GetCornerRadius(), 0,
					fillCr, borderCr, GuLogicalFill_TransparencyChecker);
			}
		}
		else if (bgPaint == GuBgPaint_Screen)
		{
			// Прозрачный фон экрана: только подложка под текст при необходимости (пока без заливки).
		}

		// Текст рисуется в области GetTextPosition() — она может совпадать
		// с элементом («Весь элемент») или быть задана отдельно.
		const CString& label = elem->GetTextUtf8();
		if (!label.IsEmpty())
		{
			GuProject& project = GuGetProject();
			const GuFont drawFont = project.ResolveElementDrawFont(elem, scr);
			const GuLcdUiFontBitmap* pLcdFont = project.GetFontBitmapForDraw(drawFont);
			COLORREF tx = GuRgb565ToColorRef(elem->GetTextColorForVisualState(vis));
			COLORREF backCr = GuRgb565ToColorRef(elem->GetBackColorForVisualState(vis));
			{
				static int s_drawTracePassesLeft = 3;
				if (s_drawTracePassesLeft > 0)
				{
					--s_drawTracePassesLeft;
					CString labelShort = label;
					if (labelShort.GetLength() > 40)
						labelShort = labelShort.Left(40) + _T("...");
					const BOOL useLcd = (pLcdFont != NULL && project.IsFontSelectionEnabled());
					GuFileTraceWriteF(
						_T("[draw] elem[%u] fontResolve=%u catalogOn=%d bitmap=%s text=\"%s\""),
						(unsigned)i,
						(unsigned)drawFont,
						(int)project.IsFontSelectionEnabled(),
						useLcd ? _T("lcd_ui") : _T("GDI"),
						(LPCTSTR)labelShort);
					if (!useLcd)
					{
						GuFileTraceWriteF(
							_T("[draw]   GDI reason: pLcdFont=%s GuFontIsUnset=%d"),
							pLcdFont != NULL ? _T("ok") : _T("NULL"),
							(int)GuFontIsUnset(drawFont));
					}
				}
			}
			if (pLcdFont != NULL && project.IsFontSelectionEnabled())
			{
				UINT16 lcdOpt = GuLcdUiText_Regular;
				if (bgPaint != GuBgPaint_Fill)
					lcdOpt = GuLcdUiText_TransBack;
				GuLcdUiText::DrawStringInRect(
					dc,
					*pLcdFont,
					label,
					elem->GetTextPosition(),
					elem->GetTextAlignH(),
					elem->GetTextAlignV(),
					lcdOpt,
					device.left,
					device.top,
					m_zoomPercent,
					(int)project.GetDisplayWidth(),
					(int)project.GetDisplayHeight(),
					tx,
					backCr);
			}
			else
			{
				CRect trc;
				LogicalToDevice(elem->GetTextPosition(), trc);
				const int oldBk = dc.SetBkMode(TRANSPARENT);
				COLORREF oldTx = dc.SetTextColor(tx);
				UINT dt = DT_NOPREFIX | DT_END_ELLIPSIS | DT_WORD_ELLIPSIS;
				switch (elem->GetTextAlignH())
				{
				case GuAlignH_Center: dt |= DT_CENTER; break;
				case GuAlignH_Right:  dt |= DT_RIGHT; break;
				default:              dt |= DT_LEFT; break;
				}
				switch (elem->GetTextAlignV())
				{
				case GuAlignV_Center: dt |= DT_VCENTER | DT_SINGLELINE; break;
				case GuAlignV_Bottom: dt |= DT_BOTTOM | DT_SINGLELINE; break;
				default:              dt |= DT_TOP | DT_SINGLELINE; break;
				}
				dc.DrawText(label, &trc, dt);
				dc.SetTextColor(oldTx);
				dc.SetBkMode(oldBk);
			}
		}
	}

	// Выделение рисуем последним, поверх всех элементов.
	if (sel >= 0)
	{
		const GuElement* elem = scr->GetElement((size_t)sel);
		if (elem != NULL)
			DrawSelection(dc, elem->GetPosition(), scr->GetElementDesignLocked((size_t)sel));
	}
}

// Пунктирная рамка выделения и четыре ручки по углам.
void CChildView::DrawSelection(CDC& dc, const GuRect& logical, BOOL lockedFixed)
{
	CRect rc;
	LogicalToDevice(logical, rc);

	// Пунктирная рамка без заливки (NULL_BRUSH), чтобы не закрывать элемент.
	const COLORREF selColor = (lockedFixed != FALSE) ? RGB(110, 110, 110) : RGB(0, 0, 200);
	CPen penSel(PS_DOT, 1, selColor);
	CPen* pOldPen = dc.SelectObject(&penSel);
	CBrush* pNullBrush = CBrush::FromHandle((HBRUSH)GetStockObject(NULL_BRUSH));
	CBrush* pOldBrush = dc.SelectObject(pNullBrush);
	dc.Rectangle(&rc);
	dc.SelectObject(pOldBrush);
	dc.SelectObject(pOldPen);

	int corners[4][2];
	LogicalToDeviceCornerPoints(logical, corners);
	for (int i = 0; i < 4; ++i)
		DrawHandle(dc, corners[i][0], corners[i][1], selColor);
}

// Полная отрисовка холста: серый фон, белый дисплей, сетка, элементы, рамка.
void CChildView::DrawDesignCanvas(CDC& dc)
{
	CRect client;
	GetClientRect(&client);

	// Фон вокруг дисплея — нейтральный серый.
	dc.FillSolidRect(&client, RGB(160, 160, 160));

	CRect device;
	GetDeviceRect(device);
	if (device.IsRectEmpty())
		return;

	// Фон дисплея — цвет активного экрана (TG_SCREEN::backcolor).
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	COLORREF displayFill = RGB(255, 255, 255);
	if (scr != NULL)
		displayFill = GuRgb565ToColorRef(scr->GetBackColor());
	dc.FillSolidRect(&device, displayFill);

	// Подложка «Дизайн» экрана (между фоном и сеткой); не в export tgui.
	if (scr != NULL)
	{
		GuDrawScreenDesignUnderlay(
			dc.GetSafeHdc(),
			device,
			project.ResolveAssetPath(scr->GetDesignUnderlayPath()),
			scr->GetDesignUnderlayTransparency(),
			scr->IsDesignUnderlayDisabled());
	}

	// Сетка рисуется только при включённом флаге «Вид → Сетка → Показать».
	if (project.IsGridVisible())
	{
		const int gridLogical = max(1, (int)project.GetGridSize());
		const int dispW = (int)project.GetDisplayWidth();
		const int dispH = (int)project.GetDisplayHeight();
		CPen penGrid(PS_SOLID, 1, RGB(220, 220, 220));
		CPen* pOldPen = dc.SelectObject(&penGrid);

		// Линии сетки: та же формула device = origin + MulDiv(logical, zoom, 100), что и у элементов.
		// Шаг в device-пикселях накапливал ошибку округления при zoom != 100 %.
		for (int lx = gridLogical; lx < dispW; lx += gridLogical)
		{
			const int x = device.left + MulDiv(lx, m_zoomPercent, 100);
			dc.MoveTo(x, device.top);
			dc.LineTo(x, device.bottom);
		}
		for (int ly = gridLogical; ly < dispH; ly += gridLogical)
		{
			const int y = device.top + MulDiv(ly, m_zoomPercent, 100);
			dc.MoveTo(device.left, y);
			dc.LineTo(device.right, y);
		}

		dc.SelectObject(pOldPen);
	}

	DrawElements(dc, device);

	// Рамка дисплея — тёмная линия в 2 px.
	CPen penFrame(PS_SOLID, 2, RGB(40, 40, 40));
	CPen* pOldPen = dc.SelectObject(&penFrame);
	CBrush* pNullBrush = CBrush::FromHandle((HBRUSH)GetStockObject(NULL_BRUSH));
	CBrush* pOldBrush = dc.SelectObject(pNullBrush);
	dc.Rectangle(&device);
	dc.SelectObject(pOldBrush);
	dc.SelectObject(pOldPen);
}

// Отрисовка через двойную буферизацию: рисуем в память и одним BitBlt
// переносим на экран — так не видно мерцания при перерисовке.
void CChildView::OnPaint()
{
	CPaintDC dc(this);

	CRect client;
	GetClientRect(&client);
	CDC memDC;
	CBitmap bmp;
	if (memDC.CreateCompatibleDC(&dc) && bmp.CreateCompatibleBitmap(&dc, client.Width(), client.Height()))
	{
		CBitmap* pOldBmp = memDC.SelectObject(&bmp);
		DrawDesignCanvas(memDC);
		dc.BitBlt(0, 0, client.Width(), client.Height(), &memDC, 0, 0, SRCCOPY);
		memDC.SelectObject(pOldBmp);
	}
	else
	{
		// Если буфер не создался (мало памяти) — рисуем напрямую.
		DrawDesignCanvas(dc);
	}
}

// Фон не стираем: OnPaint рисует всё сам (чтобы не было мерцания).
BOOL CChildView::OnEraseBkgnd(CDC* /*pDC*/)
{
	return TRUE;
}

// Пересчитать панораму при изменении размера холста.
// Во время перетаскивания разделителя панели свойств перерисовку откладывает родитель.
void CChildView::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	ClampPan();
	CWnd* pParent = GetParent();
	if (pParent != NULL)
	{
		CDesignHostWnd* pHost = static_cast<CDesignHostWnd*>(pParent);
		if (pHost->IsPropSplitterDragging())
			return;
	}
	Invalidate(FALSE);
}

// Колесо мыши: Ctrl — зум, Shift — горизонтальный пан, без модификаторов — вертикальный.
BOOL CChildView::OnMouseWheel(UINT nFlags, short zDelta, CPoint pt)
{
	if (nFlags & MK_CONTROL)
	{
		ScreenToClient(&pt);
		const int step = (zDelta > 0) ? 25 : -25;
		SetZoomPercent(m_zoomPercent + step);
		return TRUE;
	}

	ScreenToClient(&pt);
	const int scrollPx = MulDiv((int)zDelta, kPanWheelStepPx, 120);	// 120 — один щелчок
	if (nFlags & MK_SHIFT)
		AddPan(scrollPx, 0);
	else
		AddPan(0, scrollPx);
	return TRUE;
}

// Запомнить состояние элемента в начале перетаскивания.
// Дальнейшие перемещения считаются относительно этой стартовой геометрии,
// поэтому ошибка округления не накапливается.
void CChildView::BeginDrag(DragMode mode, int elementIndex, int cornerIndex, const CPoint& clientPt)
{
	m_dragMode = mode;
	m_dragElementIndex = elementIndex;
	m_dragResizeCorner = cornerIndex;
	m_dragStartClient = clientPt;

	GuScreen* scr = GuGetProject().GetActiveScreen();
	if (scr == NULL)
		return;
	GuElement* elem = scr->GetElement((size_t)elementIndex);
	if (elem == NULL || scr->GetElementDesignLocked((size_t)elementIndex))
		return;
	m_dragStartRect = elem->GetPosition();
	SetCapture();
}

// Пересчитать геометрию элемента по текущему положению курсора.
// Шаги: смещение → нормализация → минимальный размер → привязка к сетке → клэмп.
void CChildView::UpdateDrag(const CPoint& clientPt)
{
	if (m_dragMode == DragNone || m_dragElementIndex < 0)
		return;

	GuProject& project = GuGetProject();
	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return;
	GuElement* elem = scr->GetElement((size_t)m_dragElementIndex);
	if (elem == NULL)
		return;

	// Стартовая точка в логических координатах (нужна для вычисления смещения).
	int startLx = 0, startLy = 0;
	if (!ClientToLogical(m_dragStartClient, startLx, startLy))
		return;

	// Текущая точка считаем без проверки границ дисплея: элемент можно «дотянуть»
	// до края и дальше клэмп приведёт его сам.
	CRect device;
	GetDeviceRect(device);
	const int curLxFull = MulDiv(clientPt.x - device.left, 100, m_zoomPercent);
	const int curLyFull = MulDiv(clientPt.y - device.top, 100, m_zoomPercent);
	const int dx = curLxFull - startLx;
	const int dy = curLyFull - startLy;

	GuRect rc = m_dragStartRect;
	if (m_dragMode == DragMove)
	{
		// Перемещение: двигаются обе границы.
		rc.left = (INT16)((int)m_dragStartRect.left + dx);
		rc.top = (INT16)((int)m_dragStartRect.top + dy);
		rc.right = (INT16)((int)m_dragStartRect.right + dx);
		rc.bottom = (INT16)((int)m_dragStartRect.bottom + dy);
	}
	else if (m_dragMode == DragResizeCorner)
	{
		// Изменение размера: двигаются только две границы выбранного угла.
		switch (m_dragResizeCorner)
		{
		case kCornerNW:
			rc.left = (INT16)((int)m_dragStartRect.left + dx);
			rc.top = (INT16)((int)m_dragStartRect.top + dy);
			break;
		case kCornerNE:
			rc.right = (INT16)((int)m_dragStartRect.right + dx);
			rc.top = (INT16)((int)m_dragStartRect.top + dy);
			break;
		case kCornerSW:
			rc.left = (INT16)((int)m_dragStartRect.left + dx);
			rc.bottom = (INT16)((int)m_dragStartRect.bottom + dy);
			break;
		case kCornerSE:
		default:
			rc.right = (INT16)((int)m_dragStartRect.right + dx);
			rc.bottom = (INT16)((int)m_dragStartRect.bottom + dy);
			break;
		}
	}

	// Прямоугольник мог «вывернуться» — нормализуем.
	GuRectNormalize(rc);
	// Минимальный размер — шаг сетки (или 1 px), чтобы элемент не исчез.
	const int minSize = max(1, (int)project.GetGridSize());
	if (rc.right - rc.left < minSize)
	{
		// Тянем левую границу — сдвигаем её к правой, иначе растягиваем правую.
		if (m_dragMode == DragResizeCorner && (m_dragResizeCorner == kCornerNW || m_dragResizeCorner == kCornerSW))
			rc.left = (INT16)(rc.right - minSize);
		else
			rc.right = (INT16)(rc.left + minSize);
	}
	if (rc.bottom - rc.top < minSize)
	{
		if (m_dragMode == DragResizeCorner && (m_dragResizeCorner == kCornerNW || m_dragResizeCorner == kCornerNE))
			rc.top = (INT16)(rc.bottom - minSize);
		else
			rc.bottom = (INT16)(rc.top + minSize);
	}

	// Привязка к сетке (если включена в проекте).
	if (project.IsGridSnapEnabled())
	{
		const int g = (int)project.GetGridSize();
		if (m_dragMode == DragMove)
			GuRectSnapMove(rc, g);
		else if (m_dragMode == DragResizeCorner)
			GuRectSnapResizeCorner(rc, g, m_dragResizeCorner);
	}

	// Элемент не может выйти за пределы дисплея.
	GuRectClampToDisplay(rc, project.GetDisplayWidth(), project.GetDisplayHeight());
	elem->SetPosition(rc);
	project.SetModified(TRUE);
	Invalidate(FALSE);
	RefreshDesignStatusBar();
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->UpdateWindowTitle();
}

// Завершить перетаскивание: освободить мышь, сбросить режим,
// перерисовать холст и синхронизировать панель свойств.
void CChildView::EndDrag(const CPoint& clientPt)
{
	UNREFERENCED_PARAMETER(clientPt);
	if (m_dragMode == DragNone)
		return;

	if (GetCapture() == this)
		ReleaseCapture();
	m_dragMode = DragNone;
	m_dragElementIndex = -1;
	Invalidate(FALSE);
	NotifyElementGeometryChanged();
}

// Клик левой кнопкой:
//   1) ручка выделенного элемента → изменение размера;
//   2) попадание в элемент → выделение и перемещение;
//   3) пустое место → снять выделение.
void CChildView::OnLButtonDown(UINT nFlags, CPoint point)
{
	SetFocus();
	GuProject& project = GuGetProject();

	int lx = 0, ly = 0;
	const BOOL inDevice = ClientToLogical(point, lx, ly);

	int hit = -1;
	if (inDevice)
		hit = HitTestElement(lx, ly);

	// Сначала проверяем ручки выделенного элемента: они приоритетнее перемещения.
	const int sel = project.GetSelectedElementIndex();
	GuScreen* activeScr = project.GetActiveScreen();
	if (sel >= 0 && activeScr != NULL)
	{
		const GuElement* selElem = activeScr->GetElement((size_t)sel);
		if (selElem != NULL && !activeScr->GetElementDesignLocked((size_t)sel))
		{
			const int corner = HitTestResizeHandle(point, selElem->GetPosition());
			if (corner >= 0)
			{
				BeginDrag(DragResizeCorner, sel, corner, point);
				return;
			}
		}
	}

	if (hit >= 0)
	{
		// Выбрали элемент: выделяем; перемещение — только если не зафиксирован.
		project.SetSelectedElementIndex(hit);
		const GuElement* hitElem = activeScr->GetElement((size_t)hit);
		if (hitElem != NULL && !activeScr->GetElementDesignLocked((size_t)hit))
			BeginDrag(DragMove, hit, -1, point);
		Invalidate(FALSE);
		RefreshDesignStatusBar();
		CMainFrame* pFrameSel = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrameSel != NULL)
			pFrameSel->RefreshPropertiesPane();
		return;
	}

	// Клик мимо элементов — снимаем выделение.
	project.ClearSelection();
	Invalidate(FALSE);
	RefreshDesignStatusBar();
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshPropertiesPane();
	CWnd::OnLButtonDown(nFlags, point);
}

// Отпускание левой кнопки завершает активное перетаскивание.
void CChildView::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (m_dragMode != DragNone)
		EndDrag(point);
	CWnd::OnLButtonUp(nFlags, point);
}

// Средняя кнопка — панорамирование холста: запоминаем точку и текущий пан.
void CChildView::OnMButtonDown(UINT nFlags, CPoint point)
{
	if (m_middlePanActive)
		return;
	m_middlePanActive = TRUE;
	m_middlePanStartClient = point;
	m_middlePanStartOffsetX = m_panX;
	m_middlePanStartOffsetY = m_panY;
	SetCapture();
	SetFocus();
	CWnd::OnMButtonDown(nFlags, point);
}

// Отпускание средней кнопки — выключаем панорамирование.
void CChildView::OnMButtonUp(UINT nFlags, CPoint point)
{
	if (m_middlePanActive)
	{
		m_middlePanActive = FALSE;
		if (GetCapture() == this)
			ReleaseCapture();
	}
	CWnd::OnMButtonUp(nFlags, point);
}

// Движение мыши: пан средней кнопкой, либо обновление курсора/статусбара,
// либо продолжение перетаскивания элемента.
void CChildView::OnMouseMove(UINT nFlags, CPoint point)
{
	if (m_middlePanActive && (nFlags & MK_MBUTTON))
	{
		// Панорама считается от стартового смещения — без накопления ошибки.
		m_panX = m_middlePanStartOffsetX + (point.x - m_middlePanStartClient.x);
		m_panY = m_middlePanStartOffsetY + (point.y - m_middlePanStartClient.y);
		ClampPan();
		Invalidate(FALSE);
		UpdateCanvasCursorFromPoint(point);
		RefreshDesignStatusBar();
		CWnd::OnMouseMove(nFlags, point);
		return;
	}

	EnableMouseLeaveTracking();
	UpdateCanvasCursorFromPoint(point);
	UpdateHoverResizeHandle(point);
	RefreshDesignStatusBar();

	if (m_dragMode != DragNone && (nFlags & MK_LBUTTON))
		UpdateDrag(point);
	CWnd::OnMouseMove(nFlags, point);
}

// Форма курсора: панорамирование, изменение размера или стандартная стрелка.
BOOL CChildView::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	if (nHitTest == HTCLIENT && pWnd == this)
	{
		if (m_middlePanActive)
		{
			::SetCursor(m_hCursorPan);
			return TRUE;
		}
		if (m_hoverResizeCorner == kCornerNW || m_hoverResizeCorner == kCornerSE)
		{
			::SetCursor(m_hCursorNWSE);
			return TRUE;
		}
		if (m_hoverResizeCorner == kCornerNE || m_hoverResizeCorner == kCornerSW)
		{
			::SetCursor(m_hCursorNESW);
			return TRUE;
		}
	}
	return CWnd::OnSetCursor(pWnd, nHitTest, message);
}

// Курсор ушёл с холста: сбрасываем «горячую» ручку и координаты в статусбаре.
void CChildView::OnMouseLeave()
{
	if (!m_middlePanActive)
		m_hoverResizeCorner = -1;
	m_canvasCursorValid = FALSE;
	RefreshDesignStatusBar();
	CWnd::OnMouseLeave();
}

// Delete на холсте удаляет выделенный элемент (только если фокус на холсте).
void CChildView::OnKeyDown(UINT nKey, UINT nRepCnt, UINT nFlags)
{
	if (nKey == VK_DELETE && GetFocus() == this)
	{
		OnProjectDeleteElement();
		return;
	}
	CWnd::OnKeyDown(nKey, nRepCnt, nFlags);
}

// «Проект → Добавить элемент»: центр нового элемента — под курсором,
// либо центр дисплея, если курсор вне холста.
void CChildView::OnProjectAddElement()
{
	CPoint cursor;
	::GetCursorPos(&cursor);
	ScreenToClient(&cursor);

	const GuProject& project = GuGetProject();
	int centerX = (int)project.GetDisplayWidth() / 2;
	int centerY = (int)project.GetDisplayHeight() / 2;
	int lx = 0;
	int ly = 0;
	if (ClientToLogical(cursor, lx, ly))
	{
		centerX = lx;
		centerY = ly;
	}

	const size_t newIdx = GuGetProject().AddElementOnActiveScreen(centerX, centerY);
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		if (newIdx != (size_t)-1)
		{
			const size_t si = GuGetProject().GetActiveScreenIndex();
			pFrame->GetDesignHost().NotifyElementAdded(si, newIdx);
		}
		pFrame->RefreshAfterSelectionChange();
	}
	else
		RefreshDesignStatusBar();
}

// «Проект → Добавить экран».
void CChildView::OnProjectAddScreen()
{
	const size_t newScr = GuGetProject().AddScreen();
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyScreenAdded(newScr);
		pFrame->RefreshAfterSelectionChange();
	}
}

// «Проект → Удалить экран».
void CChildView::OnProjectDeleteScreen()
{
	GuProject& project = GuGetProject();
	const size_t removedScr = project.GetActiveScreenIndex();
	if (!project.DeleteActiveScreen())
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyScreenRemoved(removedScr);
		pFrame->RefreshAfterSelectionChange();
	}
}

// Серый «Удалить экран», если в проекте единственный экран.
void CChildView::OnUpdateProjectDeleteScreen(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(GuGetProject().GetScreenCount() > 1);
}

// «Проект → Предыдущий экран».
void CChildView::OnProjectPrevScreen()
{
	if (!GuGetProject().SelectPrevScreen())
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

// «Проект → Следующий экран».
void CChildView::OnProjectNextScreen()
{
	if (!GuGetProject().SelectNextScreen())
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

// «Проект → Удалить элемент» (и Delete на холсте).
void CChildView::OnProjectDeleteElement()
{
	const GuProject& project = GuGetProject();
	const int sel = project.GetSelectedElementIndex();
	const GuScreen* scr = project.GetActiveScreen();
	if (sel >= 0 && scr != NULL)
	{
		const GuElement* elem = scr->GetElement((size_t)sel);
		if (elem != NULL && scr->GetElementDesignLocked((size_t)sel))
			return;
	}
	GuProject& projectDel = GuGetProject();
	const size_t siDel = projectDel.GetActiveScreenIndex();
	const int removedElem = projectDel.GetSelectedElementIndex();
	if (!projectDel.DeleteSelectedElement())
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		if (removedElem >= 0)
			pFrame->GetDesignHost().NotifyElementRemoved(siDel, (size_t)removedElem);
		pFrame->RefreshAfterSelectionChange();
	}
}

// Пункт меню «Удалить элемент» доступен только при наличии выделения.
void CChildView::OnUpdateProjectDeleteElement(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const int sel = project.GetSelectedElementIndex();
	BOOL canDelete = (sel >= 0);
	if (canDelete)
	{
		const GuScreen* scr = project.GetActiveScreen();
		const GuElement* elem = (scr != NULL) ? scr->GetElement((size_t)sel) : NULL;
		if (elem != NULL && scr->GetElementDesignLocked((size_t)sel))
			canDelete = FALSE;
	}
	pCmdUI->Enable(canDelete);
}

// «Предыдущий экран» доступен, если активный экран не первый.
void CChildView::OnUpdateProjectPrevScreen(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(GuGetProject().GetActiveScreenIndex() > 0);
}

// «Следующий экран» доступен, если активный экран не последний.
void CChildView::OnUpdateProjectNextScreen(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	pCmdUI->Enable(project.GetActiveScreenIndex() + 1 < project.GetScreenCount());
}
