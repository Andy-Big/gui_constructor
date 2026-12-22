// GuProjectTreeCtrl.h : иерархия проекта (TG_CONFIG → экраны → элементы).

#pragma once

#include <vector>
#include "../model/GuTypes.h"

// Тип узла в дереве навигации редактора (не совпадает с prevscreen/childscreen tgui).
// Под экраном два узла-заголовка слоёв (plan.md §7.3): «Элементы» и «Фон».
// Галочка в подписи (☑/☐) показывает активный слой; это НЕ TVS_CHECKBOXES —
// чекбокс тогда появился бы у каждой строки (корень, экраны, элементы).
enum GuProjectTreeNodeKind
{
	GuProjectTree_Config = 1,			// корень «Настройки GUI» (GuTguiConfig)
	GuProjectTree_Screen = 2,			// экран проекта
	GuProjectTree_Element = 3,			// элемент на экране
	GuProjectTree_ElementsBranch = 4,	// узел-заголовок слоя «Элементы»
	GuProjectTree_BackgroundBranch = 5,	// узел-заголовок слоя «Фон»
	GuProjectTree_Primitive = 6			// графический примитив фона экрана
};

// Упаковать тип узла и индексы в LPARAM дерева (см. GuProjectTreePackData).
class GuProjectTreeCtrl : public CTreeCtrl
{
public:
	GuProjectTreeCtrl();

	// Полная перестройка (только новый документ / загрузка .guip).
	void RebuildFromProject();
	// Выделить узел по текущему выбору в GuProject (без TVN_SELCHANGED).
	void SyncSelectionFromProject();

	// Инкрементальные изменения состава/подписей (без DeleteAllItems).
	void OnScreenAdded(size_t screenIndex);
	void OnScreenRemoved(size_t removedScreenIndex);
	void OnScreenRenamed(size_t screenIndex);

	void OnElementAdded(size_t screenIndex, size_t elementIndex);
	void OnElementRemoved(size_t screenIndex, size_t removedElementIndex);
	void OnElementRenamed(size_t screenIndex, size_t elementIndex);

	// Примитивы фона: вставка/удаление в ветке «Фон» (без DeleteAllItems).
	void OnPrimitiveAdded(size_t screenIndex, size_t primitiveIndex);
	void OnPrimitiveRemoved(size_t screenIndex, size_t removedPrimitiveIndex);

	// Обновить представление активного слоя: подписи-галочки веток и серый цвет
	// пунктов неактивной ветки. Вызывается после смены слоя (клик по заголовку
	// или загрузка значения из профиля).
	void RefreshLayerPresentation();

	// Сделать активными экран screenIndex и слой layer.
	// Нужно перед выбором объекта, принадлежащего слою: узлы обеих веток видны
	// в дереве всегда, но изменять и выделять объект можно только в его слое.
	// screenIndex вне диапазона — экран не меняется (только слой).
	// Возвращает TRUE, если экран или слой действительно сменились; при смене
	// слоя активный слой сохраняется в профиль приложения (это состояние
	// инструмента, а не документа).
	BOOL ActivateScreenAndLayer(size_t screenIndex, GuCanvasLayer layer);

	// Порядок элементов экрана изменился НЕ через дерево (контекстное меню холста,
	// пункты подменю «Порядок»): перестроить ветку «Элементы» по модели и подсветить
	// выделенный объект. Модель порядок и индекс выделения уже пересчитала
	// (GuProject::MoveElement), дереву остаётся только показать результат.
	void OnElementOrderChanged(size_t screenIndex);
	// Порядок примитивов экрана изменился НЕ через дерево (панель инструментов,
	// подменю «Порядок» контекстного меню холста): перестроить ветку «Фон» по
	// модели — модель индексы выделения уже пересчитала.
	void OnPrimitiveOrderChanged(size_t screenIndex);

protected:
	afx_msg void OnSelchanged(NMHDR* pNMHDR, LRESULT* pResult);
	// Ctrl+клик по элементу дерева — добавить/убрать его в множественном выделении
	// (как Ctrl+клик на холсте); обычный клик — одиночный выбор через OnSelchanged.
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	// Начало перетаскивания узла (разрешено только для элементов экрана).
	afx_msg void OnBegindrag(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	// Правая кнопка мыши — контекстное меню экрана/элемента (с предварительным
	// выделением узла под курсором).
	afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
	// Потеря захвата мыши (Alt+Tab, меню и т.п.) — отмена перетаскивания.
	afx_msg void OnCaptureChanged(CWnd* pWnd);
	// Esc во время перетаскивания — отмена без изменения порядка;
	// Ctrl+↑ / Ctrl+↓ — сдвиг выделенного элемента в порядке отрисовки;
	// Delete — удаление выделенного экрана/элемента с подтверждением.
	afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
	// Серый текст пунктов неактивной ветки (NM_CUSTOMDRAW, CDDS_ITEMPREPAINT).
	afx_msg void OnCustomDraw(NMHDR* pNMHDR, LRESULT* pResult);
	DECLARE_MESSAGE_MAP()

private:
	void OnUserSelection(DWORD_PTR itemData);

	// Удалить выделенный узел по клавише Delete (через ExecuteContextCommand, чтобы
	// подтверждение и ограничения совпадали с контекстным меню).
	// Возвращает TRUE, если клавишу обработали; FALSE — удалять нечего (корень
	// конфигурации, единственный экран, зафиксированный элемент).
	BOOL DeleteSelectedItemByKeyboard();

	// Выполнить команду контекстного меню дерева.
	// cmd — идентификатор из GuProjectTreeContextCmd;
	// kind/screenIndex/elementIndex — узел, на котором было вызвано меню
	// (элемент — тот, на котором вызвано, а не обязательно выделенный).
	void ExecuteContextCommand(UINT cmd, GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex);

	// --- Перетаскивание элементов внутри экрана (порядок отрисовки) ---

	// Сдвинуть выделенный элемент на delta позиций в порядке отрисовки
	// (delta = -1 — к началу списка, +1 — к концу). Работает как перетаскивание:
	// меняет модель, перестраивает ветку экрана и обновляет холст.
	// Возвращает TRUE, если порядок изменился (или FALSE при неверном узле/на краю).
	BOOL MoveSelectedElementByKeyboard(int delta);

	// Сдвинуть выделенный ПРИМИТИВ на delta позиций в порядке отрисовки слоя «Фон»
	// (delta = -1 — раньше в списке, +1 — позже/поверх). Работает как перетаскивание:
	// меняет модель, перестраивает ветку «Фон» и обновляет холст.
	// Возвращает TRUE, если порядок изменился (FALSE — выделен не примитив или он на краю).
	BOOL MoveSelectedPrimitiveByKeyboard(int delta);

	// Обновить позицию вставки и линию-маркер под текущей точкой курсора.
	void UpdateDropMarker(CPoint point);
	// Вычислить позицию вставки slot по точке броска (клиентские координаты).
	// Возвращает FALSE, если бросать в это место нельзя (другой экран, корень и т.п.).
	BOOL ComputeDropSlot(CPoint point, size_t& slot, HTREEITEM& markerItem, BOOL& markerAfter) const;
	// Нарисовать линию вставки над/под узлом (2 px, как в Проводнике).
	void DrawDropMarker(HTREEITEM hItem, BOOL after);
	// Стереть нарисованную линию вставки (и сбросить её состояние).
	void EraseDropMarker();
	// Завершить перетаскивание: убрать «призрак», линию и захват мыши;
	// при applyDrop == TRUE применить новый порядок в модели и дереве.
	void EndElementDrag(BOOL applyDrop);
	// Перестроить ветку элементов экрана после смены порядка (без полного Rebuild).
	void RebuildElementBranch(size_t screenIndex);
	// Перестроить ветку «Фон» (после дублирования/смены порядка примитивов).
	void RebuildPrimitiveBranch(size_t screenIndex);

	BOOL EnsureConfigRoot();
	HTREEITEM GetScreenTreeItem(size_t screenIndex) const;
	// Узел-заголовок слоя «Элементы» экрана (первый ребёнок узла экрана).
	HTREEITEM GetElementBranchItem(size_t screenIndex) const;
	// Узел-заголовок слоя «Фон» экрана (второй ребёнок узла экрана).
	HTREEITEM GetBackgroundBranchItem(size_t screenIndex) const;
	// Элемент — N-й ребёнок ветки «Элементы» (а не экрана: элементы сдвинуты на уровень ниже).
	HTREEITEM GetElementTreeItem(size_t screenIndex, size_t elementIndex) const;
	// Примитив — N-й ребёнок ветки «Фон» (этап 1: ветка пуста, но функция нужна
	// для переиндексации и будущих операций).
	HTREEITEM GetPrimitiveTreeItem(size_t screenIndex, size_t primitiveIndex) const;
	void ReindexScreenBranchesFrom(size_t firstScreenIndex);
	// Перенумеровать элементы внутри ветки «Элементы» (данные узлов хранят индекс).
	void ReindexElementBranch(size_t screenIndex);
	// Перенумеровать примитивы внутри ветки «Фон».
	void ReindexPrimitiveBranch(size_t screenIndex);
	// Подпись узла-заголовка слоя: «☑ Элементы» у активного, «☐ Фон» у неактивного.
	static CString LayerBranchLabel(LPCTSTR title, BOOL active);
	// Обновить подпись ветки и раскрыть её (вызывается после переключения слоя).
	void UpdateLayerBranchLabels(size_t screenIndex);
	static CString ElementTreeLabel(const class GuElement* elem);
	// Подпись примитива: «Прямоугольник 1», «Круг 1», «Линия 1» — номер внутри
	// вида (пользователю важен «который по счёту круг», а не общий номер).
	static CString PrimitiveTreeLabel(const class GuScreen* scr, size_t primitiveIndex);

	void SetItemPackedData(HTREEITEM hItem, GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex);

	BOOL m_syncingSelection;
	HTREEITEM m_hConfigRoot;

	// --- Состояние перетаскивания элементов между строками дерева ---
	BOOL       m_dragActive;		// TRUE — идёт перетаскивание узла
	BOOL       m_dragPrimitive;		// TRUE — перетаскивается примитив («Фон»), FALSE — элемент
	size_t     m_dragScreenIndex;	// индекс экрана перетаскиваемого объекта
	size_t     m_dragFromIndex;		// исходный индекс элемента на экране
	CImageList* m_pDragImage;		// «призрак» узла при перетаскивании (владеет класс)
	BOOL       m_dropAllowed;		// TRUE — бросок в текущую позицию допустим
	size_t     m_dropSlot;			// позиция вставки (0..GetElementCount) для броска
	HTREEITEM  m_dropMarkerItem;	// узел, у которого нарисована линия вставки
	BOOL       m_dropMarkerAfter;	// TRUE — линия под узлом, FALSE — над узлом
	BOOL       m_dropMarkerValid;	// TRUE — линия сейчас нарисована (нужно стереть)
	CRect      m_dropMarkerRect;	// прямоугольник линии в клиентских координатах
};

// Упаковать тип узла и индексы в LPARAM дерева (см. GuProjectTreePackData):
// kind << 56 | screenIndex << 24 | (elementIndex + 1), 0 в поле элемента — «не элемент».
DWORD_PTR GuProjectTreePackData(GuProjectTreeNodeKind kind, size_t screenIndex, int elementIndex);
// Распаковать данные узла: elementIndex == -1 для экрана и корня конфигурации.
BOOL GuProjectTreeUnpackData(DWORD_PTR packed, GuProjectTreeNodeKind& kind, size_t& screenIndex, int& elementIndex);

class GuProject;	// объявление типа для параметра GuConfirmDeleteScreen (модель проекта)

// Подтверждение удаления экрана — общее для контекстного меню дерева и меню
// «Проект → Удалить экран», поэтому диалог живёт здесь, а не в двух местах.
// Текст перечисляет зависимые объекты (prevscreen/childscreen), ссылки на удалённый
// экран модель обнулит (GuProject::DeleteScreen, fixes.md P2.16).
// project — документ (только чтение); screenIndex — удаляемый экран.
// Возвращает TRUE, если пользователь подтвердил удаление; FALSE — отказался,
// экрана нет или он единственный в проекте.
BOOL GuConfirmDeleteScreen(const GuProject& project, size_t screenIndex);

// Подтверждение удаления элемента — тоже одно на две точки входа: контекстное
// меню дерева и контекстное меню элемента на холсте (кнопка «Удалить»).
// project — документ (только чтение); screenIndex/elementIndex — удаляемый элемент.
// Возвращает TRUE, если пользователь подтвердил удаление; FALSE — отказался,
// элемента нет или он зафиксирован («замок» группы «Дизайн»).
BOOL GuConfirmDeleteElement(const GuProject& project, size_t screenIndex, size_t elementIndex);

// Подтверждение удаления группы выбранных элементов (множественное выделение).
// project — документ (только чтение); screenIndex — активный экран;
// indices — индексы выбранных элементов. Возвращает TRUE, если пользователь
// подтвердил удаление; FALSE — отказался, набор пуст/невалиден или в нём есть
// зафиксированный элемент (операция блокируется целиком).
BOOL GuConfirmDeleteElements(const GuProject& project, size_t screenIndex,
	const std::vector<int>& indices);