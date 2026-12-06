// GuProjectTreeCtrl.h : иерархия проекта (TG_CONFIG → экраны → элементы).

#pragma once

// Тип узла в дереве навигации редактора (не совпадает с prevscreen/childscreen tgui).
enum GuProjectTreeNodeKind
{
	GuProjectTree_Config = 1,	// корень «Настройки GUI» (GuTguiConfig)
	GuProjectTree_Screen = 2,	// экран проекта
	GuProjectTree_Element = 3	// элемент на экране
};

// Упаковать тип узла и индексы в LPARAM дерева (см. GuProjectTreePackData).
class GuProjectTreeCtrl : public CTreeCtrl
{
public:
	GuProjectTreeCtrl();

	// Полная перестройка (только новый документ / загрузка .guip).
	void RebuildFromProject();
	// Выделить узел по текущему выбору в GuProject (без TVN_SELCHANGED).
	void SyncSelectionFromProject();

	// Инкрементальные изменения состава/подписей (без DeleteAllItems).
	void OnScreenAdded(size_t screenIndex);
	void OnScreenRemoved(size_t removedScreenIndex);
	void OnScreenRenamed(size_t screenIndex);

	void OnElementAdded(size_t screenIndex, size_t elementIndex);
	void OnElementRemoved(size_t screenIndex, size_t removedElementIndex);
	void OnElementRenamed(size_t screenIndex, size_t elementIndex);

protected:
	afx_msg void OnSelchanged(NMHDR* pNMHDR, LRESULT* pResult);
	DECLARE_MESSAGE_MAP()

private:
	void OnUserSelection(DWORD_PTR itemData);

	BOOL EnsureConfigRoot();
	HTREEITEM GetScreenTreeItem(size_t screenIndex) const;
	HTREEITEM GetElementTreeItem(size_t screenIndex, size_t elementIndex) const;
	void ReindexScreenBranchesFrom(size_t firstScreenIndex);
	void ReindexElementBranch(size_t screenIndex);
	static CString ElementTreeLabel(const class GuElement* elem);

	void SetItemPackedData(HTREEITEM hItem, GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex);

	BOOL m_syncingSelection;
	HTREEITEM m_hConfigRoot;
};

DWORD_PTR GuProjectTreePackData(GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex);
BOOL GuProjectTreeUnpackData(DWORD_PTR packed, GuProjectTreeNodeKind& kind, size_t& screenIndex, int& elementIndex);