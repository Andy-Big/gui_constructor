
// MainFrm.cpp : реализация класса CMainFrame
//

#include "stdafx.h"
#include "gui_construct.h"

#include "MainFrm.h"
#include "GuDisplaySettingsDlg.h"
#include "GuGridSizeDlg.h"
#include "model/GuProject.h"
#include "model/GuElement.h"
#include "Resource.h"
#include <afxdlgs.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// CMainFrame

IMPLEMENT_DYNAMIC(CMainFrame, CFrameWnd)

BEGIN_MESSAGE_MAP(CMainFrame, CFrameWnd)
	ON_WM_CREATE()
	ON_WM_CLOSE()
	ON_WM_SETFOCUS()
	ON_MESSAGE(WM_SETMESSAGESTRING, &CMainFrame::OnSetMessageString)
	ON_COMMAND(ID_FILE_NEW, &CMainFrame::OnFileNew)
	ON_COMMAND(ID_FILE_OPEN, &CMainFrame::OnFileOpen)
	ON_COMMAND(ID_FILE_SAVE, &CMainFrame::OnFileSave)
	ON_COMMAND(ID_FILE_SAVE_AS, &CMainFrame::OnFileSaveAs)
	ON_COMMAND(ID_FILE_DISPLAY_SETTINGS, &CMainFrame::OnFileDisplaySettings)
	ON_COMMAND(ID_VIEW_GRID_SHOW, &CMainFrame::OnViewGridShow)
	ON_UPDATE_COMMAND_UI(ID_VIEW_GRID_SHOW, &CMainFrame::OnUpdateViewGridShow)
	ON_COMMAND(ID_VIEW_GRID_SNAP, &CMainFrame::OnViewGridSnap)
	ON_UPDATE_COMMAND_UI(ID_VIEW_GRID_SNAP, &CMainFrame::OnUpdateViewGridSnap)
	ON_COMMAND(ID_VIEW_GRID_SIZE, &CMainFrame::OnViewGridSize)
	ON_COMMAND(ID_APP_EXIT, &CMainFrame::OnAppExit)
END_MESSAGE_MAP()

static UINT indicators[] =
{
	ID_INDICATOR_GU_ZOOM,
	ID_INDICATOR_GU_CURSOR,
	ID_INDICATOR_GU_SELECTION,
};

// создание/уничтожение CMainFrame

CMainFrame::CMainFrame()
{
	// TODO: добавьте код инициализации члена
}

CMainFrame::~CMainFrame()
{
}

int CMainFrame::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CFrameWnd::OnCreate(lpCreateStruct) == -1)
		return -1;

	if (!m_wndToolBar.CreateEx(this, TBSTYLE_FLAT, WS_CHILD | WS_VISIBLE | CBRS_TOP | CBRS_GRIPPER | CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_DYNAMIC) ||
		!m_wndToolBar.LoadToolBar(IDR_MAINFRAME))
	{
		TRACE0("Не удалось создать панель инструментов\n");
		return -1;      // не удалось создать
	}

	if (!m_wndStatusBar.Create(this))
	{
		TRACE0("Не удалось создать строку состояния\n");
		return -1;      // не удалось создать
	}
	m_wndStatusBar.SetIndicators(indicators, sizeof(indicators)/sizeof(UINT));
	m_wndStatusBar.SetPaneInfo(0, ID_INDICATOR_GU_ZOOM, SBPS_NORMAL, 110);
	m_wndStatusBar.SetPaneInfo(1, ID_INDICATOR_GU_CURSOR, SBPS_NORMAL, 120);
	m_wndStatusBar.SetPaneInfo(2, ID_INDICATOR_GU_SELECTION, SBPS_STRETCH, 160);

	if (!m_wndDesignHost.Create(NULL, NULL, AFX_WS_DEFAULT_VIEW,
		CRect(0, 0, 0, 0), this, AFX_IDW_PANE_FIRST, NULL))
	{
		TRACE0("Не удалось создать область конструктора\n");
		return -1;
	}

	m_wndToolBar.EnableDocking(CBRS_ALIGN_ANY);
	EnableDocking(CBRS_ALIGN_ANY);
	DockControlBar(&m_wndToolBar);

	UpdateWindowTitle();
	UpdateDesignStatusBar();

	return 0;
}

BOOL CMainFrame::PreCreateWindow(CREATESTRUCT& cs)
{
	if( !CFrameWnd::PreCreateWindow(cs) )
		return FALSE;
	// TODO: изменить класс Window или стили посредством изменения
	//  CREATESTRUCT cs

	cs.dwExStyle &= ~WS_EX_CLIENTEDGE;
	cs.lpszClass = AfxRegisterWndClass(0);
	return TRUE;
}

// диагностика CMainFrame

#ifdef _DEBUG
void CMainFrame::AssertValid() const
{
	CFrameWnd::AssertValid();
}

void CMainFrame::Dump(CDumpContext& dc) const
{
	CFrameWnd::Dump(dc);
}
#endif //_DEBUG


// обработчики сообщений CMainFrame

void CMainFrame::UpdateDesignStatusBar()
{
	const GuProject& project = GuGetProject();

	CString zoom;
	zoom.Format(_T("Zoom: %d%%"), DesignView().GetZoomPercent());
	m_wndStatusBar.SetPaneText(0, zoom);

	int cursorX = 0;
	int cursorY = 0;
	CString cursor;
	if (DesignView().GetCanvasCursor(cursorX, cursorY))
		cursor.Format(_T("X:%d Y:%d"), cursorX, cursorY);
	else
		cursor = _T("X:— Y:—");
	m_wndStatusBar.SetPaneText(1, cursor);

	CString selection;
	const int sel = project.GetSelectedElementIndex();
	const GuScreen* scr = project.GetActiveScreen();
	if (sel >= 0 && scr != NULL)
	{
		const GuElement* elem = scr->GetElement((size_t)sel);
		if (elem != NULL)
		{
			const GuRect& rc = elem->GetPosition();
			const int w = rc.Width() + 1;
			const int h = rc.Height() + 1;
			selection.Format(_T("X:%d Y:%d %dx%d"), (int)rc.left, (int)rc.top, w, h);
		}
	}
	if (selection.IsEmpty())
		selection = _T("—");
	m_wndStatusBar.SetPaneText(2, selection);
}

LRESULT CMainFrame::OnSetMessageString(WPARAM wParam, LPARAM lParam)
{
	const LRESULT lr = CFrameWnd::OnSetMessageString(wParam, lParam);
	UpdateDesignStatusBar();
	return lr;
}

void CMainFrame::ActivateFrame(int nCmdShow)
{
	CFrameWnd::ActivateFrame(nCmdShow);
	UpdateDesignStatusBar();
	UpdateWindowTitle();
}

LPCTSTR CMainFrame::GuipFileFilter()
{
	return _T("Проект gui_construct (*.guip)|*.guip|Все файлы (*.*)|*.*||");
}

void CMainFrame::UpdateWindowTitle()
{
	const GuProject& project = GuGetProject();
	CString docName;
	if (project.GetPath().IsEmpty())
		docName = _T("Без названия");
	else
	{
		docName = project.GetPath();
		int slash = max(docName.ReverseFind(_T('\\')), docName.ReverseFind(_T('/')));
		if (slash >= 0)
			docName = docName.Mid(slash + 1);
	}
	if (project.IsModified())
		docName += _T('*');
	CString title;
	title.Format(_T("GUI_Constructor - %s"), (LPCTSTR)docName);
	SetWindowText(title);
}

void CMainFrame::RefreshAfterProjectChange()
{
	m_wndDesignHost.RefreshScreenList();
	DesignView().Invalidate(FALSE);
	UpdateDesignStatusBar();
	RefreshPropertiesPane();
	UpdateWindowTitle();
}

void CMainFrame::RefreshPropertiesPane()
{
	m_wndDesignHost.RefreshPropertiesPane();
}

BOOL CMainFrame::PromptSaveIfModified()
{
	GuProject& project = GuGetProject();
	if (!project.IsModified())
		return TRUE;

	const int answer = AfxMessageBox(
		_T("Сохранить изменения?"),
		MB_YESNOCANCEL | MB_ICONQUESTION);
	if (answer == IDCANCEL)
		return FALSE;
	if (answer == IDYES)
	{
		if (project.GetPath().IsEmpty())
		{
			OnFileSaveAs();
			return !project.IsModified();
		}
		if (!project.Save())
		{
			AfxMessageBox(_T("Не удалось сохранить файл."),
				MB_ICONERROR);
			return FALSE;
		}
		RefreshAfterProjectChange();
	}
	return TRUE;
}

void CMainFrame::OnFileNew()
{
	if (!PromptSaveIfModified())
		return;
	GuGetProject().NewDocument();
	RefreshAfterProjectChange();
}

void CMainFrame::OnFileOpen()
{
	if (!PromptSaveIfModified())
		return;

	CFileDialog dlg(TRUE, _T("guip"), NULL,
		OFN_HIDEREADONLY | OFN_FILEMUSTEXIST,
		GuipFileFilter(), this);
	if (dlg.DoModal() != IDOK)
		return;

	if (!GuGetProject().LoadFromFile(dlg.GetPathName()))
	{
		AfxMessageBox(_T("Не удалось открыть проект."), MB_ICONERROR);
		return;
	}
	RefreshAfterProjectChange();
}

void CMainFrame::OnFileSave()
{
	GuProject& project = GuGetProject();
	if (project.GetPath().IsEmpty())
	{
		OnFileSaveAs();
		return;
	}
	if (!project.Save())
	{
		AfxMessageBox(_T("Не удалось сохранить файл."), MB_ICONERROR);
		return;
	}
	RefreshAfterProjectChange();
}

void CMainFrame::OnFileSaveAs()
{
	CFileDialog dlg(FALSE, _T("guip"), NULL,
		OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
		GuipFileFilter(), this);
	if (dlg.DoModal() != IDOK)
		return;

	if (!GuGetProject().SaveToFile(dlg.GetPathName()))
	{
		AfxMessageBox(_T("Не удалось сохранить файл."), MB_ICONERROR);
		return;
	}
	RefreshAfterProjectChange();
}

void CMainFrame::OnProjectGridSnap()
{
	GuProject& project = GuGetProject();
	project.SetGridSnapEnabled(!project.IsGridSnapEnabled());
	project.SetModified(TRUE);
}

void CMainFrame::OnUpdateProjectGridSnap(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(GuGetProject().IsGridSnapEnabled());
}

void CMainFrame::OnProjectGridSize()
{
	GuProject& project = GuGetProject();
	GuGridSizeDlg dlg(project.GetGridSize(), this);
	if (dlg.DoModal() != IDOK)
		return;
	if (!project.SetGridSize(dlg.GetGridSize()))
		return;
	project.SetModified(TRUE);
	RefreshAfterProjectChange();
}

void CMainFrame::OnFileDisplaySettings()
{
	GuProject& project = GuGetProject();
	GuDisplaySettingsDlg dlg(project.GetDisplayWidth(), project.GetDisplayHeight(), this);
	if (dlg.DoModal() != IDOK)
		return;
	if (!project.SetDisplaySize(dlg.GetDisplayWidth(), dlg.GetDisplayHeight()))
		return;
	project.SetModified(TRUE);
	RefreshAfterProjectChange();
}

void CMainFrame::OnAppExit()
{
	if (!PromptSaveIfModified())
		return;
	PostMessage(WM_CLOSE);
}

void CMainFrame::OnClose()
{
	if (!PromptSaveIfModified())
		return;
	CFrameWnd::OnClose();
}

void CMainFrame::OnSetFocus(CWnd* /*pOldWnd*/)
{
	// передача фокуса окну представления
	DesignView().SetFocus();
}

BOOL CMainFrame::OnCmdMsg(UINT nID, int nCode, void* pExtra, AFX_CMDHANDLERINFO* pHandlerInfo)
{
	// разрешить ошибки в представлении при выполнении команды
	if (DesignView().OnCmdMsg(nID, nCode, pExtra, pHandlerInfo))
		return TRUE;

	// в противном случае выполняется обработка по умолчанию
	return CFrameWnd::OnCmdMsg(nID, nCode, pExtra, pHandlerInfo);
}

