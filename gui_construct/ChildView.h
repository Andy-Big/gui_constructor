// ChildView.h : холст конструктора CChildView (область экрана проекта).
//
// Холст рисует дисплей проекта (масштабируется), сетку, элементы, выделение
// и ручки изменения размера; обрабатывает выбор элемента, перетаскивание,
// изменение размера, пан и зум.

#pragma once

#include <vector>
#include "model/GuTypes.h"
#include "model/GuPrimitive.h"
#include "view/GuLogicalPixelDraw.h"
#include "view/GuLogicalSurface.h"

class GuScreen;	// модель экрана: нужна только в объявлении CollectElementVisualRects

class CChildView : public CWnd
{
public:
	CChildView();

public:
	int GetZoomPercent() const { return m_zoomPercent; }	// масштаб холста, % (25..800)
	// Установить масштаб с ограничением диапазона и перерисовать холст.
	void SetZoomPercent(int percent);
	// Обновить панели строки состояния (zoom, курсор, выделение).
	void RefreshDesignStatusBar();
	// Геометрия выделенного элемента изменилась — обновить статусбар и панель свойств.
	void NotifyElementGeometryChanged();
	// Логические координаты под курсором (FALSE — курсор вне дисплея).
	BOOL GetCanvasCursor(int& logicalX, int& logicalY) const;

	// --- Активный инструмент холста (панель «Инструменты») ---
	// «Выделение» — обычный режим холста (выбор/перетаскивание/ручки). Остальные
	// инструменты рисуют примитивы фона протяжкой и доступны только в слое «Фон»
	// (в слое «Элементы» кнопки погашены, слой сам не переключается).
	enum CanvasTool
	{
		ToolSelect = 0,		// режим выделения (по умолчанию, активен в обоих слоях)
		ToolPrimRect,		// рисовать прямоугольник фона
		ToolPrimCircle,		// рисовать круг фона
		ToolPrimLine,		// рисовать линию фона
		ToolPrimText,		// рисовать текстовый регион фона
		ToolPrimImage,		// рисовать изображение фона (без картинки, заглушка)
		ToolCount			// число инструментов (не значение)
	};
	// Текущий инструмент холста.
	CanvasTool GetActiveTool() const { return m_activeTool; }
	// Выбрать инструмент. Инструмент фигуры в слое «Элементы» игнорируется
	// (слой автоматически не переключается). Активная протяжка отменяется.
	void SetActiveTool(CanvasTool tool);
	// Сбросить инструмент на «Выделение» (Esc, смена слоя в дереве).
	// TRUE — до вызова был активен инструмент фигуры.
	BOOL CancelActiveTool();
	// TRUE — активен инструмент рисования фигуры (не «Выделение»).
	// (CancelActiveTool/SetActiveTool объявлены рядом.)
	BOOL IsDrawingToolActive() const { return m_activeTool != ToolSelect; }

	// «Копировать» выделенный элемент активного экрана в буфер проекта (Ctrl+C,
	// «Правка → Копировать»). Нужен главному окну: клавиатура обрабатывается в
	// CMainFrame::PreTranslateMessage, когда фокус на холсте, а не в полях ввода.
	void CopySelectedElement();
	// «Вырезать» выделенный элемент активного экрана (Ctrl+X, «Правка → Вырезать»):
	// копирует снимок в буфер и удаляет элемент без подтверждения. Работает только
	// в слое «Элементы» и для незафиксированного элемента; TRUE — элемент вырезан.
	BOOL CutSelectedElement();
	// «Вставить» элемент из буфера с центром в логической точке (логические px дисплея).
	// Создаёт новый элемент, обновляет дерево/холст/свойства. FALSE — буфер пуст,
	// активный слой не «Элементы» или модели не удалось вставить элемент.
	BOOL PasteElementAt(int logicalX, int logicalY);
	// «Вставить» элемент из буфера в центр дисплея (меню экрана в дереве,
	// Ctrl+V при курсоре вне холста).
	BOOL PasteElementAtCenter();
	// «Вставить» элемент из буфера под курсором (Ctrl+V с фокусом на холсте):
	// если курсор над дисплеем холста — центром в логическую точку под курсором,
	// иначе (курсор вне холста/дисплея) — в центр дисплея. FALSE — не вставлено.
	BOOL PasteElementAtCursor();

	// «Правка → Копировать/Вырезать/Вставить» по АКТИВНОМУ слою: в слое
	// «Элементы» работают с элементами (буфер элемента), в слое «Фон» — с
	// примитивами (буфер примитивов). Обработчики главного меню, панели
	// «Правка» и Ctrl+X/C/V на холсте вызывают именно эти методы.
	void CopySelectedObject();
	BOOL CutSelectedObject();
	BOOL PasteObjectAtCursor();
	// Delete на холсте по АКТИВНОМУ слою: в слое «Элементы» — удалить выделенный
	// элемент (или группу) общим путём OnProjectDeleteElement, в слое «Фон» —
	// удалить выделенный незафиксированный примитив (OnCanvasDeletePrimitive).
	// Вызывается из PreTranslateMessage при фокусе строго на холсте (иначе
	// акселератор VK_DELETE вёл бы только в команду удаления элемента) и из
	// OnKeyDown как дублирующий путь.
	void DeleteSelectedObject();

	// Копировать выделенный примитив активного экрана в буфер примитивов.
	void CopySelectedPrimitive();
	// Вырезать выделенный незафиксированный примитив: копирует в буфер и удаляет
	// без подтверждения. FALSE — активный слой не «Фон», примитив не выделен или
	// зафиксирован.
	BOOL CutSelectedPrimitive();
	// Вставить примитив из буфера с центром габарита в логической точке.
	BOOL PastePrimitiveAt(int logicalX, int logicalY);
	// Вставить примитив из буфера в центр дисплея.
	BOOL PastePrimitiveAtCenter();
	// Вставить примитив из буфера под курсором (как PasteElementAtCursor: над
	// дисплеем — в точку под курсором, иначе — в центр дисплея).
	BOOL PastePrimitiveAtCursor();

	// «Заморозить» кадр на время перетаскивания разделителя панелей.
	// Снимает копию клиента в память; пока заморозка активна, OnPaint выводит
	// этот снимок (сдвинутый под новый размер окна) вместо полной перерисовки —
	// иначе при SetRedraw(FALSE)/смене размера холст показывал бы фон родителя
	// (светло-серый COLOR_3DFACE) и «пропадал» до конца перетаскивания.
	void BeginSplitterFreeze();
	// Снять заморозку и перерисовать холст нормально (полный кадр).
	void EndSplitterFreeze();
	// TRUE — сейчас показывается замороженный снимок.
	BOOL IsSplitterFrozen() const { return m_freezeActive; }

protected:
	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);

public:
	virtual ~CChildView();

protected:
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnDestroy();
	afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnMButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnMButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg void OnKeyDown(UINT nKey, UINT nRepCnt, UINT nFlags);
	afx_msg UINT OnGetDlgCode();
	afx_msg void OnProjectAddElement();
	// Доступность «Проект → Добавить элемент» (и клавиши Insert): команда работает
	// только в активном слое «Элементы» (plan.md §7.3).
	afx_msg void OnUpdateProjectAddElement(CCmdUI* pCmdUI);
	afx_msg void OnProjectAddScreen();
	afx_msg void OnProjectDeleteScreen();
	afx_msg void OnUpdateProjectDeleteScreen(CCmdUI* pCmdUI);
	afx_msg void OnProjectPrevScreen();
	afx_msg void OnProjectNextScreen();
	afx_msg void OnProjectDeleteElement();
	afx_msg void OnUpdateProjectDeleteElement(CCmdUI* pCmdUI);
	// «Копировать стиль» / «Вставить стиль» выделенного элемента (контекстные меню
	// холста и дерева, клавиши Ctrl+Shift+C / Ctrl+Shift+V).
	afx_msg void OnProjectCopyStyle();
	afx_msg void OnProjectPasteStyle();
	afx_msg void OnUpdateProjectCopyStyle(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectPasteStyle(CCmdUI* pCmdUI);
	// Команды главного меню «Правка → Вырезать/Копировать/Вставить»: пока работают
	// только с выделенным элементом активного слоя «Элементы» (буфер элемента
	// GuProject). В будущем будут распространяться и на слой «Фон».
	afx_msg void OnEditCut();
	afx_msg void OnEditCopy();
	afx_msg void OnEditPaste();
	afx_msg void OnUpdateEditCut(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditCopy(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditPaste(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectPrevScreen(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectNextScreen(CCmdUI* pCmdUI);

	// --- Команды панели «Инструменты» (диапазон ID_TOOL_*) ---
	afx_msg void OnToolCommand(UINT nID);
	afx_msg void OnUpdateToolCommand(CCmdUI* pCmdUI);

	// --- Команды панели «Элементы» ---
	afx_msg void OnProjectOrderElement(UINT nID);
	afx_msg void OnUpdateProjectOrderElement(CCmdUI* pCmdUI);

	// --- Команды панели «Фон» ---
	afx_msg void OnProjectDuplicatePrimitive();
	afx_msg void OnProjectDeletePrimitive();
	afx_msg void OnProjectCopyPrimitiveStyle();
	afx_msg void OnProjectPastePrimitiveStyle();
	afx_msg void OnProjectOrderPrimitive(UINT nID);
	afx_msg void OnUpdateProjectDuplicatePrimitive(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectDeletePrimitive(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectCopyPrimitiveStyle(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectPastePrimitiveStyle(CCmdUI* pCmdUI);
	afx_msg void OnUpdateProjectOrderPrimitive(CCmdUI* pCmdUI);
	DECLARE_MESSAGE_MAP()

private:
	// Что делает текущее перетаскивание левой кнопкой.
	enum DragMode
	{
		DragNone = 0,		// ничего не тянем
		DragMove,			// перемещение элемента
		DragResizeCorner	// изменение размера за угол
	};

	// Индексы углов элемента (порядок совпадает с массивами в GuTypes).
	static const int kCornerNW = 0;	// левый верхний
	static const int kCornerNE = 1;	// правый верхний
	static const int kCornerSW = 2;	// левый нижний
	static const int kCornerSE = 3;	// правый нижний

	void GetDeviceRect(CRect& rectDevice) const;
	// Экранные координаты клиента → логические координаты дисплея.
	// FALSE, если точка вне дисплея проекта.
	BOOL ClientToLogical(const CPoint& clientPt, int& lx, int& ly) const;
	// TG_RECT inclusive → CRect для GDI (right/bottom exclusive).
	void LogicalToDevice(const GuRect& logical, CRect& deviceRc) const;
	void LogicalToDevicePoint(int logicalX, int logicalY, int& deviceX, int& deviceY) const;

	// Нарисовать весь холст: серый фон, дисплей, сетку, элементы, рамку.
	//
	// targetBits — пиксели целевого буфера кадра (top-down 32bpp DIB размером
	// targetWidth × targetHeight): в них раскрывается логический растр дисплея.
	// NULL — буфер не DIB (нет памяти), элементы выводятся только GDI-текстом.
	void DrawDesignCanvas(CDC& dc, DWORD* targetBits, int targetWidth, int targetHeight);
	// Нарисовать элементы активного экрана в логический растр и вывести его в кадр.
	// targetBits — см. DrawDesignCanvas; при GDI-тексте (нет каталога шрифтов)
	// накопленный растр выводится и очищается, чтобы надпись легла в правильном
	// порядке слоёв (fixes.md 2.1).
	void DrawElements(CDC& dc, const CRect& device, DWORD* targetBits, int targetWidth, int targetHeight);
	// Нарисовать примитивы фона активного экрана (слой ниже сетки и элементов).
	// Растеризаторы — 1:1 с ili9341 (view/GuPrimRaster), порядок вектора =
	// порядок перекрытия. Вызывается из DrawDesignCanvas до сетки.
	void DrawPrimitives(CDC& dc, const CRect& device, DWORD* targetBits, int targetWidth, int targetHeight);
	// Вывести нарисованные пиксели m_logicalSurface в буфер кадра (device-координаты)
	// и очистить растр. Область ограничивается клипом dc и видимой частью дисплея.
	// halfBlend == TRUE — пиксели смешиваются с кадром 50/50 (элементы в слое «Фон»
	// рисуются полупрозрачными, plan.md §7.3); FALSE — обычная запись
	// (примитивы фона всегда непрозрачны, как на МК).
	void FlushLogicalSurface(CDC& dc, const CRect& device, DWORD* targetBits, int targetWidth, int targetHeight,
		BOOL halfBlend);
	// Заливка и рамка элемента в логическом растре (превью как на TFT).
	void DrawElementFillAndBorder(GuLogicalSurface& surface, const GuRect& logicalOuter,
		int cornerRadiusLogical, int borderWidthLogical, COLORREF fillCr, COLORREF borderCr,
		GuLogicalFillPattern fillPattern = GuLogicalFill_Solid) const;
	// Пунктирная рамка выделения + ручки (lockedFixed — серый стиль).
	// showHandles = FALSE — рамка группы без ручек изменения размера.
	void DrawSelection(CDC& dc, const GuRect& logical, BOOL lockedFixed, BOOL showHandles);
	// Выделение примитива фона: пунктирная рамка по его габариту + ручки по виду
	// (Rect/Circle — четыре угловые, Line — две концевые).
	void DrawPrimitiveSelection(CDC& dc, const GuPrimitive& prim);
	// Одна квадратная ручка изменения размера с центром (cx, cy) и цветом заливки.
	void DrawHandle(CDC& dc, int cx, int cy, COLORREF color) const;

	// Максимум прямоугольников, которые объект реально занимает на кадре:
	// границы, область текста, нарисованные глифы, растянутый фон-BMP.
	// Объявлено здесь, потому что используется в объявлениях выше по классу.
	static const int kMaxVisualRects = 4;

	// Индекс элемента под логической точкой (-1 — нет); перебор сверху вниз.
	int HitTestElement(int lx, int ly) const;
	// Индекс примитива фона под логической точкой (-1 — нет). Перебор от последнего
	// (верхнего по z) к первому. Проверка идёт по ФИГУРЕ, а не по GetBoundsRect():
	// у круга — расстояние до центра, у линии — расстояние до отрезка, у
	// прямоугольника — попадание в фигуру. Допуск — kHitTolerancePx в DEVICE-
	// пикселях (пересчитывается в логические по текущему зуму), иначе линию
	// толщиной 1–2 px мышью не поймать (plan.md §7.3).
	int HitTestPrimitive(int lx, int ly) const;
	// Допуск хита в логических пикселях под текущий зум (>= 1).
	int HitToleranceLogicalPx() const;
	// Индекс угловой ручки под точкой клиента (-1 — нет).
	int HitTestResizeHandle(const CPoint& clientPt, const GuRect& logical) const;
	// Индекс ручки примитива под точкой клиента (-1 — нет). Ручки по видам:
	// Rect — четыре угловые (как у элемента), Circle — четыре угловые по описанному
	// квадрату (тяга меняет радиус), Line — две концевые.
	int HitTestPrimitiveHandle(const CPoint& clientPt, const GuPrimitive& prim) const;

	// Начать перетаскивание/изменение размера элемента.
	// collapseOnClick = TRUE — элемент кликнут внутри группы без Ctrl: при
	// отпускании без движения выделение схлопывается в этот элемент.
	void BeginDrag(DragMode mode, int elementIndex, int cornerIndex,
		const CPoint& clientPt, BOOL collapseOnClick = FALSE);
	// Пересчитать геометрию элемента по текущей позиции курсора.
	void UpdateDrag(const CPoint& clientPt);
	// Завершить перетаскивание и обновить связанные панели.
	void EndDrag(const CPoint& clientPt);

	// --- Примитивы фона: взаимодействие на холсте (plan.md §7.3) ---

	// Начать перетаскивание/изменение размера примитива. handleIndex: у Rect и
	// Circle — индекс угла описанного прямоугольника (kCorner*), у Line — индекс
	// конца (0 — x1/y1, 1 — x2/y2). При DragMove handleIndex не используется.
	void BeginPrimitiveDrag(DragMode mode, int primitiveIndex, int handleIndex, const CPoint& clientPt);
	// Пересчитать геометрию перетаскиваемого примитива по позиции курсора.
	void UpdatePrimitiveDrag(const CPoint& clientPt);
	// Перетаскивание примитива сейчас активно (нужно для ветвления UpdateDrag/EndDrag).
	BOOL IsPrimitiveDragActive() const { return m_dragPrimitiveIndex >= 0; }

	// Логические прямоугольники, которые примитив занимает на кадре (TG_RECT
	// inclusive) — для частичной инвалидации. У линии полоса РАСШИРЯЕТСЯ на
	// смещение параллельных Брезенхемов (-width/2 .. width-1-width/2) по меньшей
	// оси разброса, иначе от толстой линии остаются «хвосты».
	int CollectPrimitiveVisualRects(const GuScreen* scr, int index, GuRect outRects[kMaxVisualRects]);
	// Перерисовать полосу «было + стало» после правки геометрии примитива.
	void InvalidatePrimitiveVisualChange(const GuScreen* scr, int index,
		const GuRect* beforeRects, int beforeCount);

	// Сдвинуть выделенный примитив стрелками клавиатуры (правила те же, что у
	// элемента: без Shift — ровно dx/dy, с Shift — на линию сетки в сторону
	// движения). У линии двигаются оба конца, у круга — центр. FALSE — двигать нечего.
	BOOL NudgeSelectedPrimitive(int dx, int dy, BOOL snapToGrid);

	// Обработка клика левой кнопкой в активном слое «Фон» (ручки выделенного
	// примитива → попадание в примитив → снятие выделения). Вынесено из
	// OnLButtonDown, чтобы ветка слоя не раздувала общий обработчик.
	void OnLButtonDownBackground(CPoint point, int lx, int ly, BOOL inDevice);

	// --- Контекстное меню холста (правая кнопка мыши) ---

	// Показать меню экрана (правый клик мимо элементов в слое «Элементы»).
	// clientPt — точка нажатия в координатах клиента, logicalX/logicalY — её
	// логические координаты; inDevice = FALSE, если точка вне дисплея
	// (тогда новый элемент ставится в центр дисплея).
	void ShowCanvasScreenContextMenu(const CPoint& clientPt, int logicalX, int logicalY, BOOL inDevice);
	// Показать меню элемента (правый клик по элементу в слое «Элементы»).
	// elementIndex — элемент под курсором (он же становится выделенным),
	// clientPt — точка нажатия в координатах клиента (позиция меню).
	// Пункты: «Состояние отображения» (Enabled/Pressed/Disabled/Active),
	// «Зафиксирован», «Порядок» (Вперёд/Назад/На передний план/На задний план),
	// «Удалить» — с тем же подтверждением, что в контекстном меню дерева.
	void ShowCanvasElementContextMenu(int elementIndex, const CPoint& clientPt);
	// Вставить новый элемент 20×20 с центром в логической точке (logicalX, logicalY).
	// Общий путь для команды «Проект → Добавить элемент» и контекстного меню холста:
	// элемент создаётся с дефолтными размерами/свойствами и становится выделенным.
	// FALSE — активный слой не «Элементы» или экрана нет.
	BOOL AddNewElementAt(int logicalX, int logicalY);

	// Delete на холсте в слое «Фон»: удалить выделенный примитив (без диалога,
	// как Delete элемента; подтверждение есть только в дереве).
	void OnCanvasDeletePrimitive();

	// --- Инструменты рисования примитивов протяжкой ---
	// Начать/продолжить/завершить протяжку активным инструментом фигуры.
	void BeginPrimitiveDraw(const CPoint& clientPt, int logicalX, int logicalY);
	void UpdatePrimitiveDraw(const CPoint& clientPt);
	void FinishPrimitiveDraw(const CPoint& clientPt);
	// Взять текущую точку протяжки в логических координатах (с привязкой к сетке
	// и клэмпом к дисплею, если привязка включена). Возвращает FALSE, если
	// инструмент не фигура.
	BOOL GetDrawPoint(int rawLx, int rawLy, int& snappedX, int& snappedY) const;
	// Нарисовать пунктирный предпросмотр фигуры в кадре (DrawDesignCanvas).
	void DrawPrimitiveDrawPreview(CDC& dc) const;
	// Подтверждение добавления первого примитива в экран с пользовательской
	// функцией отрисовки (как в контекстном меню дерева). FALSE — пользователь
	// отказался. Используется всеми путями создания примитивов с холста.
	BOOL ConfirmAddPrimitiveAllowed() const;
	// Создать примитив дефолтного размера в логической точке (клик инструментом
	// без протяжки, «Добавить примитив» контекстного меню фона). FALSE — не слой
	// «Фон», отказ подтверждения или модель не смогла создать запись.
	BOOL AddNewPrimitiveAt(GuPrimitiveKind kind, int logicalX, int logicalY);

	// --- Команды порядка/примитивов ---
	// Действие порядка отрисовки: на шаг назад/вперёд, на задний/передний план.
	enum OrderAction
	{
		OrderBack = 0,	// на шаг назад (раньше в списке, ниже)
		OrderForward,	// на шаг вперёд (позже в списке, выше)
		OrderToBack,	// на задний план (в начало списка)
		OrderToFront	// на передний план (в конец списка)
	};
	// Доступность команд порядка для выделенных элементов (с учётом группы).
	void GetElementOrderAvailability(BOOL& canBack, BOOL& canForward,
		BOOL& canToBack, BOOL& canToFront) const;
	// Доступность команд порядка для выделенного примитива.
	void GetPrimitiveOrderAvailability(BOOL& canBack, BOOL& canForward,
		BOOL& canToBack, BOOL& canToFront) const;
	// Выполнить команду порядка для элементов; TRUE — порядок изменился.
	BOOL PerformElementOrder(OrderAction action);
	// Выполнить команду порядка для примитива; TRUE — порядок изменился.
	BOOL PerformPrimitiveOrder(OrderAction action);
	// Дублировать выделенный примитив (панель «Фон», контекстное меню).
	void DuplicateSelectedPrimitive();
	// Удалить выделенный примитив с подтверждением (контекстное меню).
	void DeleteSelectedPrimitiveWithConfirm();

	// --- Контекстное меню холста в слое «Фон» ---
	// Меню пустого фона: «Добавить примитив ▸ 5 видов», «Вставить скопированный
	// примитив», подменю «Сетка» (по аналогии с меню экрана слоя «Элементы»).
	void ShowCanvasBackgroundContextMenu(const CPoint& clientPt, int logicalX, int logicalY, BOOL inDevice);
	// Меню примитива (правый клик по примитиву): фиксация, порядок, стиль,
	// копировать/вырезать, дублировать, удалить — по аналогии с меню элемента.
	void ShowCanvasPrimitiveContextMenu(int primitiveIndex, const CPoint& clientPt);

	// --- Состояние инструмента и протяжки ---
	CanvasTool m_activeTool;		// активный инструмент (по умолчанию ToolSelect)
	BOOL m_drawingPrimitive;		// TRUE — идёт протяжка активным инструментом фигуры
	BOOL m_drawingDragged;			// TRUE — порог протяжки пройден (не клик)
	CPoint m_drawStartClient;		// точка нажатия в координатах клиента (порог)
	int m_drawStartX;				// стартовая точка протяжки, логические px
	int m_drawStartY;
	int m_drawCurX;					// текущая точка протяжки, логические px
	int m_drawCurY;

	int m_zoomPercent;							// текущий масштаб холста, %
	static const int kZoomMinPercent = 25;		// минимальный масштаб, %
	static const int kZoomMaxPercent = 800;		// максимальный масштаб, %
	// Запас device-пикселей для пунктирной рамки выделения и ручек: они рисуются
	// вокруг границ элемента, поэтому полоса инвалидации расширяется на эту величину.
	static const int kHandleSizePx = 6;			// размер ручки изменения размера, px
	// Допуск попадания мышью в примитив фона, DEVICE-пиксели (plan.md
	// §7.3): линию толщиной 1–2 px иначе не поймать — ручки перекрывают её целиком,
	// а на малом зуме логический пиксель физически мельче. Переводится в логические
	// пиксели по текущему зуму (HitToleranceLogicalPx).
	static const int kHitTolerancePx = 5;
	static const int kPanEdgeMarginPx = 50;		// минимальный зазор до края при пане, px
	static const int kPanWheelStepPx = 40;		// сдвиг пана за один шаг колеса, px

	// Экранные координаты четырёх углов прямоугольника: [i][0]=x, [i][1]=y.
	void LogicalToDeviceCornerPoints(const GuRect& logical, int corners[4][2]) const;
	// Сдвинуть панораму и ограничить её видимой областью.
	void AddPan(int deltaX, int deltaY);
	// Не дать уехать холсту за пределы клиентской области.
	void ClampPan();
	// Размер дисплея в экранных пикселях с учётом зума.
	void GetDeviceSize(int& devW, int& devH) const;

	DragMode m_dragMode;		// текущий режим перетаскивания
	int m_dragElementIndex;		// индекс элемента, по которому нажали (-1 — нет)
	int m_dragResizeCorner;		// индекс угла при изменении размера (-1 — нет)
	GuRect m_dragStartRect;		// геометрия элемента в начале перетаскивания (resize)
	// --- Групповое перетаскивание элементов (слой «Элементы») ---
	std::vector<int> m_dragElementIndices;		// индексы всех перетаскиваемых элементов (1 при resize)
	std::vector<GuRect> m_dragStartElementRects;	// исходная геометрия в том же порядке
	GuRect m_dragStartGroupBounds;	// объединённый габарит группы на начало DragMove
	BOOL m_dragGroupLocked;		// TRUE — в группе есть зафиксированный: перемещение запрещено
	BOOL m_dragCollapseOnClick;	// TRUE — при отпускании без движения схлопнуть выбор в один элемент
	int m_dragClickedElement;	// элемент, по которому нажали (для схлопывания выделения)
	// Примитив фона, который сейчас тянут (-1 — тянем не примитив, а элемент).
	// Состояние элемента и примитива живёт рядом: одновременно активно только одно
	// из двух, а хранить общий «вид выделения» в drag-состоянии незачем.
	int m_dragPrimitiveIndex;
	int m_dragPrimitiveHandle;	// ручка примитива (индекс угла/конца, -1 — перемещение)
	GuPrimitive m_dragStartPrim;	// снимок примитива в начале перетаскивания
	CPoint m_dragStartClient;	// позиция курсора в начале перетаскивания
	// TRUE — порог сдвига мыши (kDragThresholdPx) пройден, геометрия уже пересчитывается.
	// FALSE — кнопка нажата, но это ещё не перетаскивание: элемент не двигается и
	// не привязывается к сетке (иначе клик по элементу вне сетки сразу его «прыгал»).
	BOOL m_dragActivated;

	BOOL m_canvasCursorValid;	// TRUE — m_canvasCursorX/Y актуальны
	int  m_canvasCursorX;		// логический X под курсором
	int  m_canvasCursorY;		// логический Y под курсором

	// Обновить логические координаты курсора по точке клиента.
	void UpdateCanvasCursorFromPoint(CPoint clientPt);
	// Запросить у Windows уведомление WM_MOUSELEAVE (один раз на вход курсора).
	void EnableMouseLeaveTracking();
	// Определить, над какой ручкой находится курсор (для формы курсора).
	void UpdateHoverResizeHandle(CPoint clientPt);

	int      m_hoverResizeCorner;	// угол/ручка под курсором (-1 — нет); для примитива
									// это индекс его ручки (0..3 — угол, 0..1 — конец линии)
	HCURSOR  m_hCursorArrow;		// обычная стрелка
	HCURSOR  m_hCursorNWSE;			// курсор изменения размера NW-SE
	HCURSOR  m_hCursorNESW;			// курсор изменения размера NE-SW
	HCURSOR  m_hCursorPan;			// курсор панорамирования (средняя кнопка)

	int   m_panX;					// смещение панорамы по X от центра, px
	int   m_panY;					// смещение панорамы по Y от центра, px
	BOOL  m_middlePanActive;		// TRUE — идёт панорамирование средней кнопкой
	CPoint m_middlePanStartClient;	// позиция курсора в начале пана
	int   m_middlePanStartOffsetX;	// m_panX в начале пана
	int   m_middlePanStartOffsetY;	// m_panY в начале пана

	// --- Постоянный буфер кадра (fixes.md 2.2) ---
	//
	// Раньше OnPaint создавал CDC и CBitmap на каждый WM_PAINT — при drag это
	// десятки МБ аллокаций в секунду и нагрузка на менеджер GDI-объектов.
	// Теперь буфер живёт между кадрами и пересоздаётся только при смене размера
	// клиента (OnSize). В него рисуется ТОЛЬКО запрошенная инвалидацией полоса,
	// и она же переносится на экран одним BitBlt: остальные пиксели окна уже
	// актуальны, полный кадр на каждое движение мыши не нужен.
	//
	// Гарантировать TRUE — буфер готов к рисованию размера width×height;
	// FALSE — создать не удалось (мало памяти), вызывающий рисует напрямую в DC окна.
	BOOL EnsureFrameBuffer(int width, int height);
	// Освободить DC/битмап постоянного буфера (OnSize, OnDestroy).
	void ReleaseFrameBuffer();

	// Собрать логические прямоугольники, которые элемент РЕАЛЬНО занимает на кадре
	// (TG_RECT inclusive), — по ним строится полоса инвалидации.
	//
	// Почему не только GetPosition()/GetTextPosition(): текстовый рендер lcd_ui
	// центрирует надпись по её полной ширине и не урезает до области текста, поэтому
	// надпись может вылезти за GetTextPosition(); фон-BMP рисуется целиком от левого
	// верхнего угла и тоже бывает больше элемента. Без учёта этих частей при
	// перетаскивании от них остаются следы на прежнем месте.
	//
	// Параметры: scr — экран элемента (NULL — ничего не добавляется), index — индекс
	// элемента на экране, outRects — массив не менее kMaxVisualRects элементов.
	// Возвращает число заполненных прямоугольников (0..kMaxVisualRects).
	int CollectElementVisualRects(const GuScreen* scr, int index, GuRect outRects[kMaxVisualRects]);

	// Инвалидировать в device-координатах объединение логических прямоугольников
	// rects[0..count-1] (TG_RECT inclusive). Передаются все прямоугольники, которые
	// элемент занимает на кадре (см. CollectElementVisualRects) — и в прежнем, и в
	// новом положении: без этого на экране оставались бы «призраки» надписи.
	// Запас kHandleSizePx — на пунктирную рамку выделения и ручки: они выходят за
	// границы элемента, и без запаса оставались бы «хвосты» прежнего положения.
	// Пустое пересечение с клиентом не инвалидируется.
	void InvalidateLogicalBand(const GuRect* rects, int count);

	// Перерисовать полосу «было + стало» после правки геометрии элемента:
	// beforeRects[0..beforeCount-1] — снимок CollectElementVisualRects ДО правки,
	// после правки прямоугольники собираются заново. Вызывать сразу ПОСЛЕ
	// SetPosition, пока модель уже обновлена, а кадр ещё показывает старое.
	// scr — экран элемента, index — индекс элемента на экране.
	void InvalidateElementVisualChange(const GuScreen* scr, int index,
		const GuRect* beforeRects, int beforeCount);

	// Сдвинуть выделенный элемент стрелками клавиатуры.
	// dx/dy — смещение в ЛОГИЧЕСКИХ пикселях дисплея (dy > 0 — вниз); при
	// snapToGrid = TRUE используются только их ЗНАКИ (направление).
	// snapToGrid = TRUE (Shift) — левый верхний угол встаёт на ближайшую линию
	// сетки в сторону движения (GuRectSnapMoveDirection), шаг берётся из проекта;
	// FALSE — обычный сдвиг ровно на dx/dy (±1 px), привязка к сетке не применяется,
	// даже если она включена в проекте.
	// Возвращает TRUE, если клавиша обработана (есть выбранный незафиксированный
	// элемент); FALSE — двигать нечего.
	BOOL NudgeSelectedElement(int dx, int dy, BOOL snapToGrid);

	int      m_frameWidth;		// ширина постоянного буфера кадра, px (клиент)
	int      m_frameHeight;		// высота постоянного буфера кадра, px (клиент)
	CDC      m_frameDC;			// DC постоянного буфера кадра
	CBitmap  m_frameBmp;		// DIB-секция постоянного буфера кадра (top-down, 32 bpp)
	CBitmap* m_frameOldBmp;		// прежний битмап m_frameDC (восстанавливается при освобождении)
	DWORD*   m_frameBits;		// пиксели m_frameBmp (0x00RRGGBB) или NULL, если буфер не DIB

	// --- Логический растр дисплея (fixes.md 2.1) ---
	//
	// Элементы и lcd_ui-текст рисуются в память логического размера дисплея, а не
	// попиксельным GDI. Растр живёт между кадрами и пересоздаётся только при смене
	// размера дисплея (EnsureSize в DrawElements).
	GuLogicalSurface m_logicalSurface;

	// --- Замороженный кадр на время перетаскивания разделителя панелей ---
	//
	// Во время drag ширина холста меняется на каждом WM_MOUSEMOVE. Полная
	// отрисовка (сетка + элементы + текст) десятки раз в секунду не нужна:
	// снимаем кадр один раз в BeginSplitterFreeze() и выводим его же со сдвигом
	// на половину прироста клиента — дисплей центрируется, поэтому снимок встаёт
	// ровно туда, куда его поставила бы настоящая перерисовка.
	BOOL     m_freezeActive;		// TRUE — OnPaint выводит снимок, а не полный кадр
	CDC      m_freezeDC;			// совместимый DC со снимком клиента на начало drag
	CBitmap  m_freezeBmp;			// снимок клиента (DIB, ширина×высота на начало drag)
	CBitmap* m_freezeOldBmp;		// прежний битмап m_freezeDC (восстанавливается при снятии)
	DWORD*   m_freezeBits;			// пиксели m_freezeBmp (0x00RRGGBB) или NULL
	int      m_freezeWidth;			// ширина снимка, px
	int      m_freezeHeight;		// высота снимка, px
	// Освободить DC/битмап заморозки (общий код EndSplitterFreeze и деструктора).
	void ReleaseFreezeFrame();
};
