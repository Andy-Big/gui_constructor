// DesignHostWnd.h : клиентская область главного окна — список экранов, холст и панель свойств.
//
// Раскладка по горизонтали:  [дерево проекта][разделитель][холст][разделитель][панель свойств].
// Ширина дерева и панели свойств меняется перетаскиванием своего разделителя:
// дерево — не уже kScreenListPaneWidthMin и не шире kScreenListPaneWidthMax,
// панель свойств — не уже kPropertiesPaneWidthMin; холсту всегда остаётся место.

#pragma once

#include "GuProjectTreeCtrl.h"
#include "GuPropertiesPane.h"
#include "GuResourcePane.h"
#include "../ChildView.h"

// Клиентская область рамки: список экранов + холст (AFX_IDW_PANE_FIRST).
class CDesignHostWnd : public CWnd
{
	DECLARE_DYNAMIC(CDesignHostWnd)

public:
	CDesignHostWnd();

	CChildView& GetChildView() { return m_wndView; }			// холст конструктора
	GuProjectTreeCtrl& GetProjectTree() { return m_wndProjectTree; }	// дерево проекта слева
	CGuResourcePane& GetResourcePane() { return m_wndResourcePane; }	// панель ресурсов под деревом

	// Перечитать таблицы ресурсов (после импорта/удаления/загрузки .guip).
	void RefreshResourcePane();

	// Полная перестройка дерева (новый документ / загрузка .guip).
	void RebuildProjectTreeFromModel();
	// Инкрементальные правки дерева (без DeleteAllItems).
	void NotifyScreenAdded(size_t screenIndex);
	void NotifyScreenRemoved(size_t removedScreenIndex);
	void NotifyScreenRenamed(size_t screenIndex);
	void NotifyElementAdded(size_t screenIndex, size_t elementIndex);
	void NotifyElementRemoved(size_t screenIndex, size_t removedElementIndex);
	void NotifyElementRenamed(size_t screenIndex, size_t elementIndex);
	// Примитивы фона: вставка/удаление узла в ветке «Фон».
	void NotifyPrimitiveAdded(size_t screenIndex, size_t primitiveIndex);
	void NotifyPrimitiveRemoved(size_t screenIndex, size_t removedPrimitiveIndex);
	// Перестроить панель свойств по текущему выделению.
	void RefreshPropertiesPane();
	void SyncPropertiesPaneGeometry();

	// TRUE — пользователь сейчас тянет любой разделитель (дерева или панели свойств).
	BOOL IsSplitterDragging() const { return m_propSplitterDrag || m_listSplitterDrag || m_leftHSplitterDrag; }

	// TRUE — клавиатурный фокус в панели свойств (в т.ч. встроенный Edit property grid).
	// Нужно, чтобы Del в поле свойства не вызывал «Удалить элемент» с акселератора.
	BOOL IsFocusInPropertiesSubtree() const;
	// TRUE — фокус в дереве проекта (или в его in-place Edit). Нужно, чтобы Del
	// обрабатывало само дерево (удаление экрана/элемента с подтверждением), а не
	// акселератор «Удалить элемент» с холста (fixes.md P2.14).
	BOOL IsFocusInProjectTreeSubtree() const;

	static const int kScreenListPaneWidthDefault = 240;	// ширина дерева проекта по умолчанию, px
	static const int kScreenListPaneWidthMin = 180;		// минимальная ширина левой колонки, px
	static const int kScreenListPaneWidthMax = 480;		// максимальная ширина дерева, px
	static const int kPropertiesPaneWidthDefault = 260;	// ширина панели свойств по умолчанию
	static const int kPropertiesPaneWidthMin = 260;		// минимальная ширина панели свойств
	static const int kCanvasMinWidth = 40;				// минимум, который остаётся холсту
	static const int kSplitterGapPx = 4;				// толщина полосы-разделителя, px
	static const int kResourcePaneHeightDefault = 220;	// высота панели ресурсов по умолчанию, px
	static const int kResourcePaneHeightMin = 160;		// минимум высоты панели ресурсов, px
	static const int kProjectTreeHeightMin = 150;		// минимум высоты дерева проекта, px

protected:
	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);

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
	// Прямоугольник полосы-разделителя панели свойств (пустой, если места нет).
	void GetPropSplitterGapRect(CRect& gap) const;
	// Прямоугольник полосы-разделителя дерева (справа от дерева; пустой, если места нет).
	void GetListSplitterGapRect(CRect& gap) const;
	// Прямоугольник горизонтальной полосы между деревом и панелью ресурсов.
	void GetLeftHSplitterGapRect(CRect& gap) const;
	// Попадает ли точка в полосу-разделитель (с допуском ±2 px).
	BOOL HitTestPropSplitter(CPoint pt) const;
	BOOL HitTestListSplitter(CPoint pt) const;
	BOOL HitTestLeftHSplitter(CPoint pt) const;
	// Ограничить ширину панели свойств разумными пределами.
	void ClampPropertiesPaneWidth();
	// Ограничить ширину дерева пределами kScreenListPaneWidthMin..Max и местом под холст.
	void ClampScreenListPaneWidth();
	// Ограничить высоту панели ресурсов (дереву остаётся не меньше kProjectTreeHeightMin).
	void ClampResourcePaneHeight();
	// Задать ширину панели свойств, ограничить и переложить дочерние окна.
	void SetPropertiesPaneWidth(int width);
	// Задать ширину дерева проекта, ограничить и переложить дочерние окна.
	void SetScreenListPaneWidth(int width);
	// Задать высоту панели ресурсов, ограничить и переложить дочерние окна.
	void SetResourcePaneHeight(int height);
	// Перерисовать только полосу, затронутую перетаскиванием (без мерцания всего холста).
	void InvalidateSplitterBand(const CRect& client,
		const CRect& rcCanvasBefore, const CRect& rcPropsBefore,
		const CRect& gapListBefore, const CRect& gapPropBefore);
	// Завершить перетаскивание разделителя: снять захват, вернуть холсту перерисовку.
	void EndSplitterDrag();

	int  m_screenListPaneWidth;			// текущая ширина дерева проекта, px
	int  m_propertiesPaneWidth;			// текущая ширина панели свойств, px
	BOOL m_listSplitterDrag;			// TRUE — идёт перетаскивание разделителя дерева
	int  m_listSplitterDragStartX;		// X курсора в момент начала перетаскивания дерева
	int  m_listSplitterDragStartWidth;	// ширина дерева в момент начала перетаскивания
	BOOL m_propSplitterDrag;			// TRUE — идёт перетаскивание разделителя панели свойств
	int  m_propSplitterDragStartX;		// X курсора в момент начала перетаскивания
	int  m_propSplitterDragStartWidth;	// ширина панели в момент начала перетаскивания

	BOOL m_leftHSplitterDrag;			// TRUE — идёт перетаскивание разделителя под деревом
	int  m_leftHSplitterDragStartY;		// Y курсора в момент начала перетаскивания, px
	int  m_leftHSplitterDragStartHeight;	// высота панели ресурсов в момент начала, px
	int  m_resourcePaneHeight;			// текущая высота панели ресурсов, px

	GuProjectTreeCtrl m_wndProjectTree;	// дерево: TG_CONFIG → экраны → элементы
	CGuResourcePane   m_wndResourcePane;	// панель ресурсов под деревом (вкладки/поиск/список)
	CChildView        m_wndView;		// холст конструктора
	CGuPropertiesPane m_wndProperties;	// панель свойств выделенного элемента
};
