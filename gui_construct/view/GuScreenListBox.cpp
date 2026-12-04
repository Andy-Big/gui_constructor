#include "stdafx.h"
#include "GuScreenListBox.h"
#include "../MainFrm.h"
#include "../model/GuProject.h"

GuScreenListBox::GuScreenListBox()
	: m_syncingSelection(FALSE)
{
}

BEGIN_MESSAGE_MAP(GuScreenListBox, CListBox)
	ON_CONTROL_REFLECT(LBN_SELCHANGE, &GuScreenListBox::OnLbnSelchange)
END_MESSAGE_MAP()

void GuScreenListBox::RefreshFromProject()
{
	const int prevSel = GetCurSel();
	ResetContent();

	const GuProject& project = GuGetProject();
	for (size_t i = 0; i < project.GetScreenCount(); ++i)
	{
		const GuScreen* scr = project.GetScreen(i);
		if (scr == NULL)
			continue;
		const int idx = AddString(scr->GetName());
		if (idx >= 0)
			SetItemData(idx, (DWORD_PTR)i);
	}

	SyncActiveSelection();
	if (GetCurSel() < 0 && prevSel >= 0 && prevSel < GetCount())
		SetCurSel(prevSel);
}

void GuScreenListBox::SyncActiveSelection()
{
	const GuProject& project = GuGetProject();
	const size_t active = project.GetActiveScreenIndex();
	m_syncingSelection = TRUE;
	for (int i = 0; i < GetCount(); ++i)
	{
		if (GetItemData(i) == (DWORD_PTR)active)
		{
			SetCurSel(i);
			m_syncingSelection = FALSE;
			return;
		}
	}
	if (GetCount() > 0)
		SetCurSel(0);
	m_syncingSelection = FALSE;
}

void GuScreenListBox::OnLbnSelchange()
{
	if (m_syncingSelection)
		return;
	const int sel = GetCurSel();
	if (sel < 0)
		return;
	const size_t index = (size_t)GetItemData(sel);
	GuProject& project = GuGetProject();
	if (index >= project.GetScreenCount())
		return;
	project.SetActiveScreenIndex(index);
	project.ClearSelection();

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterProjectChange();
}