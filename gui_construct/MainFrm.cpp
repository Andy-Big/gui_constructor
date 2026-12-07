// MainFrm.cpp : реализация класса CMainFrame — главного окна конструктора.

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
	ON_COMMAND_RANGE(ID_FILE_MRU_FILE1, ID_FILE_MRU_FILE16, &CMainFrame::OnOpenRecentFile)
	ON_WM_INITMENUPOPUP()
	ON_COMMAND(ID_VIEW_GRID_SHOW, &CMainFrame::OnViewGridShow)
	ON_UPDATE_COMMAND_UI(ID_VIEW_GRID_SHOW, &CMainFrame::OnUpdateViewGridShow)
	ON_COMMAND(ID_VIEW_GRID_SNAP, &CMainFrame::OnViewGridSnap)
	ON_UPDATE_COMMAND_UI(ID_VIEW_GRID_SNAP, &CMainFrame::OnUpdateViewGridSnap)
	ON_COMMAND(ID_VIEW_GRID_SIZE, &CMainFrame::OnViewGridSize)
	ON_COMMAND(ID_APP_EXIT, &CMainFrame::OnAppExit)
END_MESSAGE_MAP()

// Панели строки состояния: масштаб, координаты курсора, геометрия выделения.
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

// Создание окна: панель инструментов, строка состояния и область конструктора.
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
	// Ширины панелей: zoom и курсор фиксированные, выделение — растягивается.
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

// В поле property grid Del должен удалять символ, а не элемент с холста
// (акселератор VK_DELETE → ID_PROJECT_DELETE_ELEMENT в .rc).
// В дереве проекта Del обрабатывает само дерево: удаляет выделенный экран/элемент
// с подтверждением, как контекстное меню (fixes.md P2.14). Поэтому для дерева
// акселератор не применяем — сообщение уходит в GuProjectTreeCtrl::OnKeyDown.
BOOL CMainFrame::PreTranslateMessage(MSG* pMsg)
{
	if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_DELETE)
	{
		if (m_wndDesignHost.IsFocusInPropertiesSubtree()
			|| m_wndDesignHost.IsFocusInProjectTreeSubtree())
			return CWnd::PreTranslateMessage(pMsg);
	}
	return CFrameWnd::PreTranslateMessage(pMsg);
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

// Пересчитать текст трёх панелей строки состояния:
// «Zoom: N%», «X:… Y:…» и «X:… Y:… ШxВ» выделенного элемента.
void CMainFrame::UpdateDesignStatusBar()
{
	const GuProject& project = GuGetProject();

	CString zoom;
	zoom.Format(_T("Zoom: %d%%"), DesignView().GetZoomPercent());
	m_wndStatusBar.SetPaneText(0, zoom);

	// Координаты курсора в логических пикселях дисплея.
	int cursorX = 0;
	int cursorY = 0;
	CString cursor;
	if (DesignView().GetCanvasCursor(cursorX, cursorY))
		cursor.Format(_T("X:%d Y:%d"), cursorX, cursorY);
	else
		cursor = _T("X:— Y:—");
	m_wndStatusBar.SetPaneText(1, cursor);

	// Геометрия выделенного элемента (ширина/высота = разница границ + 1).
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

// При смене текста сообщения в строке состояния MFC перерисовывает её —
// после этого восстанавливаем наши панели.
LRESULT CMainFrame::OnSetMessageString(WPARAM wParam, LPARAM lParam)
{
	const LRESULT lr = CFrameWnd::OnSetMessageString(wParam, lParam);
	UpdateDesignStatusBar();
	return lr;
}

// Активация окна: обновляем строку состояния и заголовок.
void CMainFrame::ActivateFrame(int nCmdShow)
{
	CFrameWnd::ActivateFrame(nCmdShow);
	UpdateDesignStatusBar();
	UpdateWindowTitle();
}

// Фильтр диалогов «Файл → Открыть/Сохранить как».
LPCTSTR CMainFrame::GuipFileFilter()
{
	return _T("Проект gui_construct (*.guip)|*.guip|Все файлы (*.*)|*.*||");
}

// Заголовок: "GUI_Constructor - <имя файла>" + «*», если есть несохранённые изменения.
void CMainFrame::UpdateWindowTitle()
{
	const GuProject& project = GuGetProject();
	CString docName;
	if (project.GetPath().IsEmpty())
		docName = _T("Без названия");
	else
	{
		// Показываем только имя файла без каталога.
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

// Холст, статусбар, property grid и подсветка узла дерева — без DeleteAllItems.
void CMainFrame::RefreshAfterSelectionChange()
{
	RefreshPropertiesPane();
	DesignView().Invalidate(FALSE);
	UpdateDesignStatusBar();
	UpdateWindowTitle();
}

void CMainFrame::RebuildProjectTreeFromModel()
{
	m_wndDesignHost.RebuildProjectTreeFromModel();
	RefreshAfterSelectionChange();
}

void CMainFrame::RefreshAfterProjectChange()
{
	RefreshAfterSelectionChange();
}

// Проброс запроса к панели свойств (панель живёт внутри области конструктора).
void CMainFrame::RefreshPropertiesPane()
{
	m_wndDesignHost.RefreshPropertiesPane();
}

void CMainFrame::SyncPropertiesPaneGeometry()
{
	m_wndDesignHost.SyncPropertiesPaneGeometry();
}

// Спросить «Сохранить изменения?» при закрытии/новом документе.
// Возвращает TRUE, если можно продолжать (сохранено или не нужно), FALSE — отмена.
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
		// Новый документ без файла — сначала спрашиваем имя файла.
		if (project.GetPath().IsEmpty())
		{
			OnFileSaveAs();
			return !project.IsModified();
		}
		if (!project.Save())
		{
			ReportSaveFailure();
			return FALSE;
		}
		RefreshAfterProjectChange();
	}
	return TRUE;
}

// «Файл → Создать»: новый пустой документ.
void CMainFrame::OnFileNew()
{
	if (!PromptSaveIfModified())
		return;
	GuGetProject().NewDocument();
	RebuildProjectTreeFromModel();
}

// Загрузить проект с диска; при успехе — MRU и перерисовка.
BOOL CMainFrame::OpenProjectFile(LPCTSTR path)
{
	if (path == NULL || path[0] == 0)
		return FALSE;
	if (!GuGetProject().LoadFromFile(path))
		return FALSE;
	if (GuGetProject().ConsumeFontCatalogMissingWarning())
	{
		const GuProject& proj = GuGetProject();
		CString relativePath = proj.GetFontsCatalogPath();
		if (relativePath.IsEmpty())
			relativePath = _T("(не задан)");
		CString absolutePath = proj.GetFontsCatalogResolvedAbsolutePath();
		if (absolutePath.IsEmpty())
			absolutePath = _T("(не удалось восстановить полный путь)");
		CString msg;
		msg.Format(
			_T("Каталог шрифтов lcd_ui не найден, в нём нет lcd_ui_fonts.h и файлов fnt*\n")
			_T("или ни один шрифт не разобрался (подробности — в gui_construct_trace.log).\n\n")
			_T("Относительный путь в проекте:\n%s\n\n")
			_T("Полный путь (восстановленный из относительного):\n%s\n\n")
			_T("Выбор шрифтов в свойствах отключён. Номера шрифтов в проекте сохранены."),
			(LPCTSTR)relativePath,
			(LPCTSTR)absolutePath);
		AfxMessageBox(msg, MB_ICONWARNING);
	}
	// P2.10: имена из старых .guip могли не соответствовать политике идентификаторов C
	// (кириллица, пробелы, дубликаты) — при чтении они исправлены автоматически.
	const int normalizedNames = GuGetProject().ConsumeNameNormalizationWarning();
	if (normalizedNames > 0)
	{
		CString msg;
		msg.Format(
			_T("В проекте %d имён экранов/элементов не соответствовало правилам\n")
			_T("идентификаторов C ([A-Za-z_][A-Za-z0-9_]*) или повторялось.\n\n")
			_T("Имена исправлены автоматически (транслитерация, '_', суффиксы _1, _2 …).\n")
			_T("Проект помечен изменённым — сохраните его, чтобы записать новые имена."),
			normalizedNames);
		AfxMessageBox(msg, MB_ICONWARNING);
	}
	theApp.AddRecentProjectPath(path);
	RebuildProjectTreeFromModel();
	return TRUE;
}

// «Файл → Открыть...»: диалог выбора .guip и загрузка проекта.
void CMainFrame::OnFileOpen()
{
	if (!PromptSaveIfModified())
		return;

	CFileDialog dlg(TRUE, _T("guip"), NULL,
		OFN_HIDEREADONLY | OFN_FILEMUSTEXIST,
		GuipFileFilter(), this);
	if (dlg.DoModal() != IDOK)
		return;

	if (!OpenProjectFile(dlg.GetPathName()))
		AfxMessageBox(_T("Не удалось открыть проект."), MB_ICONERROR);
}

// Индекс POPUP «Открыть последний ...» в меню «Файл» (0=Создать, 1=Открыть, 2=MRU, …).
static const UINT kFileMenuRecentPopupIndex = 2;

// MRU только внутри подменю: CRecentFileList::UpdateMenu нельзя вешать на ON_UPDATE_COMMAND_UI
// ID_FILE_MRU_FILE1 — иначе пункты вставляются в корень «Файл».
void CMainFrame::OnInitMenuPopup(CMenu* pPopupMenu, UINT nIndex, BOOL bSysMenu)
{
	CFrameWnd::OnInitMenuPopup(pPopupMenu, nIndex, bSysMenu);
	if (bSysMenu || pPopupMenu == NULL)
		return;

	// POPUP «Открыть последний …» в меню «Файл» (nIndex — позиция в родительском меню).
	if (nIndex == kFileMenuRecentPopupIndex)
	{
		theApp.FillRecentProjectSubMenu(pPopupMenu);
		return;
	}

	// Меню «Файл» на панели (nIndex == 0).
	if (nIndex == 0)
	{
		// Случайные MRU в корне «Файл» (старые версии) — только прямые потомки, не POPUP.
		for (int pos = (int)pPopupMenu->GetMenuItemCount() - 1; pos >= 0; --pos)
		{
			const UINT id = pPopupMenu->GetMenuItemID((UINT)pos);
			if (id >= ID_FILE_MRU_FILE1 && id <= ID_FILE_MRU_FILE16)
				pPopupMenu->DeleteMenu((UINT)pos, MF_BYPOSITION);
		}

		const BOOL hasRecent = !theApp.GetRecentProjectPath(0).IsEmpty();
		pPopupMenu->EnableMenuItem(
			kFileMenuRecentPopupIndex,
			MF_BYPOSITION | (hasRecent ? MF_ENABLED : MF_GRAYED));
	}
}

// Выбор пункта из списка последних проектов (ID_FILE_MRU_FILE1 …).
void CMainFrame::OnOpenRecentFile(UINT nID)
{
	if (!PromptSaveIfModified())
		return;

	const UINT index = nID - ID_FILE_MRU_FILE1;
	const CString path = theApp.GetRecentProjectPath((int)index);
	if (path.IsEmpty())
		return;

	if (!OpenProjectFile(path))
	{
		AfxMessageBox(_T("Не удалось открыть файл.\n") + path, MB_ICONERROR);
		theApp.RemoveRecentProjectPath(path);
		return;
	}

	theApp.PromoteRecentProjectPath(path);
}

// «Файл → Сохранить»: если пути нет — переходим к «Сохранить как».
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
		ReportSaveFailure();
		return;
	}
	theApp.AddRecentProjectPath(project.GetPath());
	RefreshAfterProjectChange();
}

// «Файл → Сохранить как...»: спросить путь и записать проект.
void CMainFrame::OnFileSaveAs()
{
	CFileDialog dlg(FALSE, _T("guip"), NULL,
		OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
		GuipFileFilter(), this);
	if (dlg.DoModal() != IDOK)
		return;

	if (!GuGetProject().SaveToFile(dlg.GetPathName()))
	{
		ReportSaveFailure();
		return;
	}
	theApp.AddRecentProjectPath(dlg.GetPathName());
	RefreshAfterProjectChange();
}

// Показать причину неудачи сохранения (P2.18).
// GuProject::Save/SaveToFile кладут конкретное описание в GetLastSaveError()
// (например, «строка "Значение" (экран "Main", элемент "btn1") слишком длинная»).
// Если причины нет — выводим общее сообщение, чтобы диалог не был пустым.
void CMainFrame::ReportSaveFailure()
{
	const CString& reason = GuGetProject().GetLastSaveError();
	CString message;
	if (reason.IsEmpty())
		message = _T("Не удалось сохранить файл.");
	else
		message.Format(_T("Не удалось сохранить файл.\n\n%s"), (LPCTSTR)reason);
	AfxMessageBox(message, MB_ICONERROR);
}

// «Вид → Сетка → Показать»: переключить отрисовку сетки (сохраняется в .guip v4+).
void CMainFrame::OnViewGridShow()
{
	GuProject& project = GuGetProject();
	project.SetGridVisible(!project.IsGridVisible());
	project.SetModified(TRUE);
	DesignView().Invalidate(FALSE);
	// Документ стал изменённым — «*» в заголовке (иначе его обновил бы только drag).
	UpdateWindowTitle();
}

// Галочка пункта «Показать» соответствует флагу проекта.
void CMainFrame::OnUpdateViewGridShow(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(GuGetProject().IsGridVisible());
}

// «Вид → Сетка → Привязка»: включить/выключить привязку элементов к сетке.
void CMainFrame::OnViewGridSnap()
{
	GuProject& project = GuGetProject();
	project.SetGridSnapEnabled(!project.IsGridSnapEnabled());
	project.SetModified(TRUE);
	// Документ стал изменённым — «*» в заголовке (см. OnViewGridShow).
	UpdateWindowTitle();
}

// Галочка пункта «Привязка».
void CMainFrame::OnUpdateViewGridSnap(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(GuGetProject().IsGridSnapEnabled());
}

// «Вид → Сетка → Размер...»: диалог шага сетки.
void CMainFrame::OnViewGridSize()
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

// «Файл → Параметры дисплея...»: размер экрана проекта (элементы подгоняются).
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

// «Файл → Выход»: спросить о сохранении и закрыть окно.
void CMainFrame::OnAppExit()
{
	if (!PromptSaveIfModified())
		return;
	PostMessage(WM_CLOSE);
}

// Закрытие окна: без подтверждения сохранения закрытие отменяется.
void CMainFrame::OnClose()
{
	if (!PromptSaveIfModified())
		return;
	CFrameWnd::OnClose();
}

// При получении фокуса рамкой передаём его холсту, чтобы работал Delete.
void CMainFrame::OnSetFocus(CWnd* /*pOldWnd*/)
{
	// передача фокуса окну представления
	DesignView().SetFocus();
}

// Сначала команды обрабатывает холст (меню «Проект»), затем — рамка по умолчанию.
BOOL CMainFrame::OnCmdMsg(UINT nID, int nCode, void* pExtra, AFX_CMDHANDLERINFO* pHandlerInfo)
{
	if (nID == ID_PROJECT_DELETE_ELEMENT && nCode == CN_COMMAND
		&& m_wndDesignHost.IsFocusInPropertiesSubtree())
		return FALSE;

	// разрешить ошибки в представлении при выполнении команды
	if (DesignView().OnCmdMsg(nID, nCode, pExtra, pHandlerInfo))
		return TRUE;

	// в противном случае выполняется обработка по умолчанию
	return CFrameWnd::OnCmdMsg(nID, nCode, pExtra, pHandlerInfo);
}
