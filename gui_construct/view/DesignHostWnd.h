// DesignHostWnd.h : клиентская область главного окна — список экранов, холст и панель свойств.
//
// Раскладка по горизонтали:  [список экранов][холст][разделитель][панель свойств].
// Ширина панели свойств меняется перетаскиванием разделителя (не уже kPropertiesPaneWidthMin).

#pragma once

#include "GuProjectTreeCtrl.h"
#include "GuPropertiesPane.h"
#include "../ChildView.h"

// Клиентская область рамки: список экранов + холст (AFX_IDW_PANE_FIRST).
class CDesignHostWnd : public CWnd
{
public:
	CDesignHostWnd();

	CChildView& GetChildView() { return m_wndView; }			// холст конструктора
	GuProjectTreeCtrl& GetProjectTree() { return m_wndProjectTree; }	// дерево проекта слева

	// Полная перестройка дерева (новый документ / загрузка .guip).
	void RebuildProjectTreeFromModel();
	// Инкрементальные правки дерева (без DeleteAllItems).
	void NotifyScreenAdded(size_t screenIndex);
	void NotifyScreenRemoved(size_t removedScreenIndex);
	void NotifyScreenRenamed(size_t screenIndex);
	void NotifyElementAdded(size_t screenIndex, size_t elementIndex);
	void NotifyElementRemoved(size_t screenIndex, size_t removedElementIndex);
	void NotifyElementRenamed(size_t screenIndex, size_t elementIndex);
	// Перестроить панель свойств по текущему выделению.
	void RefreshPropertiesPane();
	void SyncPropertiesPaneGeometry();

	// TRUE — пользователь сейчас тянет разделитель панели свойств
	// (в это время холст не перерисовывается, чтобы не мерцал).
	BOOL IsPropSplitterDragging() const { return m_propSplitterDrag; }

	// TRUE — клавиатурный фокус в панели свойств (в т.ч. встроенный Edit property grid).
	// Нужно, чтобы Del в поле свойства не вызывал «Удалить элемент» с акселератора.
	BOOL IsFocusInPropertiesSubtree() const;

	static const int kScreenListPaneWidth = 200;		// ширина дерева проекта, px
	static const int kPropertiesPaneWidthDefault = 260;	// ширина панели свойств по умолчанию
	static const int kPropertiesPaneWidthMin = 260;		// минимальная ширина панели свойств
	static const int kCanvasMinWidth = 40;				// минимум, который остаётся холсту
	static const int kPropSplitterGapPx = 4;			// толщина полосы-разделителя, px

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
	// Разложить дочерние окна по текущей ширине клиентской области.
	void LayoutChildren();
	// Прямоугольник полосы-разделителя (пустой, если места нет).
	void GetPropSplitterGapRect(CRect& gap) const;
	// Попадает ли точка в полосу-разделитель (с допуском ±2 px).
	BOOL HitTestPropSplitter(CPoint pt) const;
	// Ограничить ширину панели свойств разумными пределами.
	void ClampPropertiesPaneWidth();
	// Задать ширину панели свойств, ограничить и переложить дочерние окна.
	void SetPropertiesPaneWidth(int width);
	// Перерисовать только полосу, затронутую перетаскиванием (без мерцания всего холста).
	void InvalidatePropSplitterBand(const CRect& client, const CRect& rcCanvasBefore, const CRect& rcPropsBefore, const CRect& gapBefore);

	int  m_propertiesPaneWidth;			// текущая ширина панели свойств, px
	BOOL m_propSplitterDrag;			// TRUE — идёт перетаскивание разделителя
	int  m_propSplitterDragStartX;		// X курсора в момент начала перетаскивания
	int  m_propSplitterDragStartWidth;	// ширина панели в момент начала перетаскивания

	GuProjectTreeCtrl m_wndProjectTree;	// дерево: TG_CONFIG → экраны → элементы
	CChildView        m_wndView;		// холст конструктора
	CGuPropertiesPane m_wndProperties;	// панель свойств выделенного элемента
};
