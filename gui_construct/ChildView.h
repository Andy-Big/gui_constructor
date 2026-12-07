// ChildView.h : холст конструктора CChildView (область экрана проекта).
//
// Холст рисует дисплей проекта (масштабируется), сетку, элементы, выделение
// и ручки изменения размера; обрабатывает выбор элемента, перетаскивание,
// изменение размера, пан и зум.

#pragma once

#include "model/GuTypes.h"
#include "view/GuLogicalPixelDraw.h"

class CChildView : public CWnd
{
public:
	CChildView();

public:
	int GetZoomPercent() const { return m_zoomPercent; }	// масштаб холста, % (25..800)
	// Установить масштаб с ограничением диапазона и перерисовать холст.
	void SetZoomPercent(int percent);
	// Обновить панели строки состояния (zoom, курсор, выделение).
	void RefreshDesignStatusBar();
	// Геометрия выделенного элемента изменилась — обновить статусбар и панель свойств.
	void NotifyElementGeometryChanged();
	// Логические координаты под курсором (FALSE — курсор вне дисплея).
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
	afx_msg void OnProjectDeleteScreen();
	afx_msg void OnUpdateProjectDeleteScreen(CCmdUI* pCmdUI);
	afx_msg void OnProjectPrevScreen();
	afx_msg void OnProjectNextScreen();
	afx_msg void OnProjectDeleteElement();
	afx_msg void OnUpdateProjectDeleteElement(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectPrevScreen(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectNextScreen(CCmdUI* pCmdUI);
	DECLARE_MESSAGE_MAP()

private:
	// Что делает текущее перетаскивание левой кнопкой.
	enum DragMode
	{
		DragNone = 0,		// ничего не тянем
		DragMove,			// перемещение элемента
		DragResizeCorner	// изменение размера за угол
	};

	// Индексы углов элемента (порядок совпадает с массивами в GuTypes).
	static const int kCornerNW = 0;	// левый верхний
	static const int kCornerNE = 1;	// правый верхний
	static const int kCornerSW = 2;	// левый нижний
	static const int kCornerSE = 3;	// правый нижний

	void GetDeviceRect(CRect& rectDevice) const;
	// Экранные координаты клиента → логические координаты дисплея.
	// FALSE, если точка вне дисплея проекта.
	BOOL ClientToLogical(const CPoint& clientPt, int& lx, int& ly) const;
	// TG_RECT inclusive → CRect для GDI (right/bottom exclusive).
	void LogicalToDevice(const GuRect& logical, CRect& deviceRc) const;
	void LogicalToDevicePoint(int logicalX, int logicalY, int& deviceX, int& deviceY) const;

	// Нарисовать весь холст: серый фон, дисплей, сетку, элементы, рамку.
	void DrawDesignCanvas(CDC& dc);
	// Нарисовать элементы активного экрана и выделение выбранного.
	void DrawElements(CDC& dc, const CRect& device);
	// Заливка и рамка элемента — логические пиксели дисплея (превью как на TFT).
	void DrawElementFillAndBorder(CDC& dc, const CRect& devicePanel, const GuRect& logicalOuter,
		int cornerRadiusLogical, int borderWidthLogical, COLORREF fillCr, COLORREF borderCr,
		GuLogicalFillPattern fillPattern = GuLogicalFill_Solid) const;
	// Пунктирная рамка выделения + четыре ручки (lockedFixed — серый стиль).
	void DrawSelection(CDC& dc, const GuRect& logical, BOOL lockedFixed);
	// Одна квадратная ручка изменения размера с центром (cx, cy) и цветом заливки.
	void DrawHandle(CDC& dc, int cx, int cy, COLORREF color) const;

	// Индекс элемента под логической точкой (-1 — нет); перебор сверху вниз.
	int HitTestElement(int lx, int ly) const;
	// Индекс угловой ручки под точкой клиента (-1 — нет).
	int HitTestResizeHandle(const CPoint& clientPt, const GuRect& logical) const;

	// Начать перетаскивание/изменение размера элемента.
	void BeginDrag(DragMode mode, int elementIndex, int cornerIndex, const CPoint& clientPt);
	// Пересчитать геометрию элемента по текущей позиции курсора.
	void UpdateDrag(const CPoint& clientPt);
	// Завершить перетаскивание и обновить связанные панели.
	void EndDrag(const CPoint& clientPt);

	int m_zoomPercent;							// текущий масштаб холста, %
	static const int kZoomMinPercent = 25;		// минимальный масштаб, %
	static const int kZoomMaxPercent = 800;		// максимальный масштаб, %
	static const int kHandleSizePx = 6;			// размер ручки изменения размера, px
	static const int kPanEdgeMarginPx = 50;		// минимальный зазор до края при пане, px
	static const int kPanWheelStepPx = 40;		// сдвиг пана за один шаг колеса, px

	// Экранные координаты четырёх углов прямоугольника: [i][0]=x, [i][1]=y.
	void LogicalToDeviceCornerPoints(const GuRect& logical, int corners[4][2]) const;
	// Сдвинуть панораму и ограничить её видимой областью.
	void AddPan(int deltaX, int deltaY);
	// Не дать уехать холсту за пределы клиентской области.
	void ClampPan();
	// Размер дисплея в экранных пикселях с учётом зума.
	void GetDeviceSize(int& devW, int& devH) const;

	DragMode m_dragMode;		// текущий режим перетаскивания
	int m_dragElementIndex;		// индекс перетаскиваемого элемента (-1 — нет)
	int m_dragResizeCorner;		// индекс угла при изменении размера (-1 — нет)
	GuRect m_dragStartRect;		// геометрия элемента в начале перетаскивания
	CPoint m_dragStartClient;	// позиция курсора в начале перетаскивания

	BOOL m_canvasCursorValid;	// TRUE — m_canvasCursorX/Y актуальны
	int  m_canvasCursorX;		// логический X под курсором
	int  m_canvasCursorY;		// логический Y под курсором

	// Обновить логические координаты курсора по точке клиента.
	void UpdateCanvasCursorFromPoint(CPoint clientPt);
	// Запросить у Windows уведомление WM_MOUSELEAVE (один раз на вход курсора).
	void EnableMouseLeaveTracking();
	// Определить, над какой ручкой находится курсор (для формы курсора).
	void UpdateHoverResizeHandle(CPoint clientPt);

	int      m_hoverResizeCorner;	// угол под курсором (-1 — нет)
	HCURSOR  m_hCursorArrow;		// обычная стрелка
	HCURSOR  m_hCursorNWSE;			// курсор изменения размера NW-SE
	HCURSOR  m_hCursorNESW;			// курсор изменения размера NE-SW
	HCURSOR  m_hCursorPan;			// курсор панорамирования (средняя кнопка)

	int   m_panX;					// смещение панорамы по X от центра, px
	int   m_panY;					// смещение панорамы по Y от центра, px
	BOOL  m_middlePanActive;		// TRUE — идёт панорамирование средней кнопкой
	CPoint m_middlePanStartClient;	// позиция курсора в начале пана
	int   m_middlePanStartOffsetX;	// m_panX в начале пана
	int   m_middlePanStartOffsetY;	// m_panY в начале пана
};
