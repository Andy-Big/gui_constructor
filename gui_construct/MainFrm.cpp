// MainFrm.cpp : реализация класса CMainFrame — главного окна конструктора.

#include "stdafx.h"
#include "gui_construct.h"

#include "MainFrm.h"
#include "GuDisplaySettingsDlg.h"
#include "GuGridSizeDlg.h"
#include "model/GuProject.h"
#include "model/GuElement.h"
#include "model/GuResourceImport.h"
#include "model/GuLcdUiFontParser.h"
#include "export/GuExport.h"
#include "export/GuProjectMemory.h"
#include "view/GuProjectSummaryDlg.h"
#include "view/GuExportResultDlg.h"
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
	ON_WM_ERASEBKGND()
	ON_MESSAGE(WM_SETMESSAGESTRING, &CMainFrame::OnSetMessageString)
	ON_COMMAND(ID_FILE_NEW, &CMainFrame::OnFileNew)
	ON_COMMAND(ID_FILE_OPEN, &CMainFrame::OnFileOpen)
	ON_COMMAND(ID_FILE_SAVE, &CMainFrame::OnFileSave)
	ON_COMMAND(ID_FILE_SAVE_AS, &CMainFrame::OnFileSaveAs)
	ON_COMMAND(ID_FILE_EXPORT, &CMainFrame::OnFileExport)
	ON_COMMAND(ID_FILE_DISPLAY_SETTINGS, &CMainFrame::OnFileDisplaySettings)
	ON_COMMAND_RANGE(ID_FILE_MRU_FILE1, ID_FILE_MRU_FILE16, &CMainFrame::OnOpenRecentFile)
	ON_WM_INITMENUPOPUP()
	ON_COMMAND(ID_VIEW_GRID_SHOW, &CMainFrame::OnViewGridShow)
	ON_UPDATE_COMMAND_UI(ID_VIEW_GRID_SHOW, &CMainFrame::OnUpdateViewGridShow)
	ON_COMMAND(ID_VIEW_GRID_SNAP, &CMainFrame::OnViewGridSnap)
	ON_UPDATE_COMMAND_UI(ID_VIEW_GRID_SNAP, &CMainFrame::OnUpdateViewGridSnap)
	ON_COMMAND(ID_VIEW_GRID_SIZE, &CMainFrame::OnViewGridSize)
	ON_COMMAND(ID_PROJECT_IMPORT_IMAGES, &CMainFrame::OnProjectImportImages)
	ON_COMMAND(ID_PROJECT_IMPORT_UNDERLAYS, &CMainFrame::OnProjectImportUnderlays)
	ON_COMMAND(ID_PROJECT_IMPORT_FONTS, &CMainFrame::OnProjectImportFonts)
	ON_COMMAND(ID_PROJECT_SUMMARY, &CMainFrame::OnProjectSummary)
	ON_COMMAND(ID_APP_EXIT, &CMainFrame::OnAppExit)
	ON_COMMAND_RANGE(ID_VIEW_TOOLBAR_FILE, ID_VIEW_TOOLBAR_BACKGROUND, &CMainFrame::OnViewToolBarToggle)
	ON_UPDATE_COMMAND_UI_RANGE(ID_VIEW_TOOLBAR_FILE, ID_VIEW_TOOLBAR_BACKGROUND, &CMainFrame::OnUpdateViewToolBarToggle)
END_MESSAGE_MAP()

// Панели строки состояния: масштаб, координаты курсора, активный слой, геометрия выделения.
static UINT indicators[] =
{
	ID_INDICATOR_GU_ZOOM,
	ID_INDICATOR_GU_CURSOR,
	ID_INDICATOR_GU_LAYER,
	ID_INDICATOR_GU_SELECTION,
};

// --- Геометрия главного окна (профиль приложения) ---
//
// Размер и положение окна — настройка рабочего места, а не проекта: она лежит в
// профиле приложения (реестр), а не в .guip, чтобы открытие чужого проекта не
// двигало окно. Запись — одна структура, версия проверяется при чтении.

namespace
{

// Ключ профиля приложения, под которым лежит запись о положении главного окна.
static LPCTSTR kProfileMainFrameLayout = _T("Layout\\MainFrame");

// Версия формата записи: при изменении структуры значение увеличивается, а старая
// запись игнорируется — окно открывается по умолчанию из ресурса IDR_MAINFRAME.
static const DWORD kMainFrameLayoutVersion = 1;

// Флаг записи: при закрытии окно было развёрнуто (максимизировано).
static const DWORD kMainFrameLayoutMaximized = 0x1;

// Минимальные размеры, которые принимаются из сохранённой записи: окно меньше этого
// (или с вывернутыми границами) считаем испорченной записью и не применяем.
static const int kMainFrameLayoutMinWidth = 640;
static const int kMainFrameLayoutMinHeight = 480;

// Сохраняемая геометрия главного окна.
struct MainFrameLayout
{
	DWORD m_version;	// версия структуры (kMainFrameLayoutVersion)
	DWORD m_flags;		// kMainFrameLayoutMaximized, если окно было развёрнуто
	int m_left;			// границы окна в восстановленном (не максимизированном)
	int m_top;			// состоянии, координаты экрана, px
	int m_right;
	int m_bottom;
};

} // namespace

// создание/уничтожение CMainFrame

CMainFrame::CMainFrame()
	: m_toolBarAreaHeight(0)
{
	// По умолчанию все панели видны и идут в естественном порядке; профиль может
	// переопределить видимость и порядок (LoadToolBarsLayout).
	for (int i = 0; i < ToolBarPanelCount; ++i)
	{
		m_toolBarVisible[i] = TRUE;
		m_toolBarOrder[i] = i;
		m_toolBarWidth[i] = 0;
		m_toolBarHeight[i] = 0;
	}
}

CMainFrame::~CMainFrame()
{
}

// Создание окна: панель инструментов, строка состояния и область конструктора.
int CMainFrame::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CFrameWnd::OnCreate(lpCreateStruct) == -1)
		return -1;

	// Пять фиксированных панелей инструментов (без докинга и заголовков).
	// Раскладка — в LayoutToolBars: в одну строку, при нехватке ширины
	// последняя не поместившаяся панель переносится на следующую строку.
	static const UINT kToolBarRes[ToolBarPanelCount] = {
		IDR_TOOLBAR_FILE, IDR_TOOLBAR_EDIT, IDR_TOOLBAR_TOOLS,
		IDR_TOOLBAR_ELEMENTS, IDR_TOOLBAR_BACKGROUND
	};
	static const UINT kToolBarIdw[ToolBarPanelCount] = {
		IDW_GU_TOOLBAR_FILE, IDW_GU_TOOLBAR_EDIT, IDW_GU_TOOLBAR_TOOLS,
		IDW_GU_TOOLBAR_ELEMENTS, IDW_GU_TOOLBAR_BACKGROUND
	};
	for (int i = 0; i < ToolBarPanelCount; ++i)
	{
		if (!CreateToolBarPanel(i, kToolBarRes[i], kToolBarIdw[i]))
		{
			TRACE0("Не удалось создать панель инструментов\n");
			return -1;
		}
	}

	if (!m_wndStatusBar.Create(this))
	{
		TRACE0("Не удалось создать строку состояния\n");
		return -1;      // не удалось создать
	}
	m_wndStatusBar.SetIndicators(indicators, sizeof(indicators)/sizeof(UINT));
	// Ширины панелей: zoom, курсор и слой фиксированные, выделение — растягивается.
	m_wndStatusBar.SetPaneInfo(0, ID_INDICATOR_GU_ZOOM, SBPS_NORMAL, 110);
	m_wndStatusBar.SetPaneInfo(1, ID_INDICATOR_GU_CURSOR, SBPS_NORMAL, 120);
	m_wndStatusBar.SetPaneInfo(2, ID_INDICATOR_GU_LAYER, SBPS_NORMAL, 130);
	m_wndStatusBar.SetPaneInfo(3, ID_INDICATOR_GU_SELECTION, SBPS_STRETCH, 160);

	// Активный слой — из профиля приложения: до создания области конструктора,
	// чтобы дерево проекта сразу построило ветки с правильной галочкой.
	LoadActiveCanvasLayer();

	if (!m_wndDesignHost.Create(NULL, NULL, AFX_WS_DEFAULT_VIEW,
		CRect(0, 0, 0, 0), this, AFX_IDW_PANE_FIRST, NULL))
	{
		TRACE0("Не удалось создать область конструктора\n");
		return -1;
	}

	// Порядок/видимость панелей — из профиля приложения, затем раскладка.
	LoadToolBarsLayout();
	LayoutToolBars();

	UpdateWindowTitle();
	UpdateDesignStatusBar();

	return 0;
}

// --- Фиксированные панели инструментов ---

// Создать панель инструментов по ресурсу IDR_TOOLBAR_*.
// Панель — обычный дочерний CToolBar без CBRS_ALIGN_* (не докингуется и не
// переставляется MFC); CBRS_TOOLTIPS включает всплывающие подсказки, тексты
// которых берутся из STRINGTABLE по id команды (CFrameWnd::OnToolTipText).
// Возвращает TRUE при успешном создании и загрузке растра/кнопок.
BOOL CMainFrame::CreateToolBarPanel(int panelIndex, UINT resId, UINT idw)
{
	if (panelIndex < 0 || panelIndex >= ToolBarPanelCount)
		return FALSE;

	CToolBar& bar = m_wndToolBars[panelIndex];
	// CBRS_SIZE_FIXED обязателен: без CBRS_ORIENT_HORZ (панель не докингуется)
	// CToolBar::Layout() при первой отрисовке считает панель вертикальной и
	// вызывает CalcDynamicLayout(0, LM_VERTDOCK | LM_COMMIT) — SizeToolBar
	// разносит кнопки по одной на строку (TBSTATE_WRAP) и коммитит это в
	// контрол, из-за чего в окне высотой в одну строку видна только первая
	// иконка. С CBRS_SIZE_FIXED CalcLayout не вызывает SizeToolBar (кнопки
	// остаются в одну строку), а CBRS_ALIGN_* не задан — MFC панель не двигает.
	if (!bar.CreateEx(this, TBSTYLE_FLAT,
		WS_CHILD | WS_VISIBLE | CBRS_TOOLTIPS | CBRS_SIZE_FIXED,
		CRect(2, 2, 2, 2), idw))
	{
		return FALSE;
	}
	if (!bar.LoadToolBar(resId))
		return FALSE;

	// Кнопки инструментов — переключатели (radio-семантика через SetRadio в
	// ON_UPDATE_COMMAND_UI): TBBS_CHECKBOX позволяет CToolBar показать нажатое
	// состояние (CToolCmdUI::SetCheck сам добавляет этот стиль при первом вызове).
	if (panelIndex == ToolBarTools)
	{
		const int buttonCount = bar.GetToolBarCtrl().GetButtonCount();
		for (int i = 0; i < buttonCount; ++i)
			bar.SetButtonStyle(i, bar.GetButtonStyle(i) | TBBS_CHECKBOX);
	}

	// Естественный размер полосы: ширина кнопок с рамками панели, высота кнопки
	// с верхней/нижней рамкой. Нужен для переноса панелей по строкам.
	CSize natural = bar.CalcFixedLayout(FALSE, TRUE);
	if (natural.cx <= 0 || natural.cy <= 0)
	{
		const int buttonCount = (int)bar.GetToolBarCtrl().GetButtonCount();
		natural.cx = buttonCount * 23 + 4;
		natural.cy = 26;
	}
	m_toolBarWidth[panelIndex] = natural.cx;
	m_toolBarHeight[panelIndex] = natural.cy;
	return TRUE;
}

// Прочитать порядок и видимость панелей из профиля приложения.
// Запись версионирована: при несовпадении версии, неверном порядке (не
// перестановка 0..ToolBarPanelCount-1) или отсутствии записи — значения по
// умолчанию (все видны, естественный порядок).
void CMainFrame::LoadToolBarsLayout()
{
	for (int i = 0; i < ToolBarPanelCount; ++i)
	{
		m_toolBarVisible[i] = TRUE;
		m_toolBarOrder[i] = i;
	}
	static const DWORD kToolBarLayoutVersion = 1;
	if (AfxGetApp()->GetProfileInt(_T("Settings"), _T("Layout\\ToolBarVersion"), 0)
		!= (int)kToolBarLayoutVersion)
	{
		return;
	}

	const int mask = AfxGetApp()->GetProfileInt(_T("Settings"),
		_T("Layout\\ToolBarVisibleMask"), (1 << ToolBarPanelCount) - 1);
	for (int i = 0; i < ToolBarPanelCount; ++i)
		m_toolBarVisible[i] = ((mask >> i) & 1) != 0 ? TRUE : FALSE;

	// Порядок обязан быть перестановкой всех панелей; иначе оставляем естественный.
	int order[ToolBarPanelCount];
	BOOL used[ToolBarPanelCount];
	for (int i = 0; i < ToolBarPanelCount; ++i)
		used[i] = FALSE;
	BOOL orderOk = TRUE;
	for (int pos = 0; pos < ToolBarPanelCount; ++pos)
	{
		CString key;
		key.Format(_T("Layout\\ToolBarOrder%d"), pos);
		const int idx = AfxGetApp()->GetProfileInt(_T("Settings"), key, pos);
		if (idx < 0 || idx >= ToolBarPanelCount || used[idx])
		{
			orderOk = FALSE;
			break;
		}
		order[pos] = idx;
		used[idx] = TRUE;
	}
	if (orderOk)
	{
		for (int pos = 0; pos < ToolBarPanelCount; ++pos)
			m_toolBarOrder[pos] = order[pos];
	}
}

// Сохранить порядок и видимость панелей в профиль приложения.
void CMainFrame::SaveToolBarsLayout()
{
	static const DWORD kToolBarLayoutVersion = 1;
	AfxGetApp()->WriteProfileInt(_T("Settings"), _T("Layout\\ToolBarVersion"),
		(int)kToolBarLayoutVersion);
	int mask = 0;
	for (int i = 0; i < ToolBarPanelCount; ++i)
	{
		if (m_toolBarVisible[i])
			mask |= (1 << i);
	}
	AfxGetApp()->WriteProfileInt(_T("Settings"), _T("Layout\\ToolBarVisibleMask"), mask);
	for (int pos = 0; pos < ToolBarPanelCount; ++pos)
	{
		CString key;
		key.Format(_T("Layout\\ToolBarOrder%d"), pos);
		AfxGetApp()->WriteProfileInt(_T("Settings"), key, m_toolBarOrder[pos]);
	}
}

// Разложить видимые панели инструментов по строкам сверху вниз и сдвинуть
// область конструктора под них.
// Алгоритм: панели идут в порядке m_toolBarOrder; каждая ставится в текущую
// строку справа от предыдущих; если не помещается по ширине клиента и это не
// первая панель строки — переносится на следующую строку. Высота области
// панелей = сумма высот строк. Если ширина клиента меньше самой панели, она
// остаётся в строке и обрезается краем окна (переносить её всё равно некуда).
void CMainFrame::LayoutToolBars()
{
	if (!GetSafeHwnd())
		return;
	CRect client;
	GetClientRect(&client);
	const int oldAreaHeight = m_toolBarAreaHeight;

	int x = 0;			// левый край следующей панели в строке, px
	int y = 0;			// верх текущей строки, px
	int rowHeight = 0;	// высота текущей строки (максимум по панелям), px
	BOOL anyVisible = FALSE;
	for (int pos = 0; pos < ToolBarPanelCount; ++pos)
	{
		const int idx = m_toolBarOrder[pos];
		CToolBar& bar = m_wndToolBars[idx];
		if (!bar.GetSafeHwnd())
			continue;
		if (!m_toolBarVisible[idx])
		{
			bar.ShowWindow(SW_HIDE);
			continue;
		}
		const int w = m_toolBarWidth[idx];
		const int h = m_toolBarHeight[idx];
		if (w <= 0 || h <= 0)
		{
			bar.ShowWindow(SW_HIDE);
			continue;
		}
		if (anyVisible && x > 0 && x + w > client.Width())
		{
			// Не помещается в текущей строке — переносим на следующую.
			x = 0;
			y += rowHeight;
			rowHeight = 0;
		}
		else if (!anyVisible && pos > 0)
		{
			// Первая видимая панель: даже если предыдущие скрыты, она с (0, 0).
			x = 0;
			y = 0;
			rowHeight = 0;
		}
		bar.MoveWindow(x, y, w, h, TRUE);
		bar.ShowWindow(SW_SHOWNA);
		x += w;
		if (h > rowHeight)
			rowHeight = h;
		anyVisible = TRUE;
	}
	m_toolBarAreaHeight = anyVisible ? (y + rowHeight) : 0;

	// Область конструктора занимает остаток клиента под панелями, но НЕ
	// перекрывает строку состояния внизу: её top в координатах клиента и есть
	// нижняя граница области конструктора. Если строка состояния скрыта/ещё не
	// разложена (top <= 0), ограничение не применяется — иначе область
	// растянулась бы до самого низа и закрыла бы строку состояния.
	if (m_wndDesignHost.GetSafeHwnd())
	{
		int bottomLimit = client.Height();
		if (m_wndStatusBar.GetSafeHwnd() && m_wndStatusBar.IsWindowVisible())
		{
			CRect statusRc;
			m_wndStatusBar.GetWindowRect(&statusRc);
			ScreenToClient(&statusRc);
			if (statusRc.top > 0 && statusRc.top < bottomLimit)
				bottomLimit = statusRc.top;
		}
		const int bodyH = max(0, bottomLimit - m_toolBarAreaHeight);
		m_wndDesignHost.MoveWindow(0, m_toolBarAreaHeight, client.Width(), bodyH, TRUE);
	}

	// Если высота полосы изменилась, перерисовать освободившуюся/занятую полосу
	// фона (WS_CLIPCHILDREN не даёт залить сами панели).
	if (oldAreaHeight != m_toolBarAreaHeight)
	{
		CRect band(0, 0, client.Width(), max(oldAreaHeight, m_toolBarAreaHeight));
		InvalidateRect(&band, FALSE);
	}
}

// Пересчёт раскладки рамки: сначала штатный CFrameWnd (позиционирует дочернюю
// область конструктора по клиенту), затем собственная раскладка панелей —
// она сдвигает область конструктора вниз на высоту панелей.
void CMainFrame::RecalcLayout(BOOL bNotify)
{
	CFrameWnd::RecalcLayout(bNotify);
	LayoutToolBars();
}

// Фон рамки: заливаем клиент цветом COLOR_3DFACE. WS_CLIPCHILDREN исключает
// дочерние окна (панели и область конструктора) из области рисования, поэтому
// заливка достаётся только незанятым панелями участкам строки.
BOOL CMainFrame::OnEraseBkgnd(CDC* pDC)
{
	CRect client;
	GetClientRect(&client);
	if (pDC != NULL && !client.IsRectEmpty())
		pDC->FillSolidRect(&client, ::GetSysColor(COLOR_3DFACE));
	return TRUE;
}

// Команда меню «Вид → Панели инструментов → <панель>»: переключить видимость.
int CMainFrame::ToolBarPanelFromViewCmd(UINT nID)
{
	switch (nID)
	{
	case ID_VIEW_TOOLBAR_FILE:       return ToolBarFile;
	case ID_VIEW_TOOLBAR_EDIT:       return ToolBarEdit;
	case ID_VIEW_TOOLBAR_TOOLS:      return ToolBarTools;
	case ID_VIEW_TOOLBAR_ELEMENTS:   return ToolBarElements;
	case ID_VIEW_TOOLBAR_BACKGROUND: return ToolBarBackground;
	default:                         return -1;
	}
}

void CMainFrame::OnViewToolBarToggle(UINT nID)
{
	const int panel = ToolBarPanelFromViewCmd(nID);
	if (panel < 0)
		return;
	m_toolBarVisible[panel] = m_toolBarVisible[panel] ? FALSE : TRUE;
	LayoutToolBars();
	SaveToolBarsLayout();
}

// Галочка в меню «Вид → Панели инструментов» соответствует видимости панели.
void CMainFrame::OnUpdateViewToolBarToggle(CCmdUI* pCmdUI)
{
	const int panel = ToolBarPanelFromViewCmd(pCmdUI->m_nID);
	if (panel < 0)
		return;
	pCmdUI->SetCheck(m_toolBarVisible[panel] ? 1 : 0);
}

// В поле property grid Del должен удалять символ, а не элемент с холста
// (акселератор VK_DELETE → ID_PROJECT_DELETE_ELEMENT в .rc).
// В дереве проекта Del обрабатывает само дерево: удаляет выделенный экран/элемент
// с подтверждением, как контекстное меню (fixes.md P2.14). Поэтому для дерева
// акселератор не применяем — сообщение уходит в GuProjectTreeCtrl::OnKeyDown.
// Insert по той же причине не доходит до команды при фокусе в property grid:
// там он переключает режим вставки символа в строковом поле, а не создаёт элемент.
BOOL CMainFrame::PreTranslateMessage(MSG* pMsg)
{
	if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_DELETE)
	{
		if (m_wndDesignHost.IsFocusInPropertiesSubtree()
			|| m_wndDesignHost.IsFocusInProjectTreeSubtree())
			return CWnd::PreTranslateMessage(pMsg);
		// Фокус строго на холсте: удаляем объект активного слоя (в «Фоне» —
		// примитив, в «Элементах» — элемент/группу). Перехват нужен потому, что
		// акселератор VK_DELETE в .rc ведёт в ID_PROJECT_DELETE_ELEMENT — команду
		// удаления элемента, которая в слое «Фон» ничего не делает.
		// С модификаторами (Shift+Delete — вырезать и т.п.) не перехватываем:
		// клавиша уходит акселератору как раньше.
		const BOOL hasModifier =
			((::GetKeyState(VK_CONTROL) | ::GetKeyState(VK_SHIFT) | ::GetKeyState(VK_MENU)) & 0x8000) != 0;
		if (!hasModifier && ::GetFocus() == DesignView().GetSafeHwnd())
		{
			DesignView().DeleteSelectedObject();
			return TRUE;
		}
	}
	if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_INSERT)
	{
		if (m_wndDesignHost.IsFocusInPropertiesSubtree())
			return CWnd::PreTranslateMessage(pMsg);
	}
	// Esc отключает активный инструмент рисования фигуры (возврат к «Выделению»),
	// если фокус не в поле ввода (там Esc остаётся редактору).
	if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_ESCAPE
		&& DesignView().IsDrawingToolActive())
	{
		const HWND hFocus = ::GetFocus();
		BOOL inEdit = FALSE;
		if (hFocus != NULL)
		{
			TCHAR cls[16] = { 0 };
			inEdit = (::GetClassName(hFocus, cls, 16) > 0
				&& _tcsicmp(cls, _T("Edit")) == 0);
		}
		if (!inEdit)
		{
			DesignView().CancelActiveTool();
			return TRUE;
		}
	}
	// Ctrl+X / Ctrl+C / Ctrl+V на холсте — «Вырезать» / «Копировать» / «Вставить»
	// элемент через сессионный буфер проекта. Перехватываем при фокусе строго на
	// холсте: в полях property grid/ресурсов и в дереве клавиши остаются их
	// контролам. Shift не допускаем — Ctrl+Shift+C/V заняты стилем элемента.
	// Ctrl+V вставляет под курсором, если он над дисплеем холста, иначе — в центр.
	// Если же фокус в обычном поле ввода (CEdit, например поиск панели ресурсов),
	// отправляем WM_COPY/WM_CUT/WM_PASTE полю: иначе акселератор главного меню
	// «Правка» (ID_EDIT_COPY/CUT/PASTE) увёл бы команду в буфер элемента.
	if (pMsg->message == WM_KEYDOWN
		&& (pMsg->wParam == 'C' || pMsg->wParam == 'V' || pMsg->wParam == 'X'))
	{
		const BOOL ctrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
		const BOOL shift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
		const BOOL alt = (::GetKeyState(VK_MENU) & 0x8000) != 0;
		if (ctrl && !shift && !alt)
		{
			const HWND hFocus = ::GetFocus();
			if (hFocus == DesignView().GetSafeHwnd())
			{
				// Команды идут по активному слою: в «Элементах» — буфер элемента,
				// в «Фоне» — буфер примитивов (см. CopySelectedObject и др.).
				if (pMsg->wParam == 'C')
					DesignView().CopySelectedObject();
				else if (pMsg->wParam == 'X')
					DesignView().CutSelectedObject();
				else
					DesignView().PasteObjectAtCursor();
				return TRUE;
			}
			// Класс поля ввода — «Edit» (CEdit, CMFCMaskedEdit — тоже Edit).
			if (hFocus != NULL)
			{
				TCHAR cls[16] = { 0 };
				if (::GetClassName(hFocus, cls, 16) > 0
					&& _tcsicmp(cls, _T("Edit")) == 0)
				{
					if (pMsg->wParam == 'C')
						::SendMessage(hFocus, WM_COPY, 0, 0);
					else if (pMsg->wParam == 'X')
						::SendMessage(hFocus, WM_CUT, 0, 0);
					else
						::SendMessage(hFocus, WM_PASTE, 0, 0);
					return TRUE;
				}
			}
		}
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
	// WS_CLIPCHILDREN: фон рамки (полоса панелей инструментов) не заливает
	// панели и область конструктора при перерисовке/изменении размера.
	cs.style |= WS_CLIPCHILDREN;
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

	// Геометрия выделенного элемента (ширина/высота = разница границ + 1);
	// при множественном выделении показываем количество выбранных элементов.
	CString selection;
	const int sel = project.GetSelectedElementIndex();
	const GuScreen* scr = project.GetActiveScreen();
	const int selCount = project.GetSelectedElementCount();
	if (selCount > 1)
	{
		selection.Format(_T("Выбрано: %d"), selCount);
	}
	else if (sel >= 0 && scr != NULL)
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
	m_wndStatusBar.SetPaneText(3, selection);

	// Активный слой холста — режим инструмента (plan.md §7.3):
	// «Элементы» или «Фон». Смена слоя снимает выделение, поэтому панель
	// выделения выше уже показывает «—».
	CString layer;
	layer.Format(_T("Слой: %s"), GuCanvasLayerDisplayName(project.GetActiveLayer()));
	m_wndStatusBar.SetPaneText(2, layer);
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

// Восстановить сохранённые при закрытии размер, положение и состояние окна.
// Возвращает значение для ShowWindow (SW_SHOWNORMAL или SW_SHOWMAXIMIZED) либо -1,
// если записи нет, она испорчена или попадает только на отсутствующий монитор:
// тогда окно остаётся таким, каким его создал LoadFrame по ресурсу IDR_MAINFRAME.
int CMainFrame::RestoreMainFrameLayout()
{
	UINT size = 0;
	BYTE* data = NULL;
	if (!AfxGetApp()->GetProfileBinary(_T("Settings"), kProfileMainFrameLayout, &data, &size))
		return -1;

	// GetProfileBinary выделяет буфер через new[] — освободить его нужно в любом
	// случае, поэтому сначала копируем запись в локальную структуру.
	MainFrameLayout layout;
	const BOOL sizeOk = (data != NULL && size == sizeof(layout));
	if (sizeOk)
		memcpy(&layout, data, sizeof(layout));
	delete[] data;

	if (!sizeOk || layout.m_version != kMainFrameLayoutVersion)
		return -1;
	// Вывернутые или слишком маленькие границы — запись непригодна.
	if (layout.m_right - layout.m_left < kMainFrameLayoutMinWidth
		|| layout.m_bottom - layout.m_top < kMainFrameLayoutMinHeight)
		return -1;

	// Монитор, на котором окно было в прошлый раз, могли отключить: сохранённый
	// прямоугольник обязан пересекаться хотя бы с одним экраном, иначе ставить
	// окно «за кадр» нельзя — пользователь его не найдёт.
	const RECT saved = { layout.m_left, layout.m_top, layout.m_right, layout.m_bottom };
	if (MonitorFromRect(&saved, MONITOR_DEFAULTTONULL) == NULL)
		return -1;

	WINDOWPLACEMENT wp;
	wp.length = sizeof(wp);
	if (!GetWindowPlacement(&wp))
		return -1;
	// Развёрнутое окно хранится как «обычные» границы + флаг, поэтому максимизация
	// восстанавливается независимо от текущих координат окна.
	wp.rcNormalPosition = saved;
	wp.showCmd = (layout.m_flags & kMainFrameLayoutMaximized) ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
	if (!SetWindowPlacement(&wp))
		return -1;
	return (int)wp.showCmd;
}

// Запомнить текущие размер, положение и состояние (обычное/развёрнутое) окна.
// Нормальные границы берутся из GetWindowPlacement, а не из GetWindowRect:
// у развёрнутого окна GetWindowRect уже равен экрану, и без этого при следующем
// запуске «обычным» размером окна стал бы размер во весь экран.
void CMainFrame::SaveMainFrameLayout()
{
	WINDOWPLACEMENT wp;
	wp.length = sizeof(wp);
	if (!GetWindowPlacement(&wp))
		return;

	MainFrameLayout layout;
	layout.m_version = kMainFrameLayoutVersion;
	// Свёрнутое окно при следующем запуске разворачивать не нужно — пишем
	// «обычное» состояние, а координаты берём из нормальных границ.
	layout.m_flags = (wp.showCmd == SW_SHOWMAXIMIZED) ? kMainFrameLayoutMaximized : 0;
	layout.m_left = wp.rcNormalPosition.left;
	layout.m_top = wp.rcNormalPosition.top;
	layout.m_right = wp.rcNormalPosition.right;
	layout.m_bottom = wp.rcNormalPosition.bottom;

	AfxGetApp()->WriteProfileBinary(_T("Settings"), kProfileMainFrameLayout,
		reinterpret_cast<LPBYTE>(&layout), (UINT)sizeof(layout));
}

// --- Активный слой холста (профиль приложения) ---
//
// Слой — состояние инструмента, а не данные проекта (plan.md §7.3):
// в .guip он не пишется, иначе открытие чужого проекта меняло бы режим работы.
// Значение: 0 — «Элементы», 1 — «Фон»; всё прочее читается как «Элементы».

// Ключ профиля приложения с активным слоем холста.
static LPCTSTR kProfileActiveCanvasLayer = _T("ActiveCanvasLayer");

// Прочитать активный слой из профиля и применить к проекту.
// Вызывается один раз при создании главного окна — до построения дерева,
// чтобы подпись-галочка ветки сразу соответствовала режиму.
void CMainFrame::LoadActiveCanvasLayer()
{
	const int value = AfxGetApp()->GetProfileInt(
		_T("Settings"), kProfileActiveCanvasLayer, 0);
	GuGetProject().SetActiveLayer(
		(value == 1) ? GuCanvasLayer_Background : GuCanvasLayer_Elements);
}

// Запомнить активный слой в профиле приложения (вызывается сразу при переключении,
// чтобы режим не зависел от корректного закрытия приложения).
void CMainFrame::SaveActiveCanvasLayer()
{
	const int value =
		(GuGetProject().GetActiveLayer() == GuCanvasLayer_Background) ? 1 : 0;
	AfxGetApp()->WriteProfileInt(_T("Settings"), kProfileActiveCanvasLayer, value);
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
	// Таблицы ресурсов после загрузки/нового документа другие — список вкладок
	// «Изображения»/«Шрифты» перечитывается вместе с деревом.
	RefreshResourcePane();
	RefreshAfterSelectionChange();
}

// Смена проекта целиком (новый документ, загрузка): обновить зависимости вида.
void CMainFrame::RefreshAfterProjectChange()
{
	RefreshResourcePane();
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

// Перечитать панель ресурсов (импорт/удаление/загрузка проекта).
void CMainFrame::RefreshResourcePane()
{
	m_wndDesignHost.RefreshResourcePane();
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
	// v16 и ниже хранили ПУТИ ресурсов (фон экрана/элемента, подложка), а v17 встраивает
	// файлы внутрь .guip: такие ссылки при чтении обнулены — сообщаем, сколько потеряно.
	const int legacyDropped = GuGetProject().ConsumeLegacyAssetsDroppedWarning();
	if (legacyDropped > 0)
	{
		CString msg;
		msg.Format(
			_T("Проект сохранён в старом формате: %d ссылок на внешние файлы\n")
			_T("(фон экрана/элемента, подложка «Дизайн») не перенесены в формат v17.\n\n")
			_T("Формат v17 хранит все ресурсы внутри .guip, путей больше нет.\n")
			_T("Импортируйте нужные файлы: «Проект → Импорт изображений…» и\n")
			_T("«Проект → Импорт шрифтов…», затем укажите их в свойствах.\n\n")
			_T("Проект помечен изменённым — сохраните его, чтобы записать новый формат."),
			legacyDropped);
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

	// Стартовая папка — последняя папка открытия проекта из .guip (v22).
	// Строка живёт до конца DoModal: lpstrInitialDir — просто указатель.
	CString initialDir = GuGetProject().GetLastFolder(GuProjectFolder_OpenProject);
	CFileDialog dlg(TRUE, _T("guip"), NULL,
		OFN_HIDEREADONLY | OFN_FILEMUSTEXIST,
		GuipFileFilter(), this);
	if (!initialDir.IsEmpty())
		dlg.m_ofn.lpstrInitialDir = initialDir;
	if (dlg.DoModal() != IDOK)
		return;

	if (!OpenProjectFile(dlg.GetPathName()))
		AfxMessageBox(_T("Не удалось открыть проект."), MB_ICONERROR);
}

// Индекс POPUP «Открыть последний ...» в меню «Файл» (0=Создать, 1=Открыть, 2=MRU, …).
static const UINT kFileMenuRecentPopupIndex = 2;

// MRU только внутри подменю: CRecentFileList::UpdateMenu нельзя вешать на ON_UPDATE_COMMAND_UI
// ID_FILE_MRU_FILE1 — иначе пункты вставляются в корень «Файл».
// Само подменю ищем по HMENU, а не по nIndex: nIndex — позиция POPUP в его
// родителе, и у разных меню он совпадает (меню «Правка» в строке тоже третье,
// nIndex == 2), из-за чего MRU-список затирал пункты «Правка» (найдено на UI).
void CMainFrame::OnInitMenuPopup(CMenu* pPopupMenu, UINT nIndex, BOOL bSysMenu)
{
	CFrameWnd::OnInitMenuPopup(pPopupMenu, nIndex, bSysMenu);
	if (bSysMenu || pPopupMenu == NULL)
		return;

	// Меню «Файл» (первый POPUP строки меню) и его подменю «Открыть последний …».
	CMenu* pMainMenu = GetMenu();
	CMenu* pFileMenu = (pMainMenu != NULL) ? pMainMenu->GetSubMenu(0) : NULL;
	if (pFileMenu == NULL)
		return;
	CMenu* pRecentMenu = pFileMenu->GetSubMenu((int)kFileMenuRecentPopupIndex);
	const HMENU hPopup = pPopupMenu->GetSafeHmenu();

	// Открыто подменю «Открыть последний …» — заполняем его списком MRU.
	if (pRecentMenu != NULL && hPopup == pRecentMenu->GetSafeHmenu())
	{
		theApp.FillRecentProjectSubMenu(pPopupMenu);
		return;
	}

	// Открыто меню «Файл».
	if (hPopup == pFileMenu->GetSafeHmenu())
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
	// Стартовая папка — та же, что у диалога «Открыть» (последний путь проекта
	// из .guip v22; при сохранении SaveToFile обновит её на папку назначения).
	CString initialDir = GuGetProject().GetLastFolder(GuProjectFolder_OpenProject);
	CFileDialog dlg(FALSE, _T("guip"), NULL,
		OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
		GuipFileFilter(), this);
	if (!initialDir.IsEmpty())
		dlg.m_ofn.lpstrInitialDir = initialDir;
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

// «Файл → Экспорт...»: выбрать одну папку и сгенерировать набор для прошивки.
//
// Экспорт не пишет .guip: всё берётся из модели в памяти (в модели обновляется
// только путь экспорта v22). Внутри выбранной папки создаются tgui/, fonts/,
// images/; при ошибке preflight'а файлы не пишутся.
void CMainFrame::OnFileExport()
{
	// Стартовая папка — последняя папка экспорта из .guip (v22); у нового проекта
	// она пустая, тогда CFolderPickerDialog откроется по умолчанию Windows.
	const CString lastDir = GuGetProject().GetLastFolder(GuProjectFolder_Export);
	CFolderPickerDialog dlg(lastDir, 0, this, 0);
	dlg.m_ofn.lpstrTitle = _T("Папка экспорта (внутри создаются tgui, fonts, images)");
	if (dlg.DoModal() != IDOK)
		return;

	const CString root = dlg.GetPathName();
	GuExportReport report;
	const BOOL ok = GuExportProject(GuGetProject(), root, report);
	if (ok)
	{
		// Путь экспорта — часть .guip v22: обновляем и показываем «*» в заголовке,
		// чтобы пользователь сохранил проект (отмена в диалоге путь не меняет).
		GuGetProject().SetLastFolder(GuProjectFolder_Export, root);
		UpdateWindowTitle();
	}

	// Отчёт: сначала итог, затем ошибки, предупреждения и список файлов.
	CString msg;
	if (ok)
	{
		msg.Format(_T("Экспорт завершён.\n\nПапка: %s\nЭкранов: %d, элементов: %d, примитивов: %d, изображений: %d\n")
			_T("Файлов записано: %d"),
			(LPCTSTR)root, report.m_screenCount, report.m_elementCount,
			report.m_primitiveCount, report.m_imageCount, (int)report.m_files.size());
	}
	else
	{
		msg.Format(_T("Экспорт не выполнен.\n\nПапка: %s"), (LPCTSTR)root);
	}

	if (!report.m_errors.empty())
	{
		msg += _T("\n\nОшибки:");
		for (size_t i = 0; i < report.m_errors.size(); ++i)
		{
			msg += _T("\n- ");
			msg += report.m_errors[i];
		}
	}
	if (!report.m_warnings.empty())
	{
		msg += _T("\n\nПредупреждения:");
		for (size_t i = 0; i < report.m_warnings.size(); ++i)
		{
			msg += _T("\n- ");
			msg += report.m_warnings[i];
		}
	}
	if (!report.m_files.empty())
	{
		msg += _T("\n\nФайлы:");
		for (size_t i = 0; i < report.m_files.size(); ++i)
		{
			msg += _T("\n- ");
			msg += report.m_files[i].m_relativePath;
		}
	}
	if (!report.m_keptFiles.empty())
	{
		msg += _T("\n\nСохранены без изменений (пользовательский код):");
		for (size_t i = 0; i < report.m_keptFiles.size(); ++i)
		{
			msg += _T("\n- ");
			msg += report.m_keptFiles[i];
		}
	}
	if (!report.m_deletedFiles.empty())
	{
		msg += _T("\n\nУдалены старые generated-файлы:");
		for (size_t i = 0; i < report.m_deletedFiles.size(); ++i)
		{
			msg += _T("\n- ");
			msg += report.m_deletedFiles[i];
		}
	}

	// Отчёт показываем в отдельном диалоге с прокручиваемой областью: при большом
	// числе файлов текст не помещается в MessageBox и не должен растягивать окно
	// за пределы экрана. Текст с '\n' диалог сам приводит к CRLF для EDIT.
	GuExportResultDlg resultDlg(msg, this);
	resultDlg.DoModal();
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

// «Проект → Параметры дисплея...»: размер экрана проекта (элементы подгоняются).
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

// «Проект → Сводка по проекту»: оценка ОЗУ/ПЗУ МК по текущей модели.
// Экспорт не выполняется и модель не меняется; изображения декодируются и
// кодируются в cimg для точного размера, поэтому на время расчёта — курсор ожидания.
void CMainFrame::OnProjectSummary()
{
	CWaitCursor wait;
	const GuProjectMemorySummary summary = GuComputeProjectMemory(GuGetProject());
	GuProjectSummaryDlg dlg(summary, this);
	dlg.DoModal();
}

// «Файл → Выход»: спросить о сохранении и закрыть окно.
void CMainFrame::OnAppExit()
{
	if (!PromptSaveIfModified())
		return;
	PostMessage(WM_CLOSE);
}

// Закрытие окна: без подтверждения сохранения закрытие отменяется.
// После подтверждения запоминаем геометрию окна (профиль приложения).
void CMainFrame::OnClose()
{
	if (!PromptSaveIfModified())
		return;
	SaveToolBarsLayout();
	SaveMainFrameLayout();
	CFrameWnd::OnClose();
}

// --- Импорт ресурсов (§7.4 plan.md) ---

// Сводный отчёт импорта пачки файлов: одна операция — один диалог.
// counts — импортировано/заменено/без изменений; errors — строки причин отказа.
// Вызывается один раз на пачку (ошибка одного файла не отменяет остальные).
void CMainFrame::ReportImportSummary(LPCTSTR title, int imported, int replaced,
	int unchanged, const std::vector<CString>& errors)
{
	CString msg;
	msg.Format(_T("%s\n\nИмпортировано: %d\nЗаменено: %d\nБез изменений: %d"),
		title, imported, replaced, unchanged);
	if (!errors.empty())
	{
		msg += _T("\n\nОшибки:");
		for (size_t i = 0; i < errors.size(); ++i)
			msg += _T("\n• ") + errors[i];
	}
	AfxMessageBox(msg, errors.empty() ? MB_ICONINFORMATION : MB_ICONWARNING);
}

// Увеличить буфер списка файлов у диалога мультивыбора.
//
// Штатный CFileDialog (MFC VS2012) хранит lpstrFile в m_szFileName[_MAX_PATH]
// (260 символов), а OFN_ALLOWMULTISELECT пишет туда весь список:
// «папка\0файл1\0файл2\0...\0». Пачка длинных путей в 260 символов не влезает
// (16 шрифтов из EXAMPLE_PROJECT — 282), и хвост списка обрезается прямо посреди
// имени: fnt48num1_lcd.c превращается в fnt48num1_, после чего импорт падает с
// «не удалось открыть файл». Подменяем указатель на большой буфер; buffer должен
// быть объявлен ДО dlg, чтобы жить дольше диалога.
// Параметры: dlg — уже созданный диалог (до DoModal); buffer — буфер-владелец
// размера kFileDialogBufferChars символов.
static void UseLargeMultiSelectBuffer(CFileDialog& dlg, CString& buffer)
{
	// Запас: 32768 TCHAR (64 КБ в Unicode) — сотни путей длиной до MAX_PATH.
	const int kFileDialogBufferChars = 32768;
	LPTSTR p = buffer.GetBuffer(kFileDialogBufferChars);
	p[0] = _T('\0');
	dlg.m_ofn.lpstrFile = p;
	dlg.m_ofn.nMaxFile = kFileDialogBufferChars;
}

// Импорт изображений или подложек: мультивыбор файлов → байты попадают в таблицу
// проекта, имена задаёт стем файла (GuResourceReadImageFile). Совпавшее имя с другим
// содержимым — один вопрос на всю пачку, затем замена (ссылки модели не меняются).
void CMainFrame::ImportImageFiles(BOOL underlay)
{
	GuProject& project = GuGetProject();
	// У изображений и подложек свои стартовые папки в .guip v22.
	const GuProjectFolderKind folderKind = underlay
		? GuProjectFolder_ImportUnderlays : GuProjectFolder_ImportImages;
	const CString lastDir = project.GetLastFolder(folderKind);
	CString fileBuffer;	// собственный буфер списка мультивыбора (см. UseLargeMultiSelectBuffer)
	CFileDialog dlg(TRUE, NULL, NULL,
		OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_EXPLORER,
		underlay
			? _T("Изображения (*.png;*.bmp;*.jpg;*.jpeg)|*.png;*.bmp;*.jpg;*.jpeg|Все файлы (*.*)|*.*||")
			: _T("Изображения (*.png;*.bmp;*.jpg;*.jpeg)|*.png;*.bmp;*.jpg;*.jpeg|Все файлы (*.*)|*.*||"),
		this);
	UseLargeMultiSelectBuffer(dlg, fileBuffer);
	CString initialDir = lastDir;
	if (!initialDir.IsEmpty())
		dlg.m_ofn.lpstrInitialDir = initialDir;
	if (dlg.DoModal() != IDOK)
		return;

	// Папка последнего успешного выбора хранится в проекте (.guip v22);
	// «Отмена» в диалоге сюда не доходит, поэтому путь остаётся прежним.
	if (!dlg.GetFolderPath().IsEmpty())
		project.SetLastFolder(folderKind, dlg.GetFolderPath());

	int imported = 0;
	int unchanged = 0;
	std::vector<CString> errors;
	// Индекс последнего реально добавленного/заменённого изображения: после обновления
	// панели его строка выделяется, чтобы пользователь сразу увидел новый ресурс.
	size_t lastImported = (size_t)-1;
	// Файлы, чьё имя уже занято другим содержимым: замену подтверждаем одним вопросом.
	std::vector<GuImageResource> pendingReplace;

	POSITION pos = dlg.GetStartPosition();
	while (pos != NULL)
	{
		const CString path = dlg.GetNextPathName(pos);
		GuImageResource image;
		CString error;
		if (!GuResourceReadImageFile(path, image, &error))
		{
			CString line;
			line.Format(_T("%s: %s"), (LPCTSTR)path, (LPCTSTR)error);
			errors.push_back(line);
			continue;
		}

		BOOL replaced = FALSE;
		BOOL equal = FALSE;
		const size_t index = underlay
			? project.ImportUnderlay(image, FALSE, replaced, equal)
			: project.ImportImage(image, FALSE, replaced, equal);
		if (index != (size_t)-1)
		{
			if (equal)
				++unchanged;
			else
			{
				++imported;
				lastImported = index;
			}
		}
		else
		{
			// Имя занято, содержимое другое — решение принимается после диалога.
			pendingReplace.push_back(image);
		}
	}

	int replacedCount = 0;
	if (!pendingReplace.empty())
	{
		CString names;
		for (size_t i = 0; i < pendingReplace.size(); ++i)
		{
			if (i > 0)
				names += _T(", ");
			names += pendingReplace[i].m_name;
		}
		CString question;
		question.Format(
			_T("В проекте уже есть %d ресурс(ов) с такими же именами, но другим содержимым:\n\n%s\n\n")
			_T("Заменить их? Ссылки в экранах и элементах сохранятся, картинки обновятся."),
			(int)pendingReplace.size(), (LPCTSTR)names);
		if (AfxMessageBox(question, MB_YESNO | MB_ICONQUESTION) == IDYES)
		{
			for (size_t i = 0; i < pendingReplace.size(); ++i)
			{
				BOOL replaced = FALSE;
				BOOL equal = FALSE;
				const size_t index = underlay
					? project.ImportUnderlay(pendingReplace[i], TRUE, replaced, equal)
					: project.ImportImage(pendingReplace[i], TRUE, replaced, equal);
				if (index != (size_t)-1 && replaced)
				{
					++replacedCount;
					lastImported = index;
				}
			}
		}
		else
		{
			CString line = _T("Замена отклонена пользователем для: ");
			line += names;
			errors.push_back(line);
		}
	}

	// Ресурсы могли добавиться/смениться — обновляем панель, свойства и холст.
	m_wndDesignHost.RefreshResourcePane();
	// Последний импортированный ресурс выделяется в списке (если открыта вкладка
	// изображений): так видно, что именно попало в проект.
	if (lastImported != (size_t)-1)
		m_wndDesignHost.GetResourcePane().SelectImageResource(lastImported, underlay);
	RefreshAfterSelectionChange();
	ReportImportSummary(underlay ? _T("Импорт подложек") : _T("Импорт изображений"),
		imported, replacedCount, unchanged, errors);
}

// Импорт шрифтов: мультивыбор любых *.cpp/*.c (имя файла ничего не значит,
// годность определяет содержимое — объявление LCDUI_FONT font_*).
void CMainFrame::ImportFontFiles()
{
	GuProject& project = GuGetProject();
	// Стартовая папка импорта шрифтов хранится в проекте (.guip v22).
	const CString lastDir = project.GetLastFolder(GuProjectFolder_ImportFonts);
	CString fileBuffer;	// собственный буфер списка мультивыбора (см. UseLargeMultiSelectBuffer)
	CFileDialog dlg(TRUE, NULL, NULL,
		OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_EXPLORER,
		_T("Исходники шрифтов C/C++ (*.cpp;*.c)|*.cpp;*.c|Все файлы (*.*)|*.*||"),
		this);
	UseLargeMultiSelectBuffer(dlg, fileBuffer);
	CString initialDir = lastDir;
	if (!initialDir.IsEmpty())
		dlg.m_ofn.lpstrInitialDir = initialDir;
	if (dlg.DoModal() != IDOK)
		return;

	// «Отмена» в диалоге путь не меняет; после выбора папка запоминается в проекте.
	if (!dlg.GetFolderPath().IsEmpty())
		project.SetLastFolder(GuProjectFolder_ImportFonts, dlg.GetFolderPath());

	int imported = 0;
	int unchanged = 0;
	std::vector<CString> errors;
	std::vector<GuFontResource> pendingReplace;

	POSITION pos = dlg.GetStartPosition();
	while (pos != NULL)
	{
		const CString path = dlg.GetNextPathName(pos);
		GuFontSourceData source;
		CString error;
		if (!GuLcdUiFontParserLoadFile(path, source, &error))
		{
			CString line;
			line.Format(_T("%s: %s"), (LPCTSTR)path, (LPCTSTR)error);
			errors.push_back(line);
			continue;
		}

		GuFontResource font;
		font.m_name = source.m_name;
		font.m_bitmap = source.m_bitmap;

		BOOL replaced = FALSE;
		BOOL equal = FALSE;
		const size_t index = project.ImportFont(font, FALSE, replaced, equal);
		if (index != (size_t)-1)
		{
			if (equal)
				++unchanged;
			else
				++imported;
		}
		else
			pendingReplace.push_back(font);
	}

	int replacedCount = 0;
	if (!pendingReplace.empty())
	{
		CString names;
		for (size_t i = 0; i < pendingReplace.size(); ++i)
		{
			if (i > 0)
				names += _T(", ");
			names += pendingReplace[i].m_name;
		}
		CString question;
		question.Format(
			_T("В проекте уже есть %d шрифт(ов) с такими же именами, но другим содержимым:\n\n%s\n\n")
			_T("Заменить их? Текст элементов, использующих эти шрифты, нарисуется заново."),
			(int)pendingReplace.size(), (LPCTSTR)names);
		if (AfxMessageBox(question, MB_YESNO | MB_ICONQUESTION) == IDYES)
		{
			for (size_t i = 0; i < pendingReplace.size(); ++i)
			{
				BOOL replaced = FALSE;
				BOOL equal = FALSE;
				const size_t index = project.ImportFont(pendingReplace[i], TRUE, replaced, equal);
				if (index != (size_t)-1 && replaced)
					++replacedCount;
			}
		}
		else
		{
			CString line = _T("Замена отклонена пользователем для: ");
			line += names;
			errors.push_back(line);
		}
	}

	m_wndDesignHost.RefreshResourcePane();
	RefreshAfterSelectionChange();
	ReportImportSummary(_T("Импорт шрифтов"), imported, replacedCount, unchanged, errors);
}

void CMainFrame::OnProjectImportImages()
{
	ImportImageFiles(FALSE);
}

void CMainFrame::OnProjectImportUnderlays()
{
	ImportImageFiles(TRUE);
}

void CMainFrame::OnProjectImportFonts()
{
	ImportFontFiles();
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
