// GuProjectTreeCtrl.cpp : дерево проекта (инкрементальные обновления).

#include "stdafx.h"
#include "GuProjectTreeCtrl.h"
#include "GuPropertyUiStrings.h"
#include "../MainFrm.h"
#include "../model/GuProject.h"
#include "../model/GuScreen.h"
#include "../model/GuElement.h"
#include "../model/GuPrimitive.h"

// --- Раскладка упакованных данных узла дерева в DWORD_PTR (64 бита на x64) ---
// биты  0..23 — индекс элемента на экране со смещением +1 (0 — «узел не элемент»);
// биты 24..55 — индекс экрана (до 4 294 967 295);
// биты 56..63 — тип узла GuProjectTreeNodeKind (1..6).
//
// Смещение +1 у индекса элемента — чтобы явно отличать «нет элемента» от индекса 0
// (fixes.md P2.13): раньше -1 паковалось как 0xFFFF, а распаковывалось в 65535,
// и любая проверка elementIndex < 0 для узла экрана/корня сработала бы неверно.
// Разрядность расширена: прежние 16 бит на индекс молча схлопывали >65535 узлов.
static const int kTreeElementIndexBits = 24;
static const DWORD_PTR kTreeElementIndexMask = (((DWORD_PTR)1) << kTreeElementIndexBits) - 1;

// Упаковать тип узла и индексы в LPARAM дерева (lParam узла CTreeCtrl).
// kind — тип узла (GuProjectTree_Config/Screen/Element);
// screenIndex — индекс экрана в проекте (для корня «Настройки GUI» — 0);
// elementIndex — индекс элемента на экране, -1 — узел не является элементом.
// Возвращает значение для SetItemData/SetItemDataPtr.
DWORD_PTR GuProjectTreePackData(GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex)
{
	// Поле индекса элемента: отрицательный (-1) пишем как 0 (маркер «не элемент»),
	// иначе храним индекс + 1 и обрезаем по разрядности поля.
	const DWORD_PTR elementField =
		(elementIndex < 0) ? 0 : (((DWORD_PTR)elementIndex + 1) & kTreeElementIndexMask);
	const DWORD_PTR k = ((DWORD_PTR)kind & 0xFF) << 56;
	const DWORD_PTR si = ((DWORD_PTR)screenIndex & 0xFFFFFFFF) << kTreeElementIndexBits;
	return k | si | elementField;
}

// Распаковать данные узла дерева (см. GuProjectTreePackData).
// kind — тип узла; screenIndex — индекс экрана; elementIndex — индекс элемента
// или -1, если узел — экран/корень конфигурации (у примитива «слот» хранит его индекс).
// Возвращает TRUE, если тип узла допустим (1..6), иначе FALSE.
BOOL GuProjectTreeUnpackData(DWORD_PTR packed, GuProjectTreeNodeKind& kind, size_t& screenIndex, int& elementIndex)
{
	kind = (GuProjectTreeNodeKind)((packed >> 56) & 0xFF);
	screenIndex = (size_t)((packed >> kTreeElementIndexBits) & 0xFFFFFFFF);
	const DWORD_PTR elementField = packed & kTreeElementIndexMask;
	elementIndex = (elementField == 0) ? -1 : (int)(elementField - 1);
	return kind >= GuProjectTree_Config && kind <= GuProjectTree_Primitive;
}

// Подтверждение удаления экрана (fixes.md P2.16) — единый диалог для контекстного
// меню дерева и для пункта «Проект → Удалить экран» (ChildView::OnProjectDeleteScreen).
// Помимо вопроса об удалении перечисляет зависимые объекты: экраны с prevscreen и
// элементы с childscreen, указывающие на удаляемый экран, — их ссылки модель обнулит
// (GuProject::DeleteScreen → ClearScreenReferences), и пользователь должен это видеть.
// project — документ (только чтение); screenIndex — удаляемый экран.
// Возвращает TRUE, если пользователь выбрал «Да»; FALSE — «Нет», экрана нет или
// он единственный в проекте (инвариант «хотя бы один экран»).
BOOL GuConfirmDeleteScreen(const GuProject& project, size_t screenIndex)
{
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL || project.GetScreenCount() <= 1)
		return FALSE;

	CString msg;
	msg.Format(_T("Удалить экран «%s» со всеми элементами?"), (LPCTSTR)scr->GetName());

	// Счётчики ссылок на этот экран в ДРУГИХ экранах/элементах (сам экран не считается).
	int prevRefs = 0;
	int childRefs = 0;
	project.CountScreenReferences(screenIndex, prevRefs, childRefs);
	if (prevRefs > 0 || childRefs > 0)
	{
		msg += _T("\n\nНа этот экран ссылаются другие объекты:");
		if (prevRefs > 0)
		{
			CString line;
			line.Format(_T("\n- «Род. экран» (prevscreen): %d"), prevRefs);
			msg += line;
		}
		if (childRefs > 0)
		{
			CString line;
			line.Format(_T("\n- «Дочерний экран» (childscreen): %d"), childRefs);
			msg += line;
		}
		msg += _T("\n\nСсылки на удалённый экран будут сброшены.");
	}

	// DEFBUTTON2: по Enter по умолчанию безопасный ответ «Нет».
	return AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

// Подтверждение удаления элемента — общий диалог контекстного меню дерева и
// контекстного меню элемента на холсте (иначе тексты «Удалить элемент «…»?»
// разошлись бы). Зафиксированный элемент (флаг группы «Дизайн») не удаляется:
// как и пункт меню, диалог в этом случае не показывается.
BOOL GuConfirmDeleteElement(const GuProject& project, size_t screenIndex, size_t elementIndex)
{
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;
	const GuElement* elem = scr->GetElement(elementIndex);
	if (elem == NULL || scr->GetElementDesignLocked(elementIndex))
		return FALSE;

	// Пустое имя в подписи заменяем тем же текстом, что и в дереве.
	CString name = elem->GetElementName();
	if (name.IsEmpty())
		name = _T("(элемент)");
	CString msg;
	msg.Format(_T("Удалить элемент «%s»?"), (LPCTSTR)name);

	// DEFBUTTON2: по Enter по умолчанию безопасный ответ «Нет».
	return AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

// Подтверждение удаления группы выбранных элементов (множественное выделение).
// В отличие от одиночного диалога, группа с любым зафиксированным элементом
// не удаляется целиком (кнопка/пункт меню погашены, но проверка страхует вызов).
BOOL GuConfirmDeleteElements(const GuProject& project, size_t screenIndex,
	const std::vector<int>& indices)
{
	if (indices.empty())
		return FALSE;
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;
	for (size_t i = 0; i < indices.size(); ++i)
	{
		const size_t idx = (size_t)indices[i];
		if (idx >= scr->GetElementCount() || scr->GetElementDesignLocked(idx))
			return FALSE;
	}
	CString msg;
	msg.Format(_T("Удалить выбранные элементы (%d)?"), (int)indices.size());
	// DEFBUTTON2: по Enter по умолчанию безопасный ответ «Нет».
	return AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

GuProjectTreeCtrl::GuProjectTreeCtrl()
	: m_syncingSelection(FALSE)
	, m_hConfigRoot(NULL)
	, m_dragActive(FALSE)
	, m_dragPrimitive(FALSE)
	, m_dragScreenIndex(0)
	, m_dragFromIndex(0)
	, m_pDragImage(NULL)
	, m_dropAllowed(FALSE)
	, m_dropSlot(0)
	, m_dropMarkerItem(NULL)
	, m_dropMarkerAfter(FALSE)
	, m_dropMarkerValid(FALSE)
{
}

BEGIN_MESSAGE_MAP(GuProjectTreeCtrl, CTreeCtrl)
	ON_WM_LBUTTONDOWN()
	ON_NOTIFY_REFLECT(TVN_SELCHANGED, &GuProjectTreeCtrl::OnSelchanged)
	// Перетаскивание элементов для смены порядка отрисовки на экране.
	ON_NOTIFY_REFLECT(TVN_BEGINDRAG, &GuProjectTreeCtrl::OnBegindrag)
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONUP()
	// Контекстное меню экранов и элементов дерева.
	ON_WM_RBUTTONDOWN()
	ON_WM_CAPTURECHANGED()
	ON_WM_KEYDOWN()
	// Серый текст узлов неактивного слоя (CDDS_ITEMPREPAINT).
	ON_NOTIFY_REFLECT(NM_CUSTOMDRAW, &GuProjectTreeCtrl::OnCustomDraw)
END_MESSAGE_MAP()

// Команды контекстного меню дерева. Меню строится программно (не ресурс .rc):
// состав и доступность пунктов зависят от типа узла (экран / элемент).
enum GuProjectTreeContextCmd
{
	GuTreeCmd_InsertScreen = 1,		// вставить новый экран ниже узла
	GuTreeCmd_DuplicateScreen = 2,	// дублировать экран ниже узла
	GuTreeCmd_InsertElement = 3,	// вставить новый элемент
	GuTreeCmd_DuplicateElement = 4,	// дублировать элемент ниже узла
	GuTreeCmd_DeleteScreen = 5,		// удалить экран (с подтверждением)
	GuTreeCmd_DeleteElement = 6,	// удалить элемент (с подтверждением)
	// Примитивы фона: три пункта подменю ветки «Фон» (plan.md §7.3)
	// и команды узла-примитива. Вид фиксируется пунктом меню — в панели свойств
	// сменить его нельзя (§5.7).
	GuTreeCmd_AddPrimitiveRect = 7,
	GuTreeCmd_AddPrimitiveCircle = 8,
	GuTreeCmd_AddPrimitiveLine = 9,
	GuTreeCmd_DuplicatePrimitive = 10,
	GuTreeCmd_DeletePrimitive = 11,
	GuTreeCmd_AddPrimitiveText = 12,
	// Буфер стиля элемента (сессионный, в .guip не пишется): те же команды, что
	// в контекстном меню элемента на холсте и по Ctrl+Shift+C / Ctrl+Shift+V.
	GuTreeCmd_CopyStyle = 13,
	GuTreeCmd_PasteStyle = 14,
	// Буфер элемента (сессионный): те же команды «Копировать»/«Вырезать»/«Вставить»,
	// что в меню элемента на холсте и по Ctrl+C / Ctrl+V на холсте.
	GuTreeCmd_CopyElement = 15,
	GuTreeCmd_PasteElement = 16,
	GuTreeCmd_CutElement = 17,		// копировать элемент в буфер и удалить его
	GuTreeCmd_AddPrimitiveImage = 18	// примитив-изображение из таблицы IMAGE (v21)
};

static HTREEITEM InsertTreeChild(
	CTreeCtrl& tree, HTREEITEM parent, LPCTSTR text, DWORD_PTR data, HTREEITEM insertAfter = TVI_LAST)
{
	TVINSERTSTRUCT tvis;
	memset(&tvis, 0, sizeof(tvis));
	tvis.hParent = parent;
	tvis.hInsertAfter = insertAfter;
	tvis.item.mask = TVIF_TEXT | TVIF_PARAM;
	tvis.item.pszText = (LPTSTR)text;
	tvis.item.lParam = (LPARAM)data;
	return tree.InsertItem(&tvis);
}

void GuProjectTreeCtrl::SetItemPackedData(
	HTREEITEM hItem, GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex)
{
	if (hItem == NULL)
		return;
	SetItemData(hItem, (DWORD_PTR)GuProjectTreePackData(kind, screenIndex, elementIndex));
}

CString GuProjectTreeCtrl::ElementTreeLabel(const GuElement* elem)
{
	if (elem == NULL)
		return _T("(элемент)");
	CString label = elem->GetElementName();
	if (label.IsEmpty())
		label = _T("(элемент)");
	return label;
}

// Подпись примитива: вид + порядковый номер ВНУТРИ вида («Круг 2» — второй круг
// экрана, а не второй примитив). Своего имени у примитива нет (plan.md
// §7.3): символов в export он не даёт.
CString GuProjectTreeCtrl::PrimitiveTreeLabel(const GuScreen* scr, size_t primitiveIndex)
{
	const GuPrimitive* prim = (scr != NULL) ? scr->GetPrimitive(primitiveIndex) : NULL;
	if (prim == NULL)
		return _T("(примитив)");

	// Порядковый номер — число примитивов этого вида до текущего включительно.
	size_t ordinal = 0;
	for (size_t i = 0; i <= primitiveIndex && i < scr->GetPrimitiveCount(); ++i)
	{
		const GuPrimitive* prev = scr->GetPrimitive(i);
		if (prev != NULL && prev->kind == prim->kind)
			++ordinal;
	}

	CString label;
	label.Format(_T("%s %u"),
		GuPrimitiveKindDisplayName((GuPrimitiveKind)prim->kind), (unsigned)ordinal);
	return label;
}

BOOL GuProjectTreeCtrl::EnsureConfigRoot()
{
	if (m_hConfigRoot != NULL)
	{
		GuProjectTreeNodeKind kind;
		size_t si = 0;
		int ei = -1;
		if (GuProjectTreeUnpackData((DWORD_PTR)GetItemData(m_hConfigRoot), kind, si, ei)
			&& kind == GuProjectTree_Config)
			return TRUE;
	}
	if (m_hConfigRoot != NULL)
	{
		DeleteItem(m_hConfigRoot);
		m_hConfigRoot = NULL;
	}
	if (GetRootItem() != NULL)
		DeleteAllItems();

	m_hConfigRoot = InsertTreeChild(
		*this, TVI_ROOT, GU_PROP_STR_CONFIG_ROOT,
		GuProjectTreePackData(GuProjectTree_Config, 0, -1));
	Expand(m_hConfigRoot, TVE_EXPAND);
	return m_hConfigRoot != NULL;
}

HTREEITEM GuProjectTreeCtrl::GetScreenTreeItem(size_t screenIndex) const
{
	if (m_hConfigRoot == NULL)
		return NULL;
	HTREEITEM h = GetChildItem(m_hConfigRoot);
	for (size_t i = 0; h != NULL && i < screenIndex; ++i)
		h = GetNextSiblingItem(h);
	return h;
}

HTREEITEM GuProjectTreeCtrl::GetElementBranchItem(size_t screenIndex) const
{
	const HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr == NULL)
		return NULL;
	// Ветка «Элементы» вставляется первой (см. OnScreenAdded), поэтому берём первого
	// ребёнка, но проверяем тип: после будущих правок порядок не должен «съезжать» молча.
	HTREEITEM h = GetChildItem(hScr);
	GuProjectTreeNodeKind kind;
	size_t si = 0;
	int ei = -1;
	if (h != NULL && GuProjectTreeUnpackData((DWORD_PTR)GetItemData(h), kind, si, ei)
		&& kind == GuProjectTree_ElementsBranch)
		return h;
	return NULL;
}

HTREEITEM GuProjectTreeCtrl::GetBackgroundBranchItem(size_t screenIndex) const
{
	const HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr == NULL)
		return NULL;
	// «Фон» — второй ребёнок узла экрана.
	HTREEITEM h = GetChildItem(hScr);
	if (h == NULL)
		return NULL;
	h = GetNextSiblingItem(h);
	GuProjectTreeNodeKind kind;
	size_t si = 0;
	int ei = -1;
	if (h != NULL && GuProjectTreeUnpackData((DWORD_PTR)GetItemData(h), kind, si, ei)
		&& kind == GuProjectTree_BackgroundBranch)
		return h;
	return NULL;
}

HTREEITEM GuProjectTreeCtrl::GetElementTreeItem(size_t screenIndex, size_t elementIndex) const
{
	// Элементы — дети ветки «Элементы», а не узла экрана (слои добавлены в
	// plan.md §7.3, этап 1).
	const HTREEITEM hBranch = GetElementBranchItem(screenIndex);
	if (hBranch == NULL)
		return NULL;
	HTREEITEM h = GetChildItem(hBranch);
	for (size_t i = 0; h != NULL && i < elementIndex; ++i)
		h = GetNextSiblingItem(h);
	return h;
}

HTREEITEM GuProjectTreeCtrl::GetPrimitiveTreeItem(size_t screenIndex, size_t primitiveIndex) const
{
	const HTREEITEM hBranch = GetBackgroundBranchItem(screenIndex);
	if (hBranch == NULL)
		return NULL;
	HTREEITEM h = GetChildItem(hBranch);
	for (size_t i = 0; h != NULL && i < primitiveIndex; ++i)
		h = GetNextSiblingItem(h);
	return h;
}

void GuProjectTreeCtrl::ReindexElementBranch(size_t screenIndex)
{
	const HTREEITEM hBranch = GetElementBranchItem(screenIndex);
	if (hBranch == NULL)
		return;
	int ei = 0;
	for (HTREEITEM h = GetChildItem(hBranch); h != NULL; h = GetNextSiblingItem(h))
	{
		SetItemPackedData(h, GuProjectTree_Element, screenIndex, ei);
		++ei;
	}
}

void GuProjectTreeCtrl::ReindexPrimitiveBranch(size_t screenIndex)
{
	const HTREEITEM hBranch = GetBackgroundBranchItem(screenIndex);
	if (hBranch == NULL)
		return;
	int pi = 0;
	for (HTREEITEM h = GetChildItem(hBranch); h != NULL; h = GetNextSiblingItem(h))
	{
		SetItemPackedData(h, GuProjectTree_Primitive, screenIndex, pi);
		++pi;
	}
}

// Подпись узла-заголовка слоя: галочка — СИМВОЛ в тексте, а не состояние чекбокса.
// TVS_CHECKBOXES показывал бы чекбокс у каждой строки (корень, экраны, элементы),
// а своя state-image-лента сломала бы отступ у всего дерева (§2.4).
CString GuProjectTreeCtrl::LayerBranchLabel(LPCTSTR title, BOOL active)
{
	CString label;
	label.Format(_T("%s %s"), active ? _T("☑") : _T("☐"), title);
	return label;
}

void GuProjectTreeCtrl::UpdateLayerBranchLabels(size_t screenIndex)
{
	const BOOL elementsActive =
		(GuGetProject().GetActiveLayer() == GuCanvasLayer_Elements);
	const HTREEITEM hElemBranch = GetElementBranchItem(screenIndex);
	if (hElemBranch != NULL)
		SetItemText(hElemBranch, LayerBranchLabel(_T("Элементы"), elementsActive));
	const HTREEITEM hBgBranch = GetBackgroundBranchItem(screenIndex);
	if (hBgBranch != NULL)
		SetItemText(hBgBranch, LayerBranchLabel(_T("Фон"), !elementsActive));
}

void GuProjectTreeCtrl::ReindexScreenBranchesFrom(size_t firstScreenIndex)
{
	HTREEITEM hScr = GetScreenTreeItem(firstScreenIndex);
	for (size_t si = firstScreenIndex; hScr != NULL; ++si, hScr = GetNextSiblingItem(hScr))
	{
		SetItemPackedData(hScr, GuProjectTree_Screen, si, -1);
		// Узлы-заголовки слоёв тоже хранят индекс экрана (упакованные данные),
		// поэтому при вставке/удалении экрана их нужно обновить вместе с детьми.
		const HTREEITEM hElemBranch = GetElementBranchItem(si);
		if (hElemBranch != NULL)
			SetItemPackedData(hElemBranch, GuProjectTree_ElementsBranch, si, -1);
		const HTREEITEM hBgBranch = GetBackgroundBranchItem(si);
		if (hBgBranch != NULL)
			SetItemPackedData(hBgBranch, GuProjectTree_BackgroundBranch, si, -1);
		ReindexElementBranch(si);
		ReindexPrimitiveBranch(si);
	}
}

void GuProjectTreeCtrl::RebuildFromProject()
{
	m_syncingSelection = TRUE;
	DeleteAllItems();
	m_hConfigRoot = NULL;

	const GuProject& project = GuGetProject();
	EnsureConfigRoot();

	for (size_t si = 0; si < project.GetScreenCount(); ++si)
		OnScreenAdded(si);

	Expand(m_hConfigRoot, TVE_EXPAND);
	SyncSelectionFromProject();
	m_syncingSelection = FALSE;
}

void GuProjectTreeCtrl::OnScreenAdded(size_t screenIndex)
{
	if (!EnsureConfigRoot())
		return;

	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return;

	HTREEITEM insertAfter = TVI_FIRST;
	if (screenIndex > 0)
	{
		const HTREEITEM hPrev = GetScreenTreeItem(screenIndex - 1);
		if (hPrev != NULL)
			insertAfter = hPrev;
	}

	const HTREEITEM hScr = InsertTreeChild(
		*this, m_hConfigRoot, scr->GetName(),
		GuProjectTreePackData(GuProjectTree_Screen, screenIndex, -1),
		insertAfter == TVI_FIRST ? TVI_FIRST : insertAfter);

	if (hScr == NULL)
		return;

	// Два узла-заголовка слоёв (plan.md §7.3): под экраном сначала
	// «Элементы», затем «Фон». Элементы переехали на уровень ниже — в ветку.
	const BOOL elementsActive =
		(project.GetActiveLayer() == GuCanvasLayer_Elements);
	const HTREEITEM hElemBranch = InsertTreeChild(
		*this, hScr, LayerBranchLabel(_T("Элементы"), elementsActive),
		GuProjectTreePackData(GuProjectTree_ElementsBranch, screenIndex, -1));
	const HTREEITEM hBgBranch = InsertTreeChild(
		*this, hScr, LayerBranchLabel(_T("Фон"), !elementsActive),
		GuProjectTreePackData(GuProjectTree_BackgroundBranch, screenIndex, -1));

	if (hElemBranch != NULL)
	{
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			const GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			InsertTreeChild(
				*this, hElemBranch, ElementTreeLabel(elem),
				GuProjectTreePackData(GuProjectTree_Element, screenIndex, (int)ei));
		}
	}
	// Примитивы фона — дети ветки «Фон», в порядке перекрытия.
	if (hBgBranch != NULL)
	{
		for (size_t pi = 0; pi < scr->GetPrimitiveCount(); ++pi)
		{
			if (scr->GetPrimitive(pi) == NULL)
				continue;
			InsertTreeChild(
				*this, hBgBranch, PrimitiveTreeLabel(scr, pi),
				GuProjectTreePackData(GuProjectTree_Primitive, screenIndex, (int)pi));
		}
	}

	Expand(hScr, TVE_EXPAND);
	// Показываем содержимое активного слоя (по умолчанию — элементы, как до этапа 1).
	if (elementsActive && hElemBranch != NULL)
		Expand(hElemBranch, TVE_EXPAND);
	else if (!elementsActive && hBgBranch != NULL)
		Expand(hBgBranch, TVE_EXPAND);

	// Экран мог быть вставлен не в конец списка (контекстное меню «Вставить новый
	// экран»/«Дублировать экран»): экраны ниже сдвинулись на одну позицию, а в их
	// узлах хранятся старые индексы. Без переиндексации, например, узел «Экран2»
	// остаётся с индексом 1, который теперь принадлежит новому «Экран3», и выбор
	// «Экран2» переключал бы активным чужой экран. Переиндексация затрагивает
	// только экраны от вставленного и ниже; при новом документе (последовательное
	// добавление в конец) она ничего не меняет.
	ReindexScreenBranchesFrom(screenIndex);
}

void GuProjectTreeCtrl::OnScreenRemoved(size_t removedScreenIndex)
{
	const HTREEITEM h = GetScreenTreeItem(removedScreenIndex);
	if (h != NULL)
		DeleteItem(h);
	ReindexScreenBranchesFrom(removedScreenIndex);
}

void GuProjectTreeCtrl::OnScreenRenamed(size_t screenIndex)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	const HTREEITEM h = GetScreenTreeItem(screenIndex);
	if (scr != NULL && h != NULL)
		SetItemText(h, scr->GetName());
}

void GuProjectTreeCtrl::OnElementAdded(size_t screenIndex, size_t elementIndex)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return;
	const GuElement* elem = scr->GetElement(elementIndex);
	if (elem == NULL)
		return;

	HTREEITEM hElemBranch = GetElementBranchItem(screenIndex);
	if (hElemBranch == NULL)
	{
		// Узла экрана (или его веток) ещё нет — создаём экран целиком.
		// OnScreenAdded вставит в ветку все элементы экрана, включая новый,
		// поэтому отдельная вставка ниже не нужна.
		OnScreenAdded(screenIndex);
		return;
	}

	HTREEITEM insertAfter = TVI_LAST;
	if (elementIndex > 0)
	{
		const HTREEITEM hPrev = GetElementTreeItem(screenIndex, elementIndex - 1);
		if (hPrev != NULL)
			insertAfter = hPrev;
	}

	InsertTreeChild(
		*this, hElemBranch, ElementTreeLabel(elem),
		GuProjectTreePackData(GuProjectTree_Element, screenIndex, (int)elementIndex),
		insertAfter == TVI_LAST ? TVI_LAST : insertAfter);

	// Новый элемент должен быть виден: раскрываем ветку и узел экрана.
	const HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr != NULL)
		Expand(hScr, TVE_EXPAND);
	Expand(hElemBranch, TVE_EXPAND);

	ReindexElementBranch(screenIndex);
}

void GuProjectTreeCtrl::OnElementRemoved(size_t screenIndex, size_t removedElementIndex)
{
	// На время удаления узла подавляем TVN_SELCHANGED: при удалении выделенного
	// узла контрол сам выбирает следующий, и OnSelchanged выделил бы в модели
	// другой элемент вместо снятия выделения (модель его уже сняла в DeleteElement).
	// Фактическую подсветку (текущий экран) выставит SyncSelectionFromProject.
	m_syncingSelection = TRUE;
	const HTREEITEM h = GetElementTreeItem(screenIndex, removedElementIndex);
	if (h != NULL)
		DeleteItem(h);
	ReindexElementBranch(screenIndex);
	m_syncingSelection = FALSE;
}

void GuProjectTreeCtrl::OnElementRenamed(size_t screenIndex, size_t elementIndex)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return;
	const GuElement* elem = scr->GetElement(elementIndex);
	const HTREEITEM h = GetElementTreeItem(screenIndex, elementIndex);
	if (elem != NULL && h != NULL)
		SetItemText(h, ElementTreeLabel(elem));
}

// Вставить узел нового примитива в ветку «Фон» (аналог OnElementAdded).
// Ветка могла быть свёрнута — раскрываем её и узел экрана, чтобы новый объект
// был виден сразу после команды «Добавить примитив».
void GuProjectTreeCtrl::OnPrimitiveAdded(size_t screenIndex, size_t primitiveIndex)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return;
	if (scr->GetPrimitive(primitiveIndex) == NULL)
		return;

	HTREEITEM hBranch = GetBackgroundBranchItem(screenIndex);
	if (hBranch == NULL)
	{
		// Узла экрана ещё нет — пересоздаём ветку целиком (там будут все примитивы).
		OnScreenAdded(screenIndex);
		return;
	}

	HTREEITEM insertAfter = TVI_LAST;
	if (primitiveIndex > 0)
	{
		const HTREEITEM hPrev = GetPrimitiveTreeItem(screenIndex, primitiveIndex - 1);
		if (hPrev != NULL)
			insertAfter = hPrev;
	}

	InsertTreeChild(
		*this, hBranch, PrimitiveTreeLabel(scr, primitiveIndex),
		GuProjectTreePackData(GuProjectTree_Primitive, screenIndex, (int)primitiveIndex),
		insertAfter == TVI_LAST ? TVI_LAST : insertAfter);

	const HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr != NULL)
		Expand(hScr, TVE_EXPAND);
	Expand(hBranch, TVE_EXPAND);

	ReindexPrimitiveBranch(screenIndex);
}

// Удалить узел примитива; индексы следующих записей уменьшились на 1.
void GuProjectTreeCtrl::OnPrimitiveRemoved(size_t screenIndex, size_t removedPrimitiveIndex)
{
	const HTREEITEM h = GetPrimitiveTreeItem(screenIndex, removedPrimitiveIndex);
	if (h != NULL)
		DeleteItem(h);
	ReindexPrimitiveBranch(screenIndex);
}

static HTREEITEM FindTreeItemByPackedData(CTreeCtrl& tree, HTREEITEM hItem, DWORD_PTR targetData)
{
	while (hItem != NULL)
	{
		if ((DWORD_PTR)tree.GetItemData(hItem) == targetData)
			return hItem;
		const HTREEITEM found = FindTreeItemByPackedData(tree, tree.GetChildItem(hItem), targetData);
		if (found != NULL)
			return found;
		hItem = tree.GetNextSiblingItem(hItem);
	}
	return NULL;
}

void GuProjectTreeCtrl::SyncSelectionFromProject()
{
	if (m_hConfigRoot == NULL)
		return;

	const GuProject& project = GuGetProject();
	const size_t activeScreen = project.GetActiveScreenIndex();
	DWORD_PTR want = 0;
	switch (project.GetSelectionKind())
	{
	case GuSelection_Config:
		want = GuProjectTreePackData(GuProjectTree_Config, 0, -1);
		break;
	case GuSelection_Element:
		want = GuProjectTreePackData(GuProjectTree_Element, activeScreen,
			project.GetSelectedElementIndex());
		break;
	case GuSelection_Primitive:
		want = GuProjectTreePackData(GuProjectTree_Primitive, activeScreen,
			project.GetSelectedPrimitiveIndex());
		break;
	default:
		// Ничего не выделено — подсвечиваем сам экран (как до появления слоёв).
		want = GuProjectTreePackData(GuProjectTree_Screen, activeScreen, -1);
		break;
	}

	// Ветка с выделенным объектом должна быть раскрыта, иначе SelectItem
	// выделит невидимый ребёнок свёрнутого узла.
	if (project.GetSelectionKind() == GuSelection_Element)
	{
		const HTREEITEM hBranch = GetElementBranchItem(activeScreen);
		if (hBranch != NULL)
			Expand(hBranch, TVE_EXPAND);
	}
	else if (project.GetSelectionKind() == GuSelection_Primitive)
	{
		const HTREEITEM hBranch = GetBackgroundBranchItem(activeScreen);
		if (hBranch != NULL)
			Expand(hBranch, TVE_EXPAND);
	}

	m_syncingSelection = TRUE;
	HTREEITEM hHit = FindTreeItemByPackedData(*this, m_hConfigRoot, want);
	if (hHit != NULL)
	{
		SelectItem(hHit);
		EnsureVisible(hHit);
	}
	else
		SelectItem(m_hConfigRoot);
	m_syncingSelection = FALSE;
	// Подсветка остальных элементов группы рисуется в OnCustomDraw по модели,
	// поэтому после смены выделения просим контрол перерисовать строки.
	Invalidate();
}

// Обновить представление активного слоя во всех экранах: подписи-галочки веток
// и (через перерисовку) серый цвет пунктов неактивной ветки.
// Раскрываем ветку активного слоя: при переключении на «Фон» пользователь должен
// сразу видеть содержимое слоя, в который он перешёл.
void GuProjectTreeCtrl::RefreshLayerPresentation()
{
	if (m_hConfigRoot == NULL)
		return;
	const GuProject& project = GuGetProject();
	const BOOL elementsActive = (project.GetActiveLayer() == GuCanvasLayer_Elements);
	for (size_t si = 0; si < project.GetScreenCount(); ++si)
		UpdateLayerBranchLabels(si);

	const size_t activeScreen = project.GetActiveScreenIndex();
	const HTREEITEM hBranch = elementsActive
		? GetElementBranchItem(activeScreen) : GetBackgroundBranchItem(activeScreen);
	if (hBranch != NULL)
		Expand(hBranch, TVE_EXPAND);

	// Серый цвет неактивной ветки задаётся в OnCustomDraw — перерисовать список.
	Invalidate();
}

// Сделать активными экран screenIndex и слой layer; TRUE — состояние изменилось.
//
// Узлы обеих веток («Элементы» и «Фон») видны в дереве всегда, но объект
// выделяется и правится только в своём слое. Поэтому выбор узла неактивной
// ветки должен СНАЧАЛА переключить слой (как клик по заголовку слоя), иначе
// строгая проверка режима отбрасывала бы выбор и пользователь видел бы, что
// клик по примитиву «ничего не делает».
//
// Смена экрана/слоя в модели снимает выделение (GuProject::SetActiveScreenIndex
// / SetActiveLayer), поэтому вызывать помощник нужно ДО выбора объекта.
// Активный слой — состояние инструмента, а не документа: при его смене он
// сразу пишется в профиль (как при клике по заголовку слоя).
BOOL GuProjectTreeCtrl::ActivateScreenAndLayer(size_t screenIndex, GuCanvasLayer layer)
{
	GuProject& project = GuGetProject();
	BOOL screenChanged = FALSE;
	if (screenIndex < project.GetScreenCount()
		&& project.GetActiveScreenIndex() != screenIndex)
	{
		project.SetActiveScreenIndex(screenIndex);	// сбрасывает выделение
		screenChanged = TRUE;
	}

	const BOOL layerChanged = (project.GetActiveLayer() != layer);
	if (layerChanged)
		project.SetActiveLayer(layer);				// сбрасывает выделение

	if (!screenChanged && !layerChanged)
		return FALSE;

	// Подписи-галочки веток, серый цвет неактивной и раскрытие активной.
	RefreshLayerPresentation();
	if (layerChanged)
	{
		CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrame != NULL)
		{
			pFrame->SaveActiveCanvasLayer();
			// Смена слоя отключает инструмент рисования фигуры (возврат к
			// «Выделению»): в «Элементах» рисование примитивов не работает.
			pFrame->DesignView().CancelActiveTool();
		}
	}
	return TRUE;
}

// Порядок элементов изменился не из дерева (меню «Порядок» на холсте):
// модель уже переставила элементы и пересчитала индекс выделения, поэтому
// достаточно перестроить ветку «Элементы» — она читает порядок из модели.
void GuProjectTreeCtrl::OnElementOrderChanged(size_t screenIndex)
{
	RebuildElementBranch(screenIndex);
}

// Порядок примитивов изменился не из дерева — перестроить ветку «Фон».
void GuProjectTreeCtrl::OnPrimitiveOrderChanged(size_t screenIndex)
{
	RebuildPrimitiveBranch(screenIndex);
}

void GuProjectTreeCtrl::OnUserSelection(DWORD_PTR itemData)
{
	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData(itemData, kind, screenIndex, elementIndex))
		return;

	GuProject& project = GuGetProject();
	switch (kind)
	{
	case GuProjectTree_Config:
		project.SelectProjectConfig();
		break;
	case GuProjectTree_Screen:
		if (screenIndex < project.GetScreenCount())
		{
			project.SetActiveScreenIndex(screenIndex);
			project.ClearSelection();
		}
		break;
	case GuProjectTree_ElementsBranch:
	case GuProjectTree_BackgroundBranch:
	{
		// Клик по узлу-заголовку переключает активный слой, а не выбирает объект.
		// Повторный клик по активному слою ничего не меняет (§2.4).
		//
		// Заголовок принадлежит КОНКРЕТНОМУ экрану, поэтому клик по ветке другого
		// экрана должен вдобавок сделать этот экран активным: иначе холст продолжал
		// бы показывать прежний экран, а режим переключался «невидимо». Раньше
		// screenIndex из упакованных данных использовался только для поиска узла,
		// и у второго и следующих экранов клик по «Фон»/«Элементам» не работал.
		const GuCanvasLayer layer = (kind == GuProjectTree_ElementsBranch)
			? GuCanvasLayer_Elements : GuCanvasLayer_Background;
		// Ни слой, ни экран не сменились — состояние не трогаем: возвращаем подсветку
		// тому, что реально выделено в модели («ничего не меняется»); если выделения
		// нет — заголовок остаётся подсвеченным как индикатор слоя, а панель свойств
		// показывает экран.
		if (!ActivateScreenAndLayer(screenIndex, layer))
		{
			if (project.GetSelectionKind() != GuSelection_None)
				SyncSelectionFromProject();
			return;
		}

		CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrame != NULL)
			pFrame->RefreshAfterSelectionChange();
		// RefreshAfterSelectionChange → RefreshPropertiesPane синхронизирует выделение
		// дерева с моделью, а в модели после смены слоя выделения нет — контрол
		// подсветил бы узел экрана. Возвращаем подсветку на заголовок слоя.
		const HTREEITEM hBranch = (layer == GuCanvasLayer_Elements)
			? GetElementBranchItem(screenIndex) : GetBackgroundBranchItem(screenIndex);
		if (hBranch != NULL)
		{
			m_syncingSelection = TRUE;
			SelectItem(hBranch);
			m_syncingSelection = FALSE;
		}
		// Узел-заголовок остаётся выделенным в дереве; модель при этом хранит
		// «ничего не выделено».
		return;
	}
	case GuProjectTree_Element:
		// Объекты выбираются в своём слое: узел элемента виден и в слое «Фон»,
		// но выбор в неактивной ветке не срабатывал бы (строгий режим). Поэтому
		// клик по элементу сначала активирует слой «Элементы» — как клик по
		// заголовку ветки, — и только затем выделяет объект.
		if (screenIndex < project.GetScreenCount())
		{
			ActivateScreenAndLayer(screenIndex, GuCanvasLayer_Elements);
			project.SetSelectedElementIndex(elementIndex);
		}
		break;
	case GuProjectTree_Primitive:
		// Зеркальное правило: клик по примитиву в слое «Элементы» переключает
		// слой на «Фон» и выделяет примитив (иначе выбор молча отменялся).
		if (screenIndex < project.GetScreenCount())
		{
			ActivateScreenAndLayer(screenIndex, GuCanvasLayer_Background);
			project.SelectPrimitive(elementIndex);
		}
		break;
	default:
		return;
	}

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

void GuProjectTreeCtrl::OnSelchanged(NMHDR* /*pNMHDR*/, LRESULT* pResult)
{
	if (m_syncingSelection)
	{
		*pResult = 0;
		return;
	}
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel == NULL)
	{
		*pResult = 0;
		return;
	}
	OnUserSelection((DWORD_PTR)GetItemData(hSel));
	*pResult = 0;
}

// Серый текст пунктов слоя, который сейчас неактивен (plan.md §7.3).
// Серыми рисуются и узлы-заголовки веток, и их содержимое: элементы при активном
// «Фоне», примитивы — при активных «Элементах». Активный слой показывается
// обычным цветом и «☑» в подписи заголовка, неактивный — серым (COLOR_GRAYTEXT)
// с «☐». Механизм — NM_CUSTOMDRAW: CDDS_PREPAINT просит CDDS_ITEMPREPAINT для
// каждой строки, и только у узлов слоёв мы меняем цвет.
// pNMHDR — NMTVCUSTOMDRAW (dwItemSpec — HTREEITEM строки);
// pResult — CDRF_NOTIFYITEMDRAW на этапе PREPAINT, CDRF_NEWFONT — если цвет изменён.
void GuProjectTreeCtrl::OnCustomDraw(NMHDR* pNMHDR, LRESULT* pResult)
{
	NMTVCUSTOMDRAW* pCD = reinterpret_cast<NMTVCUSTOMDRAW*>(pNMHDR);
	*pResult = CDRF_DODEFAULT;

	if (pCD->nmcd.dwDrawStage == CDDS_PREPAINT)
	{
		// Нужны уведомления по каждой строке — без этого ITEMPREPAINT не придёт.
		*pResult = CDRF_NOTIFYITEMDRAW;
		return;
	}
	if (pCD->nmcd.dwDrawStage != CDDS_ITEMPREPAINT)
		return;

	// Меняем цвет только у узлов слоёв: корень и экраны должны выглядеть как раньше.
	const HTREEITEM hItem = (HTREEITEM)pCD->nmcd.dwItemSpec;
	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hItem), kind, screenIndex, elementIndex))
		return;
	if (kind != GuProjectTree_ElementsBranch && kind != GuProjectTree_BackgroundBranch
		&& kind != GuProjectTree_Element && kind != GuProjectTree_Primitive)
		return;

	const GuProject& project = GuGetProject();
	// «Элементы» активны при GuCanvasLayer_Elements, «Фон» — наоборот.
	const BOOL elementsActive =
		(project.GetActiveLayer() == GuCanvasLayer_Elements);
	const BOOL belongsToElements =
		(kind == GuProjectTree_ElementsBranch || kind == GuProjectTree_Element);
	if (belongsToElements != elementsActive)
	{
		pCD->clrText = ::GetSysColor(COLOR_GRAYTEXT);
		// NEWFONT сообщает контролу, что clrText/iLevel изменены и их нужно применить.
		*pResult = CDRF_NEWFONT;
		return;
	}

	// Множественное выделение: нативный выделен primary-элемент (m_selectionIndex),
	// остальные выбранные элементы подсвечиваем фоном, как в списке с мультивыбором.
	if (kind == GuProjectTree_Element && elementIndex >= 0
		&& project.GetSelectionKind() == GuSelection_Element
		&& project.GetSelectedElementCount() > 1
		&& project.IsElementSelected(elementIndex)
		&& hItem != GetSelectedItem())
	{
		pCD->clrTextBk = RGB(204, 232, 255);
		*pResult = CDRF_NEWFONT;
	}
}

// Ctrl+клик по элементу дерева — переключить его в множественном выделении
// (та же семантика, что Ctrl+клик на холсте). Обычный клик не перехватываем:
// его обрабатывает CTreeCtrl → TVN_SELCHANGED → одиночный выбор.
void GuProjectTreeCtrl::OnLButtonDown(UINT nFlags, CPoint point)
{
	if ((nFlags & MK_CONTROL) != 0 && !m_dragActive)
	{
		const HTREEITEM hItem = HitTest(point);
		GuProjectTreeNodeKind kind;
		size_t screenIndex = 0;
		int elementIndex = -1;
		if (hItem != NULL
			&& GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hItem), kind, screenIndex, elementIndex)
			&& kind == GuProjectTree_Element && elementIndex >= 0)
		{
			GuProject& project = GuGetProject();
			if (screenIndex < project.GetScreenCount())
			{
				// Клик по элементу другого экрана/слоя сначала активирует их
				// (это сбрасывает выделение), затем элемент добавляется в набор.
				ActivateScreenAndLayer(screenIndex, GuCanvasLayer_Elements);
				project.ToggleElementSelection(elementIndex);
				SetFocus();
				CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
				if (pFrame != NULL)
					pFrame->RefreshAfterSelectionChange();
				else
					SyncSelectionFromProject();
				return;
			}
		}
	}
	CTreeCtrl::OnLButtonDown(nFlags, point);
}

// Начало перетаскивания узла дерева (уведомление TVN_BEGINDRAG).
// Перетаскивать разрешено только элементы экрана: корень «Настройки GUI»
// и сами экраны — статичные узлы иерархии.
// pNMHDR — NMTREEVIEW: itemNew — перетаскиваемый узел, ptDrag — точка начала drag.
// pResult — стандартный код уведомления (0).
void GuProjectTreeCtrl::OnBegindrag(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMTREEVIEW pNMTreeView = reinterpret_cast<LPNMTREEVIEW>(pNMHDR);
	*pResult = 0;

	// Разбираем упакованные данные узла: нужны экран и индекс элемента.
	// lParam узла берём у контрола по hItem из уведомления (в itemNew он не гарантирован).
	const HTREEITEM hItem = pNMTreeView->itemNew.hItem;
	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hItem), kind, screenIndex, elementIndex))
		return;
	// Что перетаскиваем: элемент слоя «Элементы» или примитив слоя «Фон».
	// Каждый слой переставляется только внутри себя — порядок отрисовки у них свой
	// (элементы рисуются поверх примитивов, см. plan.md §7.3).
	BOOL isPrimitive = FALSE;
	if (kind == GuProjectTree_Element && elementIndex >= 0)
	{
		// В слое «Фон» элементы видны, но неактивны (§2.5): перетаскивать их нельзя.
		if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Elements)
			return;
		// Групповое выделение перетаскиванием одиночной строки не переставляем.
		if (GuGetProject().GetSelectedElementCount() > 1)
			return;
	}
	else if (kind == GuProjectTree_Primitive && elementIndex >= 0)
	{
		// Примитив переставляется только в активном слое «Фон» — так же строго,
		// как элемент в слое «Элементы».
		if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Background)
			return;
		isPrimitive = TRUE;
	}
	else
	{
		return;		// корень, экраны, заголовки слоёв — статичные узлы иерархии
	}

	// Один объект переставлять некуда — перетаскивание не начинаем.
	const GuScreen* scr = GuGetProject().GetScreen(screenIndex);
	if (scr == NULL)
		return;
	const size_t objectCount = isPrimitive
		? scr->GetPrimitiveCount() : scr->GetElementCount();
	if (objectCount < 2)
		return;

	m_dragActive = TRUE;
	m_dragPrimitive = isPrimitive;
	m_dragScreenIndex = screenIndex;
	m_dragFromIndex = (size_t)elementIndex;
	m_dropAllowed = FALSE;
	m_dropSlot = 0;

	// «Призрак» узла создаёт сам контрол дерева; владеет им класс (удаляем в EndElementDrag).
	m_pDragImage = CreateDragImage(hItem);
	if (m_pDragImage != NULL)
	{
		// Смещение по X, чтобы подпись узла не закрывала точку броска.
		m_pDragImage->BeginDrag(0, CPoint(16, 0));
		m_pDragImage->DragEnter(this, pNMTreeView->ptDrag);
	}
	// Захват мыши: пока кнопка нажата, сообщения приходят в дерево,
	// даже если курсор вышел за его пределы.
	SetCapture();
}

// Перемещение мыши во время перетаскивания: автопрокрутка у краёв и
// обновление линии вставки под курсором. Вне drag — обычная обработка контрола.
void GuProjectTreeCtrl::OnMouseMove(UINT nFlags, CPoint point)
{
	if (!m_dragActive)
	{
		CTreeCtrl::OnMouseMove(nFlags, point);
		return;
	}

	// Автопрокрутка: у верхнего/нижнего края прокручиваем по строке за событие,
	// иначе до невидимых строк списка не «дотянуться».
	const int kAutoScrollMarginPx = 16;
	CRect rcClient;
	GetClientRect(&rcClient);
	if (point.y < rcClient.top + kAutoScrollMarginPx)
	{
		// Прокрутка перерисует клиент — линию убираем заранее, чтобы не «залипла».
		EraseDropMarker();
		SendMessage(WM_VSCROLL, SB_LINEUP, 0);
	}
	else if (point.y > rcClient.bottom - kAutoScrollMarginPx)
	{
		EraseDropMarker();
		SendMessage(WM_VSCROLL, SB_LINEDOWN, 0);
	}

	if (m_pDragImage != NULL)
		m_pDragImage->DragMove(point);
	UpdateDropMarker(point);
}

// Отпускание левой кнопки мыши: завершить перетаскивание и применить порядок.
// point — точка отпускания в клиентских координатах дерева.
void GuProjectTreeCtrl::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (!m_dragActive)
	{
		CTreeCtrl::OnLButtonUp(nFlags, point);
		return;
	}
	// Пересчитываем позицию вставки по фактической точке отпускания
	// (последний WM_MOUSEMOVE мог прийти в другую точку).
	UpdateDropMarker(point);
	EndElementDrag(TRUE);
}

// Вычислить позицию вставки slot по точке броска point (клиентские координаты).
// markerItem/markerAfter — где нарисовать линию вставки (узел и «под ним/над ним»).
// Возвращает FALSE, если бросать в эту точку нельзя: пустое место, корень
// «Настройки GUI» или узел другого экрана (переставляем только внутри экрана).
BOOL GuProjectTreeCtrl::ComputeDropSlot(
	CPoint point, size_t& slot, HTREEITEM& markerItem, BOOL& markerAfter) const
{
	slot = 0;
	markerItem = NULL;
	markerAfter = FALSE;

	const HTREEITEM hTarget = HitTest(point);
	if (hTarget == NULL)
		return FALSE;

	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hTarget), kind, screenIndex, elementIndex))
		return FALSE;
	// Переставляем объекты только внутри одного экрана и только в своём слое.
	if (screenIndex != m_dragScreenIndex)
		return FALSE;

	// Ожидаемый вид узла-цели: перетаскиваем примитив — узлы «Фон», иначе «Элементы».
	// Бросок на строку другого слоя запрещён: порядок отрисовки у слоёв независимый.
	const GuProjectTreeNodeKind objectKind = m_dragPrimitive
		? GuProjectTree_Primitive : GuProjectTree_Element;
	const GuProjectTreeNodeKind branchKind = m_dragPrimitive
		? GuProjectTree_BackgroundBranch : GuProjectTree_ElementsBranch;

	if (kind == objectKind && elementIndex >= 0)
	{
		CRect rcItem;
		if (!GetItemRect(hTarget, &rcItem, TRUE))
			return FALSE;
		// Верхняя половина строки — вставка перед объектом, нижняя — после.
		const BOOL after = point.y > rcItem.CenterPoint().y;
		slot = (size_t)elementIndex + (after ? 1 : 0);
		markerItem = hTarget;
		markerAfter = after;
		return TRUE;
	}

	// Бросок на заголовок экрана или на заголовок своего слоя — в конец списка:
	// объект рисуется поверх остальных своего слоя.
	if (kind == GuProjectTree_Screen || kind == branchKind)
	{
		const GuScreen* scr = GuGetProject().GetScreen(m_dragScreenIndex);
		if (scr == NULL)
			return FALSE;
		const size_t count = m_dragPrimitive
			? scr->GetPrimitiveCount() : scr->GetElementCount();
		if (count == 0)
			return FALSE;
		slot = count;
		markerItem = m_dragPrimitive
			? GetPrimitiveTreeItem(m_dragScreenIndex, slot - 1)
			: GetElementTreeItem(m_dragScreenIndex, slot - 1);
		markerAfter = TRUE;
		if (markerItem == NULL)
			return FALSE;
		// Если ветка слоя свёрнута, у ребёнка нет прямоугольника: линию
		// рисуем под самим узлом-заголовком, куда бросили (наглядно — «в ветку»).
		CRect rcChild;
		if (!GetItemRect(markerItem, &rcChild, TRUE))
			markerItem = hTarget;
		return TRUE;
	}

	return FALSE;	// корень «Настройки GUI», чужой слой, заголовки экранов
}

// Обновить состояние вставки под курсором и перерисовать линию, если позиция изменилась.
// point — текущая точка курсора в клиентских координатах дерева.
void GuProjectTreeCtrl::UpdateDropMarker(CPoint point)
{
	size_t slot = 0;
	HTREEITEM markerItem = NULL;
	BOOL markerAfter = FALSE;
	const BOOL allowed = ComputeDropSlot(point, slot, markerItem, markerAfter);

	// Позиция не изменилась — линию не трогаем (меньше мерцания при движении).
	if (allowed == m_dropAllowed
		&& (!allowed || (markerItem == m_dropMarkerItem && markerAfter == m_dropMarkerAfter)))
	{
		if (allowed)
			m_dropSlot = slot;
		return;
	}

	// «Призрак» на время перерисовки линии прячем, иначе он мигает.
	if (m_pDragImage != NULL)
		m_pDragImage->DragShowNolock(FALSE);
	EraseDropMarker();
	m_dropAllowed = allowed;
	m_dropSlot = slot;
	if (allowed)
		DrawDropMarker(markerItem, markerAfter);
	if (m_pDragImage != NULL)
		m_pDragImage->DragShowNolock(TRUE);
}

// Нарисовать линию вставки: 2 px по верхней или нижней границе строки узла.
// hItem — узел, относительно которого рисуется линия; after — TRUE для линии под узлом.
void GuProjectTreeCtrl::DrawDropMarker(HTREEITEM hItem, BOOL after)
{
	CRect rcItem;
	if (hItem == NULL || !GetItemRect(hItem, &rcItem, TRUE))
		return;
	// bTextOnly = TRUE: прямоугольник во всю ширину клиента — линия на всю строку.
	const int y = after ? rcItem.bottom : rcItem.top;
	m_dropMarkerRect.SetRect(rcItem.left, y - 1, rcItem.right, y + 1);
	CClientDC dc(this);
	dc.FillSolidRect(m_dropMarkerRect, RGB(0, 0, 0));
	m_dropMarkerItem = hItem;
	m_dropMarkerAfter = after;
	m_dropMarkerValid = TRUE;
}

// Стереть линию вставки: перерисовываем только её полосу, чтобы не мигал весь список.
void GuProjectTreeCtrl::EraseDropMarker()
{
	if (m_dropMarkerValid)
	{
		InvalidateRect(m_dropMarkerRect, FALSE);
		// UpdateWindow убирает линию сразу; иначе она останется до следующего WM_PAINT.
		UpdateWindow();
	}
	m_dropMarkerValid = FALSE;
	m_dropMarkerRect.SetRectEmpty();
	m_dropMarkerItem = NULL;
	m_dropMarkerAfter = FALSE;
}

// Завершить перетаскивание.
// applyDrop == TRUE — применить новый порядок (если бросок допустим),
// FALSE — просто отменить (Esc, потеря захвата мыши).
void GuProjectTreeCtrl::EndElementDrag(BOOL applyDrop)
{
	// Флаг сбрасываем первым: ReleaseCapture ниже вызовет WM_CAPTURECHANGED,
	// и рекурсивного вызова этого метода быть не должно.
	m_dragActive = FALSE;

	if (m_pDragImage != NULL)
	{
		m_pDragImage->DragLeave(this);
		m_pDragImage->EndDrag();
		delete m_pDragImage;		// CreateDragImage выделяет CImageList динамически
		m_pDragImage = NULL;
	}
	EraseDropMarker();

	// Запоминаем параметры до сброса состояния: они нужны для применения порядка.
	const size_t screenIndex = m_dragScreenIndex;
	const size_t fromIndex = m_dragFromIndex;
	const size_t slot = m_dropSlot;
	const BOOL apply = applyDrop && m_dropAllowed;
	const BOOL draggingPrimitive = m_dragPrimitive;

	if (::GetCapture() == GetSafeHwnd())
		ReleaseCapture();

	m_dropAllowed = FALSE;
	m_dropSlot = 0;
	m_dragPrimitive = FALSE;

	if (!apply)
		return;

	// Переставляем объект в модели; при отсутствии изменений ничего не перерисовываем.
	GuProject& project = GuGetProject();
	const BOOL moved = draggingPrimitive
		? project.MovePrimitive(screenIndex, fromIndex, slot)
		: project.MoveElement(screenIndex, fromIndex, slot);
	if (!moved)
		return;

	// Порядок узлов в дереве должен совпадать с моделью, затем обновляем холст/свойства.
	if (draggingPrimitive)
		RebuildPrimitiveBranch(screenIndex);
	else
		RebuildElementBranch(screenIndex);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

// Перестроить только ветку элементов одного экрана (после смены порядка).
// Полный RebuildFromProject здесь не нужен: остальные узлы не меняются.
// Важно: перестраиваются ТОЛЬКО дети ветки «Элементы» — узел-заголовок слоя и
// ветка «Фон» остаются на месте (и сохраняют своё состояние раскрытия).
// screenIndex — индекс экрана, ветку которого перестраиваем.
void GuProjectTreeCtrl::RebuildElementBranch(size_t screenIndex)
{
	const HTREEITEM hBranch = GetElementBranchItem(screenIndex);
	if (hBranch == NULL)
		return;

	// На время удаления/вставки узлов подавляем TVN_SELCHANGED: иначе контрол
	// может отправить уведомление при удалении выделенного узла и сбросить выделение.
	m_syncingSelection = TRUE;
	HTREEITEM h = GetChildItem(hBranch);
	while (h != NULL)
	{
		const HTREEITEM hNext = GetNextSiblingItem(h);
		DeleteItem(h);
		h = hNext;
	}

	// Заново вставляем элементы в новом порядке; индексы в данных узлов — по модели.
	const GuScreen* scr = GuGetProject().GetScreen(screenIndex);
	if (scr != NULL)
	{
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			const GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			InsertTreeChild(
				*this, hBranch, ElementTreeLabel(elem),
				GuProjectTreePackData(GuProjectTree_Element, screenIndex, (int)ei));
		}
	}
	const HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr != NULL)
		Expand(hScr, TVE_EXPAND);
	Expand(hBranch, TVE_EXPAND);
	m_syncingSelection = FALSE;

	// Модель уже хранит новый индекс выделенного элемента — подсветить его и показать.
	SyncSelectionFromProject();
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel != NULL)
		EnsureVisible(hSel);
}

// Перестроить ветку «Фон» после дублирования/смены порядка примитивов.
// Делает то же, что RebuildElementBranch, но для второго слоя.
void GuProjectTreeCtrl::RebuildPrimitiveBranch(size_t screenIndex)
{
	const HTREEITEM hBranch = GetBackgroundBranchItem(screenIndex);
	if (hBranch == NULL)
		return;

	// На время удаления/вставки узлов подавляем TVN_SELCHANGED (см. RebuildElementBranch).
	m_syncingSelection = TRUE;
	HTREEITEM h = GetChildItem(hBranch);
	while (h != NULL)
	{
		const HTREEITEM hNext = GetNextSiblingItem(h);
		DeleteItem(h);
		h = hNext;
	}

	const GuScreen* scr = GuGetProject().GetScreen(screenIndex);
	if (scr != NULL)
	{
		for (size_t pi = 0; pi < scr->GetPrimitiveCount(); ++pi)
		{
			if (scr->GetPrimitive(pi) == NULL)
				continue;
			InsertTreeChild(
				*this, hBranch, PrimitiveTreeLabel(scr, pi),
				GuProjectTreePackData(GuProjectTree_Primitive, screenIndex, (int)pi));
		}
	}
	const HTREEITEM hScr = GetScreenTreeItem(screenIndex);
	if (hScr != NULL)
		Expand(hScr, TVE_EXPAND);
	Expand(hBranch, TVE_EXPAND);
	m_syncingSelection = FALSE;

	SyncSelectionFromProject();
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel != NULL)
		EnsureVisible(hSel);
}

// Потеря захвата мыши (Alt+Tab, открытие меню, клик в другое окно) — отмена drag.
void GuProjectTreeCtrl::OnCaptureChanged(CWnd* pWnd)
{
	if (m_dragActive)
		EndElementDrag(FALSE);
	CTreeCtrl::OnCaptureChanged(pWnd);
}

// Esc во время перетаскивания — отмена без изменения порядка элементов;
// Ctrl+↑ / Ctrl+↓ — сдвиг выделенного элемента в порядке отрисовки на одну позицию;
// Delete — удаление выделенного экрана/элемента с подтверждением (как в контекстном меню).
void GuProjectTreeCtrl::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (m_dragActive && nChar == VK_ESCAPE)
	{
		EndElementDrag(FALSE);
		return;
	}

	// Ctrl+↑ / Ctrl+↓. Обработчик живёт в дереве, поэтому клавиши срабатывают
	// только когда клавиатурный фокус действительно в этом списке (не на холсте
	// и не в полях панели свойств — там свои обработчики).
	// m_dragActive исключаем: во время перетаскивания порядок применяется мышью.
	const BOOL ctrlPressed = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
	if (ctrlPressed && !m_dragActive && (nChar == VK_UP || nChar == VK_DOWN))
	{
		// Клавишу «съедаем» только если сдвиг действительно выполнен: когда выделен
		// экран/корень или элемент уже на краю списка, отдаём её контролу, иначе
		// перестаёт работать обычная прокрутка списка (fixes.md P2.14).
		if (MoveSelectedElementByKeyboard(nChar == VK_UP ? -1 : 1))
			return;
		if (MoveSelectedPrimitiveByKeyboard(nChar == VK_UP ? -1 : 1))
			return;
	}

	// Delete: удаляем выделенный узел тем же путём, что и контекстное меню
	// (одно подтверждение, проверка «последнего экрана» и «замка» элемента).
	if (nChar == VK_DELETE && !m_dragActive)
	{
		if (DeleteSelectedItemByKeyboard())
			return;
	}

	CTreeCtrl::OnKeyDown(nChar, nRepCnt, nFlags);
}

// Удалить выделенный в дереве узел по клавише Delete (fixes.md P2.14).
// Само удаление выполняет ExecuteContextCommand — тот же код, что и для контекстного
// меню, поэтому подтверждение и ограничения (последний экран, «замок» элемента)
// совпадают с меню. Возвращает TRUE, если клавиша обработана (команда запущена,
// в том числе когда пользователь отказался в диалоге подтверждения);
// FALSE — удалять нечего: корень «Настройки GUI», единственный экран или
// зафиксированный элемент (тогда клавиша уходит базовому классу).
BOOL GuProjectTreeCtrl::DeleteSelectedItemByKeyboard()
{
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel == NULL)
		return FALSE;

	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hSel), kind, screenIndex, elementIndex))
		return FALSE;

	const GuProject& project = GuGetProject();
	if (kind == GuProjectTree_Screen)
	{
		// Последний экран не удаляется — как серый пункт «Удалить экран» в меню.
		if (project.GetScreenCount() <= 1)
			return FALSE;
		ExecuteContextCommand(GuTreeCmd_DeleteScreen, kind, screenIndex, -1);
		return TRUE;
	}

	if (kind == GuProjectTree_Element && elementIndex >= 0)
	{
		// Групповое выделение: Delete удаляет группу (если в ней есть зафиксированный —
		// операция блокируется, клавишу считаем обработанной без диалога).
		if (project.GetSelectedElementCount() > 1
			&& project.IsElementSelected(elementIndex))
		{
			if (project.HasLockedSelectedElement())
				return TRUE;
			ExecuteContextCommand(GuTreeCmd_DeleteElement, kind, screenIndex, elementIndex);
			return TRUE;
		}
		// Зафиксированный («замок» группы «Дизайн») элемент не удаляется.
		const GuScreen* scr = project.GetScreen(screenIndex);
		if (scr == NULL || scr->GetElementDesignLocked((size_t)elementIndex))
			return FALSE;
		ExecuteContextCommand(GuTreeCmd_DeleteElement, kind, screenIndex, elementIndex);
		return TRUE;
	}

	if (kind == GuProjectTree_Primitive && elementIndex >= 0)
	{
		// Примитив выделяется/удаляется только в активном слое «Фон» (§2.5).
		if (project.GetActiveLayer() != GuCanvasLayer_Background)
			return FALSE;
		// Зафиксированный примитив не удаляется — как зафиксированный элемент.
		const GuScreen* scr = project.GetScreen(screenIndex);
		const GuPrimitive* prim = (scr != NULL)
			? scr->GetPrimitive((size_t)elementIndex) : NULL;
		if (prim == NULL || prim->IsLocked())
			return FALSE;
		ExecuteContextCommand(GuTreeCmd_DeletePrimitive, kind, screenIndex, elementIndex);
		return TRUE;
	}

	// Корень «Настройки GUI» (GuProjectTree_Config) удалять нельзя.
	return FALSE;
}

// Сдвинуть выделенный элемент по дереву на delta позиций в порядке отрисовки.
// delta — направление: -1 — на одну строку выше (раньше в списке = ниже на холсте),
// +1 — на одну строку ниже (позже в списке = поверх остальных).
// Возвращает TRUE, если порядок действительно изменился; FALSE — выделен не элемент,
// элементов меньше двух или элемент уже на краю списка.
BOOL GuProjectTreeCtrl::MoveSelectedElementByKeyboard(int delta)
{
	if (delta == 0)
		return FALSE;

	// Переставляем только элементы: корень «Настройки GUI» и заголовки экранов
	// — статичные узлы иерархии (как и при перетаскивании мышью).
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel == NULL)
		return FALSE;

	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hSel), kind, screenIndex, elementIndex))
		return FALSE;
	if (kind != GuProjectTree_Element || elementIndex < 0)
		return FALSE;

	GuProject& project = GuGetProject();
	// При групповом выделении пошаговая перестановка одного элемента не выполняется.
	if (project.GetSelectedElementCount() > 1)
		return FALSE;
	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;

	const size_t count = scr->GetElementCount();
	const size_t fromIndex = (size_t)elementIndex;

	// Новый слот вставки в модели (см. GuScreen::MoveElementToSlot):
	// вверх — место предыдущего элемента, вниз — сразу за следующим.
	// На краях списка сдвиг невозможен.
	if (delta < 0)
	{
		if (fromIndex == 0)
			return FALSE;
	}
	else
	{
		if (fromIndex + 1 >= count)
			return FALSE;
	}
	const size_t slotIndex = (delta < 0) ? fromIndex - 1 : fromIndex + 2;

	if (!project.MoveElement(screenIndex, fromIndex, slotIndex))
		return FALSE;

	// Порядок узлов дерева приводим к модели, затем обновляем холст,
	// панель свойств и строку состояния.
	RebuildElementBranch(screenIndex);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
	return TRUE;
}

// Сдвинуть выделенный примитив по дереву на delta позиций в порядке отрисовки.
// delta — направление: -1 — на одну строку выше (раньше в списке = ниже на холсте),
// +1 — на одну строку ниже (позже в списке = поверх остальных примитивов).
// Возвращает TRUE, если порядок действительно изменился; FALSE — выделен не примитив,
// примитивов меньше двух, объект уже на краю списка или слой «Фон» не активен.
BOOL GuProjectTreeCtrl::MoveSelectedPrimitiveByKeyboard(int delta)
{
	if (delta == 0)
		return FALSE;

	// Переставляются только примитивы; заголовки слоёв и экраны — статичные узлы.
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel == NULL)
		return FALSE;

	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hSel), kind, screenIndex, elementIndex))
		return FALSE;
	if (kind != GuProjectTree_Primitive || elementIndex < 0)
		return FALSE;

	GuProject& project = GuGetProject();
	// В неактивном слое примитивы серые и не выбираются кликом, но если узел
	// остался выделен после переключения слоя — сдвиг не выполняем (строгий режим §2.5).
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return FALSE;

	const GuScreen* scr = project.GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;

	const size_t count = scr->GetPrimitiveCount();
	const size_t fromIndex = (size_t)elementIndex;

	// Слот считаем так же, как у элементов (см. GuScreen::MovePrimitiveToSlot):
	// вверх — место предыдущего примитива, вниз — сразу за следующим.
	if (delta < 0)
	{
		if (fromIndex == 0)
			return FALSE;
	}
	else
	{
		if (fromIndex + 1 >= count)
			return FALSE;
	}
	const size_t slotIndex = (delta < 0) ? fromIndex - 1 : fromIndex + 2;

	if (!project.MovePrimitive(screenIndex, fromIndex, slotIndex))
		return FALSE;

	// Порядок узлов ветки «Фон» приводим к модели, затем обновляем холст,
	// панель свойств и строку состояния.
	RebuildPrimitiveBranch(screenIndex);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
	return TRUE;
}

// Правая кнопка мыши в дереве: выделяем узел под курсором (чтобы подсветка
// соответствовала объекту, к которому относится меню) и показываем контекстное
// меню для экрана или элемента. Корень «Настройки GUI» меню не имеет.
// nFlags — состояние клавиш; point — точка нажатия в клиентских координатах.
void GuProjectTreeCtrl::OnRButtonDown(UINT nFlags, CPoint point)
{
	// Правый клик по элементу, входящему в множественное выделение, группу не
	// сбрасывает: нативное выделение CTreeCtrl схлопнуло бы выбор в один узел,
	// поэтому для этого случая базовый обработчик не вызываем и SelectItem не делаем.
	const HTREEITEM hItem = HitTest(point);
	GuProjectTreeNodeKind kind;
	size_t screenIndex = 0;
	int elementIndex = -1;
	BOOL groupCtx = FALSE;
	if (hItem != NULL
		&& GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hItem), kind, screenIndex, elementIndex)
		&& kind == GuProjectTree_Element && elementIndex >= 0)
	{
		const GuProject& projectCheck = GuGetProject();
		if (projectCheck.GetActiveLayer() == GuCanvasLayer_Elements
			&& screenIndex == projectCheck.GetActiveScreenIndex()
			&& projectCheck.GetSelectedElementCount() > 1
			&& projectCheck.IsElementSelected(elementIndex))
		{
			groupCtx = TRUE;
		}
	}
	if (!groupCtx)
		CTreeCtrl::OnRButtonDown(nFlags, point);

	// Во время перетаскивания элемента меню не показываем: его модальный цикл
	// конфликтует с захватом мыши и линией вставки.
	if (m_dragActive)
		return;

	if (hItem == NULL)
		return;

	if (!GuProjectTreeUnpackData((DWORD_PTR)GetItemData(hItem), kind, screenIndex, elementIndex))
		return;

	// Ветка «Элементы» меню не имеет: добавление элемента живёт в меню «Проект»
	// и в контекстном меню экрана. Ветка «Фон» — единственная точка входа
	// создания примитивов (plan.md §7.3).
	if (kind == GuProjectTree_ElementsBranch)
		return;
	// В неактивном слое содержимое ветки рисуется серым, но выбор узла объекта
	// сам активирует его слой (см. ActivateScreenAndLayer), поэтому правый клик
	// по элементу/примитиву переключает слой и строит своё меню — как левый.

	// Выделение узла переводит выбор в модель (экран/элемент/примитив) — команды
	// меню применяются к тому объекту, на котором вызвано меню. Для ветки «Фон»
	// SelectItem ещё и переключает слой/экран: без этого команда создания ушла бы
	// в неактивную ветку, где примитив нельзя ни выделить, ни править.
	// Для группового контекста выделение уже в модели — узел не перевыбираем.
	if (!groupCtx)
		SelectItem(hItem);
	SetFocus();

	if (kind != GuProjectTree_Screen && kind != GuProjectTree_Element
		&& kind != GuProjectTree_BackgroundBranch && kind != GuProjectTree_Primitive)
		return;

	// Меню строится программно: у экранов и элементов разный набор пунктов.
	CMenu menu;
	if (!menu.CreatePopupMenu())
		return;

	const GuProject& project = GuGetProject();
	// В слое «Фон» элементы не создаются (plan.md §7.3) — пункт «Вставить
	// новый элемент» погашен, как и команда «Проект → Добавить элемент» (Insert).
	const BOOL elementsLayer = (project.GetActiveLayer() == GuCanvasLayer_Elements);
	const UINT addElementFlags = elementsLayer ? MF_STRING : (MF_STRING | MF_GRAYED);
	if (kind == GuProjectTree_Screen)
	{
		menu.AppendMenu(MF_STRING, GuTreeCmd_InsertScreen, _T("Вставить новый экран"));
		menu.AppendMenu(MF_STRING, GuTreeCmd_DuplicateScreen, _T("Дублировать экран"));
		menu.AppendMenu(addElementFlags, GuTreeCmd_InsertElement, _T("Вставить новый элемент"));
		// «Вставить скопированный элемент» — новый элемент из буфера «Копировать»
		// (центр дисплея). Пункт погашен при пустом буфере и в слое «Фон», где
		// элементы не создаются (как «Вставить новый элемент»).
		menu.AppendMenu((elementsLayer && project.HasElementClipboard())
			? MF_STRING : (MF_STRING | MF_GRAYED),
			GuTreeCmd_PasteElement, _T("Вставить скопированный элемент"));
		menu.AppendMenu(MF_SEPARATOR);
		// Последний экран удалять нельзя (инвариант проекта: хотя бы один экран).
		const UINT deleteFlags = (project.GetScreenCount() > 1)
			? MF_STRING : (MF_STRING | MF_GRAYED);
		menu.AppendMenu(deleteFlags, GuTreeCmd_DeleteScreen, _T("Удалить экран"));
	}
	else if (kind == GuProjectTree_Element)
	{
		menu.AppendMenu(MF_STRING, GuTreeCmd_InsertElement, _T("Вставить новый элемент"));
		// При групповом выделении одиночные команды (дублирование, стиль,
		// копирование/вырезание) не работают — пункты погашены.
		menu.AppendMenu(MF_STRING | (groupCtx ? MF_GRAYED : 0),
			GuTreeCmd_DuplicateElement, _T("Дублировать элемент"));
		menu.AppendMenu(MF_SEPARATOR);
		// Зафиксированный («замок» группы «Дизайн») элемент не удаляем —
		// как и пункт меню «Проект → Удалить элемент». Он же не принимает стиль:
		// у зафиксированного правится только группа «Дизайн». Для группы
		// блокировка действует, если зафиксирован хотя бы один элемент.
		const GuScreen* scr = project.GetScreen(screenIndex);
		const BOOL locked = (scr != NULL && elementIndex >= 0)
			? scr->GetElementDesignLocked((size_t)elementIndex) : FALSE;
		const BOOL anyLocked = groupCtx ? (project.HasLockedSelectedElement() != FALSE) : locked;
		// «Копировать стиль» — только одиночному элементу (чтение модели), для
		// группы погашено. «Вставить стиль» доступно и группе (стиль применяется
		// ко всем выделенным), если буфер не пуст и среди выделенных нет
		// зафиксированного.
		menu.AppendMenu(MF_STRING | (groupCtx ? MF_GRAYED : 0),
			GuTreeCmd_CopyStyle, _T("Копировать стиль"));
		menu.AppendMenu(MF_STRING | ((project.HasStyleClipboard() && !anyLocked) ? 0 : MF_GRAYED),
			GuTreeCmd_PasteStyle, _T("Вставить стиль"));
		menu.AppendMenu(MF_SEPARATOR);
		// «Копировать»/«Вырезать» — снимок всего элемента (кроме фиксации и колбэков)
		// в буфер; «Вырезать» дополнительно удаляет элемент (зафиксированный не
		// вырезается, как и не удаляется). «Вставить скопированный элемент» живёт
		// в меню экрана (вставка создаёт новый объект, а не меняет элемент под курсором).
		menu.AppendMenu(MF_STRING | (groupCtx ? MF_GRAYED : 0),
			GuTreeCmd_CopyElement, _T("Копировать"));
		menu.AppendMenu(MF_STRING | ((groupCtx || locked) ? MF_GRAYED : 0),
			GuTreeCmd_CutElement, _T("Вырезать"));
		menu.AppendMenu(MF_SEPARATOR);
		CString deleteLabel;
		if (groupCtx)
			deleteLabel.Format(_T("Удалить выбранные элементы (%d)"),
				project.GetSelectedElementCount());
		else
			deleteLabel = _T("Удалить элемент");
		menu.AppendMenu(MF_STRING | (anyLocked ? MF_GRAYED : 0),
			GuTreeCmd_DeleteElement, deleteLabel);
	}
	else if (kind == GuProjectTree_BackgroundBranch)
	{
		// Единственная точка входа создания примитивов (§2.10). Пункты — виды;
		// скругление задаётся потом свойством radius у прямоугольника.
		CMenu submenu;
		if (!submenu.CreatePopupMenu())
			return;
		submenu.AppendMenu(MF_STRING, GuTreeCmd_AddPrimitiveRect, _T("Прямоугольник"));
		submenu.AppendMenu(MF_STRING, GuTreeCmd_AddPrimitiveCircle, _T("Круг"));
		submenu.AppendMenu(MF_STRING, GuTreeCmd_AddPrimitiveLine, _T("Линия"));
		submenu.AppendMenu(MF_STRING, GuTreeCmd_AddPrimitiveText, _T("Текст"));
		submenu.AppendMenu(MF_STRING, GuTreeCmd_AddPrimitiveImage, _T("Изображение"));
		// Detach передаёт владение подменю родительскому menu; иначе деструктор
		// CMenu уничтожил бы вложенное меню раньше, чем оно перестанет быть нужно.
		menu.AppendMenu(MF_POPUP, (UINT_PTR)submenu.Detach(), _T("Добавить примитив"));
	}
	else	// GuProjectTree_Primitive
	{
		const GuScreen* scr = project.GetScreen(screenIndex);
		const GuPrimitive* prim = (scr != NULL && elementIndex >= 0)
			? scr->GetPrimitive((size_t)elementIndex) : NULL;
		if (prim == NULL)
			return;
		menu.AppendMenu(MF_STRING, GuTreeCmd_DuplicatePrimitive,
			_T("Дублировать примитив"));
		menu.AppendMenu(MF_SEPARATOR);
		// Зафиксированный примитив не удаляем — как зафиксированный элемент.
		menu.AppendMenu(MF_STRING | (prim->IsLocked() ? MF_GRAYED : 0),
			GuTreeCmd_DeletePrimitive, _T("Удалить примитив"));
	}

	CPoint screenPt = point;
	ClientToScreen(&screenPt);
	// Меню должно получить фокус, иначе оно не закроется по клику вне его.
	SetForegroundWindow();
	// TPM_RETURNCMD: TrackPopupMenu сам возвращает выбранную команду и не
	// отправляет WM_COMMAND — отдельные ON_COMMAND-обработчики не нужны.
	const UINT cmd = (UINT)menu.TrackPopupMenu(
		TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
		screenPt.x, screenPt.y, this);
	menu.DestroyMenu();

	if (cmd != 0)
		ExecuteContextCommand(cmd, kind, screenIndex, elementIndex);
}

// Выполнить команду контекстного меню дерева.
// cmd — GuTreeCmd_*; kind/screenIndex/elementIndex — узел, на котором вызвано меню.
// После изменения модели обновляем только затронутую ветку дерева и связанные панели.
void GuProjectTreeCtrl::ExecuteContextCommand(
	UINT cmd, GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex)
{
	GuProject& project = GuGetProject();
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	CDesignHostWnd* host = (pFrame != NULL) ? &pFrame->GetDesignHost() : NULL;

	switch (cmd)
	{
	case GuTreeCmd_InsertScreen:
	{
		// Новый экран — сразу за «этим» (ниже в дереве), он же становится активным.
		const size_t newIndex = project.InsertScreenAt(screenIndex + 1);
		if (host != NULL)
			host->NotifyScreenAdded(newIndex);
		break;
	}
	case GuTreeCmd_DuplicateScreen:
	{
		const size_t newIndex = project.DuplicateScreen(screenIndex);
		if (newIndex == (size_t)-1)
			return;
		if (host != NULL)
			host->NotifyScreenAdded(newIndex);
		break;
	}
	case GuTreeCmd_DeleteScreen:
	{
		const GuScreen* scr = project.GetScreen(screenIndex);
		if (scr == NULL || project.GetScreenCount() <= 1)
			return;
		if (!GuConfirmDeleteScreen(project, screenIndex))
			return;
		if (!project.DeleteScreen(screenIndex))
			return;
		if (host != NULL)
			host->NotifyScreenRemoved(screenIndex);
		break;
	}
	case GuTreeCmd_InsertElement:
	{
		// В слое «Фон» элементы не создаются (plan.md §7.3): пункт меню
		// там погашен, но команда проверяет режим ещё раз — её может вызвать
		// акселератор или будущий код в обход меню.
		if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Elements)
			return;
		// Центр вставки — центр дисплея. Для узла экрана элемент идёт в конец
		// списка (поверх остальных), для узла элемента — сразу под ним.
		const size_t insertIndex = (kind == GuProjectTree_Element && elementIndex >= 0)
			? (size_t)elementIndex + 1 : (size_t)-1;
		const size_t newIndex = project.InsertElementOnScreen(
			screenIndex,
			(int)project.GetDisplayWidth() / 2,
			(int)project.GetDisplayHeight() / 2,
			insertIndex);
		if (newIndex == (size_t)-1)
			return;
		if (host != NULL)
			host->NotifyElementAdded(screenIndex, newIndex);
		break;
	}
	case GuTreeCmd_DuplicateElement:
	{
		if (kind != GuProjectTree_Element || elementIndex < 0)
			return;
		// Как и вставка: дублировать элемент можно только в слое «Элементы».
		if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Elements)
			return;
		const size_t newIndex = project.DuplicateElement(screenIndex, (size_t)elementIndex);
		if (newIndex == (size_t)-1)
			return;
		if (host != NULL)
			host->NotifyElementAdded(screenIndex, newIndex);
		break;
	}
	case GuTreeCmd_CopyStyle:
	{
		if (kind != GuProjectTree_Element || elementIndex < 0)
			return;
		// Снимок в буфере проекта; модель и дерево не меняются — выходим без
		// общего обновления в конце (холсту и панели свойств обновляться не от чего).
		project.CopyElementStyle(screenIndex, (size_t)elementIndex);
		return;
	}
	case GuTreeCmd_PasteStyle:
	{
		if (kind != GuProjectTree_Element || elementIndex < 0)
			return;
		// Групповой контекст: выделено больше одного элемента и узел под курсором
		// входит в группу — стиль применяется ко всей группе. Иначе — только к
		// элементу узла (как одиночная команда).
		const BOOL groupPaste = (project.GetSelectedElementCount() > 1
			&& project.IsElementSelected(elementIndex) != FALSE);
		// Отказ модели (пустой буфер, фиксация) — без обновления панелей.
		// При успехе стиль применён; дерево не перестраиваем — имя и состав
		// элементов не изменились, обновление панелей выполняется ниже.
		if (groupPaste)
		{
			if (!project.PasteElementStyleToSelectedElements())
				return;
		}
		else if (!project.PasteElementStyle(screenIndex, (size_t)elementIndex))
			return;
		break;
	}
	case GuTreeCmd_CopyElement:
	{
		if (kind != GuProjectTree_Element || elementIndex < 0)
			return;
		// Снимок живёт в буфере проекта; модель и дерево не меняются — обновлять
		// панели не нужно (как у «Копировать стиль»).
		project.CopyElement(screenIndex, (size_t)elementIndex);
		return;
	}
	case GuTreeCmd_CutElement:
	{
		if (kind != GuProjectTree_Element || elementIndex < 0)
			return;
		// Зафиксированный элемент не вырезается (пункт погашен, проверка страхует).
		const GuScreen* scr = project.GetScreen(screenIndex);
		if (scr == NULL || scr->GetElementDesignLocked((size_t)elementIndex))
			return;
		// Сначала снимок в буфер (как «Копировать»), затем удаление элемента:
		// данные не теряются, поэтому подтверждение удаления не показываем.
		project.CopyElement(screenIndex, (size_t)elementIndex);
		if (!project.DeleteElement(screenIndex, (size_t)elementIndex))
			return;
		if (host != NULL)
			host->NotifyElementRemoved(screenIndex, (size_t)elementIndex);
		break;
	}
	case GuTreeCmd_PasteElement:
	{
		// «Вставить скопированный элемент» — пункт контекстного меню ЭКРАНА:
		// вставка создаёт новый элемент на этом экране, целевой «элемент под
		// курсором» не нужен. Слой проверяется ещё раз (пункт в «Фоне» погашен).
		if (kind != GuProjectTree_Screen)
			return;
		if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Elements)
			return;
		// Через меню дерева новый элемент ставится в центр дисплея (центр холста).
		const size_t newIndex = project.PasteElement(
			screenIndex,
			(int)project.GetDisplayWidth() / 2,
			(int)project.GetDisplayHeight() / 2);
		if (newIndex == (size_t)-1)
			return;
		if (host != NULL)
			host->NotifyElementAdded(screenIndex, newIndex);
		break;
	}
	case GuTreeCmd_DeleteElement:
	{
		if (kind != GuProjectTree_Element || elementIndex < 0)
			return;

		// Групповое удаление: если в модели множественное выделение и узел в нём,
		// удаляем всю группу одним подтверждением (зафиксированный блокирует).
		if (project.GetSelectedElementCount() > 1
			&& screenIndex == project.GetActiveScreenIndex()
			&& project.IsElementSelected(elementIndex))
		{
			if (project.HasLockedSelectedElement())
				return;
			const std::vector<int> indices = project.GetSelectedElementIndices();
			if (!GuConfirmDeleteElements(project, screenIndex, indices))
				return;
			const size_t siDel = project.GetActiveScreenIndex();
			if (!project.DeleteSelectedElements())
				return;
			if (host != NULL)
			{
				for (int i = (int)indices.size() - 1; i >= 0; --i)
					host->NotifyElementRemoved(siDel, (size_t)indices[i]);
			}
			break;
		}

		// Текст вопроса и проверка «элемент зафиксирован» — в общем помощнике:
		// тот же диалог показывает контекстное меню элемента на холсте.
		if (!GuConfirmDeleteElement(project, screenIndex, (size_t)elementIndex))
			return;
		if (!project.DeleteElement(screenIndex, (size_t)elementIndex))
			return;
		if (host != NULL)
			host->NotifyElementRemoved(screenIndex, (size_t)elementIndex);
		break;
	}
	case GuTreeCmd_AddPrimitiveRect:
	case GuTreeCmd_AddPrimitiveCircle:
	case GuTreeCmd_AddPrimitiveLine:
	case GuTreeCmd_AddPrimitiveText:
	case GuTreeCmd_AddPrimitiveImage:
	{
		// Создание разрешено только в активном слое «Фон»: меню по ветке уже
		// переключает слой, но команда проверяет режим ещё раз (как InsertElement).
		if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Background)
			return;
		GuPrimitiveKind primKind = GuPrim_Rect;
		if (cmd == GuTreeCmd_AddPrimitiveCircle)
			primKind = GuPrim_Circle;
		else if (cmd == GuTreeCmd_AddPrimitiveLine)
			primKind = GuPrim_Line;
		else if (cmd == GuTreeCmd_AddPrimitiveText)
			primKind = GuPrim_Text;
		else if (cmd == GuTreeCmd_AddPrimitiveImage)
			primKind = GuPrim_Image;
		// Центр вставки — центр дисплея, вставка в конец (поверх остальных).
		// Габарит 20×20 и цвета из «Настроек GUI» задаёт GuProject (§3 этап 2b).
		// Первый примитив заменит пользовательскую функцию отрисовки экрана на
		// декорную, поэтому спрашиваем заранее (plan_export.md, инвариант декора).
		const GuScreen* scrBefore = project.GetScreen(screenIndex);
		if (scrBefore != NULL && !scrBefore->RequiresGeneratedPaint()
			&& scrBefore->GetCallPaintKind() == GuScreenFunc_Custom
			&& !scrBefore->GetCustomCallPaintName().IsEmpty())
		{
			CString msg;
			msg.Format(
				_T("В экране «%s» задана своя функция отрисовки «%s».\n\n")
				_T("Примитивы фона печатает декорная функция «%s»: появление\n")
				_T("первого примитива заменит пользовательскую функцию.\n\n")
				_T("Добавить примитив?"),
				(LPCTSTR)scrBefore->GetName(),
				(LPCTSTR)scrBefore->GetCustomCallPaintName(),
				(LPCTSTR)scrBefore->MakeDecorPaintName());
			if (AfxMessageBox(msg, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
				return;
		}
		const size_t newIndex = project.InsertPrimitiveOnScreen(
			screenIndex, primKind,
			(int)project.GetDisplayWidth() / 2,
			(int)project.GetDisplayHeight() / 2,
			(size_t)-1);
		if (newIndex == (size_t)-1)
			return;
		if (host != NULL)
			host->NotifyPrimitiveAdded(screenIndex, newIndex);
		break;
	}
	case GuTreeCmd_DuplicatePrimitive:
	{
		if (kind != GuProjectTree_Primitive || elementIndex < 0)
			return;
		if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Background)
			return;
		const size_t newIndex = project.DuplicatePrimitive(screenIndex, (size_t)elementIndex);
		if (newIndex == (size_t)-1)
			return;
		if (host != NULL)
			host->NotifyPrimitiveAdded(screenIndex, newIndex);
		break;
	}
	case GuTreeCmd_DeletePrimitive:
	{
		if (kind != GuProjectTree_Primitive || elementIndex < 0)
			return;
		if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Background)
			return;
		const GuScreen* scr = project.GetScreen(screenIndex);
		const GuPrimitive* prim = (scr != NULL)
			? scr->GetPrimitive((size_t)elementIndex) : NULL;
		if (prim == NULL || prim->IsLocked())
			return;
		// Подпись в подтверждении — та же, что в дереве («Прямоугольник 1»).
		CString msg;
		msg.Format(_T("Удалить примитив «%s»?"),
			(LPCTSTR)PrimitiveTreeLabel(scr, (size_t)elementIndex));
		if (AfxMessageBox(msg, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
			return;
		if (!project.DeletePrimitive(screenIndex, (size_t)elementIndex))
			return;
		if (host != NULL)
			host->NotifyPrimitiveRemoved(screenIndex, (size_t)elementIndex);
		break;
	}
	default:
		return;
	}

	// Холст, свойства, строка состояния и выделение в дереве — по новому состоянию модели.
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();

	// Новый/соседний узел мог оказаться за пределами видимой части списка.
	const HTREEITEM hSel = GetSelectedItem();
	if (hSel != NULL)
		EnsureVisible(hSel);
}