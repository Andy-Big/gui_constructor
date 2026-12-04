
// MainFrm.h : ????????? ?????? CMainFrame
//

#pragma once
#include "view/DesignHostWnd.h"

class CMainFrame : public CFrameWnd
{
	
public:
	CMainFrame();
protected: 
	DECLARE_DYNAMIC(CMainFrame)

public:
	void UpdateDesignStatusBar();
	void RefreshAfterProjectChange();
	BOOL PromptSaveIfModified();
	void UpdateWindowTitle();
	void RefreshPropertiesPane();

	CChildView& DesignView() { return m_wndDesignHost.GetChildView(); }

public:
	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	virtual BOOL OnCmdMsg(UINT nID, int nCode, void* pExtra, AFX_CMDHANDLERINFO* pHandlerInfo);
	virtual void ActivateFrame(int nCmdShow = -1);

public:
	virtual ~CMainFrame();
#ifdef _DEBUG
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dc) const;
#endif

protected:
	CToolBar        m_wndToolBar;
	CStatusBar      m_wndStatusBar;
	CDesignHostWnd m_wndDesignHost;

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnSetFocus(CWnd *pOldWnd);
	afx_msg LRESULT OnSetMessageString(WPARAM wParam, LPARAM lParam);
	afx_msg void OnFileNew();
	afx_msg void OnFileOpen();
	afx_msg void OnFileSave();
	afx_msg void OnFileSaveAs();
	afx_msg void OnFileDisplaySettings();
	afx_msg void OnViewGridShow();
	afx_msg void OnUpdateViewGridShow(CCmdUI* pCmdUI);
	afx_msg void OnViewGridSnap();
	afx_msg void OnUpdateViewGridSnap(CCmdUI* pCmdUI);
	afx_msg void OnViewGridSize();
	afx_msg void OnAppExit();
	afx_msg void OnClose();
	DECLARE_MESSAGE_MAP()

	static LPCTSTR GuipFileFilter();

};