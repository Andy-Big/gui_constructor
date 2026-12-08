// gui_construct.cpp : поведение объекта приложения (запуск главного окна, диалог «О программе»).

#include "stdafx.h"
#include "afxwinappex.h"
#include "afxdialogex.h"
#include "gui_construct.h"
#include "model/GuFileTrace.h"
#include "MainFrm.h"
#include "view/GuDesignUnderlayDraw.h"
#include <afxshellmanager.h>


#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// Cgui_constructApp

BEGIN_MESSAGE_MAP(Cgui_constructApp, CWinApp)
	ON_COMMAND(ID_APP_ABOUT, &Cgui_constructApp::OnAppAbout)
END_MESSAGE_MAP()


// создание Cgui_constructApp

Cgui_constructApp::Cgui_constructApp()
{
	// поддержка диспетчера перезагрузки
	m_dwRestartManagerSupportFlags = AFX_RESTART_MANAGER_SUPPORT_RESTART;
#ifdef _MANAGED
	// Если приложение построено с поддержкой среды Common Language Runtime (/clr):
	//     1) Этот дополнительный параметр требуется для правильной поддержки работы диспетчера перезагрузки.
	//     2) В своем проекте для построения необходимо добавить ссылку на System.Windows.Forms.
	System::Windows::Forms::Application::SetUnhandledExceptionMode(System::Windows::Forms::UnhandledExceptionMode::ThrowException);
#endif

	// TODO: замените ниже строку идентификатора приложения строкой уникального идентификатора; рекомендуемый
	// формат для строки: ИмяКомпании.ИмяПродукта.СубПродукт.СведенияОВерсии
	SetAppID(_T("gui_construct.AppID.NoVersion"));

	// TODO: добавьте код создания,
	// Размещает весь важный код инициализации в InitInstance
}

// Единственный объект Cgui_constructApp

Cgui_constructApp theApp;


// инициализация Cgui_constructApp

// Запуск приложения: общие контролы, главное окно, показ на экране.
BOOL Cgui_constructApp::InitInstance()
{
	// InitCommonControlsEx() требуются для Windows XP, если манифест
	// приложения использует ComCtl32.dll версии 6 или более поздней версии для включения
	// стилей отображения. В противном случае будет возникать сбой при создании любого окна.
	INITCOMMONCONTROLSEX InitCtrls;
	InitCtrls.dwSize = sizeof(InitCtrls);
	// Выберите этот параметр для включения всех общих классов управления, которые необходимо использовать
	// в вашем приложении.
	InitCtrls.dwICC = ICC_WIN95_CLASSES;
	InitCommonControlsEx(&InitCtrls);

	CWinApp::InitInstance();

	// Журнал диагностики (smoke-тест парсера в него не входит: отдельный флаг
	// GU_FONT_PARSER_SMOKE_TEST, по умолчанию выключен — fixes.md P3.25).
	GuFileTraceInit();

	if (afxShellManager == NULL)
		afxShellManager = new CShellManager;

	GuDesignUnderlayInitGdiplus();

	EnableTaskbarInteraction(FALSE);

	// Для использования элемента управления RichEdit требуется метод AfxInitRichEdit2()	
	// AfxInitRichEdit2();

	// Стандартная инициализация
	// Если эти возможности не используются и необходимо уменьшить размер
	// конечного исполняемого файла, необходимо удалить из следующего
	// конкретные процедуры инициализации, которые не требуются
	// Измените раздел реестра, в котором хранятся параметры
	// TODO: следует изменить эту строку на что-нибудь подходящее,
	// например на название организации
	SetRegistryKey(_T("Локальные приложения, созданные с помощью мастера приложений"));

	// MRU: до 10 последних .guip (реестр, секция Recent File List).
	LoadStdProfileSettings(10);

	// Чтобы создать главное окно, этот код создает новый объект окна
	// рамки, а затем задает его как объект основного окна приложения
	CMainFrame* pFrame = new CMainFrame;
	if (!pFrame)
		return FALSE;
	m_pMainWnd = pFrame;
	// создайте и загрузите рамку с его ресурсами
	pFrame->LoadFrame(IDR_MAINFRAME,
		WS_OVERLAPPEDWINDOW | FWS_ADDTOTITLE, NULL,
		NULL);


	// Разрешить использование расширенных символов в горячих клавишах меню
	CMFCToolBar::m_bExtCharTranslation = TRUE;




	// Размер, положение и состояние окна (обычное/развёрнутое), сохранённые при
	// прошлом закрытии, — из профиля приложения, не из .guip. Если записи нет или
	// она непригодна, окно остаётся тем, каким его создал LoadFrame.
	int nCmdShow = pFrame->RestoreMainFrameLayout();
	if (nCmdShow == -1)
		nCmdShow = SW_SHOW;

	// Одно и только одно окно было инициализировано, поэтому отобразите и обновите его
	pFrame->ShowWindow(nCmdShow);
	pFrame->UpdateWindow();
	return TRUE;
}

// Завершение приложения: освобождение ресурсов, добавленных вручную.
int Cgui_constructApp::ExitInstance()
{
	GuFileTraceShutdown();
	GuDesignUnderlayShutdownGdiplus();
	if (afxShellManager != NULL)
	{
		delete afxShellManager;
		afxShellManager = NULL;
	}
	SaveStdProfileSettings();
	return CWinApp::ExitInstance();
}

void Cgui_constructApp::AddRecentProjectPath(LPCTSTR path)
{
	if (path == NULL || path[0] == 0 || m_pRecentFileList == NULL)
		return;
	m_pRecentFileList->Add(path);
	m_pRecentFileList->WriteList();
}

// Построить подменю последних .guip (без CRecentFileList::UpdateMenu — он ломает вложенный POPUP).
void Cgui_constructApp::FillRecentProjectSubMenu(CMenu* pSubMenu)
{
	if (pSubMenu == NULL || m_pRecentFileList == NULL)
		return;

	while (pSubMenu->GetMenuItemCount() > 0)
		pSubMenu->DeleteMenu(0, MF_BYPOSITION);

	if (GetRecentProjectPath(0).IsEmpty())
		return;

	TCHAR szCurDir[_MAX_PATH];
	const DWORD dwDirLen = GetCurrentDirectory(_MAX_PATH, szCurDir);
	int nCurDir = 0;
	if (dwDirLen > 0 && dwDirLen < _MAX_PATH)
	{
		nCurDir = (int)dwDirLen;
		if (szCurDir[nCurDir - 1] != _T('\\'))
		{
			szCurDir[nCurDir++] = _T('\\');
			szCurDir[nCurDir] = _T('\0');
		}
	}

	for (int iMRU = 0; iMRU < m_pRecentFileList->GetSize(); ++iMRU)
	{
		if (GetRecentProjectPath(iMRU).IsEmpty())
			break;

		CString strName;
		if (!m_pRecentFileList->GetDisplayName(strName, iMRU, szCurDir, nCurDir))
			break;

		// Удвоить «&», чтобы не подчёркивать букву в пути.
		CString menuText;
		LPCTSTR src = strName;
		while (*src != _T('\0'))
		{
			if (*src == _T('&'))
				menuText += _T('&');
			menuText += *src++;
		}

		const int nItem = iMRU + 1;
		CString prefix;
		if (nItem > 10)
			prefix.Format(_T("%d "), nItem);
		else if (nItem == 10)
			prefix = _T("1&0 ");
		else
			prefix.Format(_T("&%d "), nItem);

		pSubMenu->AppendMenu(
			MF_STRING,
			ID_FILE_MRU_FILE1 + (UINT)iMRU,
			prefix + menuText);
	}
}

CString Cgui_constructApp::GetRecentProjectPath(int index) const
{
	if (m_pRecentFileList == NULL || index < 0 || index >= m_pRecentFileList->GetSize())
		return CString();
	return (*m_pRecentFileList)[index];
}

void Cgui_constructApp::RemoveRecentProjectPath(LPCTSTR path)
{
	if (m_pRecentFileList == NULL || path == NULL || path[0] == 0)
		return;
	for (int i = 0; i < m_pRecentFileList->GetSize(); ++i)
	{
		if ((*m_pRecentFileList)[i].CompareNoCase(path) == 0)
		{
			m_pRecentFileList->Remove(i);
			m_pRecentFileList->WriteList();
			break;
		}
	}
}

void Cgui_constructApp::PromoteRecentProjectPath(LPCTSTR path)
{
	AddRecentProjectPath(path);
}

// обработчики сообщений Cgui_constructApp


// Диалоговое окно CAboutDlg используется для описания сведений о приложении

class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg();

// Данные диалогового окна
	enum { IDD = IDD_ABOUTBOX };

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // поддержка DDX/DDV

// Реализация
protected:
	DECLARE_MESSAGE_MAP()
};

CAboutDlg::CAboutDlg() : CDialogEx(CAboutDlg::IDD)
{
}

void CAboutDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()

// Команда приложения для запуска диалога
void Cgui_constructApp::OnAppAbout()
{
	CAboutDlg aboutDlg;
	aboutDlg.DoModal();
}

// обработчики сообщений Cgui_constructApp


