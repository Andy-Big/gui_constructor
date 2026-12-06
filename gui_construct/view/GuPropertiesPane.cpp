// GuPropertiesPane.cpp : панель свойств элемента на базе CMFCPropertyGridCtrl.
//
// Схема работы:
//   RebuildGrid()        — построить строки по элементу или активному экрану;
//   OnPropertyChanged()  — пользователь изменил значение;
//   ApplyPropertyChange()— записать значение в модель и пометить проект изменённым;
//   затем холст и статусбар перерисовываются через CMainFrame.

#include "stdafx.h"
#include "GuPropertiesPane.h"
#include "GuPropertyGridListProperty.h"
#include "GuPropertyUiStrings.h"
#include "../Resource.h"
#include "../model/GuProject.h"
#include "../model/GuElement.h"
#include "../model/GuScreen.h"
#include "../model/GuRgb565.h"
#include "../MainFrm.h"

// BOOL для чекбоксов property grid (MFC ожидает VT_BOOL, не C++ bool в variant).
static COleVariant VariantFromBool(BOOL value)
{
	COleVariant v;
	v.vt = VT_BOOL;
	v.boolVal = (value != FALSE) ? VARIANT_TRUE : VARIANT_FALSE;
	return v;
}

// Конструктор панели: property grid создаётся позже, в OnCreate.
CGuPropertiesPane::CGuPropertiesPane()
	: m_refreshing(FALSE)
{
}

BEGIN_MESSAGE_MAP(CGuPropertiesPane, CWnd)
	ON_WM_CREATE()
	ON_WM_SIZE()
	ON_REGISTERED_MESSAGE(AFX_WM_PROPERTY_CHANGED, &CGuPropertiesPane::OnPropertyChanged)
	ON_MESSAGE(WM_APP + 1, &CGuPropertiesPane::OnDeferredRebuild)
END_MESSAGE_MAP()

// Создать окно панели без заголовка; внутрь в OnCreate вложится property grid.
BOOL CGuPropertiesPane::Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID)
{
	return CWnd::Create(NULL, _T(""), dwStyle, rect, pParentWnd, nID);
}

// Привести значение свойства к строке.
// Поддерживаются поля ввода (VT_BSTR), целые (VT_I4) и дробные (VT_R8 —
// MFC иногда отдаёт числа так); всё остальное даёт пустую строку.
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

// Привести значение свойства к int.
// fallback — что вернуть, если значение пустое или не число.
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

// Создать целочисленное свойство (редактируется как строка, чтобы
// избежать ограничений спиннера MFC); id сохраняется в данных свойства.
CMFCPropertyGridProperty* CGuPropertiesPane::AddIntProp(LPCTSTR name, int value, GuPropId id)
{
	CString s;
	s.Format(_T("%d"), value);
	CMFCPropertyGridProperty* p = new CMFCPropertyGridProperty(name, (_variant_t)s, _T(""));
	p->SetData((DWORD_PTR)id);
	return p;
}

// Создать свойство-цвет: RGB565 модели показывается в диалоге как COLORREF.
CMFCPropertyGridProperty* CGuPropertiesPane::AddColorProp(LPCTSTR name, UINT16 rgb565, GuPropId id)
{
	CMFCPropertyGridColorProperty* p = new CMFCPropertyGridColorProperty(
		name, GuRgb565ToColorRef(rgb565), NULL, _T(""), (DWORD_PTR)id);
	return p;
}

// Добавить вариант в выпадающий список свойства; NULL безопасен.
void CGuPropertiesPane::AddComboOption(CMFCPropertyGridProperty* p, LPCTSTR option)
{
	if (p != NULL)
		p->AddOption(option);
}

// Запретить редактирование текста в значении свойства (CMFCPropertyGridProperty::AllowEdit).
void CGuPropertiesPane::SetListOnlyProperty(CMFCPropertyGridProperty* p)
{
	if (p != NULL)
		p->AllowEdit(FALSE);
}

// Рекурсивно включает/отключает свойство и все дочерние строки property grid.
void CGuPropertiesPane::SetPropertyTreeEnabled(CMFCPropertyGridProperty* p, BOOL enable)
{
	if (p == NULL)
		return;
	p->Enable(enable);
	for (int i = 0; i < p->GetSubItemsCount(); ++i)
		SetPropertyTreeEnabled(p->GetSubItem(i), enable);
}

// Свойства группы «Дизайн» остаются редактируемыми при зафиксированном элементе.
BOOL CGuPropertiesPane::IsDesignGroupPropertyId(GuPropId id)
{
	return id == PropDesignPreviewState || id == PropDesignLocked
		|| id == PropDesignElementName;
}

CGuPropertyGridListProperty* CGuPropertiesPane::NewListProperty(
	LPCTSTR name,
	const COleVariant& value,
	LPCTSTR desc,
	GuPropId id)
{
	CGuPropertyGridListProperty* p = new CGuPropertyGridListProperty(name, value, desc);
	p->SetData((DWORD_PTR)id);
	return p;
}

// Создание панели: создаём property grid и строим свойства по текущему выделению.
int CGuPropertiesPane::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CWnd::OnCreate(lpCreateStruct) == -1)
		return -1;

	CRect rectDummy(0, 0, 0, 0);
	const DWORD dwStyle = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_TABSTOP;
	if (!m_wndPropGrid.Create(dwStyle, rectDummy, this, IDW_GU_PROPERTIES_GRID))
		return -1;

	// Внешний вид как в VS (название слева, значение справа).
	m_wndPropGrid.EnableHeaderCtrl(TRUE);
	m_wndPropGrid.EnableDescriptionArea(FALSE);
	m_wndPropGrid.SetVSDotNetLook(TRUE);
	m_wndPropGrid.MarkModifiedProperties(FALSE);

	RebuildGrid();
	return 0;
}

// Растянуть property grid на всю клиентскую область панели.
void CGuPropertiesPane::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	if (m_wndPropGrid.GetSafeHwnd())
		m_wndPropGrid.SetWindowPos(NULL, 0, 0, cx, cy, SWP_NOZORDER | SWP_NOACTIVATE);
}

// Внешний запрос на обновление (после выбора элемента, загрузки файла и т.п.).
void CGuPropertiesPane::RefreshFromSelection()
{
	if (m_wndPropGrid.GetSafeHwnd())
		RebuildGrid();
}

// Построить свойства активного экрана (элемент не выделен).
void CGuPropertiesPane::RebuildScreenGrid(const GuScreen* scr)
{
	if (scr == NULL)
		return;

	CMFCPropertyGridProperty* pScreen = new CMFCPropertyGridProperty(GU_PROP_STR_SCREEN_GROUP);
	CMFCPropertyGridProperty* pName = new CMFCPropertyGridProperty(
		GU_PROP_STR_SCREEN_NAME,
		(_variant_t)scr->GetName(),
		GU_PROP_STR_SCREEN_NAME_DESC);
	pName->SetData((DWORD_PTR)PropScreenName);
	pScreen->AddSubItem(pName);

	CMFCPropertyGridProperty* pFont = NewListProperty(
		GU_PROP_STR_FONT,
		(_variant_t)GuFontDisplayName(scr->GetFont()),
		_T(""),
		PropScreenFont);
	for (int f = 0; f < GuFont_Count; ++f)
		AddComboOption(pFont, GuFontDisplayName((GuFont)f));
	SetListOnlyProperty(pFont);
	pScreen->AddSubItem(pFont);

	pScreen->AddSubItem(AddColorProp(GU_PROP_STR_SCREEN_TEXT_COLOR, scr->GetTextColor(), PropScreenTextColor));
	m_wndPropGrid.AddProperty(pScreen);

	CMFCPropertyGridProperty* pBg = new CMFCPropertyGridProperty(GU_PROP_STR_BACK_GROUP);
	pBg->AddSubItem(AddColorProp(GU_PROP_STR_SCREEN_BACK_COLOR, scr->GetBackColor(), PropScreenBackColor));
	CMFCPropertyGridFileProperty* pBmp = new CMFCPropertyGridFileProperty(
		GU_PROP_STR_SCREEN_BG_IMAGE, scr->GetBgImage(), TRUE, GU_PROP_STR_BMP_FILE_FILTER);
	pBmp->SetData((DWORD_PTR)PropScreenBgImage);
	pBg->AddSubItem(pBmp);
	m_wndPropGrid.AddProperty(pBg);

	CMFCPropertyGridProperty* pProc = new CMFCPropertyGridProperty(
		GU_PROP_STR_SCREEN_CUSTOM_PROCESS,
		(_variant_t)scr->GetCustomProcessFunc(),
		GU_PROP_STR_SCREEN_CUSTOM_PROCESS_DESC);
	pProc->SetData((DWORD_PTR)PropScreenCustomProcess);
	m_wndPropGrid.AddProperty(pProc);
}

// Построить все группы свойств по выделенному элементу или активному экрану.
// m_refreshing подавляет обработку уведомлений при программном заполнении.
void CGuPropertiesPane::RebuildGrid()
{
	m_refreshing = TRUE;
	m_wndPropGrid.RemoveAll();

	const GuProject& project = GuGetProject();
	const int sel = project.GetSelectedElementIndex();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
	{
		m_refreshing = FALSE;
		return;
	}
	// Нет выделенного элемента — свойства активного экрана.
	if (sel < 0)
	{
		RebuildScreenGrid(scr);
		m_refreshing = FALSE;
		return;
	}

	const GuElement* elem = scr->GetElement((size_t)sel);
	if (elem == NULL)
	{
		m_refreshing = FALSE;
		return;
	}

	// Группа «Дизайн»: имя, предпросмотр, фиксация (имя пойдёт в export).
	CMFCPropertyGridProperty* pDesign = new CMFCPropertyGridProperty(
		GU_PROP_STR_DESIGN_GROUP);
	CMFCPropertyGridProperty* pElemName = new CMFCPropertyGridProperty(
		GU_PROP_STR_DESIGN_ELEMENT_NAME,
		(_variant_t)elem->GetElementName(),
		GU_PROP_STR_DESIGN_ELEMENT_NAME_DESC);
	pElemName->SetData((DWORD_PTR)PropDesignElementName);
	pDesign->AddSubItem(pElemName);
	CMFCPropertyGridProperty* pPreview = CGuPropertiesPane::NewListProperty(
		GU_PROP_STR_DESIGN_PREVIEW_STATE,
		(_variant_t)GuVisualStateDisplayName(scr->GetElementDesignPreviewState((size_t)sel)),
		GU_PROP_STR_DESIGN_PREVIEW_DESC,
		PropDesignPreviewState);
	for (int vs = 0; vs < GuVisualState_Count; ++vs)
		AddComboOption(pPreview, GuVisualStateDisplayName((GuVisualState)vs));
	SetListOnlyProperty(pPreview);
	pDesign->AddSubItem(pPreview);
	CMFCPropertyGridProperty* pLocked = NewListProperty(
		GU_PROP_STR_DESIGN_LOCKED,
		VariantFromBool(scr->GetElementDesignLocked((size_t)sel)),
		GU_PROP_STR_DESIGN_LOCKED_DESC,
		PropDesignLocked);
	pDesign->AddSubItem(pLocked);
	m_wndPropGrid.AddProperty(pDesign);

	// Группа «Позиция»: X, Y, ширина и высота элемента.
	CMFCPropertyGridProperty* pPos = new CMFCPropertyGridProperty(
		GU_PROP_STR_POSITION);
	pPos->AddSubItem(AddIntProp(_T("X"), elem->GetX(), PropPosX));
	pPos->AddSubItem(AddIntProp(_T("Y"), elem->GetY(), PropPosY));
	pPos->AddSubItem(AddIntProp(GU_PROP_STR_WIDTH, elem->GetWidth(), PropPosW));
	pPos->AddSubItem(AddIntProp(GU_PROP_STR_HEIGHT, elem->GetHeight(), PropPosH));
	m_wndPropGrid.AddProperty(pPos);

	// Группа «Текст»: значение, шрифт, выравнивание, цвета, область на элементе.
	CMFCPropertyGridProperty* pTextGroup = new CMFCPropertyGridProperty(
		GU_PROP_STR_TEXT_POSITION);

	CMFCPropertyGridProperty* pTextValue = new CMFCPropertyGridProperty(
		GU_PROP_STR_TEXT,
		(_variant_t)elem->GetTextUtf8(),
		GU_PROP_STR_TEXT_DESC);
	pTextValue->SetData((DWORD_PTR)PropTextUtf8);
	pTextGroup->AddSubItem(pTextValue);

	CMFCPropertyGridProperty* pFont = NewListProperty(
		GU_PROP_STR_FONT,
		(_variant_t)GuFontDisplayName(elem->GetFont()),
		_T(""),
		PropFont);
	for (int f = 0; f < GuFont_Count; ++f)
		AddComboOption(pFont, GuFontDisplayName((GuFont)f));
	SetListOnlyProperty(pFont);
	pTextGroup->AddSubItem(pFont);

	static const LPCTSTR kAlignH[] = { _T("Left"), _T("Center"), _T("Right") };
	static const LPCTSTR kAlignV[] = { _T("Top"), _T("Center"), _T("Bottom") };
	CMFCPropertyGridProperty* pAh = NewListProperty(
		GU_PROP_STR_ALIGN_H,
		(_variant_t)kAlignH[elem->GetTextAlignH()],
		_T(""),
		PropAlignH);
	for (int i = 0; i < 3; ++i)
		AddComboOption(pAh, kAlignH[i]);
	SetListOnlyProperty(pAh);
	pTextGroup->AddSubItem(pAh);

	CMFCPropertyGridProperty* pAv = NewListProperty(
		GU_PROP_STR_ALIGN_V,
		(_variant_t)kAlignV[elem->GetTextAlignV()],
		_T(""),
		PropAlignV);
	for (int i = 0; i < 3; ++i)
		AddComboOption(pAv, kAlignV[i]);
	SetListOnlyProperty(pAv);
	pTextGroup->AddSubItem(pAv);

	pTextGroup->AddSubItem(AddColorProp(GU_PROP_STR_TEXT_COLOR_EN, elem->GetTextColorEn(), PropTextColorEn));
	pTextGroup->AddSubItem(AddColorProp(GU_PROP_STR_TEXT_COLOR_PRESS, elem->GetTextColorPress(), PropTextColorPress));
	pTextGroup->AddSubItem(AddColorProp(GU_PROP_STR_TEXT_COLOR_DIS, elem->GetTextColorDis(), PropTextColorDis));
	pTextGroup->AddSubItem(AddColorProp(GU_PROP_STR_TEXT_COLOR_ACT, elem->GetTextColorAct(), PropTextColorAct));

	const BOOL fullElem = elem->GetTextFullElement();
	CMFCPropertyGridProperty* pTextFull = NewListProperty(
		GU_PROP_STR_TEXT_FULL_ELEMENT,
		VariantFromBool(fullElem),
		GU_PROP_STR_TEXT_FULL_DESC,
		PropTextFullElement);
	pTextGroup->AddSubItem(pTextFull);

	CMFCPropertyGridProperty* pTextX = AddIntProp(_T("X"), elem->GetTextX(), PropTextX);
	CMFCPropertyGridProperty* pTextY = AddIntProp(_T("Y"), elem->GetTextY(), PropTextY);
	CMFCPropertyGridProperty* pTextW = AddIntProp(GU_PROP_STR_WIDTH, elem->GetTextWidth(), PropTextW);
	CMFCPropertyGridProperty* pTextH = AddIntProp(GU_PROP_STR_HEIGHT, elem->GetTextHeight(), PropTextH);
	if (fullElem)
	{
		pTextX->Enable(FALSE);
		pTextY->Enable(FALSE);
		pTextW->Enable(FALSE);
		pTextH->Enable(FALSE);
	}
	pTextGroup->AddSubItem(pTextX);
	pTextGroup->AddSubItem(pTextY);
	pTextGroup->AddSubItem(pTextW);
	pTextGroup->AddSubItem(pTextH);
	m_wndPropGrid.AddProperty(pTextGroup);

	// Группа «Фон»: тип, цвета и BMP по состояниям.
	static const LPCTSTR kBgPaint[] = {
		_T("None"),
		_T("Screen"),
		_T("Fill"),
		_T("Image"),
	};
	CMFCPropertyGridProperty* pBgGroup = new CMFCPropertyGridProperty(GU_PROP_STR_BACK_GROUP);
	CMFCPropertyGridProperty* pBgPaint = NewListProperty(
		GU_PROP_STR_BG_PAINT,
		(_variant_t)kBgPaint[elem->GetBgPaint()],
		_T(""),
		PropBgPaint);
	for (int i = 0; i < 4; ++i)
		AddComboOption(pBgPaint, kBgPaint[i]);
	SetListOnlyProperty(pBgPaint);
	pBgGroup->AddSubItem(pBgPaint);

	pBgGroup->AddSubItem(AddColorProp(GU_PROP_STR_BACK_COLOR_EN, elem->GetBackColorEn(), PropBackColorEn));
	pBgGroup->AddSubItem(AddColorProp(GU_PROP_STR_BACK_COLOR_PRESS, elem->GetBackColorPress(), PropBackColorPress));
	pBgGroup->AddSubItem(AddColorProp(GU_PROP_STR_BACK_COLOR_DIS, elem->GetBackColorDis(), PropBackColorDis));
	pBgGroup->AddSubItem(AddColorProp(GU_PROP_STR_BACK_COLOR_ACT, elem->GetBackColorAct(), PropBackColorAct));

	CMFCPropertyGridFileProperty* pBmpEn = new CMFCPropertyGridFileProperty(
		GU_PROP_STR_BMP_IMAGE_EN, elem->GetBgImageEn(), TRUE, GU_PROP_STR_BMP_FILE_FILTER);
	pBmpEn->SetData((DWORD_PTR)PropBgImageEn);
	CMFCPropertyGridFileProperty* pBmpPress = new CMFCPropertyGridFileProperty(
		GU_PROP_STR_BMP_IMAGE_PRESS, elem->GetBgImagePress(), TRUE, GU_PROP_STR_BMP_FILE_FILTER);
	pBmpPress->SetData((DWORD_PTR)PropBgImagePress);
	CMFCPropertyGridFileProperty* pBmpDis = new CMFCPropertyGridFileProperty(
		GU_PROP_STR_BMP_IMAGE_DIS, elem->GetBgImageDis(), TRUE, GU_PROP_STR_BMP_FILE_FILTER);
	pBmpDis->SetData((DWORD_PTR)PropBgImageDis);
	CMFCPropertyGridFileProperty* pBmpAct = new CMFCPropertyGridFileProperty(
		GU_PROP_STR_BMP_IMAGE_ACT, elem->GetBgImageAct(), TRUE, GU_PROP_STR_BMP_FILE_FILTER);
	pBmpAct->SetData((DWORD_PTR)PropBgImageAct);
	pBgGroup->AddSubItem(pBmpEn);
	pBgGroup->AddSubItem(pBmpPress);
	pBgGroup->AddSubItem(pBmpDis);
	pBgGroup->AddSubItem(pBmpAct);
	m_wndPropGrid.AddProperty(pBgGroup);

	// Идентификаторы tgui: кнопка и радиогруппа.
	CMFCPropertyGridProperty* pId = new CMFCPropertyGridProperty(
		_T("ID / group"));
	pId->AddSubItem(AddIntProp(_T("button_id"), (int)elem->GetButtonId(), PropButtonId));
	pId->AddSubItem(AddIntProp(_T("group_id"), (int)elem->GetGroupId(), PropGroupId));
	m_wndPropGrid.AddProperty(pId);

	// Зафиксированный элемент: все свойства кроме группы «Дизайн» только для чтения.
	if (scr->GetElementDesignLocked((size_t)sel))
	{
		for (int pi = 0; pi < m_wndPropGrid.GetPropertyCount(); ++pi)
		{
			CMFCPropertyGridProperty* pTop = m_wndPropGrid.GetProperty(pi);
			if (pTop != pDesign)
				SetPropertyTreeEnabled(pTop, FALSE);
		}
	}

	m_refreshing = FALSE;
}

// Применить изменение свойства активного экрана (без выделенного элемента).
BOOL CGuPropertiesPane::ApplyScreenPropertyChange(
	CMFCPropertyGridProperty* pProp, GuScreen* scr, GuProject& project)
{
	if (pProp == NULL || scr == NULL)
		return FALSE;

	const GuPropId id = (GuPropId)pProp->GetData();
	const COleVariant var = pProp->GetValue();
	CString str = VariantToString(var);

	switch (id)
	{
	case PropScreenName:
	{
		str.Trim();
		if (str.IsEmpty())
			return FALSE;
		const size_t activeIdx = project.GetActiveScreenIndex();
		if (!project.SetScreenName(activeIdx, str))
			return FALSE;
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropScreenFont:
	{
		GuFont font;
		if (GuParseFontName(str, font))
		{
			scr->SetFont(font);
			project.SetModified(TRUE);
		}
		return TRUE;
	}
	case PropScreenBackColor:
	case PropScreenTextColor:
	{
		COLORREF cr = RGB(0, 0, 0);
		if (pProp->IsKindOf(RUNTIME_CLASS(CMFCPropertyGridColorProperty)))
			cr = ((CMFCPropertyGridColorProperty*)pProp)->GetColor();
		else
			cr = (COLORREF)VariantToInt(var, 0);
		const UINT32 rgb24 = ((UINT32)GetRValue(cr) << 16) | ((UINT32)GetGValue(cr) << 8) | (UINT32)GetBValue(cr);
		const UINT16 rgb565 = GuRgb565FromColor24(rgb24);
		if (id == PropScreenBackColor)
			scr->SetBackColor(rgb565);
		else
			scr->SetTextColor(rgb565);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropScreenBgImage:
		scr->SetBgImage(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropScreenCustomProcess:
		scr->SetCustomProcessFunc(str);
		project.SetModified(TRUE);
		return TRUE;
	default:
		return FALSE;
	}
}

// Записать изменившееся значение свойства в выделенный элемент или экран.
// Возвращает TRUE, если изменение принято (нужно обновить холст и статусбар).
BOOL CGuPropertiesPane::ApplyPropertyChange(CMFCPropertyGridProperty* pProp)
{
	if (pProp == NULL)
		return FALSE;

	const GuPropId id = (GuPropId)pProp->GetData();
	// Свойство без нашего id не обрабатываем.
	if (id == 0)
		return FALSE;

	GuProject& project = GuGetProject();
	const int sel = project.GetSelectedElementIndex();
	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return FALSE;
	if (sel < 0)
		return ApplyScreenPropertyChange(pProp, scr, project);

	GuElement* elem = scr->GetElement((size_t)sel);
	if (elem == NULL)
		return FALSE;

	if (scr->GetElementDesignLocked((size_t)sel) && !IsDesignGroupPropertyId(id))
		return FALSE;

	const COleVariant var = pProp->GetValue();
	CString str = VariantToString(var);

	// Текущая геометрия элемента: свойства X/Y/Ш/В правят её по одному полю.
	GuRect rc = elem->GetPosition();

	switch (id)
	{
	case PropPosX:
	{
		// Сдвиг по X: правую границу пересчитываем от ширины.
		const int w = elem->GetWidth();
		rc.left = (INT16)VariantToInt(var, rc.left);
		rc.right = (INT16)((int)rc.left + w - 1);
		break;
	}
	case PropPosY:
	{
		const int h = elem->GetHeight();
		rc.top = (INT16)VariantToInt(var, rc.top);
		rc.bottom = (INT16)((int)rc.top + h - 1);
		break;
	}
	case PropPosW:
	{
		int w = VariantToInt(var, elem->GetWidth());
		if (w < 1)
			w = 1;
		rc.right = (INT16)((int)rc.left + w - 1);
		break;
	}
	case PropPosH:
	{
		int h = VariantToInt(var, elem->GetHeight());
		if (h < 1)
			h = 1;
		rc.bottom = (INT16)((int)rc.top + h - 1);
		break;
	}
	case PropDesignElementName:
	{
		const CString before = elem->GetElementName();
		const CString applied = scr->SetElementNameUnique((size_t)sel, str);
		if (applied != before)
			project.SetModified(TRUE);
		CString typed = str;
		typed.Trim();
		if (applied != typed)
			PostMessage(WM_APP + 1);
		return TRUE;
	}
	case PropDesignPreviewState:
	{
		GuVisualState vs;
		if (GuParseVisualStateName(str, vs))
		{
			scr->SetElementDesignPreviewState((size_t)sel, vs);
			project.SetModified(TRUE);
		}
		return TRUE;
	}
	case PropDesignLocked:
	{
		BOOL on = FALSE;
		if (var.vt == VT_BOOL)
			on = (var.boolVal != VARIANT_FALSE);
		else
			on = (VariantToInt(var, 0) != 0);
		scr->SetElementDesignLocked((size_t)sel, on);
		project.SetModified(TRUE);
		PostMessage(WM_APP + 1);
		return TRUE;
	}
	case PropTextUtf8:
		// Текст в UTF-16; в файл/на МК уйдёт как UTF-8.
		elem->SetTextUtf8(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropTextFullElement:
	{
		// Флаг может прийти как VT_BOOL либо строкой "0"/"1".
		bool on = false;
		if (var.vt == VT_BOOL)
			on = (var.boolVal != VARIANT_FALSE);
		else
			on = (VariantToInt(var, 0) != 0);
		elem->SetTextFullElement(on ? TRUE : FALSE);
		project.SetModified(TRUE);
		// Перестроить панель отложенно: нельзя удалять свойство внутри его уведомления.
		PostMessage(WM_APP + 1);
		return TRUE;
	}
	case PropTextX:
		// Ручная правка области текста снимает «Весь элемент» (см. GuElement).
		elem->SetTextX(VariantToInt(var, elem->GetTextX()));
		break;
	case PropTextY:
		elem->SetTextY(VariantToInt(var, elem->GetTextY()));
		break;
	case PropTextW:
		elem->SetTextWidth(VariantToInt(var, elem->GetTextWidth()));
		break;
	case PropTextH:
		elem->SetTextHeight(VariantToInt(var, elem->GetTextHeight()));
		break;
	case PropFont:
	{
		// Имя шрифта → enum; нераспознанное имя игнорируется.
		GuFont font;
		if (GuParseFontName(str, font))
			elem->SetFont(font);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropBgPaint:
		// Строка из выпадающего списка → GuBgPaint (по умолчанию None).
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
		// Цвет берём из свойства-цвета, иначе из значения как COLORREF.
		COLORREF cr = RGB(0, 0, 0);
		if (pProp->IsKindOf(RUNTIME_CLASS(CMFCPropertyGridColorProperty)))
			cr = ((CMFCPropertyGridColorProperty*)pProp)->GetColor();
		else
			cr = (COLORREF)VariantToInt(var, 0);
		// COLORREF → 0x00RRGGBB → RGB565 модели.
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

	// Сюда попадают только свойства геометрии: нормализуем, ограничиваем дисплеем
	// и записываем целиком (позиция + размер).
	if (id >= PropPosX && id <= PropPosH)
	{
		GuRectNormalize(rc);
		GuRectClampToDisplay(rc, project.GetDisplayWidth(), project.GetDisplayHeight());
		elem->SetPosition(rc);
	}

	project.SetModified(TRUE);
	return TRUE;
}

// WM_APP+1: перестроить панель после изменения флага «Весь элемент»
// (свойство нельзя удалять изнутри его собственного уведомления).
LRESULT CGuPropertiesPane::OnDeferredRebuild(WPARAM /*wParam*/, LPARAM /*lParam*/)
{
	m_refreshing = TRUE;
	RebuildGrid();
	m_refreshing = FALSE;
	return 0;
}

// Уведомление property grid: применить изменение и обновить холст, статусбар и заголовок.
LRESULT CGuPropertiesPane::OnPropertyChanged(WPARAM /*wParam*/, LPARAM lParam)
{
	// Программное перестроение панели не должно менять модель.
	if (m_refreshing)
		return 0;

	CMFCPropertyGridProperty* pProp = (CMFCPropertyGridProperty*)lParam;
	const GuPropId changedId = (GuPropId)pProp->GetData();
	if (!ApplyPropertyChange(pProp))
		return 0;

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->DesignView().Invalidate(FALSE);
		pFrame->UpdateDesignStatusBar();
		pFrame->UpdateWindowTitle();
		// Переименование экрана — синхронизировать список экранов слева.
		if (GuGetProject().GetSelectedElementIndex() < 0 && changedId == PropScreenName)
			pFrame->RefreshAfterProjectChange();
	}
	return 0;
}
