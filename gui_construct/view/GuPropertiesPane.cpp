// GuPropertiesPane.cpp : панель свойств элемента на базе CMFCPropertyGridCtrl.
//
// Схема работы:
//   RebuildGrid()        — только смена контекста (выделение, загрузка проекта);
//   SyncGrid*()          — точечное enable/значения без RemoveAll;
//   OnPropertyChanged()  — пользователь изменил значение;
//   ApplyPropertyChange()— записать значение в модель и пометить проект изменённым;
//   затем холст и статусбар перерисовываются через CMainFrame.

#include "stdafx.h"
#include <vector>
#include "GuPropertiesPane.h"
#include "GuPropertyGridListProperty.h"
#include "GuPropertyGridColorProperty.h"
#include "GuPropertyUiStrings.h"
#include "../Resource.h"
#include "../model/GuProject.h"
#include "../model/GuElement.h"
#include "../model/GuPrimitive.h"
#include "../model/GuScreen.h"
#include "../model/GuTguiConfig.h"
#include "../model/GuRgb565.h"
#include "../model/GuTypes.h"
#include "../model/GuipFile.h"
#include "../MainFrm.h"

// BOOL для чекбоксов property grid (MFC ожидает VT_BOOL, не C++ bool в variant).
static COleVariant VariantFromBool(BOOL value)
{
	COleVariant v;
	v.vt = VT_BOOL;
	v.boolVal = (value != FALSE) ? VARIANT_TRUE : VARIANT_FALSE;
	return v;
}

// Проверить, что текст свойства влезает в поле длины строки .guip (P2.18).
// value — введённое значение; fieldName — название поля для сообщения;
// screenName/elementName — путь объекта, чтобы пользователь знал, что править.
// При превышении показывает причину и возвращает FALSE (значение не принимается).
static BOOL CheckPropertyUtf8Length(const CString& value, LPCTSTR fieldName,
	const CString& screenName, const CString& elementName)
{
	const int byteLen = GuipUtf8ByteLength(value);
	if (byteLen >= 0 && byteLen <= kGuipMaxUtf8StringBytes)
		return TRUE;

	CString message;
	if (byteLen < 0)
	{
		message.Format(
			_T("Строка «%s» объекта «%s» экрана «%s» не является корректным текстом.\n")
			_T("Введите значение заново."),
			fieldName, (LPCTSTR)elementName, (LPCTSTR)screenName);
	}
	else
	{
		message.Format(
			_T("Строка «%s» объекта «%s» экрана «%s» слишком длинная:\n")
			_T("%d байт UTF-8 при пределе %d.\n\n")
			_T(".guip не сможет её сохранить — сократите текст."),
			fieldName, (LPCTSTR)elementName, (LPCTSTR)screenName,
			byteLen, kGuipMaxUtf8StringBytes);
	}
	AfxMessageBox(message, MB_ICONWARNING);
	return FALSE;
}

// Свойство-«текст» панели — см. NewListProperty, AddIntProp, AddColorProp.

// Конструктор панели: property grid создаётся позже, в OnCreate.
CGuPropertiesPane::CGuPropertiesPane()
	: m_refreshing(FALSE)
{
}

// Рекурсивно сохранить свёрнутые группы (ключ pathPrefix|GetName()).
static void SaveGroupExpandStateRecurse(
	CMFCPropertyGridProperty* pProp, CString pathPrefix, CMap<CString, LPCTSTR, BOOL, BOOL>& collapsed)
{
	if (pProp == NULL)
		return;
	if (!pProp->IsGroup())
		return;

	CString key = pathPrefix;
	if (!key.IsEmpty())
		key += _T("|");
	key += pProp->GetName();

	if (!pProp->IsExpanded())
		collapsed.SetAt(key, TRUE);
	else
		collapsed.RemoveKey(key);

	for (int i = 0; i < pProp->GetSubItemsCount(); ++i)
		SaveGroupExpandStateRecurse(pProp->GetSubItem(i), key, collapsed);
}

// Применить сохранённое состояние свёрнутости к построенному дереву свойств.
static void RestoreGroupExpandStateRecurse(
	CMFCPropertyGridProperty* pProp, CString pathPrefix, const CMap<CString, LPCTSTR, BOOL, BOOL>& collapsed)
{
	if (pProp == NULL)
		return;
	if (!pProp->IsGroup())
		return;

	CString key = pathPrefix;
	if (!key.IsEmpty())
		key += _T("|");
	key += pProp->GetName();

	BOOL isCollapsed = FALSE;
	if (collapsed.Lookup(key, isCollapsed) && isCollapsed)
		pProp->Expand(FALSE);

	for (int i = 0; i < pProp->GetSubItemsCount(); ++i)
		RestoreGroupExpandStateRecurse(pProp->GetSubItem(i), key, collapsed);
}

void CGuPropertiesPane::SaveGroupExpandState()
{
	if (!m_wndPropGrid.GetSafeHwnd())
		return;
	for (int i = 0; i < m_wndPropGrid.GetPropertyCount(); ++i)
		SaveGroupExpandStateRecurse(m_wndPropGrid.GetProperty(i), CString(), m_collapsedGroups);
}

void CGuPropertiesPane::RestoreGroupExpandState()
{
	if (!m_wndPropGrid.GetSafeHwnd())
		return;
	for (int i = 0; i < m_wndPropGrid.GetPropertyCount(); ++i)
		RestoreGroupExpandStateRecurse(m_wndPropGrid.GetProperty(i), CString(), m_collapsedGroups);
	m_wndPropGrid.AdjustLayout();
}

// Рекурсивный поиск свойства по SetData(GuPropId).
static CMFCPropertyGridProperty* FindPropertyByIdRecurse(
	CMFCPropertyGridProperty* pProp, DWORD_PTR propId)
{
	if (pProp == NULL)
		return NULL;
	if (pProp->GetData() == propId)
		return pProp;
	for (int i = 0; i < pProp->GetSubItemsCount(); ++i)
	{
		CMFCPropertyGridProperty* pFound = FindPropertyByIdRecurse(pProp->GetSubItem(i), propId);
		if (pFound != NULL)
			return pFound;
	}
	return NULL;
}

CMFCPropertyGridProperty* CGuPropertiesPane::FindPropertyById(GuPropId id) const
{
	if (!m_wndPropGrid.GetSafeHwnd())
		return NULL;
	const DWORD_PTR propId = (DWORD_PTR)id;
	for (int i = 0; i < m_wndPropGrid.GetPropertyCount(); ++i)
	{
		CMFCPropertyGridProperty* pFound =
			FindPropertyByIdRecurse(m_wndPropGrid.GetProperty(i), propId);
		if (pFound != NULL)
			return pFound;
	}
	return NULL;
}

void CGuPropertiesPane::RefreshGridLayout()
{
	if (m_wndPropGrid.GetSafeHwnd())
	{
		m_wndPropGrid.AdjustLayout();
		m_wndPropGrid.Invalidate();
	}
}

// Блокировка элемента: всё кроме группы «Дизайн» только для чтения.
void CGuPropertiesPane::SyncGridAfterDesignLockChange(BOOL locked)
{
	const CString designName = GU_PROP_STR_DESIGN_GROUP;
	for (int i = 0; i < m_wndPropGrid.GetPropertyCount(); ++i)
	{
		CMFCPropertyGridProperty* pTop = m_wndPropGrid.GetProperty(i);
		if (pTop == NULL)
			continue;
		if (pTop->GetName() == designName)
			continue;
		SetPropertyTreeEnabled(pTop, locked ? FALSE : TRUE);
	}
	RefreshGridLayout();
}

// «Весь элемент»: X/Y/Ш/В области текста включаются только в ручном режиме.
void CGuPropertiesPane::SyncGridTextRectFields(const GuElement* elem)
{
	if (elem == NULL)
		return;
	const BOOL full = elem->GetTextFullElement();
	const GuPropId ids[] = { PropTextX, PropTextY, PropTextW, PropTextH };
	const int values[] = {
		elem->GetTextX(),
		elem->GetTextY(),
		elem->GetTextWidth(),
		elem->GetTextHeight(),
	};
	for (int i = 0; i < 4; ++i)
	{
		CMFCPropertyGridProperty* p = FindPropertyById(ids[i]);
		if (p == NULL)
			continue;
		p->Enable(full ? FALSE : TRUE);
		CString s;
		s.Format(_T("%d"), values[i]);
		p->SetValue((_variant_t)s);
	}
	RefreshGridLayout();
}

// «Своя» в «Функции»: поля имён активны только для соответствующего обработчика,
// а значения перечитываются из модели — при переключении на «Своя» имя могло быть
// подставлено автоматически (EnsureCustomFuncName*), и сетка обязана это показать.
void CGuPropertiesPane::SyncGridFuncCustomFields(const GuElement* elem)
{
	if (elem == NULL)
		return;
	struct Row
	{
		GuPropId id;
		BOOL enabled;
		const CString* name;	// текущее имя из модели (показывается в поле)
	};
	const Row rows[] = {
		{ PropCustomCallPaint, elem->GetCallPaint() == GuElementFunc_Custom,
			&elem->GetCustomCallPaintName() },
		{ PropCustomCallProcess, elem->GetCallProcess() == GuElementFunc_Custom,
			&elem->GetCustomCallProcessName() },
		{ PropCustomCallPress, elem->GetCallPress() == GuElementFunc_Custom,
			&elem->GetCustomCallPressName() },
		{ PropCustomCallLongpress, elem->GetCallLongpress() == GuElementFunc_Custom,
			&elem->GetCustomCallLongpressName() },
	};
	for (int i = 0; i < (int)(sizeof(rows) / sizeof(rows[0])); ++i)
	{
		CMFCPropertyGridProperty* p = FindPropertyById(rows[i].id);
		if (p == NULL)
			continue;
		SetPropertyTreeEnabled(p, rows[i].enabled);
		// Тип варианта при создании — VT_BSTR (CString), поэтому и здесь строка:
		// SetValue с другим типом ассертит в afxpropertygridctrl.cpp.
		p->SetValue((_variant_t)*rows[i].name);
	}
	RefreshGridLayout();
}

// «Своя» в «Функции» экрана: имена активны только для paint/process с режимом Custom.
void CGuPropertiesPane::SyncGridScreenFuncCustomFields(const GuScreen* scr)
{
	if (scr == NULL)
		return;
	struct Row
	{
		GuPropId id;
		BOOL enabled;
		const CString* name;	// текущее имя из модели
	};
	const Row rows[] = {
		{ PropScreenCustomCallPaint, scr->GetCallPaintKind() == GuScreenFunc_Custom
			&& !scr->RequiresGeneratedPaint(), &scr->GetCustomCallPaintName() },
		{ PropScreenCustomCallProcess, scr->GetCallProcessKind() == GuScreenFunc_Custom,
			&scr->GetCustomCallProcessName() },
	};
	for (int i = 0; i < (int)(sizeof(rows) / sizeof(rows[0])); ++i)
	{
		CMFCPropertyGridProperty* p = FindPropertyById(rows[i].id);
		if (p == NULL)
			continue;
		SetPropertyTreeEnabled(p, rows[i].enabled);
		p->SetValue((_variant_t)*rows[i].name);
	}
	RefreshGridLayout();
}

BEGIN_MESSAGE_MAP(CGuPropertiesPane, CWnd)
	ON_WM_CREATE()
	ON_WM_SIZE()
	ON_REGISTERED_MESSAGE(AFX_WM_PROPERTY_CHANGED, &CGuPropertiesPane::OnPropertyChanged)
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

// Прочитать BOOL из значения свойства группы: чекбокс отдаёт VT_BOOL, а
// смешанный флаг — строку из списка «Да»/«Нет» (либо "1"/"0"). FALSE — значение
// пустое/не распознано (правку не применяем, не трогая модель).
static BOOL VariantToBool(const COleVariant& var, BOOL& out)
{
	if (var.vt == VT_BOOL)
	{
		out = (var.boolVal != VARIANT_FALSE) ? TRUE : FALSE;
		return TRUE;
	}
	CString s = VariantToString(var);
	s.Trim();
	if (s.IsEmpty())
		return FALSE;
	if (s == _T("Да") || s == _T("1") || s.CompareNoCase(_T("true")) == 0)
		out = TRUE;
	else
		out = FALSE;
	return TRUE;
}

// Собрать указатели на выбранные элементы активного экрана. Невалидные индексы
// пропускаются (страховка на случай, если модель изменилась между вызовом и синком).
static void GuCollectSelectedElements(const GuScreen* scr, const std::vector<int>& indices,
	std::vector<const GuElement*>& out)
{
	out.clear();
	if (scr == NULL)
		return;
	for (size_t i = 0; i < indices.size(); ++i)
	{
		const GuElement* e = scr->GetElement((size_t)indices[i]);
		if (e != NULL)
			out.push_back(e);
	}
}

// Общее значение поля у всех элементов группы (шаблон по методу-геттеру GuElement).
// Возвращает TRUE и out = общее значение, если значения совпадают; FALSE — различаются.
template <typename T, typename Getter>
static BOOL GuCommonValue(const std::vector<const GuElement*>& elems, Getter getter, T& out)
{
	if (elems.empty())
		return FALSE;
	out = (elems[0]->*getter)();
	for (size_t i = 1; i < elems.size(); ++i)
	{
		if ((elems[i]->*getter)() != out)
			return FALSE;
	}
	return TRUE;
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

// Создать свойство-цвет: RGB565 модели показывается в диалоге как COLORREF,
// кнопка строки открывает диалог с S/V-квадратом и полосой оттенка
// (CGuPropertyGridColorProperty вместо палитры из 60 готовых цветов MFC).
CMFCPropertyGridProperty* CGuPropertiesPane::AddColorProp(LPCTSTR name, UINT16 rgb565, GuPropId id)
{
	return new CGuPropertyGridColorProperty(name, rgb565, (DWORD_PTR)id, _T(""));
}

// Целочисленная строка группы: одинаковое значение — как обычно; разное —
// пустая строка (тип варианта тот же VT_BSTR, SetValue в sync не ассертит).
CMFCPropertyGridProperty* CGuPropertiesPane::AddIntPropMixed(LPCTSTR name, BOOL same,
	int value, GuPropId id)
{
	if (same)
		return AddIntProp(name, value, id);
	CMFCPropertyGridProperty* p = new CMFCPropertyGridProperty(name, (_variant_t)CString(), _T(""));
	p->SetData((DWORD_PTR)id);
	return p;
}

// Цветовая строка группы: одинаковый цвет — обычное свойство-цвет; разный —
// смешанное состояние (серый квадратик, перечёркнутый по диагоналям).
CMFCPropertyGridProperty* CGuPropertiesPane::AddColorPropMixed(LPCTSTR name, BOOL same,
	UINT16 rgb565, GuPropId id)
{
	if (same)
		return AddColorProp(name, rgb565, id);
	// Нейтральный серый RGB565 (0x808080 → RGB565) — от него стартует диалог,
	// если пользователь откроет его у смешанной строки.
	CGuPropertyGridColorProperty* p = new CGuPropertyGridColorProperty(
		name, GuRgb565FromColor24(0x808080), (DWORD_PTR)id, _T(""));
	p->SetMixed(TRUE);
	return p;
}

// Флаговая строка группы: одинаковый флаг — обычный чекбокс (VT_BOOL); разный —
// пустой список «Да»/«Нет» (значение пустое, выбор применяет флаг ко всем).
CMFCPropertyGridProperty* CGuPropertiesPane::AddBoolFlagPropMixed(LPCTSTR name, LPCTSTR desc,
	BOOL same, BOOL value, GuPropId id)
{
	if (same)
		return NewListProperty(name, VariantFromBool(value), desc, id);
	CGuPropertyGridListProperty* p = NewListProperty(name, (_variant_t)CString(), desc, id);
	AddComboOption(p, _T("Да"));
	AddComboOption(p, _T("Нет"));
	SetListOnlyProperty(p);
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

CMFCPropertyGridProperty* CGuPropertiesPane::AddScreenFuncCombo(
	LPCTSTR label, GuScreenFuncKind current, GuPropId id)
{
	CGuPropertyGridListProperty* p = NewListProperty(
		label,
		(_variant_t)GuScreenFuncKindDisplayName(current),
		_T(""),
		id);
	for (int i = 0; i < GuScreenFunc_Count; ++i)
		AddComboOption(p, GuScreenFuncKindDisplayName((GuScreenFuncKind)i));
	SetListOnlyProperty(p);
	return p;
}

CMFCPropertyGridProperty* CGuPropertiesPane::AddElementFuncCombo(
	LPCTSTR label, GuElementFuncKind current, BOOL withNavigation, GuPropId id, BOOL mixed)
{
	CString value = mixed ? CString() : CString(GuElementFuncKindDisplayName(current, withNavigation));
	CGuPropertyGridListProperty* p = NewListProperty(
		label,
		(_variant_t)value,
		_T(""),
		id);
	for (int i = 0; i < GuElementFunc_Count; ++i)
	{
		const GuElementFuncKind k = (GuElementFuncKind)i;
		if (!withNavigation
			&& (k == GuElementFunc_NextScreen || k == GuElementFunc_PrevScreen))
			continue;
		AddComboOption(p, GuElementFuncKindDisplayName(k, TRUE));
	}
	SetListOnlyProperty(p);
	return p;
}

CMFCPropertyGridProperty* CGuPropertiesPane::AddElementFuncCustomName(
	LPCTSTR suffixLabel, const CString& value, BOOL enabled, GuPropId id)
{
	CString name = GU_PROP_STR_FUNC_CUSTOM_NAME;
	name += _T(" (");
	name += suffixLabel;
	name += _T(")");
	CMFCPropertyGridProperty* p = new CMFCPropertyGridProperty(
		name, (_variant_t)value, GU_PROP_STR_FUNC_CUSTOM_NAME_DESC);
	p->SetData((DWORD_PTR)id);
	SetPropertyTreeEnabled(p, enabled);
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

	// Гриду нужен владелец для перехода по Tab между своими строками.
	m_wndPropGrid.SetTabHost(this);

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

// Перенести геометрию выделенного элемента в строки «Позиция» и область текста.
void CGuPropertiesPane::SyncGridGeometryFromElement()
{
	if (!m_wndPropGrid.GetSafeHwnd())
		return;

	const GuProject& project = GuGetProject();
	const int sel = project.GetSelectedElementIndex();
	if (sel < 0)
	{
		// Выделен не элемент — возможно, примитив фона (слои взаимоисключающие).
		// Тогда после drag/resize нужно переписать его числовые строки, иначе
		// панель продолжает показывать геометрию из модели до правки.
		SyncPrimitiveGeometryRows();
		return;
	}
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return;

	// Множественное выделение: строки X/Y/Ш/В показывают общее значение или пустое
	// (если у элементов группы значения различаются).
	const std::vector<int>& selected = project.GetSelectedElementIndices();
	if (selected.size() > 1)
	{
		SyncGridGeometryRowsMulti(scr, selected);
		return;
	}

	const GuElement* elem = scr->GetElement((size_t)sel);
	if (elem == NULL)
		return;

	struct IntProp
	{
		GuPropId id;
		int value;
	};
	const IntProp props[] = {
		{ PropPosX, elem->GetX() },
		{ PropPosY, elem->GetY() },
		{ PropPosW, elem->GetWidth() },
		{ PropPosH, elem->GetHeight() },
	};
	for (int i = 0; i < (int)(sizeof(props) / sizeof(props[0])); ++i)
	{
		CMFCPropertyGridProperty* p = FindPropertyById(props[i].id);
		if (p == NULL)
			return;
		CString s;
		s.Format(_T("%d"), props[i].value);
		p->SetValue((_variant_t)s);
	}
	SyncGridTextRectFields(elem);
}

// Переписать в панели все ЧИСЛОВЫЕ строки выделенного примитива фактическими
// значениями из модели (после перетаскивания/изменения размера на холсте).
//
// Состав строк зависит от вида, поэтому перебираются все известные числовые id,
// а недостающие строки просто не находятся в grid (FindPropertyById → NULL).
// Значение каждого поля берёт SyncPrimitiveIntProp: он же знает, что ширина/
// высота — производные GetBoundsRect, а X круга — центр, а не левый край.
//
// Возвращаемого значения нет. Вызывать только когда выделен примитив.
void CGuPropertiesPane::SyncPrimitiveGeometryRows()
{
	if (!m_wndPropGrid.GetSafeHwnd())
		return;

	// PropPrimX/PropPrimLineX1 и т.п. — альтернативные имена одного поля модели
	// для разных видов: в grid существует только один из пары.
	static const GuPropId kIntIds[] = {
		PropPrimX, PropPrimY, PropPrimW, PropPrimH,
		PropPrimRadius, PropPrimCornerRadius, PropPrimBorderWidth,
		PropPrimLineX1, PropPrimLineY1, PropPrimLineX2, PropPrimLineY2,
	};
	for (int i = 0; i < (int)(sizeof(kIntIds) / sizeof(kIntIds[0])); ++i)
	{
		CMFCPropertyGridProperty* p = FindPropertyById(kIntIds[i]);
		if (p != NULL)
			SyncPrimitiveIntProp(p, kIntIds[i]);
	}
}

CMFCPropertyGridProperty* CGuPropertiesPane::CreateFontListProperty(
	LPCTSTR label,
	GuFont currentId,
	GuPropId propId,
	const GuProject& project,
	BOOL mixed)
{
	CString value = mixed ? CString() : project.GetFontDisplayName(currentId);
	CMFCPropertyGridProperty* p = NewListProperty(
		label,
		(_variant_t)value,
		_T(""),
		propId);
	// Список — шрифты ТАБЛИЦЫ ПРОЕКТА (.guip v17, §7.4): внешнего каталога и
	// lcd_ui_fonts.h больше нет, имена задаёт импорт. Первый пункт — «(не задан)»:
	// 0xFF допустим (до generated не доходит, экспорт предупредит).
	if (project.IsFontSelectionEnabled())
	{
		AddComboOption(p, project.GetFontDisplayName(kGuFontUnset));
		for (size_t fi = 0; fi < project.GetResources().GetFontCount(); ++fi)
			AddComboOption(p, project.GetFontDisplayName((GuFont)fi));
		SetListOnlyProperty(p);
		p->Enable(TRUE);
	}
	else
		p->Enable(FALSE);
	return p;
}

// Список изображений таблицы ресурсов проекта: "(нет)" + имена импортированных картинок.
// currentIndex — текущий индекс (0xFFFF — не задан); подпись берётся из модели, чтобы
// битая ссылка показывалась как «index N (нет в таблице)» и не терялась молча.
// underlay — TRUE — таблица UNDERLAY (подложки экранов), FALSE — IMAGE (фон элементов).
CMFCPropertyGridProperty* CGuPropertiesPane::CreateImageListProperty(
	LPCTSTR label, UINT16 currentIndex, GuPropId propId,
	const GuProject& project, BOOL underlay, BOOL mixed)
{
	const GuProjectResources& res = project.GetResources();
	CString value = mixed ? CString()
		: (underlay ? project.GetUnderlayDisplayName(currentIndex)
			: project.GetImageDisplayName(currentIndex));
	CMFCPropertyGridProperty* p = NewListProperty(
		label,
		(_variant_t)value,
		_T(""),
		propId);
	// Первый пункт — «(нет)»: снять ссылку на ресурс можно только выбором из списка
	// (ручной ввод запрещён), а подпись совпадает с тем, что вернёт модель при
	// index = 0xFFFF, поэтому ParseImageDisplayName/ParseUnderlayDisplayName её узнают.
	AddComboOption(p, underlay ? project.GetUnderlayDisplayName(kGuImageNone)
		: project.GetImageDisplayName(kGuImageNone));
	const size_t count = underlay ? res.GetUnderlayCount() : res.GetImageCount();
	for (size_t i = 0; i < count; ++i)
	{
		const GuImageResource* image = underlay ? res.GetUnderlay(i) : res.GetImage(i);
		if (image != NULL)
			AddComboOption(p, image->m_name);
	}
	// Ручной ввод имени запрещён (имена задаёт импорт): только выбор из списка.
	// Пункт «(нет)» доступен всегда — он и есть способ обнулить ссылку.
	SetListOnlyProperty(p);
	p->Enable(TRUE);
	return p;
}

// Подпись цвета в группе «Элементы (по умолчанию)»: «<предмет> <состояние>».
//
// subject — GU_PROP_STR_CONFIG_BTN_TEXT_COLORS / _BACK_ / _BORDER_ («Цвет текста»,
// «Цвет фона», «Цвет рамки»); state — GU_PROP_STR_STATE_EN/_PRESS/_DIS/_ACT
// («Enabled», «Pressed», «Disabled», «Active»).
// Возвращает готовую строку для CMFCPropertyGridProperty («Цвет рамки Pressed»).
// Зачем: в группе подряд идут три набора цветов, и одинаковая подпись
// «Цвет Enabled» не давала понять, к чему относится строка.
static CString MakeConfigColorLabel(LPCTSTR subject, LPCTSTR state)
{
	CString label;
	label.Format(_T("%s %s"), subject, state);
	return label;
}

// Построить свойства активного экрана (элемент не выделен).
// Свойства TG_CONFIG (корень дерева «Настройки GUI»).
void CGuPropertiesPane::RebuildProjectConfigGrid(const GuProject& project)
{
	const GuTguiConfig& cfg = project.GetTguiConfig();

	CMFCPropertyGridProperty* pScr = new CMFCPropertyGridProperty(GU_PROP_STR_CONFIG_SCREEN_GROUP);
	pScr->AddSubItem(CreateFontListProperty(GU_PROP_STR_FONT, cfg.m_scrFont, PropCfgScrFont, project));
	pScr->AddSubItem(AddColorProp(GU_PROP_STR_SCREEN_TEXT_COLOR, cfg.m_scrTextColor, PropCfgScrTextColor));
	pScr->AddSubItem(AddColorProp(GU_PROP_STR_SCREEN_BACK_COLOR, cfg.m_scrBackColor, PropCfgScrBackColor));
	m_wndPropGrid.AddProperty(pScr);

	CMFCPropertyGridProperty* pBtn = new CMFCPropertyGridProperty(GU_PROP_STR_CONFIG_BUTTON_GROUP);
	// Цвета текста (btntextcolor_*).
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_TEXT_COLORS, GU_PROP_STR_STATE_EN), cfg.m_btnTextColorEn, PropCfgBtnTextEn));
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_TEXT_COLORS, GU_PROP_STR_STATE_PRESS), cfg.m_btnTextColorPress, PropCfgBtnTextPress));
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_TEXT_COLORS, GU_PROP_STR_STATE_DIS), cfg.m_btnTextColorDis, PropCfgBtnTextDis));
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_TEXT_COLORS, GU_PROP_STR_STATE_ACT), cfg.m_btnTextColorAct, PropCfgBtnTextAct));
	// Цвета фона (btnbackcolor_*).
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_BACK_COLORS, GU_PROP_STR_STATE_EN), cfg.m_btnBackColorEn, PropCfgBtnBackEn));
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_BACK_COLORS, GU_PROP_STR_STATE_PRESS), cfg.m_btnBackColorPress, PropCfgBtnBackPress));
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_BACK_COLORS, GU_PROP_STR_STATE_DIS), cfg.m_btnBackColorDis, PropCfgBtnBackDis));
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_BACK_COLORS, GU_PROP_STR_STATE_ACT), cfg.m_btnBackColorAct, PropCfgBtnBackAct));
	// Цвета рамки (btnbordercolor_*) — отдельный набор, а не фон.
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_BORDER_COLORS, GU_PROP_STR_STATE_EN), cfg.m_btnBorderColorEn, PropCfgBtnBorderEn));
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_BORDER_COLORS, GU_PROP_STR_STATE_PRESS), cfg.m_btnBorderColorPress, PropCfgBtnBorderPress));
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_BORDER_COLORS, GU_PROP_STR_STATE_DIS), cfg.m_btnBorderColorDis, PropCfgBtnBorderDis));
	pBtn->AddSubItem(AddColorProp(MakeConfigColorLabel(
		GU_PROP_STR_CONFIG_BTN_BORDER_COLORS, GU_PROP_STR_STATE_ACT), cfg.m_btnBorderColorAct, PropCfgBtnBorderAct));
	pBtn->AddSubItem(CreateFontListProperty(GU_PROP_STR_FONT, cfg.m_btnFont, PropCfgBtnFont, project));
	pBtn->AddSubItem(AddIntProp(GU_PROP_STR_CORNER_RADIUS, (int)cfg.m_btnCornerRadius, PropCfgBtnCornerRadius));
	pBtn->AddSubItem(AddIntProp(GU_PROP_STR_BORDER_WIDTH, (int)cfg.m_btnBorderWidth, PropCfgBtnBorderWidth));
	m_wndPropGrid.AddProperty(pBtn);

	CMFCPropertyGridProperty* pMb = new CMFCPropertyGridProperty(GU_PROP_STR_CONFIG_MSGBOX_GROUP);
	pMb->AddSubItem(CreateFontListProperty(
		GU_PROP_STR_CONFIG_MB_TEXT_FONT, cfg.m_mbTextFont, PropCfgMbTextFont, project));
	CMFCPropertyGridProperty* pMbCaptFont = CreateFontListProperty(
		GU_PROP_STR_CONFIG_MB_CAPT_FONT, cfg.m_mbCaptFont, PropCfgMbCaptFont, project);
	pMb->AddSubItem(pMbCaptFont);
	pMb->AddSubItem(AddColorProp(GU_PROP_STR_CONFIG_MB_TEXT_COLOR, cfg.m_mbTextColor, PropCfgMbTextColor));
	pMb->AddSubItem(AddColorProp(GU_PROP_STR_CONFIG_MB_BOX_BACK, cfg.m_mbBoxBackColor, PropCfgMbBoxBackColor));
	pMb->AddSubItem(AddColorProp(GU_PROP_STR_CONFIG_MB_CAPT_TEXT, cfg.m_mbCaptTextColor, PropCfgMbCaptTextColor));
	pMb->AddSubItem(AddColorProp(GU_PROP_STR_CONFIG_MB_CAPT_BACK, cfg.m_mbCaptBackColor, PropCfgMbCaptBackColor));
	m_wndPropGrid.AddProperty(pMb);
}

void CGuPropertiesPane::RebuildScreenGrid(const GuScreen* scr)
{
	if (scr == NULL)
		return;

	// Группа «Дизайн» — в начале панели (подложка только редактора).
	// После E4.5 подложка — встроенный ресурс проекта: выбор из таблицы UNDERLAY,
	// импорт — «Проект → Импорт подложки…» (путь в модель не попадает, §7.4).
	CMFCPropertyGridProperty* pScreenDesign = new CMFCPropertyGridProperty(GU_PROP_STR_SCREEN_DESIGN_GROUP);
	pScreenDesign->AddSubItem(CreateImageListProperty(
		GU_PROP_STR_SCREEN_UNDERLAY,
		scr->GetDesignUnderlayIndex(),
		PropScreenDesignUnderlay,
		GuGetProject(),
		TRUE));
	pScreenDesign->AddSubItem(AddIntProp(
		GU_PROP_STR_SCREEN_UNDERLAY_TRANSPARENCY,
		scr->GetDesignUnderlayTransparency(),
		PropScreenDesignUnderlayTransparency));
	CMFCPropertyGridProperty* pUnderlayOff = NewListProperty(
		GU_PROP_STR_SCREEN_UNDERLAY_DISABLE,
		VariantFromBool(scr->IsDesignUnderlayDisabled()),
		_T(""),
		PropScreenDesignUnderlayDisabled);
	pScreenDesign->AddSubItem(pUnderlayOff);
	m_wndPropGrid.AddProperty(pScreenDesign);

	CMFCPropertyGridProperty* pScreen = new CMFCPropertyGridProperty(GU_PROP_STR_SCREEN_GROUP);
	CMFCPropertyGridProperty* pName = new CMFCPropertyGridProperty(
		GU_PROP_STR_SCREEN_NAME,
		(_variant_t)scr->GetName(),
		GU_PROP_STR_SCREEN_NAME_DESC);
	pName->SetData((DWORD_PTR)PropScreenName);
	pScreen->AddSubItem(pName);
	m_wndPropGrid.AddProperty(pScreen);

	const GuProject& projectRef = GuGetProject();
	CMFCPropertyGridProperty* pTextGroup = new CMFCPropertyGridProperty(GU_PROP_STR_TEXT_POSITION);
	pTextGroup->AddSubItem(CreateFontListProperty(
		GU_PROP_STR_FONT, scr->GetFont(), PropScreenFont, projectRef));
	pTextGroup->AddSubItem(AddColorProp(GU_PROP_STR_SCREEN_TEXT_COLOR, scr->GetTextColor(), PropScreenTextColor));
	m_wndPropGrid.AddProperty(pTextGroup);

	CMFCPropertyGridProperty* pBg = new CMFCPropertyGridProperty(GU_PROP_STR_BACK_GROUP);
	pBg->AddSubItem(AddColorProp(GU_PROP_STR_SCREEN_BACK_COLOR, scr->GetBackColor(), PropScreenBackColor));
	// Фон экрана — изображение из таблицы IMAGE (.guip v17), а не путь к файлу.
	pBg->AddSubItem(CreateImageListProperty(
		GU_PROP_STR_SCREEN_BG_IMAGE,
		scr->GetBgImageIndex(),
		PropScreenBgImage,
		GuGetProject(),
		FALSE));
	m_wndPropGrid.AddProperty(pBg);

	CMFCPropertyGridProperty* pFuncsGroup = new CMFCPropertyGridProperty(GU_PROP_STR_FUNCS_GROUP);
	CMFCPropertyGridProperty* pPaintFunc = AddScreenFuncCombo(
		GU_PROP_STR_FUNC_PAINT, scr->GetCallPaintKind(), PropScreenCallPaint);
	pFuncsGroup->AddSubItem(pPaintFunc);
	pFuncsGroup->AddSubItem(AddScreenFuncCombo(
		GU_PROP_STR_FUNC_PROCESS, scr->GetCallProcessKind(), PropScreenCallProcess));
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_PAINT, scr->GetCustomCallPaintName(),
		scr->GetCallPaintKind() == GuScreenFunc_Custom, PropScreenCustomCallPaint));
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_PROCESS, scr->GetCustomCallProcessName(),
		scr->GetCallProcessKind() == GuScreenFunc_Custom, PropScreenCustomCallProcess));
	m_wndPropGrid.AddProperty(pFuncsGroup);

	// Фон/декор (примитивы или фон-картинка): _callpaint назначается
	// автоматически и менять его нельзя — собственная функция печатает фон,
	// декор и кнопки (plan_export.md, инвариант фона/декора).
	if (scr->RequiresGeneratedPaint())
	{
		if (pPaintFunc != NULL)
		{
			pPaintFunc->SetValue((_variant_t)GU_PROP_STR_FUNC_PAINT_DECOR);
			SetPropertyTreeEnabled(pPaintFunc, FALSE);
		}
		CMFCPropertyGridProperty* pPaintName = FindPropertyById(PropScreenCustomCallPaint);
		if (pPaintName != NULL)
			SetPropertyTreeEnabled(pPaintName, FALSE);
	}

	const GuProject& projectForScreens = GuGetProject();
	CMFCPropertyGridProperty* pOther = new CMFCPropertyGridProperty(GU_PROP_STR_OTHER_GROUP);
	CString prevScreenValue = GU_PROP_STR_CHILD_SCREEN_NONE;
	if (!scr->GetPrevScreenName().IsEmpty())
		prevScreenValue = scr->GetPrevScreenName();
	CMFCPropertyGridProperty* pPrevScr = NewListProperty(
		GU_PROP_STR_PREV_SCREEN,
		(_variant_t)prevScreenValue,
		_T(""),
		PropScreenPrevScreen);
	AddComboOption(pPrevScr, GU_PROP_STR_CHILD_SCREEN_NONE);
	for (size_t si = 0; si < projectForScreens.GetScreenCount(); ++si)
	{
		const GuScreen* ps = projectForScreens.GetScreen(si);
		if (ps != NULL)
			AddComboOption(pPrevScr, ps->GetName());
	}
	SetListOnlyProperty(pPrevScr);
	pOther->AddSubItem(pPrevScr);
	m_wndPropGrid.AddProperty(pOther);
}

// Построить все группы свойств по выделенному элементу или активному экрану.
// m_refreshing подавляет обработку уведомлений при программном заполнении.
void CGuPropertiesPane::RebuildGrid()
{
	m_refreshing = TRUE;
	SaveGroupExpandState();
	// Завершить in-place редактор до RemoveAll (иначе MFC может обращаться к удалённым CMFCPropertyGridProperty).
	m_wndPropGrid.EndEditItem(FALSE);
	m_wndPropGrid.RemoveAll();

	const GuProject& project = GuGetProject();
	if (project.IsProjectConfigSelected())
	{
		RebuildProjectConfigGrid(project);
		RestoreGroupExpandState();
		m_refreshing = FALSE;
		return;
	}

	const int sel = project.GetSelectedElementIndex();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
	{
		RestoreGroupExpandState();
		m_refreshing = FALSE;
		return;
	}

	// Выделен примитив фона — своя ветка свойств (набор строк зависит от вида).
	if (project.GetSelectionKind() == GuSelection_Primitive)
	{
		const int primSel = project.GetSelectedPrimitiveIndex();
		if (primSel >= 0)
		{
			RebuildPrimitiveGrid(scr, (size_t)primSel);
			RestoreGroupExpandState();
			m_refreshing = FALSE;
			return;
		}
	}
	// Нет выделенного элемента — свойства активного экрана.
	if (sel < 0)
	{
		RebuildScreenGrid(scr);
		RestoreGroupExpandState();
		m_refreshing = FALSE;
		return;
	}

	// Множественное выделение элементов: отдельное построение панели с общими/
	// смешанными значениями и применением правки ко всем элементам группы.
	const std::vector<int>& selected = project.GetSelectedElementIndices();
	if (selected.size() > 1)
	{
		RebuildMultiElementGrid(scr, selected);
		RestoreGroupExpandState();
		m_refreshing = FALSE;
		return;
	}

	const GuElement* elem = scr->GetElement((size_t)sel);
	if (elem == NULL)
	{
		RestoreGroupExpandState();
		m_refreshing = FALSE;
		return;
	}

	// Группа «Дизайн»: имя, состояние отображения, фиксация (имя и состояние
	// пойдут в export: имя — идентификатором кнопки, состояние — options.*).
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

	pTextGroup->AddSubItem(CreateFontListProperty(
		GU_PROP_STR_FONT,
		elem->GetFont(),
		PropFont,
		GuGetProject()));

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

	// Фон-BMP по состояниям — выбор из таблицы IMAGE проекта (.guip v17): имена
	// задаёт импорт, путь в модель не попадает (§7.4).
	CMFCPropertyGridProperty* pBmpEn = CreateImageListProperty(
		GU_PROP_STR_BMP_IMAGE_EN, elem->GetBgImageEnIndex(), PropBgImageEn, GuGetProject(), FALSE);
	CMFCPropertyGridProperty* pBmpPress = CreateImageListProperty(
		GU_PROP_STR_BMP_IMAGE_PRESS, elem->GetBgImagePressIndex(), PropBgImagePress, GuGetProject(), FALSE);
	CMFCPropertyGridProperty* pBmpDis = CreateImageListProperty(
		GU_PROP_STR_BMP_IMAGE_DIS, elem->GetBgImageDisIndex(), PropBgImageDis, GuGetProject(), FALSE);
	CMFCPropertyGridProperty* pBmpAct = CreateImageListProperty(
		GU_PROP_STR_BMP_IMAGE_ACT, elem->GetBgImageActIndex(), PropBgImageAct, GuGetProject(), FALSE);
	pBgGroup->AddSubItem(pBmpEn);
	pBgGroup->AddSubItem(pBmpPress);
	pBgGroup->AddSubItem(pBmpDis);
	pBgGroup->AddSubItem(pBmpAct);
	m_wndPropGrid.AddProperty(pBgGroup);

	// Группа «Граница»: btnbordercolor_* (TG_BUTTON).
	CMFCPropertyGridProperty* pBorderGroup = new CMFCPropertyGridProperty(GU_PROP_STR_BORDER_GROUP);
	pBorderGroup->AddSubItem(AddColorProp(GU_PROP_STR_BACK_COLOR_EN, elem->GetBorderColorEn(), PropBorderColorEn));
	pBorderGroup->AddSubItem(AddColorProp(GU_PROP_STR_BACK_COLOR_PRESS, elem->GetBorderColorPress(), PropBorderColorPress));
	pBorderGroup->AddSubItem(AddColorProp(GU_PROP_STR_BACK_COLOR_DIS, elem->GetBorderColorDis(), PropBorderColorDis));
	pBorderGroup->AddSubItem(AddColorProp(GU_PROP_STR_BACK_COLOR_ACT, elem->GetBorderColorAct(), PropBorderColorAct));
	pBorderGroup->AddSubItem(AddIntProp(GU_PROP_STR_CORNER_RADIUS, (int)elem->GetCornerRadius(), PropCornerRadius));
	pBorderGroup->AddSubItem(AddIntProp(GU_PROP_STR_BORDER_WIDTH, (int)elem->GetBorderWidth(), PropBorderWidth));
	m_wndPropGrid.AddProperty(pBorderGroup);

	// Группа «Функции»: funcs._call_* (TG_BUTTON).
	CMFCPropertyGridProperty* pFuncsGroup = new CMFCPropertyGridProperty(GU_PROP_STR_FUNCS_GROUP);
	pFuncsGroup->AddSubItem(AddElementFuncCombo(
		GU_PROP_STR_FUNC_PAINT, elem->GetCallPaint(), FALSE, PropCallPaint));
	pFuncsGroup->AddSubItem(AddElementFuncCombo(
		GU_PROP_STR_FUNC_PROCESS, elem->GetCallProcess(), FALSE, PropCallProcess));
	pFuncsGroup->AddSubItem(AddElementFuncCombo(
		GU_PROP_STR_FUNC_PRESS, elem->GetCallPress(), TRUE, PropCallPress));
	pFuncsGroup->AddSubItem(AddElementFuncCombo(
		GU_PROP_STR_FUNC_LONGPRESS, elem->GetCallLongpress(), TRUE, PropCallLongpress));
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_PAINT, elem->GetCustomCallPaintName(),
		elem->GetCallPaint() == GuElementFunc_Custom, PropCustomCallPaint));
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_PROCESS, elem->GetCustomCallProcessName(),
		elem->GetCallProcess() == GuElementFunc_Custom, PropCustomCallProcess));
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_PRESS, elem->GetCustomCallPressName(),
		elem->GetCallPress() == GuElementFunc_Custom, PropCustomCallPress));
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_LONGPRESS, elem->GetCustomCallLongpressName(),
		elem->GetCallLongpress() == GuElementFunc_Custom, PropCustomCallLongpress));
	m_wndPropGrid.AddProperty(pFuncsGroup);

	// Группа «Другое»: button_id, group_id, options.repaintonpress, childscreen (TG_BUTTON).
	const GuProject& projectForScreens = GuGetProject();
	CMFCPropertyGridProperty* pOther = new CMFCPropertyGridProperty(GU_PROP_STR_OTHER_GROUP);
	pOther->AddSubItem(AddIntProp(_T("button_id"), (int)elem->GetButtonId(), PropButtonId));
	pOther->AddSubItem(AddIntProp(_T("group_id"), (int)elem->GetGroupId(), PropGroupId));

	// options.repaintonpress: при выключенном флаге нажатие не перерисовывает
	// кнопку — на МК press-цвета не видны, и предпросмотр «Pressed» тоже
	// показывается цветами Enabled (GuElement::GetPreviewVisualState).
	pOther->AddSubItem(NewListProperty(
		GU_PROP_STR_REPAINT_ON_PRESS,
		VariantFromBool(elem->GetRepaintOnPress()),
		GU_PROP_STR_REPAINT_ON_PRESS_DESC,
		PropRepaintOnPress));

	CString childScreenValue = GU_PROP_STR_CHILD_SCREEN_NONE;
	if (!elem->GetChildScreenName().IsEmpty())
		childScreenValue = elem->GetChildScreenName();
	CMFCPropertyGridProperty* pChildScr = NewListProperty(
		GU_PROP_STR_CHILD_SCREEN,
		(_variant_t)childScreenValue,
		_T(""),
		PropChildScreen);
	AddComboOption(pChildScr, GU_PROP_STR_CHILD_SCREEN_NONE);
	for (size_t si = 0; si < projectForScreens.GetScreenCount(); ++si)
	{
		const GuScreen* ps = projectForScreens.GetScreen(si);
		if (ps != NULL)
			AddComboOption(pChildScr, ps->GetName());
	}
	SetListOnlyProperty(pChildScr);
	pOther->AddSubItem(pChildScr);
	m_wndPropGrid.AddProperty(pOther);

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

	RestoreGroupExpandState();
	m_refreshing = FALSE;
}

// Построить панель для группы выделенных элементов (множественное выделение).
// Правила показа значений: одинаковое у всех — как у одиночного элемента;
// различающееся — пустое (цвет — серый перечёркнутый квадратик, флаг — пустой
// список «Да/Нет»). Имя элемента всегда пустое и не редактируется. Доступность
// строк выставляет ApplyMultiSelectionEnableRules в конце.
void CGuPropertiesPane::RebuildMultiElementGrid(const GuScreen* scr,
	const std::vector<int>& indices)
{
	std::vector<const GuElement*> elems;
	GuCollectSelectedElements(scr, indices, elems);
	if (scr == NULL || elems.size() < 2)
		return;
	const GuProject& projectRef = GuGetProject();

	// --- Группа «Дизайн»: имя (пустое, не редактируется), состояние, фиксация ---
	CMFCPropertyGridProperty* pDesign = new CMFCPropertyGridProperty(GU_PROP_STR_DESIGN_GROUP);
	CMFCPropertyGridProperty* pElemName = new CMFCPropertyGridProperty(
		GU_PROP_STR_DESIGN_ELEMENT_NAME, (_variant_t)CString(),
		GU_PROP_STR_DESIGN_ELEMENT_NAME_DESC);
	pElemName->SetData((DWORD_PTR)PropDesignElementName);
	pElemName->AllowEdit(FALSE);
	pElemName->Enable(FALSE);
	pDesign->AddSubItem(pElemName);

	const GuVisualState firstState =
		scr->GetElementDesignPreviewState((size_t)indices[0]);
	BOOL sameState = TRUE;
	BOOL firstLocked = scr->GetElementDesignLocked((size_t)indices[0]);
	BOOL sameLocked = TRUE;
	for (size_t i = 1; i < indices.size(); ++i)
	{
		if (scr->GetElementDesignPreviewState((size_t)indices[i]) != firstState)
			sameState = FALSE;
		if (scr->GetElementDesignLocked((size_t)indices[i]) != firstLocked)
			sameLocked = FALSE;
	}
	CString stateValue = sameState
		? CString(GuVisualStateDisplayName(firstState)) : CString();
	CMFCPropertyGridProperty* pPreview = NewListProperty(
		GU_PROP_STR_DESIGN_PREVIEW_STATE, (_variant_t)stateValue,
		GU_PROP_STR_DESIGN_PREVIEW_DESC, PropDesignPreviewState);
	for (int vs = 0; vs < GuVisualState_Count; ++vs)
		AddComboOption(pPreview, GuVisualStateDisplayName((GuVisualState)vs));
	SetListOnlyProperty(pPreview);
	pDesign->AddSubItem(pPreview);
	pDesign->AddSubItem(AddBoolFlagPropMixed(
		GU_PROP_STR_DESIGN_LOCKED, GU_PROP_STR_DESIGN_LOCKED_DESC,
		sameLocked, firstLocked, PropDesignLocked));
	m_wndPropGrid.AddProperty(pDesign);

	// --- Группа «Позиция» ---
	CMFCPropertyGridProperty* pPos = new CMFCPropertyGridProperty(GU_PROP_STR_POSITION);
	int iv = 0;
	BOOL same = FALSE;
	same = GuCommonValue(elems, &GuElement::GetX, iv);
	pPos->AddSubItem(AddIntPropMixed(_T("X"), same, iv, PropPosX));
	same = GuCommonValue(elems, &GuElement::GetY, iv);
	pPos->AddSubItem(AddIntPropMixed(_T("Y"), same, iv, PropPosY));
	same = GuCommonValue(elems, &GuElement::GetWidth, iv);
	pPos->AddSubItem(AddIntPropMixed(GU_PROP_STR_WIDTH, same, iv, PropPosW));
	same = GuCommonValue(elems, &GuElement::GetHeight, iv);
	pPos->AddSubItem(AddIntPropMixed(GU_PROP_STR_HEIGHT, same, iv, PropPosH));
	m_wndPropGrid.AddProperty(pPos);

	// --- Группа «Текст» ---
	CMFCPropertyGridProperty* pTextGroup = new CMFCPropertyGridProperty(GU_PROP_STR_TEXT_POSITION);
	CString sv;
	same = GuCommonValue(elems, &GuElement::GetTextUtf8, sv);
	CMFCPropertyGridProperty* pTextValue = new CMFCPropertyGridProperty(
		GU_PROP_STR_TEXT, (_variant_t)(same ? sv : CString()), GU_PROP_STR_TEXT_DESC);
	pTextValue->SetData((DWORD_PTR)PropTextUtf8);
	pTextGroup->AddSubItem(pTextValue);

	GuFont fontVal = kGuFontUnset;
	same = GuCommonValue(elems, &GuElement::GetFont, fontVal);
	pTextGroup->AddSubItem(CreateFontListProperty(
		GU_PROP_STR_FONT, fontVal, PropFont, projectRef, !same));

	static const LPCTSTR kAlignH[] = { _T("Left"), _T("Center"), _T("Right") };
	static const LPCTSTR kAlignV[] = { _T("Top"), _T("Center"), _T("Bottom") };
	GuTextAlignH ahVal = GuAlignH_Left;
	same = GuCommonValue(elems, &GuElement::GetTextAlignH, ahVal);
	CString ahStr = same ? CString(kAlignH[(int)ahVal]) : CString();
	CMFCPropertyGridProperty* pAh = NewListProperty(
		GU_PROP_STR_ALIGN_H, (_variant_t)ahStr, _T(""), PropAlignH);
	for (int i = 0; i < 3; ++i)
		AddComboOption(pAh, kAlignH[i]);
	SetListOnlyProperty(pAh);
	pTextGroup->AddSubItem(pAh);

	GuTextAlignV avVal = GuAlignV_Top;
	same = GuCommonValue(elems, &GuElement::GetTextAlignV, avVal);
	CString avStr = same ? CString(kAlignV[(int)avVal]) : CString();
	CMFCPropertyGridProperty* pAv = NewListProperty(
		GU_PROP_STR_ALIGN_V, (_variant_t)avStr, _T(""), PropAlignV);
	for (int i = 0; i < 3; ++i)
		AddComboOption(pAv, kAlignV[i]);
	SetListOnlyProperty(pAv);
	pTextGroup->AddSubItem(pAv);

	UINT16 cv = 0;
	same = GuCommonValue(elems, &GuElement::GetTextColorEn, cv);
	pTextGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_TEXT_COLOR_EN, same, cv, PropTextColorEn));
	same = GuCommonValue(elems, &GuElement::GetTextColorPress, cv);
	pTextGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_TEXT_COLOR_PRESS, same, cv, PropTextColorPress));
	same = GuCommonValue(elems, &GuElement::GetTextColorDis, cv);
	pTextGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_TEXT_COLOR_DIS, same, cv, PropTextColorDis));
	same = GuCommonValue(elems, &GuElement::GetTextColorAct, cv);
	pTextGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_TEXT_COLOR_ACT, same, cv, PropTextColorAct));

	BOOL fullVal = FALSE;
	same = GuCommonValue(elems, &GuElement::GetTextFullElement, fullVal);
	pTextGroup->AddSubItem(AddBoolFlagPropMixed(
		GU_PROP_STR_TEXT_FULL_ELEMENT, GU_PROP_STR_TEXT_FULL_DESC,
		same, fullVal, PropTextFullElement));

	// Текстовая геометрия: при «Весь элемент» хотя бы у одного элемента строки
	// недоступны (их значения всё равно следуют за элементом); после смены флага
	// доступность пересчитывается в ApplyMultiSelectionEnableRules.
	same = GuCommonValue(elems, &GuElement::GetTextX, iv);
	pTextGroup->AddSubItem(AddIntPropMixed(_T("X"), same, iv, PropTextX));
	same = GuCommonValue(elems, &GuElement::GetTextY, iv);
	pTextGroup->AddSubItem(AddIntPropMixed(_T("Y"), same, iv, PropTextY));
	same = GuCommonValue(elems, &GuElement::GetTextWidth, iv);
	pTextGroup->AddSubItem(AddIntPropMixed(GU_PROP_STR_WIDTH, same, iv, PropTextW));
	same = GuCommonValue(elems, &GuElement::GetTextHeight, iv);
	pTextGroup->AddSubItem(AddIntPropMixed(GU_PROP_STR_HEIGHT, same, iv, PropTextH));
	m_wndPropGrid.AddProperty(pTextGroup);

	// --- Группа «Фон» ---
	static const LPCTSTR kBgPaint[] = { _T("None"), _T("Screen"), _T("Fill"), _T("Image") };
	CMFCPropertyGridProperty* pBgGroup = new CMFCPropertyGridProperty(GU_PROP_STR_BACK_GROUP);
	GuBgPaint bgVal = GuBgPaint_None;
	same = GuCommonValue(elems, &GuElement::GetBgPaint, bgVal);
	CString bgStr = same ? CString(kBgPaint[(int)bgVal]) : CString();
	CMFCPropertyGridProperty* pBgPaint = NewListProperty(
		GU_PROP_STR_BG_PAINT, (_variant_t)bgStr, _T(""), PropBgPaint);
	for (int i = 0; i < 4; ++i)
		AddComboOption(pBgPaint, kBgPaint[i]);
	SetListOnlyProperty(pBgPaint);
	pBgGroup->AddSubItem(pBgPaint);

	same = GuCommonValue(elems, &GuElement::GetBackColorEn, cv);
	pBgGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_BACK_COLOR_EN, same, cv, PropBackColorEn));
	same = GuCommonValue(elems, &GuElement::GetBackColorPress, cv);
	pBgGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_BACK_COLOR_PRESS, same, cv, PropBackColorPress));
	same = GuCommonValue(elems, &GuElement::GetBackColorDis, cv);
	pBgGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_BACK_COLOR_DIS, same, cv, PropBackColorDis));
	same = GuCommonValue(elems, &GuElement::GetBackColorAct, cv);
	pBgGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_BACK_COLOR_ACT, same, cv, PropBackColorAct));

	UINT16 imgVal = kGuImageNone;
	same = GuCommonValue(elems, &GuElement::GetBgImageEnIndex, imgVal);
	pBgGroup->AddSubItem(CreateImageListProperty(
		GU_PROP_STR_BMP_IMAGE_EN, imgVal, PropBgImageEn, projectRef, FALSE, !same));
	same = GuCommonValue(elems, &GuElement::GetBgImagePressIndex, imgVal);
	pBgGroup->AddSubItem(CreateImageListProperty(
		GU_PROP_STR_BMP_IMAGE_PRESS, imgVal, PropBgImagePress, projectRef, FALSE, !same));
	same = GuCommonValue(elems, &GuElement::GetBgImageDisIndex, imgVal);
	pBgGroup->AddSubItem(CreateImageListProperty(
		GU_PROP_STR_BMP_IMAGE_DIS, imgVal, PropBgImageDis, projectRef, FALSE, !same));
	same = GuCommonValue(elems, &GuElement::GetBgImageActIndex, imgVal);
	pBgGroup->AddSubItem(CreateImageListProperty(
		GU_PROP_STR_BMP_IMAGE_ACT, imgVal, PropBgImageAct, projectRef, FALSE, !same));
	m_wndPropGrid.AddProperty(pBgGroup);

	// --- Группа «Граница» ---
	CMFCPropertyGridProperty* pBorderGroup = new CMFCPropertyGridProperty(GU_PROP_STR_BORDER_GROUP);
	same = GuCommonValue(elems, &GuElement::GetBorderColorEn, cv);
	pBorderGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_BACK_COLOR_EN, same, cv, PropBorderColorEn));
	same = GuCommonValue(elems, &GuElement::GetBorderColorPress, cv);
	pBorderGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_BACK_COLOR_PRESS, same, cv, PropBorderColorPress));
	same = GuCommonValue(elems, &GuElement::GetBorderColorDis, cv);
	pBorderGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_BACK_COLOR_DIS, same, cv, PropBorderColorDis));
	same = GuCommonValue(elems, &GuElement::GetBorderColorAct, cv);
	pBorderGroup->AddSubItem(AddColorPropMixed(GU_PROP_STR_BACK_COLOR_ACT, same, cv, PropBorderColorAct));
	same = GuCommonValue(elems, &GuElement::GetCornerRadius, cv);
	pBorderGroup->AddSubItem(AddIntPropMixed(GU_PROP_STR_CORNER_RADIUS, same, (int)cv, PropCornerRadius));
	same = GuCommonValue(elems, &GuElement::GetBorderWidth, cv);
	pBorderGroup->AddSubItem(AddIntPropMixed(GU_PROP_STR_BORDER_WIDTH, same, (int)cv, PropBorderWidth));
	m_wndPropGrid.AddProperty(pBorderGroup);

	// --- Группа «Функции» ---
	CMFCPropertyGridProperty* pFuncsGroup = new CMFCPropertyGridProperty(GU_PROP_STR_FUNCS_GROUP);
	GuElementFuncKind fk = GuElementFunc_None;
	same = GuCommonValue(elems, &GuElement::GetCallPaint, fk);
	pFuncsGroup->AddSubItem(AddElementFuncCombo(GU_PROP_STR_FUNC_PAINT, fk, FALSE, PropCallPaint, !same));
	same = GuCommonValue(elems, &GuElement::GetCallProcess, fk);
	pFuncsGroup->AddSubItem(AddElementFuncCombo(GU_PROP_STR_FUNC_PROCESS, fk, FALSE, PropCallProcess, !same));
	same = GuCommonValue(elems, &GuElement::GetCallPress, fk);
	pFuncsGroup->AddSubItem(AddElementFuncCombo(GU_PROP_STR_FUNC_PRESS, fk, TRUE, PropCallPress, !same));
	same = GuCommonValue(elems, &GuElement::GetCallLongpress, fk);
	pFuncsGroup->AddSubItem(AddElementFuncCombo(GU_PROP_STR_FUNC_LONGPRESS, fk, TRUE, PropCallLongpress, !same));

	// Поля имён пользовательских функций: значение — общее или пустое; доступность
	// (только когда у ВСЕХ элементов режим «Своя») выставит ApplyMultiSelectionEnableRules.
	BOOL allPaintCustom = TRUE;
	BOOL allProcessCustom = TRUE;
	BOOL allPressCustom = TRUE;
	BOOL allLongpressCustom = TRUE;
	for (size_t i = 0; i < elems.size(); ++i)
	{
		if (elems[i]->GetCallPaint() != GuElementFunc_Custom)
			allPaintCustom = FALSE;
		if (elems[i]->GetCallProcess() != GuElementFunc_Custom)
			allProcessCustom = FALSE;
		if (elems[i]->GetCallPress() != GuElementFunc_Custom)
			allPressCustom = FALSE;
		if (elems[i]->GetCallLongpress() != GuElementFunc_Custom)
			allLongpressCustom = FALSE;
	}
	CString cn;
	same = GuCommonValue(elems, &GuElement::GetCustomCallPaintName, cn);
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_PAINT, same ? cn : CString(), allPaintCustom, PropCustomCallPaint));
	same = GuCommonValue(elems, &GuElement::GetCustomCallProcessName, cn);
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_PROCESS, same ? cn : CString(), allProcessCustom, PropCustomCallProcess));
	same = GuCommonValue(elems, &GuElement::GetCustomCallPressName, cn);
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_PRESS, same ? cn : CString(), allPressCustom, PropCustomCallPress));
	same = GuCommonValue(elems, &GuElement::GetCustomCallLongpressName, cn);
	pFuncsGroup->AddSubItem(AddElementFuncCustomName(
		GU_PROP_STR_FUNC_LONGPRESS, same ? cn : CString(), allLongpressCustom, PropCustomCallLongpress));
	m_wndPropGrid.AddProperty(pFuncsGroup);

	// --- Группа «Другое» ---
	CMFCPropertyGridProperty* pOther = new CMFCPropertyGridProperty(GU_PROP_STR_OTHER_GROUP);
	UINT8 bi = 0;
	same = GuCommonValue(elems, &GuElement::GetButtonId, bi);
	pOther->AddSubItem(AddIntPropMixed(_T("button_id"), same, (int)bi, PropButtonId));
	INT8 gi = 0;
	same = GuCommonValue(elems, &GuElement::GetGroupId, gi);
	pOther->AddSubItem(AddIntPropMixed(_T("group_id"), same, (int)gi, PropGroupId));
	BOOL repaintVal = TRUE;
	same = GuCommonValue(elems, &GuElement::GetRepaintOnPress, repaintVal);
	pOther->AddSubItem(AddBoolFlagPropMixed(
		GU_PROP_STR_REPAINT_ON_PRESS, GU_PROP_STR_REPAINT_ON_PRESS_DESC,
		same, repaintVal, PropRepaintOnPress));

	CString cs;
	same = GuCommonValue(elems, &GuElement::GetChildScreenName, cs);
	CString childValue;
	if (same)
		childValue = cs.IsEmpty() ? CString(GU_PROP_STR_CHILD_SCREEN_NONE) : cs;
	CMFCPropertyGridProperty* pChildScr = NewListProperty(
		GU_PROP_STR_CHILD_SCREEN, (_variant_t)childValue, _T(""), PropChildScreen);
	AddComboOption(pChildScr, GU_PROP_STR_CHILD_SCREEN_NONE);
	for (size_t si = 0; si < projectRef.GetScreenCount(); ++si)
	{
		const GuScreen* ps = projectRef.GetScreen(si);
		if (ps != NULL)
			AddComboOption(pChildScr, ps->GetName());
	}
	SetListOnlyProperty(pChildScr);
	pOther->AddSubItem(pChildScr);
	m_wndPropGrid.AddProperty(pOther);

	// Доступность строк по правилам группы (блокировка зафиксированным, имя,
	// текстовая геометрия, поля имён функций).
	ApplyMultiSelectionEnableRules(scr, indices);
}

// Синхронизировать числовую строку панели: одинаковое значение — число, разное — пусто.
void CGuPropertiesPane::SetIntRowValue(GuPropId id, BOOL same, int value)
{
	CMFCPropertyGridProperty* p = FindPropertyById(id);
	if (p == NULL)
		return;
	CString s;
	if (same)
		s.Format(_T("%d"), value);
	p->SetValue((_variant_t)s);
}

// Строки X/Y/Ш/В и области текста для группы после drag/стрелок/правки свойств.
void CGuPropertiesPane::SyncGridGeometryRowsMulti(const GuScreen* scr,
	const std::vector<int>& indices)
{
	std::vector<const GuElement*> elems;
	GuCollectSelectedElements(scr, indices, elems);
	if (elems.size() < 2)
		return;
	int v = 0;
	BOOL same = FALSE;
	same = GuCommonValue(elems, &GuElement::GetX, v);
	SetIntRowValue(PropPosX, same, v);
	same = GuCommonValue(elems, &GuElement::GetY, v);
	SetIntRowValue(PropPosY, same, v);
	same = GuCommonValue(elems, &GuElement::GetWidth, v);
	SetIntRowValue(PropPosW, same, v);
	same = GuCommonValue(elems, &GuElement::GetHeight, v);
	SetIntRowValue(PropPosH, same, v);
	SyncGridTextRectFieldsForSelection();
}

// Строки области текста для текущего выделения (одиночный элемент или группа).
void CGuPropertiesPane::SyncGridTextRectFieldsForSelection()
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL || !m_wndPropGrid.GetSafeHwnd())
		return;
	const std::vector<int>& indices = project.GetSelectedElementIndices();
	if (indices.size() <= 1)
	{
		const int sel = project.GetSelectedElementIndex();
		const GuElement* elem = (sel >= 0) ? scr->GetElement((size_t)sel) : NULL;
		if (elem != NULL)
			SyncGridTextRectFields(elem);
		return;
	}
	SyncGridTextRectFieldsMulti(scr, indices);
}

// Обновить X/Y/Ш/В области текста для группы: значения — общие/пустые,
// доступность — по «Весь элемент» и блокировке.
void CGuPropertiesPane::SyncGridTextRectFieldsMulti(const GuScreen* scr,
	const std::vector<int>& indices)
{
	std::vector<const GuElement*> elems;
	GuCollectSelectedElements(scr, indices, elems);
	if (elems.size() < 2)
		return;
	int v = 0;
	BOOL same = FALSE;
	same = GuCommonValue(elems, &GuElement::GetTextX, v);
	SetIntRowValue(PropTextX, same, v);
	same = GuCommonValue(elems, &GuElement::GetTextY, v);
	SetIntRowValue(PropTextY, same, v);
	same = GuCommonValue(elems, &GuElement::GetTextWidth, v);
	SetIntRowValue(PropTextW, same, v);
	same = GuCommonValue(elems, &GuElement::GetTextHeight, v);
	SetIntRowValue(PropTextH, same, v);
	ApplyMultiSelectionEnableRules(scr, indices);
}

// Поля имён пользовательских функций для текущего выделения (группа — общие
// значения или пустые; доступность — в ApplyMultiSelectionEnableRules).
void CGuPropertiesPane::SyncGridFuncCustomFieldsForSelection()
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL || !m_wndPropGrid.GetSafeHwnd())
		return;
	const std::vector<int>& indices = project.GetSelectedElementIndices();
	if (indices.size() <= 1)
	{
		const int sel = project.GetSelectedElementIndex();
		const GuElement* elem = (sel >= 0) ? scr->GetElement((size_t)sel) : NULL;
		if (elem != NULL)
			SyncGridFuncCustomFields(elem);
		return;
	}
	std::vector<const GuElement*> elems;
	GuCollectSelectedElements(scr, indices, elems);
	if (elems.size() < 2)
		return;

	// Таблица «строка → геттер имени»; тип возврата — const CString&.
	struct FuncRow
	{
		GuPropId id;
		const CString& (GuElement::*name)() const;
	};
	const FuncRow rows[] = {
		{ PropCustomCallPaint, &GuElement::GetCustomCallPaintName },
		{ PropCustomCallProcess, &GuElement::GetCustomCallProcessName },
		{ PropCustomCallPress, &GuElement::GetCustomCallPressName },
		{ PropCustomCallLongpress, &GuElement::GetCustomCallLongpressName },
	};
	for (int i = 0; i < (int)(sizeof(rows) / sizeof(rows[0])); ++i)
	{
		CMFCPropertyGridProperty* p = FindPropertyById(rows[i].id);
		if (p == NULL)
			continue;
		CString nameVal;
		const BOOL same = GuCommonValue(elems, rows[i].name, nameVal);
		p->SetValue((_variant_t)(same ? nameVal : CString()));
	}
	ApplyMultiSelectionEnableRules(scr, indices);
}

// Доступность строк панели для группы элементов: при любом зафиксированном
// редактируется только «Зафиксирован»; имя не редактируется никогда; текстовая
// геометрия недоступна при «Весь элемент» хотя бы у одного (или смешанном флаге);
// имена пользовательских функций — только когда у всех режим «Своя».
void CGuPropertiesPane::ApplyMultiSelectionEnableRules(const GuScreen* scr,
	const std::vector<int>& indices)
{
	if (scr == NULL || !m_wndPropGrid.GetSafeHwnd())
		return;
	std::vector<const GuElement*> elems;
	GuCollectSelectedElements(scr, indices, elems);
	if (elems.size() < 2)
		return;

	BOOL anyLocked = FALSE;
	BOOL anyFull = FALSE;
	for (size_t i = 0; i < indices.size(); ++i)
	{
		if (scr->GetElementDesignLocked((size_t)indices[i]))
			anyLocked = TRUE;
	}
	BOOL allPaintCustom = TRUE;
	BOOL allProcessCustom = TRUE;
	BOOL allPressCustom = TRUE;
	BOOL allLongpressCustom = TRUE;
	for (size_t i = 0; i < elems.size(); ++i)
	{
		if (elems[i]->GetTextFullElement())
			anyFull = TRUE;
		if (elems[i]->GetCallPaint() != GuElementFunc_Custom)
			allPaintCustom = FALSE;
		if (elems[i]->GetCallProcess() != GuElementFunc_Custom)
			allProcessCustom = FALSE;
		if (elems[i]->GetCallPress() != GuElementFunc_Custom)
			allPressCustom = FALSE;
		if (elems[i]->GetCallLongpress() != GuElementFunc_Custom)
			allLongpressCustom = FALSE;
	}

	const GuProject& project = GuGetProject();
	for (int i = 0; i < m_wndPropGrid.GetPropertyCount(); ++i)
	{
		ApplyMultiEnableRulesRecurse(m_wndPropGrid.GetProperty(i), project,
			anyLocked, anyFull, allPaintCustom, allProcessCustom,
			allPressCustom, allLongpressCustom);
	}
	RefreshGridLayout();
}

// Рекурсивно применить правила доступности к листовым строкам property grid.
void CGuPropertiesPane::ApplyMultiEnableRulesRecurse(CMFCPropertyGridProperty* pProp,
	const GuProject& project, BOOL anyLocked, BOOL anyFull,
	BOOL allPaintCustom, BOOL allProcessCustom,
	BOOL allPressCustom, BOOL allLongpressCustom)
{
	if (pProp == NULL)
		return;
	if (pProp->GetSubItemsCount() > 0)
	{
		for (int i = 0; i < pProp->GetSubItemsCount(); ++i)
			ApplyMultiEnableRulesRecurse(pProp->GetSubItem(i), project,
				anyLocked, anyFull, allPaintCustom, allProcessCustom,
				allPressCustom, allLongpressCustom);
		return;
	}
	const GuPropId id = (GuPropId)pProp->GetData();
	if (id == 0)
		return;

	BOOL enable = TRUE;
	if (anyLocked)
	{
		// Зафиксированный в группе блокирует всё, кроме самого флага «Зафиксирован».
		enable = (id == PropDesignLocked);
	}
	else
	{
		if (id == PropDesignElementName)
			enable = FALSE;
		if ((id == PropTextX || id == PropTextY || id == PropTextW || id == PropTextH)
			&& anyFull)
			enable = FALSE;
		if (id == PropCustomCallPaint && !allPaintCustom)
			enable = FALSE;
		if (id == PropCustomCallProcess && !allProcessCustom)
			enable = FALSE;
		if (id == PropCustomCallPress && !allPressCustom)
			enable = FALSE;
		if (id == PropCustomCallLongpress && !allLongpressCustom)
			enable = FALSE;
		if (id == PropFont && !project.IsFontSelectionEnabled())
			enable = FALSE;
	}
	pProp->Enable(enable);
}

// Записать RGB565 из свойства-цвета в поле GuTguiConfig.
static void ApplyConfigColorField(CMFCPropertyGridProperty* pProp, const COleVariant& var, UINT16& field)
{
	COLORREF cr = RGB(0, 0, 0);
	if (pProp->IsKindOf(RUNTIME_CLASS(CMFCPropertyGridColorProperty)))
		cr = ((CMFCPropertyGridColorProperty*)pProp)->GetColor();
	else
		cr = (COLORREF)VariantToInt(var, 0);
	const UINT32 rgb24 = ((UINT32)GetRValue(cr) << 16) | ((UINT32)GetGValue(cr) << 8) | (UINT32)GetBValue(cr);
	field = GuRgb565FromColor24(rgb24);
}

// Применить изменение поля GuTguiConfig (узел «Настройки GUI»).
BOOL CGuPropertiesPane::ApplyProjectConfigPropertyChange(
	CMFCPropertyGridProperty* pProp, GuProject& project)
{
	if (pProp == NULL)
		return FALSE;

	const GuPropId id = (GuPropId)pProp->GetData();
	GuTguiConfig& cfg = project.GetTguiConfig();
	const COleVariant var = pProp->GetValue();
	CString str = VariantToString(var);

	switch (id)
	{
	case PropCfgScrFont:
	case PropCfgBtnFont:
	case PropCfgMbTextFont:
	case PropCfgMbCaptFont:
	{
		if (!project.IsFontSelectionEnabled())
			return TRUE;
		GuFont font;
		if (project.ParseFontDisplayName(str, font))
		{
			if (id == PropCfgScrFont) cfg.m_scrFont = font;
			else if (id == PropCfgBtnFont) cfg.m_btnFont = font;
			else if (id == PropCfgMbTextFont) cfg.m_mbTextFont = font;
			else cfg.m_mbCaptFont = font;
			project.SetModified(TRUE);
		}
		return TRUE;
	}
	case PropCfgScrTextColor: ApplyConfigColorField(pProp, var, cfg.m_scrTextColor); break;
	case PropCfgScrBackColor: ApplyConfigColorField(pProp, var, cfg.m_scrBackColor); break;
	case PropCfgBtnTextEn: ApplyConfigColorField(pProp, var, cfg.m_btnTextColorEn); break;
	case PropCfgBtnTextPress: ApplyConfigColorField(pProp, var, cfg.m_btnTextColorPress); break;
	case PropCfgBtnTextDis: ApplyConfigColorField(pProp, var, cfg.m_btnTextColorDis); break;
	case PropCfgBtnTextAct: ApplyConfigColorField(pProp, var, cfg.m_btnTextColorAct); break;
	case PropCfgBtnBackEn: ApplyConfigColorField(pProp, var, cfg.m_btnBackColorEn); break;
	case PropCfgBtnBackPress: ApplyConfigColorField(pProp, var, cfg.m_btnBackColorPress); break;
	case PropCfgBtnBackDis: ApplyConfigColorField(pProp, var, cfg.m_btnBackColorDis); break;
	case PropCfgBtnBackAct: ApplyConfigColorField(pProp, var, cfg.m_btnBackColorAct); break;
	case PropCfgBtnBorderEn: ApplyConfigColorField(pProp, var, cfg.m_btnBorderColorEn); break;
	case PropCfgBtnBorderPress: ApplyConfigColorField(pProp, var, cfg.m_btnBorderColorPress); break;
	case PropCfgBtnBorderDis: ApplyConfigColorField(pProp, var, cfg.m_btnBorderColorDis); break;
	case PropCfgBtnBorderAct: ApplyConfigColorField(pProp, var, cfg.m_btnBorderColorAct); break;
	case PropCfgBtnCornerRadius:
	{
		int r = VariantToInt(var, (int)cfg.m_btnCornerRadius);
		if (r < 0)
			r = 0;
		cfg.m_btnCornerRadius = (UINT16)r;
		break;
	}
	case PropCfgBtnBorderWidth:
	{
		int w = VariantToInt(var, (int)cfg.m_btnBorderWidth);
		if (w < 0)
			w = 0;
		cfg.m_btnBorderWidth = (UINT16)w;
		break;
	}
	case PropCfgMbTextColor: ApplyConfigColorField(pProp, var, cfg.m_mbTextColor); break;
	case PropCfgMbBoxBackColor: ApplyConfigColorField(pProp, var, cfg.m_mbBoxBackColor); break;
	case PropCfgMbCaptTextColor: ApplyConfigColorField(pProp, var, cfg.m_mbCaptTextColor); break;
	case PropCfgMbCaptBackColor: ApplyConfigColorField(pProp, var, cfg.m_mbCaptBackColor); break;
	default:
		return FALSE;
	}

	project.SetModified(TRUE);
	return TRUE;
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
		// Модель приводит имя к политике C-идентификатора и уникализирует (P2.10):
		// показываем в поле фактически записанное значение.
		const CString applied = project.SetScreenName(activeIdx, str);
		if (applied.IsEmpty())
			return FALSE;
		if (applied != str)
		{
			CMFCPropertyGridProperty* pName = FindPropertyById(PropScreenName);
			if (pName != NULL)
				pName->SetValue((_variant_t)applied);
		}
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropScreenFont:
	{
		if (!project.IsFontSelectionEnabled())
			return TRUE;
		GuFont font;
		if (project.ParseFontDisplayName(str, font))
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
	{
		// Подпись «(нет)» разбирается в kGuImageNone, имя — в индекс таблицы IMAGE.
		UINT16 index = kGuImageNone;
		if (!project.ParseImageDisplayName(str, index))
			return FALSE;
		scr->SetBgImageIndex(index);
		project.SetModified(TRUE);
		// Инвариант фона: при наличии фон-картинки _callpaint закреплён за
		// generated-функцией _tgui_<Screen>ScreenPaint (как и при декоре).
		// Обновляем строку «Отрисовка» и поля имени без перестройки сетки.
		CMFCPropertyGridProperty* pPaint = FindPropertyById(PropScreenCallPaint);
		if (pPaint != NULL)
		{
			if (scr->RequiresGeneratedPaint())
			{
				pPaint->SetValue((_variant_t)GU_PROP_STR_FUNC_PAINT_DECOR);
				SetPropertyTreeEnabled(pPaint, FALSE);
			}
			else
			{
				pPaint->SetValue((_variant_t)GuScreenFuncKindDisplayName(scr->GetCallPaintKind()));
				SetPropertyTreeEnabled(pPaint, TRUE);
			}
		}
		SyncGridScreenFuncCustomFields(scr);
		return TRUE;
	}
	case PropScreenCallPaint:
	{
		// Фон/декор: режим закреплён за generated-функцией, поменять нельзя.
		if (scr->RequiresGeneratedPaint())
			return TRUE;
		GuScreenFuncKind kind;
		if (GuParseScreenFuncKindName(str, kind))
		{
			scr->SetCallPaintKind(kind);
			// «Своя» без имени — автоподстановка <имя экрана>_PaintFunc.
			// У фона/декора имя производное (_tgui_<Screen>ScreenPaint) и уже задано.
			if (kind == GuScreenFunc_Custom && !scr->RequiresGeneratedPaint()
				&& scr->GetCustomCallPaintName().IsEmpty())
			{
				scr->SetCustomCallPaintName(
					scr->MakeDefaultCustomFuncName(GuScreenSlot_Paint));
			}
			project.SetModified(TRUE);
			SyncGridScreenFuncCustomFields(scr);
		}
		return TRUE;
	}
	case PropScreenCallProcess:
	{
		GuScreenFuncKind kind;
		if (GuParseScreenFuncKindName(str, kind))
		{
			scr->SetCallProcessKind(kind);
			if (kind == GuScreenFunc_Custom && scr->GetCustomCallProcessName().IsEmpty())
			{
				scr->SetCustomCallProcessName(
					scr->MakeDefaultCustomFuncName(GuScreenSlot_Process));
			}
			project.SetModified(TRUE);
			SyncGridScreenFuncCustomFields(scr);
		}
		return TRUE;
	}
	case PropScreenCustomCallPaint:
		// Имя generated-функции производно от имени экрана и не редактируется.
		if (scr->RequiresGeneratedPaint())
			return TRUE;
		scr->SetCustomCallPaintName(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropScreenCustomCallProcess:
		scr->SetCustomCallProcessName(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropScreenPrevScreen:
	{
		str.Trim();
		if (str == GU_PROP_STR_CHILD_SCREEN_NONE)
			scr->SetPrevScreenName(_T(""));
		else
			scr->SetPrevScreenName(str);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropScreenDesignUnderlay:
		// Кэш подложек ключуется «индекс + ревизия таблицы ресурсов»: смена ссылки
		// сбрасывать кэш не требует (fixes.md P2.20, §7.4).
		{
			UINT16 index = kGuImageNone;
			if (!project.ParseUnderlayDisplayName(str, index))
				return FALSE;
			scr->SetDesignUnderlayIndex(index);
			project.SetModified(TRUE);
			return TRUE;
		}
	case PropScreenDesignUnderlayTransparency:
	{
		int t = VariantToInt(var, scr->GetDesignUnderlayTransparency());
		scr->SetDesignUnderlayTransparency(t);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropScreenDesignUnderlayDisabled:
	{
		BOOL off = FALSE;
		if (var.vt == VT_BOOL)
			off = (var.boolVal != VARIANT_FALSE);
		else
			off = (VariantToInt(var, 0) != 0);
		scr->SetDesignUnderlayDisabled(off);
		project.SetModified(TRUE);
		return TRUE;
	}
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
	if (project.IsProjectConfigSelected())
		return ApplyProjectConfigPropertyChange(pProp, project);

	// Выделен примитив фона — правка идёт в его ветку (свой набор полей).
	if (project.GetSelectionKind() == GuSelection_Primitive)
		return ApplyPrimitivePropertyChange(pProp, project);

	const int sel = project.GetSelectedElementIndex();
	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return FALSE;
	if (sel < 0)
		return ApplyScreenPropertyChange(pProp, scr, project);

	// Множественное выделение — отдельный путь: правка пишется во все элементы группы.
	const std::vector<int>& selected = project.GetSelectedElementIndices();
	if (selected.size() > 1)
		return ApplyMultiElementPropertyChange(pProp, scr, project, selected);

	GuElement* elem = scr->GetElement((size_t)sel);
	if (elem == NULL)
		return FALSE;

	if (scr->GetElementDesignLocked((size_t)sel) && !IsDesignGroupPropertyId(id))
		return FALSE;

	const COleVariant var = pProp->GetValue();
	CString str = VariantToString(var);

	// Текущая геометрия элемента: свойства X/Y/Ш/В правят её по одному полю.
	GuRect rc = elem->GetPosition();

	// Пределы координат внутри дисплея (включительно): 0..display-1.
	// Ограничение до записи в модель не даёт ошибочному вводу (например X = 10000)
	// испортить геометрию: иначе клэмпу пришлось бы «вытаскивать» элемент обратно.
	const int maxX = (project.GetDisplayWidth() > 0) ? (int)project.GetDisplayWidth() - 1 : 0;
	const int maxY = (project.GetDisplayHeight() > 0) ? (int)project.GetDisplayHeight() - 1 : 0;

	switch (id)
	{
	case PropPosX:
	{
		// Сдвиг по X: правую границу пересчитываем от ширины.
		const int w = elem->GetWidth();
		int x = VariantToInt(var, rc.left);
		// X — только 0..displayWidth-1 (значение за краем дисплея не принимаем).
		if (x < 0)
			x = 0;
		if (x > maxX)
			x = maxX;
		rc.left = (INT16)x;
		rc.right = (INT16)(x + w - 1);
		break;
	}
	case PropPosY:
	{
		const int h = elem->GetHeight();
		int y = VariantToInt(var, rc.top);
		// Y — только 0..displayHeight-1.
		if (y < 0)
			y = 0;
		if (y > maxY)
			y = maxY;
		rc.top = (INT16)y;
		rc.bottom = (INT16)(y + h - 1);
		break;
	}
	case PropPosW:
	{
		int w = VariantToInt(var, elem->GetWidth());
		// Ширина не меньше 1 px и не больше остатка дисплея справа от текущего X
		// (иначе клэмп сдвинул бы элемент влево, «потеряв» введённое значение).
		int maxW = maxX + 1 - (int)rc.left;
		if (maxW > maxX + 1)
			maxW = maxX + 1;
		if (w < 1)
			w = 1;
		if (w > maxW)
			w = maxW;
		rc.right = (INT16)((int)rc.left + w - 1);
		break;
	}
	case PropPosH:
	{
		int h = VariantToInt(var, elem->GetHeight());
		// Высота не меньше 1 px и не больше остатка дисплея снизу от текущего Y.
		int maxH = maxY + 1 - (int)rc.top;
		if (maxH > maxY + 1)
			maxH = maxY + 1;
		if (h < 1)
			h = 1;
		if (h > maxH)
			h = maxH;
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
		{
			CMFCPropertyGridProperty* pName = FindPropertyById(PropDesignElementName);
			if (pName != NULL)
				pName->SetValue((_variant_t)applied);
		}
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
		SyncGridAfterDesignLockChange(on);
		return TRUE;
	}
	case PropTextUtf8:
	{
		// P2.18: поле длины строки в .guip — UINT16 (байт UTF-8). Проверяем при вводе,
		// а не только при сохранении, чтобы пользователь сразу узнал, что текст сократить.
		if (!CheckPropertyUtf8Length(str, GU_PROP_STR_TEXT,
				scr->GetName(), elem->GetElementName()))
		{
			// Отклонённое значение возвращаем к тому, что уже лежит в модели.
			pProp->SetValue((_variant_t)elem->GetTextUtf8());
			return FALSE;
		}
		// Текст в UTF-16; в файл/на МК уйдёт как UTF-8.
		elem->SetTextUtf8(str);
		project.SetModified(TRUE);
		return TRUE;
	}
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
		SyncGridTextRectFields(elem);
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
		if (!project.IsFontSelectionEnabled())
			return TRUE;
		GuFont font;
		if (project.ParseFontDisplayName(str, font))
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
	case PropRepaintOnPress:
	{
		// Как у остальных чекбоксов панели: флаг приходит VT_BOOL либо "0"/"1".
		bool on = false;
		if (var.vt == VT_BOOL)
			on = (var.boolVal != VARIANT_FALSE);
		else
			on = (VariantToInt(var, 0) != 0);
		elem->SetRepaintOnPress(on ? TRUE : FALSE);
		project.SetModified(TRUE);
		// Вид элемента на холсте зависит от флага: если включён предпросмотр
		// «Pressed», меняются цвета — полагаемся на общую перерисовку после правки.
		return TRUE;
	}
	case PropChildScreen:
	{
		if (str == GU_PROP_STR_CHILD_SCREEN_NONE)
			elem->SetChildScreenName(_T(""));
		else
		{
			BOOL found = FALSE;
			for (size_t si = 0; si < project.GetScreenCount(); ++si)
			{
				const GuScreen* ps = project.GetScreen(si);
				if (ps != NULL && ps->GetName() == str)
				{
					found = TRUE;
					break;
				}
			}
			if (found)
				elem->SetChildScreenName(str);
			else
				return FALSE;
		}
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropCornerRadius:
	{
		int r = VariantToInt(var, (int)elem->GetCornerRadius());
		if (r < 0)
			r = 0;
		elem->SetCornerRadius((UINT16)r);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropBorderWidth:
	{
		int w = VariantToInt(var, (int)elem->GetBorderWidth());
		if (w < 0)
			w = 0;
		elem->SetBorderWidth((UINT16)w);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropCallPaint:
	{
		GuElementFuncKind kind;
		if (GuParseElementFuncKindName(str, FALSE, kind))
		{
			elem->SetCallPaint(kind);
			// «Своя» без имени: подставляем <имя>_PaintFunc. Уже заданное имя
			// не меняем — пользователь мог назвать функцию по-своему.
			if (kind == GuElementFunc_Custom && elem->GetCustomCallPaintName().IsEmpty())
				elem->SetCustomCallPaintName(elem->MakeDefaultCustomFuncName(GuElementSlot_Paint));
			project.SetModified(TRUE);
			SyncGridFuncCustomFields(elem);
		}
		return TRUE;
	}
	case PropCallProcess:
	{
		GuElementFuncKind kind;
		if (GuParseElementFuncKindName(str, FALSE, kind))
		{
			elem->SetCallProcess(kind);
			if (kind == GuElementFunc_Custom && elem->GetCustomCallProcessName().IsEmpty())
				elem->SetCustomCallProcessName(elem->MakeDefaultCustomFuncName(GuElementSlot_Process));
			project.SetModified(TRUE);
			SyncGridFuncCustomFields(elem);
		}
		return TRUE;
	}
	case PropCallPress:
	{
		GuElementFuncKind kind;
		if (GuParseElementFuncKindName(str, TRUE, kind))
		{
			elem->SetCallPress(kind);
			if (kind == GuElementFunc_Custom && elem->GetCustomCallPressName().IsEmpty())
				elem->SetCustomCallPressName(elem->MakeDefaultCustomFuncName(GuElementSlot_Press));
			project.SetModified(TRUE);
			SyncGridFuncCustomFields(elem);
		}
		return TRUE;
	}
	case PropCallLongpress:
	{
		GuElementFuncKind kind;
		if (GuParseElementFuncKindName(str, TRUE, kind))
		{
			elem->SetCallLongpress(kind);
			if (kind == GuElementFunc_Custom && elem->GetCustomCallLongpressName().IsEmpty())
				elem->SetCustomCallLongpressName(elem->MakeDefaultCustomFuncName(GuElementSlot_Longpress));
			project.SetModified(TRUE);
			SyncGridFuncCustomFields(elem);
		}
		return TRUE;
	}
	case PropCustomCallPaint:
		elem->SetCustomCallPaintName(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropCustomCallProcess:
		elem->SetCustomCallProcessName(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropCustomCallPress:
		elem->SetCustomCallPressName(str);
		project.SetModified(TRUE);
		return TRUE;
	case PropCustomCallLongpress:
		elem->SetCustomCallLongpressName(str);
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
	case PropBorderColorEn:
	case PropBorderColorPress:
	case PropBorderColorDis:
	case PropBorderColorAct:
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
		case PropBorderColorEn: elem->SetBorderColorEn(rgb565); break;
		case PropBorderColorPress: elem->SetBorderColorPress(rgb565); break;
		case PropBorderColorDis: elem->SetBorderColorDis(rgb565); break;
		case PropBorderColorAct: elem->SetBorderColorAct(rgb565); break;
		default: break;
		}
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropBgImageEn:
	case PropBgImagePress:
	case PropBgImageDis:
	case PropBgImageAct:
	{
		// Подпись «(нет)» → kGuImageNone; иначе — индекс таблицы IMAGE (.guip v17).
		UINT16 index = kGuImageNone;
		if (!project.ParseImageDisplayName(str, index))
			return FALSE;
		if (id == PropBgImageEn) elem->SetBgImageEnIndex(index);
		else if (id == PropBgImagePress) elem->SetBgImagePressIndex(index);
		else if (id == PropBgImageDis) elem->SetBgImageDisIndex(index);
		else elem->SetBgImageActIndex(index);
		project.SetModified(TRUE);
		return TRUE;
	}
	default:
		return FALSE;
	}

	// Сюда попадают только свойства геометрии: клэмп внутри нормализует
	// (left <= right) и сдвигает элемент в дисплей, сохраняя размер.
	if (id >= PropPosX && id <= PropPosH)
	{
		GuRectClampToDisplay(rc, project.GetDisplayWidth(), project.GetDisplayHeight());
		elem->SetPosition(rc);
		// Клэмп мог подправить введённые числа (и привязка «съела» размер) —
		// возвращаем в панель фактические значения и пересчитываем область текста.
		SyncGridGeometryFromElement();
	}

	project.SetModified(TRUE);
	return TRUE;
}

// Применить изменение свойства к группе выделенных элементов (множественное
// выделение). Новое значение записывается во все элементы; правила:
//   * если среди элементов есть зафиксированный — правится только «Зафиксирован»;
//   * имя элемента в группе не редактируется (возврат FALSE);
//   * пустое значение у числового/списочного свойства означает «смешанное и не
//     изменено» — модель не трогаем (возврат TRUE без изменений);
//   * геометрия применяется абсолютным значением к каждому элементу с его
//     собственным клэмпом внутри дисплея; после — строки синхронизируются.
BOOL CGuPropertiesPane::ApplyMultiElementPropertyChange(CMFCPropertyGridProperty* pProp,
	GuScreen* scr, GuProject& project, const std::vector<int>& indices)
{
	if (pProp == NULL || scr == NULL || indices.size() < 2)
		return FALSE;
	const GuPropId id = (GuPropId)pProp->GetData();
	if (id == 0 || id == PropDesignElementName)
		return FALSE;

	// Проверка индексов и фиксации: при любом зафиксированном правится только
	// сам флаг «Зафиксирован» (как в контекстном меню группы).
	std::vector<GuElement*> elems;
	elems.reserve(indices.size());
	BOOL anyLocked = FALSE;
	for (size_t k = 0; k < indices.size(); ++k)
	{
		const size_t idx = (size_t)indices[k];
		GuElement* e = scr->GetElement(idx);
		if (e == NULL)
			return FALSE;
		if (scr->GetElementDesignLocked(idx))
			anyLocked = TRUE;
		elems.push_back(e);
	}
	if (anyLocked && id != PropDesignLocked)
		return FALSE;

	const COleVariant var = pProp->GetValue();
	const CString str = VariantToString(var);
	const int maxX = (project.GetDisplayWidth() > 0) ? (int)project.GetDisplayWidth() - 1 : 0;
	const int maxY = (project.GetDisplayHeight() > 0) ? (int)project.GetDisplayHeight() - 1 : 0;

	switch (id)
	{
	case PropPosX:
	{
		if (str.IsEmpty())
			return TRUE;
		for (size_t k = 0; k < elems.size(); ++k)
		{
			GuRect rc = elems[k]->GetPosition();
			const int w = elems[k]->GetWidth();
			int x = VariantToInt(var, rc.left);
			if (x < 0) x = 0;
			if (x > maxX) x = maxX;
			rc.left = (INT16)x;
			rc.right = (INT16)(x + w - 1);
			GuRectClampToDisplay(rc, project.GetDisplayWidth(), project.GetDisplayHeight());
			elems[k]->SetPosition(rc);
		}
		project.SetModified(TRUE);
		SyncGridGeometryFromElement();
		return TRUE;
	}
	case PropPosY:
	{
		if (str.IsEmpty())
			return TRUE;
		for (size_t k = 0; k < elems.size(); ++k)
		{
			GuRect rc = elems[k]->GetPosition();
			const int h = elems[k]->GetHeight();
			int y = VariantToInt(var, rc.top);
			if (y < 0) y = 0;
			if (y > maxY) y = maxY;
			rc.top = (INT16)y;
			rc.bottom = (INT16)(y + h - 1);
			GuRectClampToDisplay(rc, project.GetDisplayWidth(), project.GetDisplayHeight());
			elems[k]->SetPosition(rc);
		}
		project.SetModified(TRUE);
		SyncGridGeometryFromElement();
		return TRUE;
	}
	case PropPosW:
	{
		if (str.IsEmpty())
			return TRUE;
		for (size_t k = 0; k < elems.size(); ++k)
		{
			GuRect rc = elems[k]->GetPosition();
			int w = VariantToInt(var, elems[k]->GetWidth());
			int maxW = maxX + 1 - (int)rc.left;
			if (maxW > maxX + 1)
				maxW = maxX + 1;
			if (w < 1) w = 1;
			if (w > maxW) w = maxW;
			rc.right = (INT16)((int)rc.left + w - 1);
			elems[k]->SetPosition(rc);
		}
		project.SetModified(TRUE);
		SyncGridGeometryFromElement();
		return TRUE;
	}
	case PropPosH:
	{
		if (str.IsEmpty())
			return TRUE;
		for (size_t k = 0; k < elems.size(); ++k)
		{
			GuRect rc = elems[k]->GetPosition();
			int h = VariantToInt(var, elems[k]->GetHeight());
			int maxH = maxY + 1 - (int)rc.top;
			if (maxH > maxY + 1)
				maxH = maxY + 1;
			if (h < 1) h = 1;
			if (h > maxH) h = maxH;
			rc.bottom = (INT16)((int)rc.top + h - 1);
			elems[k]->SetPosition(rc);
		}
		project.SetModified(TRUE);
		SyncGridGeometryFromElement();
		return TRUE;
	}
	case PropDesignPreviewState:
	{
		GuVisualState vs;
		if (str.IsEmpty() || !GuParseVisualStateName(str, vs))
			return TRUE;
		for (size_t k = 0; k < indices.size(); ++k)
			scr->SetElementDesignPreviewState((size_t)indices[k], vs);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropDesignLocked:
	{
		BOOL on = FALSE;
		if (!VariantToBool(var, on))
			return TRUE;
		for (size_t k = 0; k < indices.size(); ++k)
			scr->SetElementDesignLocked((size_t)indices[k], on);
		project.SetModified(TRUE);
		// Смена фиксации могла заблокировать/разблокировать все строки группы.
		ApplyMultiSelectionEnableRules(scr, indices);
		return TRUE;
	}
	case PropTextUtf8:
	{
		if (!CheckPropertyUtf8Length(str, GU_PROP_STR_TEXT, scr->GetName(),
				_T("выбранные элементы")))
		{
			// Отклонённое значение возвращаем к общему/пустому виду по модели.
			CString oldText;
			BOOL sameOld = TRUE;
			if (!elems.empty())
			{
				oldText = elems[0]->GetTextUtf8();
				for (size_t k = 1; k < elems.size(); ++k)
				{
					if (elems[k]->GetTextUtf8() != oldText)
					{
						sameOld = FALSE;
						break;
					}
				}
			}
			pProp->SetValue((_variant_t)(sameOld ? oldText : CString()));
			return FALSE;
		}
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetTextUtf8(str);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropTextFullElement:
	{
		BOOL on = FALSE;
		if (!VariantToBool(var, on))
			return TRUE;
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetTextFullElement(on);
		project.SetModified(TRUE);
		// Доступность/значения текстовой геометрии зависят от флага «Весь элемент».
		SyncGridTextRectFieldsForSelection();
		return TRUE;
	}
	case PropTextX:
	case PropTextY:
	case PropTextW:
	case PropTextH:
	{
		if (str.IsEmpty())
			return TRUE;
		for (size_t k = 0; k < elems.size(); ++k)
		{
			if (id == PropTextX)
				elems[k]->SetTextX(VariantToInt(var, elems[k]->GetTextX()));
			else if (id == PropTextY)
				elems[k]->SetTextY(VariantToInt(var, elems[k]->GetTextY()));
			else if (id == PropTextW)
				elems[k]->SetTextWidth(VariantToInt(var, elems[k]->GetTextWidth()));
			else
				elems[k]->SetTextHeight(VariantToInt(var, elems[k]->GetTextHeight()));
		}
		project.SetModified(TRUE);
		SyncGridTextRectFieldsForSelection();
		return TRUE;
	}
	case PropFont:
	{
		if (!project.IsFontSelectionEnabled())
			return TRUE;
		GuFont font;
		if (!str.IsEmpty() && project.ParseFontDisplayName(str, font))
		{
			for (size_t k = 0; k < elems.size(); ++k)
				elems[k]->SetFont(font);
			project.SetModified(TRUE);
		}
		return TRUE;
	}
	case PropBgPaint:
	{
		if (str.IsEmpty())
			return TRUE;
		GuBgPaint mode = GuBgPaint_None;
		if (str == _T("Screen")) mode = GuBgPaint_Screen;
		else if (str == _T("Fill")) mode = GuBgPaint_Fill;
		else if (str == _T("Image")) mode = GuBgPaint_Image;
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetBgPaint(mode);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropAlignH:
	{
		if (str.IsEmpty())
			return TRUE;
		GuTextAlignH align = GuAlignH_Left;
		if (str == _T("Center")) align = GuAlignH_Center;
		else if (str == _T("Right")) align = GuAlignH_Right;
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetTextAlignH(align);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropAlignV:
	{
		if (str.IsEmpty())
			return TRUE;
		GuTextAlignV align = GuAlignV_Top;
		if (str == _T("Center")) align = GuAlignV_Center;
		else if (str == _T("Bottom")) align = GuAlignV_Bottom;
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetTextAlignV(align);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropButtonId:
	{
		if (str.IsEmpty())
			return TRUE;
		const int value = VariantToInt(var, 0);
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetButtonId((UINT8)value);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropGroupId:
	{
		if (str.IsEmpty())
			return TRUE;
		const int value = VariantToInt(var, 0);
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetGroupId((INT8)value);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropRepaintOnPress:
	{
		BOOL on = FALSE;
		if (!VariantToBool(var, on))
			return TRUE;
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetRepaintOnPress(on);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropChildScreen:
	{
		if (str.IsEmpty())
			return TRUE;
		if (str == GU_PROP_STR_CHILD_SCREEN_NONE)
		{
			for (size_t k = 0; k < elems.size(); ++k)
				elems[k]->SetChildScreenName(_T(""));
			project.SetModified(TRUE);
			return TRUE;
		}
		BOOL found = FALSE;
		for (size_t si = 0; si < project.GetScreenCount(); ++si)
		{
			const GuScreen* ps = project.GetScreen(si);
			if (ps != NULL && ps->GetName() == str)
			{
				found = TRUE;
				break;
			}
		}
		if (!found)
			return FALSE;
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetChildScreenName(str);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropCornerRadius:
	{
		if (str.IsEmpty())
			return TRUE;
		int r = VariantToInt(var, 0);
		if (r < 0) r = 0;
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetCornerRadius((UINT16)r);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropBorderWidth:
	{
		if (str.IsEmpty())
			return TRUE;
		int w = VariantToInt(var, 0);
		if (w < 0) w = 0;
		for (size_t k = 0; k < elems.size(); ++k)
			elems[k]->SetBorderWidth((UINT16)w);
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropCallPaint:
	case PropCallProcess:
	case PropCallPress:
	case PropCallLongpress:
	{
		if (str.IsEmpty())
			return TRUE;
		const BOOL withNavigation = (id == PropCallPress || id == PropCallLongpress);
		GuElementFuncKind kind;
		if (!GuParseElementFuncKindName(str, withNavigation, kind))
			return TRUE;
		for (size_t k = 0; k < elems.size(); ++k)
		{
			GuElement* e = elems[k];
			if (id == PropCallPaint)
			{
				e->SetCallPaint(kind);
				if (kind == GuElementFunc_Custom && e->GetCustomCallPaintName().IsEmpty())
					e->SetCustomCallPaintName(e->MakeDefaultCustomFuncName(GuElementSlot_Paint));
			}
			else if (id == PropCallProcess)
			{
				e->SetCallProcess(kind);
				if (kind == GuElementFunc_Custom && e->GetCustomCallProcessName().IsEmpty())
					e->SetCustomCallProcessName(e->MakeDefaultCustomFuncName(GuElementSlot_Process));
			}
			else if (id == PropCallPress)
			{
				e->SetCallPress(kind);
				if (kind == GuElementFunc_Custom && e->GetCustomCallPressName().IsEmpty())
					e->SetCustomCallPressName(e->MakeDefaultCustomFuncName(GuElementSlot_Press));
			}
			else
			{
				e->SetCallLongpress(kind);
				if (kind == GuElementFunc_Custom && e->GetCustomCallLongpressName().IsEmpty())
					e->SetCustomCallLongpressName(e->MakeDefaultCustomFuncName(GuElementSlot_Longpress));
			}
		}
		project.SetModified(TRUE);
		SyncGridFuncCustomFieldsForSelection();
		return TRUE;
	}
	case PropCustomCallPaint:
	case PropCustomCallProcess:
	case PropCustomCallPress:
	case PropCustomCallLongpress:
	{
		for (size_t k = 0; k < elems.size(); ++k)
		{
			if (id == PropCustomCallPaint)
				elems[k]->SetCustomCallPaintName(str);
			else if (id == PropCustomCallProcess)
				elems[k]->SetCustomCallProcessName(str);
			else if (id == PropCustomCallPress)
				elems[k]->SetCustomCallPressName(str);
			else
				elems[k]->SetCustomCallLongpressName(str);
		}
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropTextColorEn:
	case PropTextColorPress:
	case PropTextColorDis:
	case PropTextColorAct:
	case PropBackColorEn:
	case PropBackColorPress:
	case PropBackColorDis:
	case PropBackColorAct:
	case PropBorderColorEn:
	case PropBorderColorPress:
	case PropBorderColorDis:
	case PropBorderColorAct:
	{
		COLORREF cr = RGB(0, 0, 0);
		if (pProp->IsKindOf(RUNTIME_CLASS(CMFCPropertyGridColorProperty)))
			cr = ((CMFCPropertyGridColorProperty*)pProp)->GetColor();
		else
			cr = (COLORREF)VariantToInt(var, 0);
		const UINT32 rgb24 = ((UINT32)GetRValue(cr) << 16) | ((UINT32)GetGValue(cr) << 8) | (UINT32)GetBValue(cr);
		const UINT16 rgb565 = GuRgb565FromColor24(rgb24);
		for (size_t k = 0; k < elems.size(); ++k)
		{
			GuElement* e = elems[k];
			switch (id)
			{
			case PropTextColorEn: e->SetTextColorEn(rgb565); break;
			case PropTextColorPress: e->SetTextColorPress(rgb565); break;
			case PropTextColorDis: e->SetTextColorDis(rgb565); break;
			case PropTextColorAct: e->SetTextColorAct(rgb565); break;
			case PropBackColorEn: e->SetBackColorEn(rgb565); break;
			case PropBackColorPress: e->SetBackColorPress(rgb565); break;
			case PropBackColorDis: e->SetBackColorDis(rgb565); break;
			case PropBackColorAct: e->SetBackColorAct(rgb565); break;
			case PropBorderColorEn: e->SetBorderColorEn(rgb565); break;
			case PropBorderColorPress: e->SetBorderColorPress(rgb565); break;
			case PropBorderColorDis: e->SetBorderColorDis(rgb565); break;
			case PropBorderColorAct: e->SetBorderColorAct(rgb565); break;
			default: break;
			}
		}
		project.SetModified(TRUE);
		return TRUE;
	}
	case PropBgImageEn:
	case PropBgImagePress:
	case PropBgImageDis:
	case PropBgImageAct:
	{
		if (str.IsEmpty())
			return TRUE;
		UINT16 index = kGuImageNone;
		if (!project.ParseImageDisplayName(str, index))
			return FALSE;
		for (size_t k = 0; k < elems.size(); ++k)
		{
			GuElement* e = elems[k];
			if (id == PropBgImageEn) e->SetBgImageEnIndex(index);
			else if (id == PropBgImagePress) e->SetBgImagePressIndex(index);
			else if (id == PropBgImageDis) e->SetBgImageDisIndex(index);
			else e->SetBgImageActIndex(index);
		}
		project.SetModified(TRUE);
		return TRUE;
	}
	default:
		return FALSE;
	}
}

// --- Примитивы фона (.guip v18, plan.md §7.3) ---

// Построить свойства выделенного примитива фона активного экрана.
// scr — активный экран (примитивы принадлежат только ему); primitiveIndex —
// индекс в GuScreen::m_primitives (0..GetPrimitiveCount()-1).
//
// Набор строк НЕ универсальный: у прямоугольника это углы и ширина/высота,
// у круга — центр и радиус, у линии — два конца. Единая таблица показывала бы
// поля, которые ни на что не влияют (правка «X2» у круга молча терялась),
// поэтому вид выбирает свою группу «Геометрия» и свой набор стиля.
// Вид примитива — только для справки: строка нередактируемая (§5.7).
void CGuPropertiesPane::RebuildPrimitiveGrid(const GuScreen* scr, size_t primitiveIndex)
{
	const GuPrimitive* prim = (scr != NULL) ? scr->GetPrimitive(primitiveIndex) : NULL;
	if (prim == NULL)
		return;

	// --- Группа «Примитив»: вид (read only) и фиксация ---
	CMFCPropertyGridProperty* pPrim = new CMFCPropertyGridProperty(GU_PROP_STR_PRIM_GROUP);
	CMFCPropertyGridProperty* pKind = new CMFCPropertyGridProperty(
		GU_PROP_STR_PRIM_KIND,
		(_variant_t)GuPrimitiveKindDisplayName((GuPrimitiveKind)prim->kind),
		GU_PROP_STR_PRIM_KIND_DESC);
	pKind->SetData((DWORD_PTR)PropPrimKind);
	// AllowEdit(FALSE) убирает выпадающий список/поле ввода, Enable(FALSE) —
	// серый цвет строки: пользователь видит значение, но не может его изменить.
	pKind->AllowEdit(FALSE);
	pKind->Enable(FALSE);
	pPrim->AddSubItem(pKind);
	// Изображение выбирается из таблицы IMAGE проекта — тем же списком, что
	// фон элемента («(нет)» + имена импортированных картинок).
	if (prim->kind == GuPrim_Image)
	{
		pPrim->AddSubItem(CreateImageListProperty(
			GU_PROP_STR_PRIM_IMAGE,
			prim->imageIndex,
			PropPrimImage,
			GuGetProject(),
			FALSE));
	}
	pPrim->AddSubItem(NewListProperty(
		GU_PROP_STR_DESIGN_LOCKED,
		VariantFromBool(prim->IsLocked()),
		GU_PROP_STR_DESIGN_LOCKED_DESC,
		PropPrimLocked));
	m_wndPropGrid.AddProperty(pPrim);

	// --- Геометрия: свой набор строк на каждый вид ---
	// Границы включительные (как TG_RECT), поэтому ширина = x2 - x1 + 1.
	CMFCPropertyGridProperty* pGeom = new CMFCPropertyGridProperty(GU_PROP_STR_PRIM_GEOMETRY);
	if (prim->kind == GuPrim_Circle)
	{
		// Центр (x1, y1) + radius; x2/y2 в модели не используются.
		pGeom->AddSubItem(AddIntProp(GU_PROP_STR_PRIM_CENTER_X, (int)prim->x1, PropPrimX));
		pGeom->AddSubItem(AddIntProp(GU_PROP_STR_PRIM_CENTER_Y, (int)prim->y1, PropPrimY));
		pGeom->AddSubItem(AddIntProp(GU_PROP_STR_PRIM_RADIUS, (int)prim->radius, PropPrimRadius));
	}
	else if (prim->kind == GuPrim_Line)
	{
		// Оба конца хранятся как есть: наклон и порядок точек произвольные.
		pGeom->AddSubItem(AddIntProp(GU_PROP_STR_PRIM_POINT_X1, (int)prim->x1, PropPrimLineX1));
		pGeom->AddSubItem(AddIntProp(GU_PROP_STR_PRIM_POINT_Y1, (int)prim->y1, PropPrimLineY1));
		pGeom->AddSubItem(AddIntProp(GU_PROP_STR_PRIM_POINT_X2, (int)prim->x2, PropPrimLineX2));
		pGeom->AddSubItem(AddIntProp(GU_PROP_STR_PRIM_POINT_Y2, (int)prim->y2, PropPrimLineY2));
	}
	else
	{
		// Rect/Text/Image: левый верхний угол + размер (правая/нижняя границы
		// производные). У изображения С КАРТИНКОЙ ширина и высота — свойство
		// картинки, поэтому строки только для чтения (серые, без ввода).
		// Изображение без картинки — заглушка произвольного размера: размер
		// редактируется как у обычного примитива.
		const GuRect bounds = prim->GetBoundsRect();
		pGeom->AddSubItem(AddIntProp(_T("X"), (int)prim->x1, PropPrimX));
		pGeom->AddSubItem(AddIntProp(_T("Y"), (int)prim->y1, PropPrimY));
		CMFCPropertyGridProperty* pWidth = AddIntProp(
			GU_PROP_STR_WIDTH, bounds.Width() + 1, PropPrimW);
		CMFCPropertyGridProperty* pHeight = AddIntProp(
			GU_PROP_STR_HEIGHT, bounds.Height() + 1, PropPrimH);
		if (prim->kind == GuPrim_Image && !GuImageIsNone(prim->imageIndex))
		{
			pWidth->AllowEdit(FALSE);
			pWidth->Enable(FALSE);
			pHeight->AllowEdit(FALSE);
			pHeight->Enable(FALSE);
		}
		pGeom->AddSubItem(pWidth);
		pGeom->AddSubItem(pHeight);
	}
	m_wndPropGrid.AddProperty(pGeom);

	// У изображения нет ни текста, ни стиля заливки/контура: его вид целиком
	// определяется картинкой, поэтому после геометрии строк больше нет.
	if (prim->kind == GuPrim_Image)
		return;

	// --- Текст: надпись, шрифт, выравнивание, цвета ---
	// У текста нет ни фигуры, ни стиля заливки/контура: это регион с надписью.
	// Поэтому вместо группы «Стиль» показывается группа «Текст», а цвета
	// называются по предмету (текст/фон). colorBorder/colorFill переиспользуются
	// как цвет надписи и цвет фона — см. GuPrimitive.h.
	if (prim->kind == GuPrim_Text)
	{
		CMFCPropertyGridProperty* pText = new CMFCPropertyGridProperty(GU_PROP_STR_TEXT_POSITION);
		CMFCPropertyGridProperty* pTextValue = new CMFCPropertyGridProperty(
			GU_PROP_STR_TEXT,
			(_variant_t)prim->text,
			GU_PROP_STR_TEXT_DESC);
		pTextValue->SetData((DWORD_PTR)PropPrimText);
		pText->AddSubItem(pTextValue);

		pText->AddSubItem(CreateFontListProperty(
			GU_PROP_STR_FONT, prim->font, PropPrimFont, GuGetProject()));

		// Те же строки Left/Center/Right и Top/Center/Bottom, что у элемента:
		// значения совпадают с HTA_*/VTA_* прошивки, поэтому parsed-код общий.
		static const LPCTSTR kAlignH[] = { _T("Left"), _T("Center"), _T("Right") };
		static const LPCTSTR kAlignV[] = { _T("Top"), _T("Center"), _T("Bottom") };
		CMFCPropertyGridProperty* pAh = NewListProperty(
			GU_PROP_STR_ALIGN_H, (_variant_t)kAlignH[prim->alignH], _T(""), PropPrimAlignH);
		for (int i = 0; i < 3; ++i)
			AddComboOption(pAh, kAlignH[i]);
		SetListOnlyProperty(pAh);
		pText->AddSubItem(pAh);

		CMFCPropertyGridProperty* pAv = NewListProperty(
			GU_PROP_STR_ALIGN_V, (_variant_t)kAlignV[prim->alignV], _T(""), PropPrimAlignV);
		for (int i = 0; i < 3; ++i)
			AddComboOption(pAv, kAlignV[i]);
		SetListOnlyProperty(pAv);
		pText->AddSubItem(pAv);

		pText->AddSubItem(AddColorProp(
			GU_PROP_STR_PRIM_TEXT_COLOR, prim->colorBorder, PropPrimBorderColor));
		pText->AddSubItem(AddColorProp(
			GU_PROP_STR_PRIM_BACK_COLOR, prim->colorFill, PropPrimFillColor));
		m_wndPropGrid.AddProperty(pText);
		return;
	}

	// --- Стиль ---
	// У линии нет ни заливки, ни «контура»: она состоит из одной линии, поэтому
	// у неё только предметные строки «Цвет» и «Толщина» (без флага Border — он
	// у линии всегда включён в модели и переключать его пользователю незачем).
	CMFCPropertyGridProperty* pStyle = new CMFCPropertyGridProperty(GU_PROP_STR_PRIM_STYLE);
	const BOOL isLine = (prim->kind == GuPrim_Line);
	if (!isLine)
	{
		pStyle->AddSubItem(NewListProperty(
			GU_PROP_STR_PRIM_FILL_ON,
			VariantFromBool((prim->style & GuPrimStyle_Fill) != 0),
			_T(""),
			PropPrimFillOn));
		// Снять оба флага нельзя: style == 0 — примитив ничего не рисует, и загрузка
		// .guip отбросила бы запись (GuPrimitiveValidateAndClamp). Отказ — в Apply.
		pStyle->AddSubItem(NewListProperty(
			GU_PROP_STR_PRIM_BORDER_ON,
			VariantFromBool((prim->style & GuPrimStyle_Border) != 0),
			_T(""),
			PropPrimBorderOn));
		pStyle->AddSubItem(AddColorProp(
			GU_PROP_STR_PRIM_FILL_COLOR, prim->colorFill, PropPrimFillColor));
		pStyle->AddSubItem(AddColorProp(
			GU_PROP_STR_PRIM_BORDER_COLOR, prim->colorBorder, PropPrimBorderColor));
		pStyle->AddSubItem(AddIntProp(
			GU_PROP_STR_PRIM_BORDER_WIDTH, (int)prim->borderWidth, PropPrimBorderWidth));
	}
	else
	{
		pStyle->AddSubItem(AddColorProp(
			GU_PROP_STR_PRIM_LINE_COLOR, prim->colorBorder, PropPrimBorderColor));
		pStyle->AddSubItem(AddIntProp(
			GU_PROP_STR_PRIM_LINE_WIDTH, (int)prim->borderWidth, PropPrimBorderWidth));
	}
	// Скругление — свойство формы прямоугольника, а не отдельный вид (§5.7).
	if (prim->kind == GuPrim_Rect)
	{
		pStyle->AddSubItem(AddIntProp(
			GU_PROP_STR_CORNER_RADIUS, (int)prim->radius, PropPrimCornerRadius));
	}
	m_wndPropGrid.AddProperty(pStyle);
}

// Переписать строку числового свойства примитива фактическим значением из
// модели. Нужно потому, что клэмп/нормализация (GuPrimitiveValidateAndClamp)
// может подрезать введённое число — панель обязана показывать то, что реально
// нарисовано, иначе пользователь видит значение, которого нет в модели.
//
// pProp — свойство панели, id — его GuPropId. Возвращает TRUE, если значение
// записано; FALSE — поле не числовое (флаг/цвет), нет выделенного примитива
// или свойство уже удалено.
BOOL CGuPropertiesPane::SyncPrimitiveIntProp(CMFCPropertyGridProperty* pProp, GuPropId id)
{
	if (pProp == NULL)
		return FALSE;

	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return FALSE;
	const int sel = project.GetSelectedPrimitiveIndex();
	if (sel < 0)
		return FALSE;
	const GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
	if (prim == NULL)
		return FALSE;

	// Ширина/высота — из производного GetBoundsRect(): у Rect правится
	// только левый верхний угол, правая/нижняя границы вычисляются.
	int actual = 0;
	switch (id)
	{
	case PropPrimX:
	case PropPrimLineX1:
		actual = (int)prim->x1; break;
	case PropPrimY:
	case PropPrimLineY1:
		actual = (int)prim->y1; break;
	case PropPrimLineX2:
		actual = (int)prim->x2; break;
	case PropPrimLineY2:
		actual = (int)prim->y2; break;
	case PropPrimW:
		actual = prim->GetBoundsRect().Width() + 1; break;
	case PropPrimH:
		actual = prim->GetBoundsRect().Height() + 1; break;
	case PropPrimRadius:
	case PropPrimCornerRadius:
		actual = (int)prim->radius; break;
	case PropPrimBorderWidth:
		actual = (int)prim->borderWidth; break;
	default:
		return FALSE;	// флаги, цвета, вид — не числа
	}

	// ВАЖНО: CMFCPropertyGridProperty::SetValue ассертит при несовпадении типа
	// варианта с уже сохранённым (afxpropertygridctrl.cpp:590–594:
	// `ASSERT(FALSE); return;` при m_varValue.vt != varValue.vt). AddIntProp
	// создаёт значение СТРОКОЙ (VT_BSTR), поэтому писать надо тоже строку:
	// (_variant_t)int дал бы VT_I4 и «Debug Assertion Failed!». Так же
	// обновляет геометрию элемента SyncGridGeometryFromElement.
	CString s;
	s.Format(_T("%d"), actual);
	pProp->SetValue((_variant_t)s);
	return TRUE;
}

// Применить изменение свойства выделенного примитива фона.
// pProp — изменённое свойство (его SetData() хранит GuPropId); project —
// документ, из него берутся активный экран, выделение и размер дисплея.
// Возвращает TRUE, если значение записано в модель (и документ помечен
// изменённым); FALSE — свойство не относится к примитиву или правка запрещена.
BOOL CGuPropertiesPane::ApplyPrimitivePropertyChange(CMFCPropertyGridProperty* pProp,
	GuProject& project)
{
	if (pProp == NULL)
		return FALSE;
	const GuPropId id = (GuPropId)pProp->GetData();
	// Диапазон расширяется вместе с набором строк примитива: PropPrimText,
	// выравнивания и изображение идут после геометрии линии. Новые id должны
	// попадать сюда, иначе их правки молча отбрасывались бы.
	if (id < PropPrimKind || id > PropPrimImage)
		return FALSE;

	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return FALSE;
	const int sel = project.GetSelectedPrimitiveIndex();
	if (sel < 0)
		return FALSE;
	GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
	if (prim == NULL)
		return FALSE;

	// Вид — только для информации: у готового примитива он не меняется (§5.7).
	if (id == PropPrimKind)
		return FALSE;
	// Зафиксированный примитив: править можно только сам флаг фиксации.
	if (prim->IsLocked() && id != PropPrimLocked)
		return FALSE;

	const COleVariant var = pProp->GetValue();
	// Текстовая форма значения: нужна строкам шрифта, выравнивания и надписи.
	const CString str = VariantToString(var);

	// Прочитать BOOL из свойства: чекбокс отдаёт VT_BOOL, но список/строка
	// может прийти числом — трактуем «не ноль» как TRUE.
	const BOOL flagOn = (var.vt == VT_BOOL)
		? (var.boolVal != VARIANT_FALSE)
		: (VariantToInt(var, 0) != 0);

	// Копия до правки: если нормализация отбросит запись (круг не помещается
	// на дисплее), возвращаем модель к прежнему состоянию.
	const GuPrimitive before = *prim;

	switch (id)
	{
	case PropPrimLocked:
		if (flagOn)
			prim->flags |= kGuPrimitiveFlagLocked;
		else
			prim->flags &= (UINT8)~kGuPrimitiveFlagLocked;
		break;

	case PropPrimText:
	{
		// Тот же предел длины UINT16, что у текста элемента (P2.18): проверяем
		// при вводе, иначе документ невозможно будет сохранить. В сообщении
		// называем объект примитивом, а не элементом — это фон, а не кнопка.
		CString objName;
		objName.Format(_T("примитив «%s»"),
			GuPrimitiveKindDisplayName((GuPrimitiveKind)prim->kind));
		if (!CheckPropertyUtf8Length(str, GU_PROP_STR_TEXT, scr->GetName(), objName))
		{
			pProp->SetValue((_variant_t)prim->text);
			return FALSE;
		}
		prim->text = str;
		break;
	}

	case PropPrimFont:
	{
		// Имена шрифтов задаёт импорт: ручной ввод не принимается.
		if (!project.IsFontSelectionEnabled())
			return TRUE;
		GuFont font;
		if (project.ParseFontDisplayName(str, font))
			prim->font = font;
		break;
	}

	case PropPrimAlignH:
		if (str == _T("Center"))
			prim->alignH = GuAlignH_Center;
		else if (str == _T("Right"))
			prim->alignH = GuAlignH_Right;
		else
			prim->alignH = GuAlignH_Left;
		break;

	case PropPrimAlignV:
		if (str == _T("Center"))
			prim->alignV = GuAlignV_Center;
		else if (str == _T("Bottom"))
			prim->alignV = GuAlignV_Bottom;
		else
			prim->alignV = GuAlignV_Top;
		break;

	case PropPrimImage:
	{
		// Изображение выбирается из таблицы IMAGE проекта; «(нет)» обнуляет
		// ссылку (примитив остаётся заглушкой). После выбора размер примитива
		// синхронизируется с размером картинки (ширина/высота только для чтения).
		UINT16 imageIndex = kGuImageNone;
		if (!project.ParseImageDisplayName(str, imageIndex))
			return FALSE;
		prim->imageIndex = imageIndex;
		project.SyncImagePrimitiveGeometry(*prim);
		break;
	}

	case PropPrimFillOn:
	case PropPrimBorderOn:
	{
		const UINT8 bit = (id == PropPrimFillOn) ? GuPrimStyle_Fill : GuPrimStyle_Border;
		const UINT8 oldStyle = prim->style;
		if (flagOn)
			prim->style |= bit;
		else
			prim->style &= (UINT8)~bit;
		// Нельзя выключить последний способ рисования: пустой style — запись,
		// которую не нарисует ни холст, ни МК. Возвращаем флаг в панели назад.
		if (prim->style == 0)
		{
			prim->style = oldStyle;
			pProp->SetValue(VariantFromBool(!flagOn));
			return FALSE;
		}
		break;
	}

	case PropPrimFillColor:
	case PropPrimBorderColor:
	{
		// Как у элементов: цвет берём из свойства-цвета, иначе из значения.
		COLORREF cr = RGB(0, 0, 0);
		if (pProp->IsKindOf(RUNTIME_CLASS(CMFCPropertyGridColorProperty)))
			cr = ((CMFCPropertyGridColorProperty*)pProp)->GetColor();
		else
			cr = (COLORREF)VariantToInt(var, 0);
		const UINT32 rgb24 = ((UINT32)GetRValue(cr) << 16) |
			((UINT32)GetGValue(cr) << 8) | (UINT32)GetBValue(cr);
		const UINT16 rgb565 = GuRgb565FromColor24(rgb24);
		if (id == PropPrimFillColor)
			prim->colorFill = rgb565;
		else
			prim->colorBorder = rgb565;
		break;
	}

	case PropPrimBorderWidth:
		prim->borderWidth = (UINT16)max(1, VariantToInt(var, (int)prim->borderWidth));
		break;

	case PropPrimCornerRadius:
		prim->radius = (UINT16)max(0, VariantToInt(var, (int)prim->radius));
		break;

	case PropPrimRadius:
		prim->radius = (UINT16)max(1, VariantToInt(var, (int)prim->radius));
		break;

	case PropPrimX:
	{
		const int value = VariantToInt(var, (int)prim->x1);
		if (prim->kind == GuPrim_Rect || prim->kind == GuPrim_Text
			|| prim->kind == GuPrim_Image)
		{
			// Прямоугольник и регион текста: X — это ПЕРЕМЕЩЕНИЕ левого края,
			// а не правка угла.
			// Если записать только x1, правая граница останется на месте, и при
			// уходе x1 правее x2 валидация (нормализация left <= right) просто
			// поменяет углы местами — пользователь увидит, что примитив не
			// сдвинулся, а изменил ширину. Поэтому ширину сохраняем явно.
			const int w = prim->GetBoundsRect().Width() + 1;
			prim->x1 = (INT16)value;
			prim->x2 = (INT16)(value + w - 1);
		}
		else
		{
			// Круг: x1 — X центра; радиус и клэмп делает валидация ниже.
			prim->x1 = (INT16)value;
		}
		break;
	}

	case PropPrimY:
	{
		const int value = VariantToInt(var, (int)prim->y1);
		if (prim->kind == GuPrim_Rect || prim->kind == GuPrim_Text
			|| prim->kind == GuPrim_Image)
		{
			// Симметрично X: Y двигает примитив, сохраняя высоту.
			const int h = prim->GetBoundsRect().Height() + 1;
			prim->y1 = (INT16)value;
			prim->y2 = (INT16)(value + h - 1);
		}
		else
		{
			prim->y1 = (INT16)value;
		}
		break;
	}

	case PropPrimW:
	{
		// Размер изображения с картинкой задаёт картинка — правка ширины запрещена.
		// У изображения без картинки (заглушка) ширина редактируется как обычная.
		if (prim->kind == GuPrim_Image && !GuImageIsNone(prim->imageIndex))
			return FALSE;
		// Ширина включительно: правая граница = левый край + ширина - 1.
		const int w = max(1, VariantToInt(var, prim->GetBoundsRect().Width() + 1));
		prim->x2 = (INT16)((int)prim->x1 + w - 1);
		break;
	}

	case PropPrimH:
	{
		// Размер изображения с картинкой задаёт картинка — правка высоты запрещена.
		if (prim->kind == GuPrim_Image && !GuImageIsNone(prim->imageIndex))
			return FALSE;
		const int h = max(1, VariantToInt(var, prim->GetBoundsRect().Height() + 1));
		prim->y2 = (INT16)((int)prim->y1 + h - 1);
		break;
	}

	case PropPrimLineX1:
		prim->x1 = (INT16)VariantToInt(var, (int)prim->x1);
		break;

	case PropPrimLineY1:
		prim->y1 = (INT16)VariantToInt(var, (int)prim->y1);
		break;

	case PropPrimLineX2:
		prim->x2 = (INT16)VariantToInt(var, (int)prim->x2);
		break;

	case PropPrimLineY2:
		prim->y2 = (INT16)VariantToInt(var, (int)prim->y2);
		break;

	default:
		return FALSE;
	}

	// Один общий шаг нормализации: у Rect — нормализация углов и клэмп в дисплей,
	// radius <= min(w, h)/2; у Circle — радиус и центр; у Line — концы, radius = 0
	// и принудительный Border. Без него в модель могли бы попасть значения,
	// не переживающие сохранение/загрузку .guip.
	if (!GuPrimitiveValidateAndClamp(*prim,
		project.GetDisplayWidth(), project.GetDisplayHeight()))
	{
		// Запись невалидна (например, круг не помещается на дисплее) —
		// откатываем правку, чтобы модель осталась сохранной, и возвращаем
		// в панель фактическое (прежнее) значение поля.
		*prim = before;
		SyncPrimitiveIntProp(pProp, id);
		return FALSE;
	}

	// Клэмп мог подрезать введённые числа — показываем в панели фактическое
	// значение поля (флаги и цвета помощник не трогает). После смены картинки
	// у изображения меняются сразу ширина и высота — обновляем всю геометрию.
	if (prim->kind == GuPrim_Image)
		SyncPrimitiveGeometryRows();
	else
		SyncPrimitiveIntProp(pProp, id);

	project.SetModified(TRUE);
	return TRUE;
}

// Собрать строки панели в порядке отображения (том же, в котором они нарисованы):
// раскрытые группы разворачиваются, свёрнутые, скрытые и отключённые строки
// пропускаются — в них нельзя ни ввести значение, ни открыть поле ввода.
// pGroup — группа, чьи дочерние строки обходятся (NULL — верхний уровень);
// rows — накопитель листовых (не групповых) строк.
static void CollectTabProperties(CMFCPropertyGridCtrl& grid,
	CMFCPropertyGridProperty* pGroup, std::vector<CMFCPropertyGridProperty*>& rows)
{
	const int count = (pGroup == NULL) ? grid.GetPropertyCount() : pGroup->GetSubItemsCount();
	for (int i = 0; i < count; ++i)
	{
		CMFCPropertyGridProperty* pProp = (pGroup == NULL)
			? grid.GetProperty(i) : pGroup->GetSubItem(i);
		if (pProp == NULL || !pProp->IsVisible())
			continue;
		if (pProp->IsGroup())
		{
			// Дети свёрнутой группы не видны — Tab проходит мимо них.
			if (pProp->IsExpanded())
				CollectTabProperties(grid, pProp, rows);
			continue;
		}
		// Отключённая строка ввода не имеет: Tab на ней «застревал» бы.
		if (pProp->IsEnabled())
			rows.push_back(pProp);
	}
}

// Найти строку панели по «паспорту» (id свойства + подпись): после фиксации
// правки панель может перестроиться (переименование экрана/элемента), и
// указатель, снятый до перестроения, стал бы недействительным.
// Возвращает NULL, если такой строки в текущем дереве нет.
static CMFCPropertyGridProperty* FindTabProperty(CMFCPropertyGridCtrl& grid,
	DWORD_PTR data, const CString& name)
{
	std::vector<CMFCPropertyGridProperty*> rows;
	CollectTabProperties(grid, NULL, rows);

	for (size_t i = 0; i < rows.size(); ++i)
	{
		if (rows[i]->GetData() == data && rows[i]->GetName() == name)
			return rows[i];
	}
	return NULL;
}

// Tab из поля свойства: перейти к следующему полю (Shift+Tab — к предыдущему),
// после крайнего — по кругу. Значение текущего поля фиксируется тем же путём,
// что и по Enter: EndEditItem(TRUE) → OnUpdateValue → AFX_WM_PROPERTY_CHANGED.
// bBack — TRUE для Shift+Tab; возвращает TRUE, если клавиша обработана.
BOOL CGuPropertiesPane::MoveFocusToAdjacentProperty(BOOL bBack)
{
	if (!m_wndPropGrid.GetSafeHwnd())
		return FALSE;

	CMFCPropertyGridProperty* pCur = m_wndPropGrid.GetCurSel();
	if (pCur == NULL)
		return FALSE;

	// Tab — команда панели, только когда фокус в её полях. Если фокус ушёл в
	// дерево или на холст, клавиша остаётся их навигацией.
	const BOOL editing = pCur->IsInPlaceEditing();
	if (!editing && GetFocus() != &m_wndPropGrid)
		return FALSE;

	// Порядок строк и «следующую» определяем ДО фиксации значения: EndEditItem
	// может перестроить панель, после чего pCur указывает на удалённый объект.
	std::vector<CMFCPropertyGridProperty*> rows;
	CollectTabProperties(m_wndPropGrid, NULL, rows);

	int cur = -1;
	for (size_t i = 0; i < rows.size(); ++i)
	{
		if (rows[i] == pCur)
		{
			cur = (int)i;
			break;
		}
	}
	// Одна строка — переходить некуда, Tab оставляем системе.
	if (cur < 0 || rows.size() < 2)
		return FALSE;

	const int rowCount = (int)rows.size();
	const int nextIndex = bBack
		? (cur + rowCount - 1) % rowCount
		: (cur + 1) % rowCount;
	// «Паспорт» следующей строки — по нему найдём её в перестроенной панели.
	const DWORD_PTR nextData = rows[(size_t)nextIndex]->GetData();
	const CString nextName = rows[(size_t)nextIndex]->GetName();

	// Невалидный ввод не отпускает фокус из поля (как при Enter в MFC).
	if (editing && !m_wndPropGrid.EndEditItem(TRUE))
		return TRUE;

	CMFCPropertyGridProperty* pNext = FindTabProperty(m_wndPropGrid, nextData, nextName);
	if (pNext == NULL)
	{
		// Набор строк стал другим — берём ту же позицию, а если она вышла за
		// предел, верхнюю строку (переход всё равно замыкается по кругу).
		std::vector<CMFCPropertyGridProperty*> rebuilt;
		CollectTabProperties(m_wndPropGrid, NULL, rebuilt);
		if (rebuilt.empty())
			return TRUE;
		pNext = rebuilt[(size_t)nextIndex < rebuilt.size() ? (size_t)nextIndex : 0];
	}

	m_wndPropGrid.SetCurSel(pNext);
	m_wndPropGrid.EnsureVisible(pNext);
	m_wndPropGrid.EditItem(pNext);

	// EditItem забирает мышь в свой capture (так делает клик по значению), а здесь
	// правка начата с клавиатуры и кнопка мыши не нажата: без освобождения первый
	// же клик в любом месте приложения ушёл бы в грид и был бы потерян.
	if (::GetCapture() == m_wndPropGrid.GetSafeHwnd())
		::ReleaseCapture();

	if (pNext->IsInPlaceEditing())
	{
		// Как OnActivateByTab у MFC: текст поля выделяется, чтобы сразу набрать
		// новое значение поверх старого.
		CEdit* pEdit = DYNAMIC_DOWNCAST(CEdit, m_wndPropGrid.GetDlgItem(AFX_PROPLIST_ID_INPLACE));
		if (pEdit != NULL && ::IsWindow(pEdit->GetSafeHwnd()))
			pEdit->SetSel(0, -1);
	}
	else
	{
		// Поле ввода у строки не создалось — фокус остаётся в списке свойств.
		m_wndPropGrid.SetFocus();
	}
	return TRUE;
}

// Конструктор грида: панель-владелец появится позже (в OnCreate панели).
CGuPropertyGridCtrl::CGuPropertyGridCtrl()
	: m_pTabHost(NULL)
{
}

// Перехват Tab/Shift+Tab из полей панели. Вызывается раньше базового
// CMFCPropertyGridCtrl::PreTranslateMessage (тот на Tab зовёт OnActivateByTab и
// начал бы править текущую строку вместо перехода к следующей), поэтому Tab при
// живом окне фокуса у грида или его поля ввода обрабатываем сами.
// Возвращает TRUE, если клавиша отработана; иначе — штатная обработка.
BOOL CGuPropertyGridCtrl::PreTranslateMessage(MSG* pMsg)
{
	// Ctrl+Tab остаётся приложению (переключение документов).
	if (m_pTabHost != NULL && pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_TAB
		&& (GetKeyState(VK_CONTROL) & 0x8000) == 0)
	{
		if (m_pTabHost->MoveFocusToAdjacentProperty((GetKeyState(VK_SHIFT) & 0x8000) != 0))
			return TRUE;
	}
	return CMFCPropertyGridCtrl::PreTranslateMessage(pMsg);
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
		// Переименование — только текст узла в дереве.
		if (changedId == PropScreenName)
		{
			pFrame->GetDesignHost().NotifyScreenRenamed(GuGetProject().GetActiveScreenIndex());
			pFrame->RefreshAfterSelectionChange();
		}
		else if (GuGetProject().GetSelectedElementIndex() >= 0 && changedId == PropDesignElementName)
		{
			const size_t si = GuGetProject().GetActiveScreenIndex();
			pFrame->GetDesignHost().NotifyElementRenamed(si, (size_t)GuGetProject().GetSelectedElementIndex());
			pFrame->RefreshAfterSelectionChange();
		}
	}
	// Смена картинки примитива-изображения меняет доступность строк «Ширина»/
	// «Высота» (с картинкой они только для чтения, без картинки — редактируются)
	// и их значения — перестраиваем панель по текущему выделению.
	if (changedId == PropPrimImage && GuGetProject().GetSelectionKind() == GuSelection_Primitive)
		RefreshFromSelection();
	return 0;
}
