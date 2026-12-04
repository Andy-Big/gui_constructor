#include "stdafx.h"
#include "GuProject.h"
#include "GuipFile.h"
#include "GuTypes.h"

static GuProject g_guProject;

GuProject& GuGetProject()
{
	return g_guProject;
}

GuProject::GuProject()
{
	SetDefaults();
	m_modified = FALSE;
	m_activeScreenIndex = 0;
	m_selectedElementIndex = -1;
}

void GuProject::SetDefaults()
{
	m_displayWidth = kDefaultDisplayWidth;
	m_displayHeight = kDefaultDisplayHeight;
	m_gridSize = kDefaultGridSize;
	m_gridSnapEnabled = TRUE;
	m_gridVisible = TRUE;
	m_screens.clear();
	m_activeScreenIndex = 0;
	m_selectedElementIndex = -1;
	EnsureDefaultScreen();
}

void GuProject::SetEditorSettings(UINT gridSize, BOOL gridSnap)
{
	if (gridSize >= kGridSizeMin && gridSize <= kGridSizeMax)
		m_gridSize = gridSize;
	m_gridSnapEnabled = gridSnap;
}

BOOL GuProject::SetGridSize(UINT size)
{
	if (size < kGridSizeMin || size > kGridSizeMax)
		return FALSE;
	m_gridSize = size;
	return TRUE;
}

void GuProject::SetGridSnapEnabled(BOOL enabled)
{
	m_gridSnapEnabled = enabled;
}

CString GuProject::MakeDefaultScreenName() const
{
	for (UINT n = 1; n < 10000; ++n)
	m_gridVisible = visible;
		CString candidate;
		candidate.Format(_T("Screen_%u"), n);
		BOOL used = FALSE;
		for (size_t i = 0; i < m_screens.size(); ++i)
		{
			if (m_screens[i].GetName() == candidate)
			{
				used = TRUE;
				break;
			}
		}
		if (!used)
			return candidate;
	}
	return _T("Screen_1");
}

BOOL GuProject::SetScreenName(size_t index, const CString& name)
{
	GuScreen* scr = GetScreen(index);
	if (scr == NULL || name.IsEmpty())
		return FALSE;
	scr->SetName(name);
	SetModified(TRUE);
	return TRUE;
}

void GuProject::EnsureDefaultScreen()
{
	if (m_screens.empty())
	{
		m_screens.push_back(GuScreen());
		m_activeScreenIndex = 0;
	}
	else if (m_activeScreenIndex >= m_screens.size())
		m_activeScreenIndex = m_screens.size() - 1;
}

void GuProject::NewDocument()
{
	SetDefaults();
	m_path.Empty();
	m_modified = FALSE;
}

void GuProject::SetModified(BOOL modified)
{
	m_modified = modified;
}

void GuProject::SetPath(const CString& path)
{
	m_path = path;
}

GuScreen* GuProject::GetScreen(size_t index)
{
	if (index >= m_screens.size())
		return NULL;
	return &m_screens[index];
}

const GuScreen* GuProject::GetScreen(size_t index) const
{
	if (index >= m_screens.size())
		return NULL;
	return &m_screens[index];
}

void GuProject::SetActiveScreenIndex(size_t index)
{
	if (index >= m_screens.size())
		return;
	m_activeScreenIndex = index;
	m_selectedElementIndex = -1;
}

GuScreen* GuProject::GetActiveScreen()
{
	EnsureDefaultScreen();
	return &m_screens[m_activeScreenIndex];
}

const GuScreen* GuProject::GetActiveScreen() const
{
	if (m_screens.empty())
		return NULL;
	if (m_activeScreenIndex >= m_screens.size())
		return NULL;
	return &m_screens[m_activeScreenIndex];
}

size_t GuProject::AddScreen()
{
	GuScreen scr;
	scr.SetName(MakeDefaultScreenName());
	m_screens.push_back(scr);
	m_activeScreenIndex = m_screens.size() - 1;
	m_selectedElementIndex = -1;
	SetModified(TRUE);
	return m_activeScreenIndex;
}

BOOL GuProject::SelectPrevScreen()
{
	if (m_activeScreenIndex == 0)
		return FALSE;
	--m_activeScreenIndex;
	m_selectedElementIndex = -1;
	return TRUE;
}

BOOL GuProject::SelectNextScreen()
{
	if (m_activeScreenIndex + 1 >= m_screens.size())
		return FALSE;
	++m_activeScreenIndex;
	m_selectedElementIndex = -1;
	return TRUE;
}

size_t GuProject::AddElementOnActiveScreen(int centerLogicalX, int centerLogicalY)
{
	GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
		return (size_t)-1;
	const size_t index = scr->AddElement();
	GuElement* elem = scr->GetElement(index);
	if (elem != NULL)
	{
		const int sz = kNewElementSize;
		const int half = sz / 2;
		GuRect rc;
		rc.left = (INT16)(centerLogicalX - half);
		rc.top = (INT16)(centerLogicalY - half);
		rc.right = (INT16)(rc.left + sz - 1);
		rc.bottom = (INT16)(rc.top + sz - 1);
		GuRectClampToDisplay(rc, m_displayWidth, m_displayHeight);
		elem->SetPosition(rc);
		elem->SyncAfterNewPlacement();
	}
	m_selectedElementIndex = (int)index;
	SetModified(TRUE);
	return index;
}

BOOL GuProject::DeleteSelectedElement()
{
	if (m_selectedElementIndex < 0)
		return FALSE;
	GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
		return FALSE;
	const size_t idx = (size_t)m_selectedElementIndex;
	if (!scr->RemoveElement(idx))
		return FALSE;
	if (scr->GetElementCount() == 0)
		m_selectedElementIndex = -1;
	else if ((size_t)m_selectedElementIndex >= scr->GetElementCount())
		m_selectedElementIndex = (int)scr->GetElementCount() - 1;
	SetModified(TRUE);
	return TRUE;
}

void GuProject::SetSelectedElementIndex(int index)
{
	const GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
	{
		m_selectedElementIndex = -1;
		return;
	}
	if (index < 0 || (size_t)index >= scr->GetElementCount())
		m_selectedElementIndex = -1;
	else
		m_selectedElementIndex = index;
}

void GuProject::ClearSelection()
{
	m_selectedElementIndex = -1;
}

void GuProject::AssignScreens(const std::vector<GuScreen>& screens, size_t activeScreenIndex)
{
	m_screens = screens;
	if (m_screens.empty())
		EnsureDefaultScreen();
	m_activeScreenIndex = activeScreenIndex;
	if (m_activeScreenIndex >= m_screens.size())
		m_activeScreenIndex = m_screens.size() - 1;
	m_selectedElementIndex = -1;
	ClampElementsToDisplay();
}

void GuProject::ClampElementsToDisplay()
{
	for (size_t s = 0; s < m_screens.size(); ++s)
	{
		GuScreen* scr = GetScreen(s);
		if (scr == NULL)
			continue;
		for (size_t e = 0; e < scr->GetElementCount(); ++e)
		{
			GuElement* elem = scr->GetElement(e);
			if (elem == NULL)
				continue;
			GuRect rc = elem->GetPosition();
			GuRectClampToDisplay(rc, m_displayWidth, m_displayHeight);
			elem->SetPosition(rc);
		}
	}
}

BOOL GuProject::SetDisplaySize(UINT width, UINT height)
{
	if (width < kDisplaySizeMin || width > kDisplaySizeMax)
		return FALSE;
	if (height < kDisplaySizeMin || height > kDisplaySizeMax)
		return FALSE;
	m_displayWidth = width;
	m_displayHeight = height;
	ClampElementsToDisplay();
	return TRUE;
}

BOOL GuProject::SaveToFile(LPCTSTR path)
{
	if (!GuipSaveFile(*this, path))
		return FALSE;
	m_path = path;
	m_modified = FALSE;
	return TRUE;
}

BOOL GuProject::Save()
{
	if (m_path.IsEmpty())
		return FALSE;
	return SaveToFile(m_path);
}

BOOL GuProject::LoadFromFile(LPCTSTR path)
{
	m_path.Empty();
	m_modified = FALSE;
	m_displayWidth = kDefaultDisplayWidth;
	m_displayHeight = kDefaultDisplayHeight;
	m_gridSize = kDefaultGridSize;
	m_gridSnapEnabled = TRUE;
	m_gridVisible = TRUE;
	m_screens.clear();
	m_activeScreenIndex = 0;
	m_selectedElementIndex = -1;

	if (!GuipLoadFile(*this, path))
	{
		SetDefaults();
		return FALSE;
	}
	m_path = path;
	m_modified = FALSE;
	m_selectedElementIndex = -1;
	EnsureDefaultScreen();
	return TRUE;
}