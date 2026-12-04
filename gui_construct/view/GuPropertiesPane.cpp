#include "stdafx.h"
#include "GuPropertiesPane.h"
#include "GuPropertyUiStrings.h"
#include "../Resource.h"
#include "../model/GuProject.h"
#include "../model/GuElement.h"
#include "../model/GuRgb565.h"
#include "../MainFrm.h"

CGuPropertiesPane::CGuPropertiesPane()
	: m_refreshing(FALSE)
{
}

BEGIN_MESSAGE_MAP(CGuPropertiesPane, CWnd)
	ON_WM_CREATE()
	ON_WM_SIZE()
	ON_REGISTERED_MESSAGE(AFX_WM_PROPERTY_CHANGED, &CGuPropertiesPane::OnPropertyChanged)
END_MESSAGE_MAP()

BOOL CGuPropertiesPane::Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID)
{
	return CWnd::Create(NULL, _T(""), dwStyle, rect, pParentWnd, nID);
}

static CString VariantToString(const COleVariant& var)
{
	if (var.vt == VT_BSTR && var.bstrVal != NULL)
		return CString(var.bstrVal);
	if (var.vt == VT_I4)
	{
		CString s;
		s.Format(_T("%d"), (int)var.lVal);
		return s;
	}
	if (var.vt == VT_R8)
	{
		CString s;
		s.Format(_T("%d"), (int)var.dblVal);
		return s;
	}
	return CString();
}

static int VariantToInt(const COleVariant& var, int fallback)
{
	if (var.vt == VT_I4)
		return (int)var.lVal;
	if (var.vt == VT_R8)
		return (int)var.dblVal;
	CString s = VariantToString(var);
	if (s.IsEmpty())
		return fallback;
	return _ttoi(s);
}

CMFCPropertyGridProperty* CGuPropertiesPane::AddIntProp(LPCTSTR name, int value, GuPropId id)
{
	CString s;
	s.Format(_T("%d"), value);
	CMFCPropertyGridProperty* p = new CMFCPropertyGridProperty(name, (_variant_t)s, _T(""));
	p->SetData((DWORD_PTR)id);
	return p;
}

CMFCPropertyGridProperty* CGuPropertiesPane::AddColorProp(LPCTSTR name, UINT16 rgb565, GuPropId id)
{
	CMFCPropertyGridColorProperty* p = new CMFCPropertyGridColorProperty(
		name, GuRgb565ToColorRef(rgb565), NULL, _T(""), (DWORD_PTR)id);
	return p;
}

void CGuPropertiesPane::AddComboOption(CMFCPropertyGridProperty* p, LPCTSTR option)
{
	if (p != NULL)
		p->AddOption(option);
}

int CGuPropertiesPane::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CWnd::OnCreate(lpCreateStruct) == -1)
		return -1;

	CRect rectDummy(0, 0, 0, 0);
	const DWORD dwStyle = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_TABSTOP;
	if (!m_wndPropGrid.Create(dwStyle, rectDummy, this, IDW_GU_PROPERTIES_GRID))
		return -1;

	m_wndPropGrid.EnableHeaderCtrl(TRUE);
	m_wndPropGrid.EnableDescriptionArea(FALSE);
	m_wndPropGrid.SetVSDotNetLook(TRUE);
	m_wndPropGrid.MarkModifiedProperties(FALSE);

	RebuildGrid();
	return 0;
}

void CGuPropertiesPane::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	if (m_wndPropGrid.GetSafeHwnd())
		m_wndPropGrid.SetWindowPos(NULL, 0, 0, cx, cy, SWP_NOZORDER | SWP_NOACTIVATE);
}

void CGuPropertiesPane::RefreshFromSelection()
{
	if (m_wndPropGrid.GetSafeHwnd())
		RebuildGrid();
}

void CGuPropertiesPane::RebuildGrid()
{
	m_refreshing = TRUE;
	m_wndPropGrid.RemoveAll();

	const GuProject& project = GuGetProject();
	const int sel = project.GetSelectedElementIndex();
	const GuScreen* scr = project.GetActiveScreen();
	if (sel < 0 || scr == NULL)
	{
		CMFCPropertyGridProperty* pInfo = new CMFCPropertyGridProperty(
			GU_PROP_STR_ELEMENT,
			_T("—"),
			GU_PROP_STR_PICK_HINT);
		m_wndPropGrid.AddProperty(pInfo);
		m_refreshing = FALSE;
		return;
	}

	const GuElement* elem = scr->GetElement((size_t)sel);
	if (elem == NULL)
	{
		m_refreshing = FALSE;
		return;
	}

	CMFCPropertyGridProperty* pPos = new CMFCPropertyGridProperty(
		GU_PROP_STR_POSITION);
	const GuRect& pos = elem->GetPosition();
	pPos->AddSubItem(AddIntProp(_T("left"), (int)pos.left, PropPosLeft));
	pPos->AddSubItem(AddIntProp(_T("top"), (int)pos.top, PropPosTop));
	pPos->AddSubItem(AddIntProp(_T("right"), (int)pos.right, PropPosRight));
	pPos->AddSubItem(AddIntProp(_T("bottom"), (int)pos.bottom, PropPosBottom));
	m_wndPropGrid.AddProperty(pPos);

	CMFCPropertyGridProperty* pText = new CMFCPropertyGridProperty(
		GU_PROP_STR_TEXT,
		(_variant_t)elem->GetTextUtf8(),
		GU_PROP_STR_TEXT_DESC);
	pText->SetData((DWORD_PTR)PropTextUtf8);
	m_wndPropGrid.AddProperty(pText);

	CMFCPropertyGridProperty* pTextPos = new CMFCPropertyGridProperty(
		GU_PROP_STR_TEXT_POSITION);
	const GuRect& tpos = elem->GetTextPosition();
	pTextPos->AddSubItem(AddIntProp(_T("left"), (int)tpos.left, PropTextPosLeft));
	pTextPos->AddSubItem(AddIntProp(_T("top"), (int)tpos.top, PropTextPosTop));
	pTextPos->AddSubItem(AddIntProp(_T("right"), (int)tpos.right, PropTextPosRight));
	pTextPos->AddSubItem(AddIntProp(_T("bottom"), (int)tpos.bottom, PropTextPosBottom));
	m_wndPropGrid.AddProperty(pTextPos);

	CMFCPropertyGridProperty* pFont = new CMFCPropertyGridProperty(
		GU_PROP_STR_FONT,
		(_variant_t)GuFontDisplayName(elem->GetFont()),
		_T(""));
	pFont->SetData((DWORD_PTR)PropFont);
	for (int f = 0; f < GuFont_Count; ++f)
		AddComboOption(pFont, GuFontDisplayName((GuFont)f));
	m_wndPropGrid.AddProperty(pFont);

	static const LPCTSTR kBgPaint[] = {
		_T("None"),
		_T("Screen"),
		_T("Fill"),
		_T("Image"),
	};
	CMFCPropertyGridProperty* pBg = new CMFCPropertyGridProperty(
		GU_PROP_STR_BG_PAINT,
		(_variant_t)kBgPaint[elem->GetBgPaint()],
		_T(""));
	pBg->SetData((DWORD_PTR)PropBgPaint);
	for (int i = 0; i < 4; ++i)
		AddComboOption(pBg, kBgPaint[i]);
	m_wndPropGrid.AddProperty(pBg);

	static const LPCTSTR kAlignH[] = { _T("Left"), _T("Center"), _T("Right") };
	static const LPCTSTR kAlignV[] = { _T("Top"), _T("Center"), _T("Bottom") };
	CMFCPropertyGridProperty* pAh = new CMFCPropertyGridProperty(
		GU_PROP_STR_ALIGN_H,
		(_variant_t)kAlignH[elem->GetTextAlignH()],
		_T(""));
	pAh->SetData((DWORD_PTR)PropAlignH);
	for (int i = 0; i < 3; ++i)
		AddComboOption(pAh, kAlignH[i]);
	m_wndPropGrid.AddProperty(pAh);

	CMFCPropertyGridProperty* pAv = new CMFCPropertyGridProperty(
		GU_PROP_STR_ALIGN_V,
		(_variant_t)kAlignV[elem->GetTextAlignV()],
		_T(""));
	pAv->SetData((DWORD_PTR)PropAlignV);
	for (int i = 0; i < 3; ++i)
		AddComboOption(pAv, kAlignV[i]);
	m_wndPropGrid.AddProperty(pAv);

	CMFCPropertyGridProperty* pId = new CMFCPropertyGridProperty(
		_T("ID / group"));
	pId->AddSubItem(AddIntProp(_T("button_id"), (int)elem->GetButtonId(), PropButtonId));
	pId->AddSubItem(AddIntProp(_T("group_id"), (int)elem->GetGroupId(), PropGroupId));
	m_wndPropGrid.AddProperty(pId);

	CMFCPropertyGridProperty* pTc = new CMFCPropertyGridProperty(
		GU_PROP_STR_TEXT_COLORS);
	pTc->AddSubItem(AddColorProp(_T("en"), elem->GetTextColorEn(), PropTextColorEn));
	pTc->AddSubItem(AddColorProp(_T("press"), elem->GetTextColorPress(), PropTextColorPress));
	pTc->AddSubItem(AddColorProp(_T("dis"), elem->GetTextColorDis(), PropTextColorDis));
	pTc->AddSubItem(AddColorProp(_T("act"), elem->GetTextColorAct(), PropTextColorAct));
	m_wndPropGrid.AddProperty(pTc);

	CMFCPropertyGridProperty* pBc = new CMFCPropertyGridProperty(
		GU_PROP_STR_BACK_COLORS);
	pBc->AddSubItem(AddColorProp(_T("en"), elem->GetBackColorEn(), PropBackColorEn));
	pBc->AddSubItem(AddColorProp(_T("press"), elem->GetBackColorPress(), PropBackColorPress));
	pBc->AddSubItem(AddColorProp(_T("dis"), elem->GetBackColorDis(), PropBackColorDis));
	pBc->AddSubItem(AddColorProp(_T("act"), elem->GetBackColorAct(), PropBackColorAct));
	m_wndPropGrid.AddProperty(pBc);

	CMFCPropertyGridProperty* pBmp = new CMFCPropertyGridProperty(
		GU_PROP_STR_BMP_GROUP);
	CMFCPropertyGridFileProperty* pBmpEn = new CMFCPropertyGridFileProperty(
		_T("en"), elem->GetBgImageEn(), TRUE, GU_PROP_STR_BMP_FILE_FILTER);
	pBmpEn->SetData((DWORD_PTR)PropBgImageEn);
	CMFCPropertyGridFileProperty* pBmpPress = new CMFCPropertyGridFileProperty(
		_T("press"), elem->GetBgImagePress(), TRUE, GU_PROP_STR_BMP_FILE_FILTER);
	pBmpPress->SetData((DWORD_PTR)PropBgImagePress);
	CMFCPropertyGridFileProperty* pBmpDis = new CMFCPropertyGridFileProperty(
		_T("dis"), elem->GetBgImageDis(), TRUE, GU_PROP_STR_BMP_FILE_FILTER);
	pBmpDis->SetData((DWORD_PTR)PropBgImageDis);
	CMFCPropertyGridFileProperty* pBmpAct = new CMFCPropertyGridFileProperty(
		_T("act"), elem->GetBgImageAct(), TRUE, GU_PROP_STR_BMP_FILE_FILTER);
	pBmpAct->SetData((DWORD_PTR)PropBgImageAct);
	pBmp->AddSubItem(pBmpEn);
	pBmp->AddSubItem(pBmpPress);
	pBmp->AddSubItem(pBmpDis);
	pBmp->AddSubItem(pBmpAct);
	m_wndPropGrid.AddProperty(pBmp);

	m_refreshing = FALSE;
}

BOOL CGuPropertiesPane::ApplyPropertyChange(CMFCPropertyGridProperty* pProp)
{
	if (pProp == NULL)
		return FALSE;

	const GuPropId id = (GuPropId)pProp->GetData();
	if (id == 0)
		return FALSE;

	GuProject& project = GuGetProject();
	const int sel = project.GetSelectedElementIndex();
	GuScreen* scr = project.GetActiveScreen();
	if (sel < 0 || scr == NULL)
		return FALSE;
	GuElement* elem = scr->GetElement((size_t)sel);
	if (elem == NULL)
		return FALSE;

	const COleVariant var = pProp->GetValue();
	CString str = VariantToString(var);

	GuRect rc = elem->GetPosition();
	GuRect trc = elem->GetTextPosition();

	switch (id)
	{
	case PropPosLeft:
		rc.left = (INT16)VariantToInt(var, rc.left);
		break;
	case PropPosTop:
		rc.top = (INT16)VariantToInt(var, rc.top);
		break;
	case PropPosRight:
		rc.right = (INT16)VariantToInt(var, rc.right);
		break;
	case PropPosBottom:
		rc.bottom = (INT16)VariantToInt(var, rc.bottom);
		break;
	case PropTextUtf8:
		elem->SetTextUtf8(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropTextPosLeft:
		trc.left = (INT16)VariantToInt(var, trc.left);
		break;
	case PropTextPosTop:
		trc.top = (INT16)VariantToInt(var, trc.top);
		break;
	case PropTextPosRight:
		trc.right = (INT16)VariantToInt(var, trc.right);
		break;
	case PropTextPosBottom:
		trc.bottom = (INT16)VariantToInt(var, trc.bottom);
		break;
	case PropFont:
	{
		GuFont font;
		if (GuParseFontName(str, font))
			elem->SetFont(font);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropBgPaint:
		if (str == _T("Screen"))
			elem->SetBgPaint(GuBgPaint_Screen);
		else if (str == _T("Fill"))
			elem->SetBgPaint(GuBgPaint_Fill);
		else if (str == _T("Image"))
			elem->SetBgPaint(GuBgPaint_Image);
		else
			elem->SetBgPaint(GuBgPaint_None);
		project.SetModified(TRUE);
		return TRUE;
	case PropAlignH:
		if (str == _T("Center"))
			elem->SetTextAlignH(GuAlignH_Center);
		else if (str == _T("Right"))
			elem->SetTextAlignH(GuAlignH_Right);
		else
			elem->SetTextAlignH(GuAlignH_Left);
		project.SetModified(TRUE);
		return TRUE;
	case PropAlignV:
		if (str == _T("Center"))
			elem->SetTextAlignV(GuAlignV_Center);
		else if (str == _T("Bottom"))
			elem->SetTextAlignV(GuAlignV_Bottom);
		else
			elem->SetTextAlignV(GuAlignV_Top);
		project.SetModified(TRUE);
		return TRUE;
	case PropButtonId:
		elem->SetButtonId((UINT8)VariantToInt(var, elem->GetButtonId()));
		project.SetModified(TRUE);
		return TRUE;
	case PropGroupId:
		elem->SetGroupId((INT8)VariantToInt(var, elem->GetGroupId()));
		project.SetModified(TRUE);
		return TRUE;
	case PropTextColorEn:
	case PropTextColorPress:
	case PropTextColorDis:
	case PropTextColorAct:
	case PropBackColorEn:
	case PropBackColorPress:
	case PropBackColorDis:
	case PropBackColorAct:
	{
		COLORREF cr = RGB(0, 0, 0);
		if (pProp->IsKindOf(RUNTIME_CLASS(CMFCPropertyGridColorProperty)))
			cr = ((CMFCPropertyGridColorProperty*)pProp)->GetColor();
		else
			cr = (COLORREF)VariantToInt(var, 0);
		const UINT32 rgb24 = ((UINT32)GetRValue(cr) << 16) | ((UINT32)GetGValue(cr) << 8) | (UINT32)GetBValue(cr);
		const UINT16 rgb565 = GuRgb565FromColor24(rgb24);
		switch (id)
		{
		case PropTextColorEn: elem->SetTextColorEn(rgb565); break;
		case PropTextColorPress: elem->SetTextColorPress(rgb565); break;
		case PropTextColorDis: elem->SetTextColorDis(rgb565); break;
		case PropTextColorAct: elem->SetTextColorAct(rgb565); break;
		case PropBackColorEn: elem->SetBackColorEn(rgb565); break;
		case PropBackColorPress: elem->SetBackColorPress(rgb565); break;
		case PropBackColorDis: elem->SetBackColorDis(rgb565); break;
		case PropBackColorAct: elem->SetBackColorAct(rgb565); break;
		default: break;
		}
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropBgImageEn:
		elem->SetBgImageEn(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropBgImagePress:
		elem->SetBgImagePress(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropBgImageDis:
		elem->SetBgImageDis(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropBgImageAct:
		elem->SetBgImageAct(str);
		project.SetModified(TRUE);
		return TRUE;
	default:
		return FALSE;
	}

	if (id >= PropPosLeft && id <= PropPosBottom)
	{
		GuRectNormalize(rc);
		GuRectClampToDisplay(rc, project.GetDisplayWidth(), project.GetDisplayHeight());
		elem->SetPosition(rc);
	}
	else if (id >= PropTextPosLeft && id <= PropTextPosBottom)
	{
		GuRectNormalize(trc);
		elem->SetTextPosition(trc);
	}

	project.SetModified(TRUE);
	return TRUE;
}

LRESULT CGuPropertiesPane::OnPropertyChanged(WPARAM /*wParam*/, LPARAM lParam)
{
	if (m_refreshing)
		return 0;

	CMFCPropertyGridProperty* pProp = (CMFCPropertyGridProperty*)lParam;
	if (!ApplyPropertyChange(pProp))
		return 0;

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->DesignView().Invalidate(FALSE);
		pFrame->UpdateDesignStatusBar();
		pFrame->UpdateWindowTitle();
	}
	return 0;
}