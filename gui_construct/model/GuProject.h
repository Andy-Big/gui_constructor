#pragma once

#include <vector>
#include "GuScreen.h"

// Параметры текущего проекта; сериализация .guip (E2+).

class GuProject
{
public:
	GuProject();

	static const UINT kDisplaySizeMin = 1;
	static const UINT kDisplaySizeMax = 2048;
	static const UINT kDefaultDisplayWidth = 320;
	static const UINT kDefaultDisplayHeight = 240;

	static const UINT kGridSizeMin = 1;
	static const UINT kGridSizeMax = 256;
	static const UINT kDefaultGridSize = 10;
	static const int kNewElementSize = 20;

	UINT GetDisplayWidth() const { return m_displayWidth; }
	UINT GetDisplayHeight() const { return m_displayHeight; }

	BOOL SetDisplaySize(UINT width, UINT height);

	UINT GetGridSize() const { return m_gridSize; }
	BOOL SetGridSize(UINT size);
	BOOL IsGridSnapEnabled() const { return m_gridSnapEnabled; }
	void SetGridSnapEnabled(BOOL enabled);
	BOOL IsGridVisible() const { return m_gridVisible; }
	void SetGridVisible(BOOL visible);

	void SetDefaults();
	void NewDocument();

	BOOL IsModified() const { return m_modified; }
	void SetModified(BOOL modified = TRUE);

	const CString& GetPath() const { return m_path; }
	void SetPath(const CString& path);

	size_t GetScreenCount() const { return m_screens.size(); }
	GuScreen* GetScreen(size_t index);
	const GuScreen* GetScreen(size_t index) const;

	size_t GetActiveScreenIndex() const { return m_activeScreenIndex; }
	void SetActiveScreenIndex(size_t index);

	GuScreen* GetActiveScreen();
	const GuScreen* GetActiveScreen() const;

	CString MakeDefaultScreenName() const;
	BOOL SetScreenName(size_t index, const CString& name);

	size_t AddScreen();
	BOOL SelectPrevScreen();
	BOOL SelectNextScreen();
	size_t AddElementOnActiveScreen(int centerLogicalX, int centerLogicalY);
	BOOL DeleteSelectedElement();

	int GetSelectedElementIndex() const { return m_selectedElementIndex; }
	void SetSelectedElementIndex(int index);
	void ClearSelection();

	BOOL SaveToFile(LPCTSTR path);
	BOOL Save();
	BOOL LoadFromFile(LPCTSTR path);

	void ClampElementsToDisplay();

	void AssignScreens(const std::vector<GuScreen>& screens, size_t activeScreenIndex);
	void SetEditorSettings(UINT gridSize, BOOL gridSnap);

private:
	void EnsureDefaultScreen();

	UINT    m_displayWidth;
	UINT    m_displayHeight;
	UINT    m_gridSize;
	BOOL    m_gridSnapEnabled;
	BOOL    m_modified;
	CString m_path;
	std::vector<GuScreen> m_screens;
	size_t  m_activeScreenIndex;
	int     m_selectedElementIndex;
};

GuProject& GuGetProject();