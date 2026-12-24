// MainFrm.h : главное окно приложения CMainFrame.
//
// Содержит панель инструментов, строку состояния с тремя панелями
// (zoom, координаты курсора, геометрия выделения) и область конструктора
// CDesignHostWnd (список экранов + холст + свойства).
// Здесь же — команды меню «Файл» и «Вид» и обновление заголовка окна.

#pragma once
#include "view/DesignHostWnd.h"

class CMainFrame : public CFrameWnd
{
	
public:
	CMainFrame();
protected: 
	DECLARE_DYNAMIC(CMainFrame)

public:
	// Обновить панели строки состояния (zoom, курсор, выделение).
	void UpdateDesignStatusBar();
	// Обновить холст, статусбар, свойства и выделение в дереве (без пересоздания дерева).
	void RefreshAfterSelectionChange();
	// Полная перестройка дерева проекта (только загрузка / новый документ).
	void RebuildProjectTreeFromModel();
	// Устаревший вызов: то же, что RefreshAfterSelectionChange.
	void RefreshAfterProjectChange();
	// Перечитать таблицы ресурсов (после импорта/удаления/загрузки .guip).
	void RefreshResourcePane();

	// Импорт ресурсов (§7.4 plan.md): диалог мультивыбора, затем сводный отчёт.
	// underlay — TRUE — импорт в таблицу UNDERLAY, FALSE — в IMAGE (фон элементов).
	void ImportImageFiles(BOOL underlay);
	void ImportFontFiles();
	// Спросить о сохранении при закрытии/новом документе.
	// TRUE — можно продолжать, FALSE — пользователь отменил действие.
	BOOL PromptSaveIfModified();
	// Обновить заголовок окна: имя файла + «*» при наличии изменений.
	void UpdateWindowTitle();
	// Перестроить панель свойств по текущему выделению.
	void RefreshPropertiesPane();
	void SyncPropertiesPaneGeometry();

	// Геометрия главного окна (профиль приложения, в .guip не хранится).
	// Восстановить сохранённые при закрытии размер, положение и состояние окна.
	// Возвращает параметр для ShowWindow (SW_SHOWNORMAL или SW_SHOWMAXIMIZED) либо
	// -1, если записи нет/она непригодна — тогда окно остаётся по ресурсу IDR_MAINFRAME.
	int RestoreMainFrameLayout();
	// Запомнить текущий размер, положение и состояние (обычное/развёрнутое) окна.
	void SaveMainFrameLayout();

	// Активный слой холста — состояние инструмента, хранится в профиле приложения
	// (plan.md §7.3), а не в .guip.
	// Прочитать сохранённый слой (0 — «Элементы», 1 — «Фон») и применить к проекту.
	void LoadActiveCanvasLayer();
	// Записать текущий активный слой в профиль приложения.
	void SaveActiveCanvasLayer();

	CChildView& DesignView() { return m_wndDesignHost.GetChildView(); }
	CDesignHostWnd& GetDesignHost() { return m_wndDesignHost; }

public:
	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	virtual BOOL PreTranslateMessage(MSG* pMsg);
	virtual BOOL OnCmdMsg(UINT nID, int nCode, void* pExtra, AFX_CMDHANDLERINFO* pHandlerInfo);
	virtual void ActivateFrame(int nCmdShow = -1);
	// Пересчёт раскладки: сначала базовый (дочерняя область конструктора), затем
	// собственная раскладка фиксированных панелей инструментов и сдвиг области
	// конструктора вниз под них. Штатный RepositionBars панели не расставляет —
	// они не докингуются (CBRS_ALIGN_* не заданы), поэтому двигаем вручную.
	virtual void RecalcLayout(BOOL bNotify = TRUE);

public:
	virtual ~CMainFrame();
#ifdef _DEBUG
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dc) const;
#endif

protected:
	// Пять фиксированных панелей инструментов: «Файл», «Правка», «Инструменты»,
	// «Элементы», «Фон». Каждая — отдельный CToolBar-ребёнок главного окна;
	// раскладка (перенос на следующую строку при нехватке ширины, видимость и
	// порядок) выполняется в LayoutToolBars, а не штатным докингом MFC.
	enum ToolBarPanel
	{
		ToolBarFile = 0,	// файловые операции: Новый/Открыть/Сохранить
		ToolBarEdit,		// правка: Вырезать/Копировать/Вставить
		ToolBarTools,		// инструменты: Выделение и 5 фигур фона
		ToolBarElements,	// команды слоя «Элементы»
		ToolBarBackground,	// команды слоя «Фон»
		ToolBarPanelCount	// число панелей (не индекс в профиле)
	};
	CToolBar        m_wndToolBars[ToolBarPanelCount];	// панели инструментов
	BOOL            m_toolBarVisible[ToolBarPanelCount];	// TRUE — панель показана
	int             m_toolBarOrder[ToolBarPanelCount];	// порядок панелей (индексы ToolBarPanel)
	int             m_toolBarWidth[ToolBarPanelCount];	// естественная ширина панели, px
	int             m_toolBarHeight[ToolBarPanelCount];	// естественная высота панели, px
	int             m_toolBarAreaHeight;				// высота области панелей, px
	CStatusBar      m_wndStatusBar;		// строка состояния с тремя панелями
	CDesignHostWnd m_wndDesignHost;		// клиентская область конструктора

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnSetFocus(CWnd *pOldWnd);
	afx_msg LRESULT OnSetMessageString(WPARAM wParam, LPARAM lParam);
	afx_msg void OnFileNew();
	afx_msg void OnFileOpen();
	afx_msg void OnFileSave();
	afx_msg void OnFileSaveAs();
	afx_msg void OnFileExport();
	afx_msg void OnOpenRecentFile(UINT nID);
	afx_msg void OnInitMenuPopup(CMenu* pPopupMenu, UINT nIndex, BOOL bSysMenu);
	afx_msg void OnFileDisplaySettings();
	afx_msg void OnViewGridShow();
	afx_msg void OnUpdateViewGridShow(CCmdUI* pCmdUI);
	afx_msg void OnViewGridSnap();
	afx_msg void OnUpdateViewGridSnap(CCmdUI* pCmdUI);
	afx_msg void OnViewGridSize();
	afx_msg void OnProjectImportImages();
	afx_msg void OnProjectImportUnderlays();
	afx_msg void OnProjectImportFonts();
	afx_msg void OnProjectSummary();
	afx_msg void OnAppExit();
	afx_msg void OnClose();
	// Показать/скрыть панель инструментов (пункты меню «Вид → Панели инструментов»).
	afx_msg void OnViewToolBarToggle(UINT nID);
	afx_msg void OnUpdateViewToolBarToggle(CCmdUI* pCmdUI);
	// Фон рамки: незанятые панелями участки области панелей заливаются цветом
	// COLOR_3DFACE (штатный OnEraseBkgnd при активной дочерней области не рисует).
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	DECLARE_MESSAGE_MAP()

private:
	// Создать одну панель инструментов по ресурсу IDR_TOOLBAR_*; вернуть TRUE при успехе.
	BOOL CreateToolBarPanel(int panelIndex, UINT resId, UINT idw);
	// Разложить видимые панели в строки по ширине клиента и сдвинуть область
	// конструктора вниз под них (перенос последней не поместившейся панели).
	void LayoutToolBars();
	// Прочитать/сохранить порядок и видимость панелей в профиле приложения.
	void LoadToolBarsLayout();
	void SaveToolBarsLayout();
	// Индекс панели по команде меню «Вид → Панели инструментов»; -1 — нет.
	static int ToolBarPanelFromViewCmd(UINT nID);

	// Фильтр диалогов открытия/сохранения для файлов .guip.
	static LPCTSTR GuipFileFilter();
	// Загрузить .guip и обновить UI; при успехе — добавить путь в список MRU.
	BOOL OpenProjectFile(LPCTSTR path);
	// Показать причину неудачи сохранения из GuProject::GetLastSaveError() (P2.18).
	void ReportSaveFailure();
	// Сводный отчёт импорта пачки файлов (одна операция — один диалог).
	void ReportImportSummary(LPCTSTR title, int imported, int replaced,
		int unchanged, const std::vector<CString>& errors);
};
