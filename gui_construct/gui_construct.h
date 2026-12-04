// gui_construct.h : главный файл заголовка для приложения gui_construct
//
#pragma once

#ifndef __AFXWIN_H__
	#error "включить stdafx.h до включения этого файла в PCH"
#endif

#include "resource.h"       // основные символы


// Cgui_constructApp:
// Класс приложения (наследник CWinApp). Создаёт главное окно CMainFrame
// и управляет временем жизни процесса. Реализация — gui_construct.cpp.
//

class Cgui_constructApp : public CWinApp
{
public:
	Cgui_constructApp();


// Переопределение
public:
	virtual BOOL InitInstance();	// создать главное окно и показать его
	virtual int ExitInstance();		// освободить ресурсы при выходе

// Реализация

public:
	afx_msg void OnAppAbout();		// пункт меню «Справка → О программе»
	DECLARE_MESSAGE_MAP()
};

extern Cgui_constructApp theApp;	// единственный экземпляр приложения
