// GuProjectTreeCtrl.cpp : дерево проекта (инкрементальные обновления).

#include "stdafx.h"
#include "GuProjectTreeCtrl.h"
#include "GuPropertyUiStrings.h"
#include "../MainFrm.h"
#include "../model/GuProject.h"
#include "../model/GuScreen.h"
#include "../model/GuElement.h"

DWORD_PTR GuProjectTreePackData(GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex)
{
	const DWORD_PTR k = (DWORD_PTR)kind & 0xFF;
	const DWORD_PTR si = screenIndex & 0xFFFF;
	const DWORD_PTR ei = (DWORD_PTR)(elementIndex & 0xFFFF);
	return (k << 32) | (si << 16) | ei;
}

BOOL GuProjectTreeUnpackData(DWORD_PTR packed, GuProjectTreeNodeKind& kind, size_t& screenIndex, int& elementIndex)
{
	kind = (GuProjectTreeNodeKind)((packed >> 32) & 0xFF);
	screenIndex = (size_t)((packed >> 16) & 0xFFFF);
	elementIndex = (int)(packed & 0xFFFF);
	return kind >= GuProjectTree_Config && kind <= GuProjectTree_Element;
}

GuProjectTreeCtrl::GuProjectTreeCtrl()
	: m_syncingSelection(FALSE)
	, m_hConfigRoot(NULL)
{
}

BEGIN_MESSAGE_MAP(GuProjectTreeCtrl, CTreeCtrl)
	ON_NOTIFY_REFLECT(TVN_SELCHANGED, &GuProjectTreeCtrl::OnSelchanged)
END_MESSAGE_MAP()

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