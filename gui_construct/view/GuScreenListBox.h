#pragma once

// Список экранов проекта (слева от холста).

class GuScreenListBox : public CListBox
{
public:
	GuScreenListBox();

	void RefreshFromProject();
	void SyncActiveSelection();

protected:
	afx_msg void OnLbnSelchange();
	DECLARE_MESSAGE_MAP()

private:
	BOOL m_syncingSelection;
};