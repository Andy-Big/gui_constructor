// GuProjectTreeCtrl.cpp : дерево проекта (инкрементальные обновления).

#include "stdafx.h"
#include "GuProjectTreeCtrl.h"
#include "GuPropertyUiStrings.h"
#include "../MainFrm.h"
#include "../model/GuProject.h"
#include "../model/GuScreen.h"
#include "../model/GuElement.h"

// --- Раскладка упакованных данных узла дерева в DWORD_PTR (64 бита на x64) ---
// биты  0..23 — индекс элемента на экране со смещением +1 (0 — «узел не элемент»);
// биты 24..55 — индекс экрана (до 4 294 967 295);
// биты 56..63 — тип узла GuProjectTreeNodeKind (1..3).
//
// Смещение +1 у индекса элемента — чтобы явно отличать «нет элемента» от индекса 0
// (fixes.md P2.13): раньше -1 паковалось как 0xFFFF, а распаковывалось в 65535,
// и любая проверка elementIndex < 0 для узла экрана/корня сработала бы неверно.
// Разрядность расширена: прежние 16 бит на индекс молча схлопывали >65535 узлов.
static const int kTreeElementIndexBits = 24;
static const DWORD_PTR kTreeElementIndexMask = (((DWORD_PTR)1) << kTreeElementIndexBits) - 1;

// Упаковать тип узла и индексы в LPARAM дерева (lParam узла CTreeCtrl).
// kind — тип узла (GuProjectTree_Config/Screen/Element);
// screenIndex — индекс экрана в проекте (для корня «Настройки GUI» — 0);
// elementIndex — индекс элемента на экране, -1 — узел не является элементом.
// Возвращает значение для SetItemData/SetItemDataPtr.
DWORD_PTR GuProjectTreePackData(GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex)
{
	// Поле индекса элемента: отрицательный (-1) пишем как 0 (маркер «не элемент»),
	// иначе храним индекс + 1 и обрезаем по разрядности поля.
	const DWORD_PTR elementField =
		(elementIndex < 0) ? 0 : (((DWORD_PTR)elementIndex + 1) & kTreeElementIndexMask);
	const DWORD_PTR k = ((DWORD_PTR)kind & 0xFF) << 56;
	const DWORD_PTR si = ((DWORD_PTR)screenIndex & 0xFFFFFFFF) << kTreeElementIndexBits;
	return k | si | elementField;
}

// Распаковать данные узла дерева (см. GuProjectTreePackData).
// kind — тип узла; screenIndex — индекс экрана; elementIndex — индекс элемента
// или -1, если узел — экран/корень конфигурации.
// Возвращает TRUE, если тип узла допустим (1..3), иначе FALSE.
BOOL GuProjectTreeUnpackData(DWORD_PTR packed, GuProjectTreeNodeKind& kind, size_t& screenIndex, int& elementIndex)
{
	kind = (GuProjectTreeNodeKind)((packed >> 56) & 0xFF);
	screenIndex = (size_t)((packed >> kTreeElementIndexBits) & 0xFFFFFFFF);
	const DWORD_PTR elementField = packed & kTreeElementIndexMask;
	elementIndex = (elementField == 0) ? -1 : (int)(elementField - 1);
	return kind >= GuProjectTree_Config && kind <= GuProjectTree_Element;
}

// Подтверждение удаления экрана (fixes.md P2.16) — единый диалог для контекстного
// меню дерева и для пункта «Проект → Удалить экран» (ChildView::OnProjectDeleteScreen).
// Помимо вопроса об удалении перечисляет зависимые объекты: экраны с prevscreen и
// элементы с childscreen, указывающие на удаляемый экран, — их ссылки модель обнулит
// (GuProject::DeleteScreen → ClearScreenReferences), и пользователь должен это видеть.
// project — документ (только чтение); screenIndex — удаляемый экран.
// Возвращает TRUE, если пользователь выбрал «Да»; FALSE — «Нет», экрана нет или
// он единственный в проекте (инвариант «хотя бы один экран»).
BOOL GuConfirmDeleteScreen(const GuProject& project, size_t screenIndex)
{
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL || project.GetScreenCount() <= 1)
		return FALSE;

	CString msg;
	msg.Format(_T("Удалить экран «%s» со всеми элементами?"), (LPCTSTR)scr->GetName());

	// Счётчики ссылок на этот экран в ДРУГИХ экранах/элементах (сам экран не считается).
	int prevRefs = 0;
	int childRefs = 0;
	project.CountScreenReferences(screenIndex, prevRefs, childRefs);
	if (prevRefs > 0 || childRefs > 0)
	{
		msg += _T("\n\nНа этот экран ссылаются другие объекты:");
		if (prevRefs > 0)
		{
			CString line;
			line.Format(_T("\n- «Род. экран» (prevscreen): %d"), prevRefs);
			msg += line;
		}
		if (childRefs > 0)
		{
			CString line;
			line.Format(_T("\n- «Дочерний экран» (childscreen): %d"), childRefs);
			msg += line;
		}
		msg += _T("\n\nСсылки на удалённый экран будут сброшены.");
	}

	// DEFBUTTON2: по Enter по умолчанию безопасный ответ «Нет».
	return AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

GuProjectTreeCtrl::GuProjectTreeCtrl()
	: m_syncingSelection(FALSE)
	, m_hConfigRoot(NULL)
	, m_dragActive(FALSE)
	, m_dragScreenIndex(0)
	, m_dragFromIndex(0)
	, m_pDragImage(NULL)
	, m_dropAllowed(FALSE)
	, m_dropSlot(0)
	, m_dropMarkerItem(NULL)
	, m_dropMarkerAfter(FALSE)
	, m_dropMarkerValid(FALSE)
{
}

BEGIN_MESSAGE_MAP(GuProjectTreeCtrl, CTreeCtrl)
	ON_NOTIFY_REFLECT(TVN_SELCHANGED, &GuProjectTreeCtrl::OnSelchanged)
	// Перетаскивание элементов для смены порядка отрисовки на экране.
	ON_NOTIFY_REFLECT(TVN_BEGINDRAG, &GuProjectTreeCtrl::OnBegindrag)
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONUP()
	// Контекстное меню экранов и элементов дерева.
	ON_WM_RBUTTONDOWN()
	ON_WM_CAPTURECHANGED()
	ON_WM_KEYDOWN()
END_MESSAGE_MAP()

// Команды контекстного меню дерева. Меню строится программно (не ресурс .rc):
// состав и доступность пунктов зависят от типа узла (экран / элемент).
enum GuProjectTreeContextCmd
{
	GuTreeCmd_InsertScreen = 1,		// вставить новый экран ниже узла
	GuTreeCmd_DuplicateScreen = 2,	// дублировать экран ниже узла
	GuTreeCmd_InsertElement = 3,	// вставить новый элемент
	GuTreeCmd_DuplicateElement = 4,	// дублировать элемент ниже узла
	GuTreeCmd_DeleteScreen = 5,		// удалить экран (с подтверждением)
	GuTreeCmd_DeleteElement = 6		// удалить элемент (с подтверждением)
};

static HTREEITEM InsertTreeChild(
	CTreeCtrl& tree, HTREEITEM parent, LPCTSTR text, DWORD_PTR data, HTREEITEM insertAfter = TVI_LAST)
{
	TVINSERTSTRUCT tvis;
	memset(&tvis, 0, sizeof(tvis));
	tvis.hParent = parent;
	tvis.hInsertAfter = insertAfter;
	tvis.item.mask = TVIF_TEXT | TVIF_PARAM;
	tvis.item.pszText = (LPTSTR)text;
	tvis.item.lParam = (LPARAM)data;
	return tree.InsertItem(&tvis);
}

void GuProjectTreeCtrl::SetItemPackedData(
	HTREEITEM hItem, GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex)
{
	if (hItem == NULL)
		return;
	SetItemData(hItem, (DWORD_PTR)GuProjectTreePackData(kind, screenIndex, elementIndex));
}

CString GuProjectTreeCtrl::ElementTreeLabel(const GuElement* elem)
{
	if (elem == NULL)
		return _T("(элемент)");
	CString label = elem->GetElementName();
	if (label.IsEmpty())
		label = _T("(элемент)");
	return label;
}

BOOL GuProjectTreeCtrl::EnsureConfigRoot()
{
	if (m_hConfigRoot != NULL)
	{
		GuProjectTreeNodeKind kind;
		size_t si = 0;
		int ei = -1;
		if (GuProjectTreeUnpackData((DWORD_PTR)GetItemData(m_hConfigRoot), kind, si, ei)
			&& kind == GuProjectTree_Config)
			return TRUE;
	}
	if (m_hConfigRoot != NULL)
	{
		DeleteItem(m_hConfigRoot);
		m_hConfigRoot = NULL;
	}
	if (GetRootItem() != NULL)
		DeleteAllItems();

	m_hConfigRoot = InsertTreeChild(
		*this, TVI_ROOT, GU_PROP_STR_CONFIG_ROOT,
		GuProjectTreePackData(GuProjectTree_Config, 0, -1));
	Expand(m_hConfigRoot, TVE_EXPAND);
	return m_hConfigRoot != NULL;
}

HTREEITEM GuProjectTreeCtrl::GetScreenTreeItem(size_t screenIndex) const
{
	if (m_hConfigRoot == NULL)
		return NULL;
	HTREEITEM h = GetChildItem(m_hConfigRoot);
	for (size_t i = 0; h != NULL && i < screenIndex; ++i)
		h = GetNextSiblingItem(h);
	return h;
}

HTREEITEM GuProjectTreeCtrl::GetElementTreeItem(size_t screenIndex, size_t elementIndex) const
{
	const HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr == NULL)
		return NULL;
	HTREEITEM h = GetChildItem(hScr);
	for (size_t i = 0; h != NULL && i < elementIndex; ++i)
		h = GetNextSiblingItem(h);
	return h;
}

void GuProjectTreeCtrl::ReindexElementBranch(size_t screenIndex)
{
	const HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr == NULL)
		return;
	int ei = 0;
	for (HTREEITEM h = GetChildItem(hScr); h != NULL; h = GetNextSiblingItem(h))
	{
		SetItemPackedData(h, GuProjectTree_Element, screenIndex, ei);
		++ei;
	}
}

void GuProjectTreeCtrl::ReindexScreenBranchesFrom(size_t firstScreenIndex)
{
	HTREEITEM hScr = GetScreenTreeItem(firstScreenIndex);
	for (size_t si = firstScreenIndex; hScr != NULL; ++si, hScr = GetNextSiblingItem(hScr))
	{
		SetItemPackedData(hScr, GuProjectTree_Screen, si, -1);
		ReindexElementBranch(si);
	}
}

void GuProjectTreeCtrl::RebuildFromProject()
{
	m_syncingSelection = TRUE;
	DeleteAllItems();
	m_hConfigRoot = NULL;

	const GuProject& project = GuGetProject();
	EnsureConfigRoot();

	for (size_t si = 0; si < project.GetScreenCount(); ++si)
		OnScreenAdded(si);

	Expand(m_hConfigRoot, TVE_EXPAND);
	SyncSelectionFromProject();
	m_syncingSelection = FALSE;
}

void GuProjectTreeCtrl::OnScreenAdded(size_t screenIndex)
{
	if (!EnsureConfigRoot())
		return;

	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return;

	HTREEITEM insertAfter = TVI_FIRST;
	if (screenIndex > 0)
	{
		const HTREEITEM hPrev = GetScreenTreeItem(screenIndex - 1);
		if (hPrev != NULL)
			insertAfter = hPrev;
	}

	const HTREEITEM hScr = InsertTreeChild(
		*this, m_hConfigRoot, scr->GetName(),
		GuProjectTreePackData(GuProjectTree_Screen, screenIndex, -1),
		insertAfter == TVI_FIRST ? TVI_FIRST : insertAfter);

	if (hScr == NULL)
		return;

	for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
	{
		const GuElement* elem = scr->GetElement(ei);
		if (elem == NULL)
			continue;
		InsertTreeChild(
			*this, hScr, ElementTreeLabel(elem),
			GuProjectTreePackData(GuProjectTree_Element, screenIndex, (int)ei));
	}
	Expand(hScr, TVE_EXPAND);

	// Экран мог быть вставлен не в конец списка (контекстное меню «Вставить новый
	// экран»/«Дублировать экран»): экраны ниже сдвинулись на одну позицию, а в их
	// узлах хранятся старые индексы. Без переиндексации, например, узел «Экран2»
	// остаётся с индексом 1, который теперь принадлежит новому «Экран3», и выбор
	// «Экран2» переключал бы активным чужой экран. Переиндексация затрагивает
	// только экраны от вставленного и ниже; при новом документе (последовательное
	// добавление в конец) она ничего не меняет.
	ReindexScreenBranchesFrom(screenIndex);
}

void GuProjectTreeCtrl::OnScreenRemoved(size_t removedScreenIndex)
{
	const HTREEITEM h = GetScreenTreeItem(removedScreenIndex);
	if (h != NULL)
		DeleteItem(h);
	ReindexScreenBranchesFrom(removedScreenIndex);
}

void GuProjectTreeCtrl::OnScreenRenamed(size_t screenIndex)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	const HTREEITEM h = GetScreenTreeItem(screenIndex);
	if (scr != NULL && h != NULL)
		SetItemText(h, scr->GetName());
}

void GuProjectTreeCtrl::OnElementAdded(size_t screenIndex, size_t elementIndex)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return;
	const GuElement* elem = scr->GetElement(elementIndex);
	if (elem == NULL)
		return;

	HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr == NULL)
	{
		OnScreenAdded(screenIndex);
		hScr = GetScreenTreeItem(screenIndex);
		if (hScr == NULL)
			return;
	}

	HTREEITEM insertAfter = TVI_LAST;
	if (elementIndex > 0)
	{
		const HTREEITEM hPrev = GetElementTreeItem(screenIndex, elementIndex - 1);
		if (hPrev != NULL)
			insertAfter = hPrev;
	}

	InsertTreeChild(
		*this, hScr, ElementTreeLabel(elem),
		GuProjectTreePackData(GuProjectTree_Element, screenIndex, (int)elementIndex),
		insertAfter == TVI_LAST ? TVI_LAST : insertAfter);

	ReindexElementBranch(screenIndex);
}

void GuProjectTreeCtrl::OnElementRemoved(size_t screenIndex, size_t removedElementIndex)
{
	const HTREEITEM h = GetElementTreeItem(screenIndex, removedElementIndex);
	if (h != NULL)
		DeleteItem(h);
	ReindexElementBranch(screenIndex);
}

void GuProjectTreeCtrl::OnElementRenamed(size_t screenIndex, size_t elementIndex)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return;
	const GuElement* elem = scr->GetElement(elementIndex);
	const HTREEITEM h = GetElementTreeItem(screenIndex, elementIndex);
	if (elem != NULL && h != NULL)
		SetItemText(h, ElementTreeLabel(elem));
}

static HTREEITEM FindTreeItemByPackedData(CTreeCtrl& tree, HTREEITEM hItem, DWORD_PTR targetData)
{
	while (hItem != NULL)
	{
		if ((DWORD_PTR)tree.GetItemData(hItem) == targetData)
			return hItem;
		const HTREEITEM found = FindTreeItemByPackedData(tree, tree.GetChildItem(hItem), targetData);
		if (found != NULL)
			return found;
		hItem = tree.GetNextSiblingItem(hItem);
	}
	return NULL;
}

void GuProjectTreeCtrl::SyncSelectionFromProject()
{
	if (m_hConfigRoot == NULL)
		return;

	const GuProject& project = GuGetProject();
	DWORD_PTR want = 0;
	if (project.IsProjectConfigSelected())
		want = GuProjectTreePackData(GuProjectTree_Config, 0, -1);
	else
	{
		const int selElem = project.GetSelectedElementIndex();
		if (selElem >= 0)
			want = GuProjectTreePackData(GuProjectTree_Element, project.GetActiveScreenIndex(), selElem);
		else
			want = GuProjectTreePackData(GuProjectTree_Screen, project.GetActiveScreenIndex(), -1);
	}

	m_syncingSelection = TRUE;
	HTREEITEM hHit = FindTreeItemByPackedData(*this, m_hConfigRoot, want);
	if (hHit != NULL)
		SelectItem(hHit);
	else
		SelectItem(m_hConfigRoot);
	m_syncingSelection = FALSE;
}

void GuProjectTreeCtrl::OnUserSelection(DWORD_PTR itemData)
{
	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData(itemData, kind, screenIndex, elementIndex))
		return;

	GuProject& project = GuGetProject();
	switch (kind)
	{
	case GuProjectTree_Config:
		project.SelectProjectConfig();
		break;
	case GuProjectTree_Screen:
		if (screenIndex < project.GetScreenCount())
		{
			project.SetActiveScreenIndex(screenIndex);
			project.ClearSelection();
		}
		break;
	case GuProjectTree_Element:
		if (screenIndex < project.GetScreenCount())
		{
			project.SetActiveScreenIndex(screenIndex);
			project.SetSelectedElementIndex(elementIndex);
		}
		break;
	default:
		return;
	}

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

void GuProjectTreeCtrl::OnSelchanged(NMHDR* /*pNMHDR*/, LRESULT* pResult)
{
	if (m_syncingSelection)
	{
		*pResult = 0;
		return;
	}
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel == NULL)
	{
		*pResult = 0;
		return;
	}
	OnUserSelection((DWORD_PTR)GetItemData(hSel));
	*pResult = 0;
}

// Начало перетаскивания узла дерева (уведомление TVN_BEGINDRAG).
// Перетаскивать разрешено только элементы экрана: корень «Настройки GUI»
// и сами экраны — статичные узлы иерархии.
// pNMHDR — NMTREEVIEW: itemNew — перетаскиваемый узел, ptDrag — точка начала drag.
// pResult — стандартный код уведомления (0).
void GuProjectTreeCtrl::OnBegindrag(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMTREEVIEW pNMTreeView = reinterpret_cast<LPNMTREEVIEW>(pNMHDR);
	*pResult = 0;

	// Разбираем упакованные данные узла: нужны экран и индекс элемента.
	// lParam узла берём у контрола по hItem из уведомления (в itemNew он не гарантирован).
	const HTREEITEM hItem = pNMTreeView->itemNew.hItem;
	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hItem), kind, screenIndex, elementIndex))
		return;
	if (kind != GuProjectTree_Element || elementIndex < 0)
		return;

	// Один элемент переставлять некуда — перетаскивание не начинаем.
	const GuScreen* scr = GuGetProject().GetScreen(screenIndex);
	if (scr == NULL || scr->GetElementCount() < 2)
		return;

	m_dragActive = TRUE;
	m_dragScreenIndex = screenIndex;
	m_dragFromIndex = (size_t)elementIndex;
	m_dropAllowed = FALSE;
	m_dropSlot = 0;

	// «Призрак» узла создаёт сам контрол дерева; владеет им класс (удаляем в EndElementDrag).
	m_pDragImage = CreateDragImage(hItem);
	if (m_pDragImage != NULL)
	{
		// Смещение по X, чтобы подпись узла не закрывала точку броска.
		m_pDragImage->BeginDrag(0, CPoint(16, 0));
		m_pDragImage->DragEnter(this, pNMTreeView->ptDrag);
	}
	// Захват мыши: пока кнопка нажата, сообщения приходят в дерево,
	// даже если курсор вышел за его пределы.
	SetCapture();
}

// Перемещение мыши во время перетаскивания: автопрокрутка у краёв и
// обновление линии вставки под курсором. Вне drag — обычная обработка контрола.
void GuProjectTreeCtrl::OnMouseMove(UINT nFlags, CPoint point)
{
	if (!m_dragActive)
	{
		CTreeCtrl::OnMouseMove(nFlags, point);
		return;
	}

	// Автопрокрутка: у верхнего/нижнего края прокручиваем по строке за событие,
	// иначе до невидимых строк списка не «дотянуться».
	const int kAutoScrollMarginPx = 16;
	CRect rcClient;
	GetClientRect(&rcClient);
	if (point.y < rcClient.top + kAutoScrollMarginPx)
	{
		// Прокрутка перерисует клиент — линию убираем заранее, чтобы не «залипла».
		EraseDropMarker();
		SendMessage(WM_VSCROLL, SB_LINEUP, 0);
	}
	else if (point.y > rcClient.bottom - kAutoScrollMarginPx)
	{
		EraseDropMarker();
		SendMessage(WM_VSCROLL, SB_LINEDOWN, 0);
	}

	if (m_pDragImage != NULL)
		m_pDragImage->DragMove(point);
	UpdateDropMarker(point);
}

// Отпускание левой кнопки мыши: завершить перетаскивание и применить порядок.
// point — точка отпускания в клиентских координатах дерева.
void GuProjectTreeCtrl::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (!m_dragActive)
	{
		CTreeCtrl::OnLButtonUp(nFlags, point);
		return;
	}
	// Пересчитываем позицию вставки по фактической точке отпускания
	// (последний WM_MOUSEMOVE мог прийти в другую точку).
	UpdateDropMarker(point);
	EndElementDrag(TRUE);
}

// Вычислить позицию вставки slot по точке броска point (клиентские координаты).
// markerItem/markerAfter — где нарисовать линию вставки (узел и «под ним/над ним»).
// Возвращает FALSE, если бросать в эту точку нельзя: пустое место, корень
// «Настройки GUI» или узел другого экрана (переставляем только внутри экрана).
BOOL GuProjectTreeCtrl::ComputeDropSlot(
	CPoint point, size_t& slot, HTREEITEM& markerItem, BOOL& markerAfter) const
{
	slot = 0;
	markerItem = NULL;
	markerAfter = FALSE;

	const HTREEITEM hTarget = HitTest(point);
	if (hTarget == NULL)
		return FALSE;

	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hTarget), kind, screenIndex, elementIndex))
		return FALSE;
	// Переставляем элементы только внутри одного экрана.
	if (screenIndex != m_dragScreenIndex)
		return FALSE;

	if (kind == GuProjectTree_Element && elementIndex >= 0)
	{
		CRect rcItem;
		if (!GetItemRect(hTarget, &rcItem, TRUE))
			return FALSE;
		// Верхняя половина строки — вставка перед элементом, нижняя — после.
		const BOOL after = point.y > rcItem.CenterPoint().y;
		slot = (size_t)elementIndex + (after ? 1 : 0);
		markerItem = hTarget;
		markerAfter = after;
		return TRUE;
	}

	if (kind == GuProjectTree_Screen)
	{
		// Бросок на заголовок экрана — в конец списка: элемент рисуется поверх остальных.
		// Линию рисуем под последним элементом (под заголовком она выглядела бы
		// как вставка перед первым элементом, хотя это не так).
		const GuScreen* scr = GuGetProject().GetScreen(m_dragScreenIndex);
		if (scr == NULL || scr->GetElementCount() == 0)
			return FALSE;
		slot = scr->GetElementCount();
		markerItem = GetElementTreeItem(m_dragScreenIndex, slot - 1);
		markerAfter = TRUE;
		return markerItem != NULL;
	}

	return FALSE;	// корень «Настройки GUI»
}

// Обновить состояние вставки под курсором и перерисовать линию, если позиция изменилась.
// point — текущая точка курсора в клиентских координатах дерева.
void GuProjectTreeCtrl::UpdateDropMarker(CPoint point)
{
	size_t slot = 0;
	HTREEITEM markerItem = NULL;
	BOOL markerAfter = FALSE;
	const BOOL allowed = ComputeDropSlot(point, slot, markerItem, markerAfter);

	// Позиция не изменилась — линию не трогаем (меньше мерцания при движении).
	if (allowed == m_dropAllowed
		&& (!allowed || (markerItem == m_dropMarkerItem && markerAfter == m_dropMarkerAfter)))
	{
		if (allowed)
			m_dropSlot = slot;
		return;
	}

	// «Призрак» на время перерисовки линии прячем, иначе он мигает.
	if (m_pDragImage != NULL)
		m_pDragImage->DragShowNolock(FALSE);
	EraseDropMarker();
	m_dropAllowed = allowed;
	m_dropSlot = slot;
	if (allowed)
		DrawDropMarker(markerItem, markerAfter);
	if (m_pDragImage != NULL)
		m_pDragImage->DragShowNolock(TRUE);
}

// Нарисовать линию вставки: 2 px по верхней или нижней границе строки узла.
// hItem — узел, относительно которого рисуется линия; after — TRUE для линии под узлом.
void GuProjectTreeCtrl::DrawDropMarker(HTREEITEM hItem, BOOL after)
{
	CRect rcItem;
	if (hItem == NULL || !GetItemRect(hItem, &rcItem, TRUE))
		return;
	// bTextOnly = TRUE: прямоугольник во всю ширину клиента — линия на всю строку.
	const int y = after ? rcItem.bottom : rcItem.top;
	m_dropMarkerRect.SetRect(rcItem.left, y - 1, rcItem.right, y + 1);
	CClientDC dc(this);
	dc.FillSolidRect(m_dropMarkerRect, RGB(0, 0, 0));
	m_dropMarkerItem = hItem;
	m_dropMarkerAfter = after;
	m_dropMarkerValid = TRUE;
}

// Стереть линию вставки: перерисовываем только её полосу, чтобы не мигал весь список.
void GuProjectTreeCtrl::EraseDropMarker()
{
	if (m_dropMarkerValid)
	{
		InvalidateRect(m_dropMarkerRect, FALSE);
		// UpdateWindow убирает линию сразу; иначе она останется до следующего WM_PAINT.
		UpdateWindow();
	}
	m_dropMarkerValid = FALSE;
	m_dropMarkerRect.SetRectEmpty();
	m_dropMarkerItem = NULL;
	m_dropMarkerAfter = FALSE;
}

// Завершить перетаскивание.
// applyDrop == TRUE — применить новый порядок (если бросок допустим),
// FALSE — просто отменить (Esc, потеря захвата мыши).
void GuProjectTreeCtrl::EndElementDrag(BOOL applyDrop)
{
	// Флаг сбрасываем первым: ReleaseCapture ниже вызовет WM_CAPTURECHANGED,
	// и рекурсивного вызова этого метода быть не должно.
	m_dragActive = FALSE;

	if (m_pDragImage != NULL)
	{
		m_pDragImage->DragLeave(this);
		m_pDragImage->EndDrag();
		delete m_pDragImage;		// CreateDragImage выделяет CImageList динамически
		m_pDragImage = NULL;
	}
	EraseDropMarker();

	// Запоминаем параметры до сброса состояния: они нужны для применения порядка.
	const size_t screenIndex = m_dragScreenIndex;
	const size_t fromIndex = m_dragFromIndex;
	const size_t slot = m_dropSlot;
	const BOOL apply = applyDrop && m_dropAllowed;

	if (::GetCapture() == GetSafeHwnd())
		ReleaseCapture();

	m_dropAllowed = FALSE;
	m_dropSlot = 0;

	if (!apply)
		return;

	// Переставляем элемент в модели; при отсутствии изменений ничего не перерисовываем.
	GuProject& project = GuGetProject();
	if (!project.MoveElement(screenIndex, fromIndex, slot))
		return;

	// Порядок узлов в дереве должен совпадать с моделью, затем обновляем холст/свойства.
	RebuildElementBranch(screenIndex);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

// Перестроить только ветку элементов одного экрана (после смены порядка).
// Полный RebuildFromProject здесь не нужен: остальные узлы не меняются.
// screenIndex — индекс экрана, ветку которого перестраиваем.
void GuProjectTreeCtrl::RebuildElementBranch(size_t screenIndex)
{
	const HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr == NULL)
		return;

	// На время удаления/вставки узлов подавляем TVN_SELCHANGED: иначе контрол
	// может отправить уведомление при удалении выделенного узла и сбросить выделение.
	m_syncingSelection = TRUE;
	HTREEITEM h = GetChildItem(hScr);
	while (h != NULL)
	{
		const HTREEITEM hNext = GetNextSiblingItem(h);
		DeleteItem(h);
		h = hNext;
	}

	// Заново вставляем элементы в новом порядке; индексы в данных узлов — по модели.
	const GuScreen* scr = GuGetProject().GetScreen(screenIndex);
	if (scr != NULL)
	{
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			const GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			InsertTreeChild(
				*this, hScr, ElementTreeLabel(elem),
				GuProjectTreePackData(GuProjectTree_Element, screenIndex, (int)ei));
		}
	}
	Expand(hScr, TVE_EXPAND);
	m_syncingSelection = FALSE;

	// Модель уже хранит новый индекс выделенного элемента — подсветить его и показать.
	SyncSelectionFromProject();
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel != NULL)
		EnsureVisible(hSel);
}

// Потеря захвата мыши (Alt+Tab, открытие меню, клик в другое окно) — отмена drag.
void GuProjectTreeCtrl::OnCaptureChanged(CWnd* pWnd)
{
	if (m_dragActive)
		EndElementDrag(FALSE);
	CTreeCtrl::OnCaptureChanged(pWnd);
}

// Esc во время перетаскивания — отмена без изменения порядка элементов;
// Ctrl+↑ / Ctrl+↓ — сдвиг выделенного элемента в порядке отрисовки на одну позицию;
// Delete — удаление выделенного экрана/элемента с подтверждением (как в контекстном меню).
void GuProjectTreeCtrl::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (m_dragActive && nChar == VK_ESCAPE)
	{
		EndElementDrag(FALSE);
		return;
	}

	// Ctrl+↑ / Ctrl+↓. Обработчик живёт в дереве, поэтому клавиши срабатывают
	// только когда клавиатурный фокус действительно в этом списке (не на холсте
	// и не в полях панели свойств — там свои обработчики).
	// m_dragActive исключаем: во время перетаскивания порядок применяется мышью.
	const BOOL ctrlPressed = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
	if (ctrlPressed && !m_dragActive && (nChar == VK_UP || nChar == VK_DOWN))
	{
		// Клавишу «съедаем» только если сдвиг действительно выполнен: когда выделен
		// экран/корень или элемент уже на краю списка, отдаём её контролу, иначе
		// перестаёт работать обычная прокрутка списка (fixes.md P2.14).
		if (MoveSelectedElementByKeyboard(nChar == VK_UP ? -1 : 1))
			return;
	}

	// Delete: удаляем выделенный узел тем же путём, что и контекстное меню
	// (одно подтверждение, проверка «последнего экрана» и «замка» элемента).
	if (nChar == VK_DELETE && !m_dragActive)
	{
		if (DeleteSelectedItemByKeyboard())
			return;
	}

	CTreeCtrl::OnKeyDown(nChar, nRepCnt, nFlags);
}

// Удалить выделенный в дереве узел по клавише Delete (fixes.md P2.14).
// Само удаление выполняет ExecuteContextCommand — тот же код, что и для контекстного
// меню, поэтому подтверждение и ограничения (последний экран, «замок» элемента)
// совпадают с меню. Возвращает TRUE, если клавиша обработана (команда запущена,
// в том числе когда пользователь отказался в диалоге подтверждения);
// FALSE — удалять нечего: корень «Настройки GUI», единственный экран или
// зафиксированный элемент (тогда клавиша уходит базовому классу).
BOOL GuProjectTreeCtrl::DeleteSelectedItemByKeyboard()
{
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel == NULL)
		return FALSE;

	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hSel), kind, screenIndex, elementIndex))
		return FALSE;

	const GuProject& project = GuGetProject();
	if (kind == GuProjectTree_Screen)
	{
		// Последний экран не удаляется — как серый пункт «Удалить экран» в меню.
		if (project.GetScreenCount() <= 1)
			return FALSE;
		ExecuteContextCommand(GuTreeCmd_DeleteScreen, kind, screenIndex, -1);
		return TRUE;
	}

	if (kind == GuProjectTree_Element && elementIndex >= 0)
	{
		// Зафиксированный («замок» группы «Дизайн») элемент не удаляется.
		const GuScreen* scr = project.GetScreen(screenIndex);
		if (scr == NULL || scr->GetElementDesignLocked((size_t)elementIndex))
			return FALSE;
		ExecuteContextCommand(GuTreeCmd_DeleteElement, kind, screenIndex, elementIndex);
		return TRUE;
	}

	// Корень «Настройки GUI» (GuProjectTree_Config) удалять нельзя.
	return FALSE;
}

// Сдвинуть выделенный элемент по дереву на delta позиций в порядке отрисовки.
// delta — направление: -1 — на одну строку выше (раньше в списке = ниже на холсте),
// +1 — на одну строку ниже (позже в списке = поверх остальных).
// Возвращает TRUE, если порядок действительно изменился; FALSE — выделен не элемент,
// элементов меньше двух или элемент уже на краю списка.
BOOL GuProjectTreeCtrl::MoveSelectedElementByKeyboard(int delta)
{
	if (delta == 0)
		return FALSE;

	// Переставляем только элементы: корень «Настройки GUI» и заголовки экранов
	// — статичные узлы иерархии (как и при перетаскивании мышью).
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel == NULL)
		return FALSE;

	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hSel), kind, screenIndex, elementIndex))
		return FALSE;
	if (kind != GuProjectTree_Element || elementIndex < 0)
		return FALSE;

	GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;

	const size_t count = scr->GetElementCount();
	const size_t fromIndex = (size_t)elementIndex;

	// Новый слот вставки в модели (см. GuScreen::MoveElementToSlot):
	// вверх — место предыдущего элемента, вниз — сразу за следующим.
	// На краях списка сдвиг невозможен.
	if (delta < 0)
	{
		if (fromIndex == 0)
			return FALSE;
	}
	else
	{
		if (fromIndex + 1 >= count)
			return FALSE;
	}
	const size_t slotIndex = (delta < 0) ? fromIndex - 1 : fromIndex + 2;

	if (!project.MoveElement(screenIndex, fromIndex, slotIndex))
		return FALSE;

	// Порядок узлов дерева приводим к модели, затем обновляем холст,
	// панель свойств и строку состояния.
	RebuildElementBranch(screenIndex);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
	return TRUE;
}

// Правая кнопка мыши в дереве: выделяем узел под курсором (чтобы подсветка
// соответствовала объекту, к которому относится меню) и показываем контекстное
// меню для экрана или элемента. Корень «Настройки GUI» меню не имеет.
// nFlags — состояние клавиш; point — точка нажатия в клиентских координатах.
void GuProjectTreeCtrl::OnRButtonDown(UINT nFlags, CPoint point)
{
	CTreeCtrl::OnRButtonDown(nFlags, point);

	// Во время перетаскивания элемента меню не показываем: его модальный цикл
	// конфликтует с захватом мыши и линией вставки.
	if (m_dragActive)
		return;

	const HTREEITEM hItem = HitTest(point);
	if (hItem == NULL)
		return;

	// Выделение узла переводит выбор в модель (экран/элемент) — команды меню
	// применяются к тому объекту, на котором вызвано меню.
	SelectItem(hItem);
	SetFocus();

	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hItem), kind, screenIndex, elementIndex))
		return;
	if (kind != GuProjectTree_Screen && kind != GuProjectTree_Element)
		return;

	// Меню строится программно: у экранов и элементов разный набор пунктов.
	CMenu menu;
	if (!menu.CreatePopupMenu())
		return;

	const GuProject& project = GuGetProject();
	if (kind == GuProjectTree_Screen)
	{
		menu.AppendMenu(MF_STRING, GuTreeCmd_InsertScreen, _T("Вставить новый экран"));
		menu.AppendMenu(MF_STRING, GuTreeCmd_DuplicateScreen, _T("Дублировать экран"));
		menu.AppendMenu(MF_STRING, GuTreeCmd_InsertElement, _T("Вставить новый элемент"));
		menu.AppendMenu(MF_SEPARATOR);
		// Последний экран удалять нельзя (инвариант проекта: хотя бы один экран).
		const UINT deleteFlags = (project.GetScreenCount() > 1)
			? MF_STRING : (MF_STRING | MF_GRAYED);
		menu.AppendMenu(deleteFlags, GuTreeCmd_DeleteScreen, _T("Удалить экран"));
	}
	else
	{
		menu.AppendMenu(MF_STRING, GuTreeCmd_InsertElement, _T("Вставить новый элемент"));
		menu.AppendMenu(MF_STRING, GuTreeCmd_DuplicateElement, _T("Дублировать элемент"));
		menu.AppendMenu(MF_SEPARATOR);
		// Зафиксированный («замок» группы «Дизайн») элемент не удаляем —
		// как и пункт меню «Проект → Удалить элемент».
		const GuScreen* scr = project.GetScreen(screenIndex);
		const BOOL locked = (scr != NULL && elementIndex >= 0)
			? scr->GetElementDesignLocked((size_t)elementIndex) : FALSE;
		menu.AppendMenu(MF_STRING | (locked ? MF_GRAYED : 0),
			GuTreeCmd_DeleteElement, _T("Удалить элемент"));
	}

	CPoint screenPt = point;
	ClientToScreen(&screenPt);
	// Меню должно получить фокус, иначе оно не закроется по клику вне его.
	SetForegroundWindow();
	// TPM_RETURNCMD: TrackPopupMenu сам возвращает выбранную команду и не
	// отправляет WM_COMMAND — отдельные ON_COMMAND-обработчики не нужны.
	const UINT cmd = (UINT)menu.TrackPopupMenu(
		TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
		screenPt.x, screenPt.y, this);
	menu.DestroyMenu();

	if (cmd != 0)
		ExecuteContextCommand(cmd, kind, screenIndex, elementIndex);
}

// Выполнить команду контекстного меню дерева.
// cmd — GuTreeCmd_*; kind/screenIndex/elementIndex — узел, на котором вызвано меню.
// После изменения модели обновляем только затронутую ветку дерева и связанные панели.
void GuProjectTreeCtrl::ExecuteContextCommand(
	UINT cmd, GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex)
{
	GuProject& project = GuGetProject();
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	CDesignHostWnd* host = (pFrame != NULL) ? &pFrame->GetDesignHost() : NULL;

	switch (cmd)
	{
	case GuTreeCmd_InsertScreen:
	{
		// Новый экран — сразу за «этим» (ниже в дереве), он же становится активным.
		const size_t newIndex = project.InsertScreenAt(screenIndex + 1);
		if (host != NULL)
			host->NotifyScreenAdded(newIndex);
		break;
	}
	case GuTreeCmd_DuplicateScreen:
	{
		const size_t newIndex = project.DuplicateScreen(screenIndex);
		if (newIndex == (size_t)-1)
			return;
		if (host != NULL)
			host->NotifyScreenAdded(newIndex);
		break;
	}
	case GuTreeCmd_DeleteScreen:
	{
		const GuScreen* scr = project.GetScreen(screenIndex);
		if (scr == NULL || project.GetScreenCount() <= 1)
			return;
		if (!GuConfirmDeleteScreen(project, screenIndex))
			return;
		if (!project.DeleteScreen(screenIndex))
			return;
		if (host != NULL)
			host->NotifyScreenRemoved(screenIndex);
		break;
	}
	case GuTreeCmd_InsertElement:
	{
		// Центр вставки — центр дисплея. Для узла экрана элемент идёт в конец
		// списка (поверх остальных), для узла элемента — сразу под ним.
		const size_t insertIndex = (kind == GuProjectTree_Element && elementIndex >= 0)
			? (size_t)elementIndex + 1 : (size_t)-1;
		const size_t newIndex = project.InsertElementOnScreen(
			screenIndex,
			(int)project.GetDisplayWidth() / 2,
			(int)project.GetDisplayHeight() / 2,
			insertIndex);
		if (newIndex == (size_t)-1)
			return;
		if (host != NULL)
			host->NotifyElementAdded(screenIndex, newIndex);
		break;
	}
	case GuTreeCmd_DuplicateElement:
	{
		if (kind != GuProjectTree_Element || elementIndex < 0)
			return;
		const size_t newIndex = project.DuplicateElement(screenIndex, (size_t)elementIndex);
		if (newIndex == (size_t)-1)
			return;
		if (host != NULL)
			host->NotifyElementAdded(screenIndex, newIndex);
		break;
	}
	case GuTreeCmd_DeleteElement:
	{
		if (kind != GuProjectTree_Element || elementIndex < 0)
			return;
		const GuScreen* scr = project.GetScreen(screenIndex);
		const GuElement* elem = (scr != NULL) ? scr->GetElement((size_t)elementIndex) : NULL;
		if (elem == NULL || scr->GetElementDesignLocked((size_t)elementIndex))
			return;
		// Пустое имя элемента в подписи заменяем тем же текстом, что и в дереве.
		CString name = elem->GetElementName();
		if (name.IsEmpty())
			name = _T("(элемент)");
		CString msg;
		msg.Format(_T("Удалить элемент «%s»?"), (LPCTSTR)name);
		if (AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
			return;
		if (!project.DeleteElement(screenIndex, (size_t)elementIndex))
			return;
		if (host != NULL)
			host->NotifyElementRemoved(screenIndex, (size_t)elementIndex);
		break;
	}
	default:
		return;
	}

	// Холст, свойства, строка состояния и выделение в дереве — по новому состоянию модели.
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();

	// Новый/соседний узел мог оказаться за пределами видимой части списка.
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel != NULL)
		EnsureVisible(hSel);
}