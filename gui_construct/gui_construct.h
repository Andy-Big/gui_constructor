
// gui_construct.h : главный файл заголовка для приложения gui_construct
//
#pragma once

#ifndef __AFXWIN_H__
	#error "включить stdafx.h до включения этого файла в PCH"
#endif

#include "resource.h"       // основные символы


// Cgui_constructApp:
// О реализации данного класса см. gui_construct.cpp
//

class Cgui_constructApp : public CWinApp
{
public:
	Cgui_constructApp();


// Переопределение
public:
	virtual BOOL InitInstance();
	virtual int ExitInstance();

// Реализация

public:
	afx_msg void OnAppAbout();
	DECLARE_MESSAGE_MAP()
};

extern Cgui_constructApp theApp;
