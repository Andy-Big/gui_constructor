// ChildView.cpp : холст конструктора (размер = дисплей проекта, сетка, zoom).
//
// Система координат:
//   * логические координаты — пиксели дисплея проекта (0..width-1, 0..height-1);
//   * экранные (device) координаты — пиксели клиентской области холста с учётом зума.
// Связь: device = origin + MulDiv(logical, zoom, 100), где origin — левый верхний
// угол дисплея на клиенте (центр + панорама).

#include "stdafx.h"
#include "gui_construct.h"
#include "ChildView.h"
#include "view/GuLcdUiText.h"
#include "MainFrm.h"
#include "view/DesignHostWnd.h"
#include "view/GuProjectTreeCtrl.h"	// GuConfirmDeleteScreen — общий диалог удаления экрана
#include "view/GuPropertyUiStrings.h"	// подписи «Дизайн» — общие с панелью свойств
#include "Resource.h"
#include "model/GuProject.h"
#include "view/GuDesignUnderlayDraw.h"
#include "model/GuElement.h"
#include "model/GuScreen.h"
#include "model/GuRgb565.h"
#include "model/GuFileTrace.h"
#include "view/GuLogicalPixelDraw.h"
#include "view/GuLogicalSurface.h"
#include "view/GuPrimRaster.h"
#include "model/GuElementBgBmp.h"
#include <vector>
#include <math.h>	// sqrt — расстояние до отрезка в hit-test примитивов

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// Цвет фона холста вокруг дисплея (нейтральный серый). Один и тот же в
// DrawDesignCanvas, в замороженном кадре и при создании буфера кадра —
// иначе при обновлении полос на стыке были бы видны разные оттенки.
static const COLORREF kCanvasBackColor = RGB(160, 160, 160);

// Порог начала перетаскивания в ФИЗИЧЕСКИХ (экранных, device) пикселях: пока
// курсор не сдвинулся от точки нажатия хотя бы на столько по одной из осей,
// геометрия элемента не пересчитывается. Нужен из-за SetCapture в BeginDrag:
// WM_MOUSEMOVE приходит уже от «дрожания» мыши на 1 px, а с включённой привязкой
// к сетке элемент в этот момент сразу прыгал на ближайшие линии сетки, хотя
// пользователь всего лишь выделял элемент кликом. Порог считается в экранных
// пикселях (а не логических): он должен ощущаться одинаково при любом zoom.
static const int kDragThresholdPx = 2;

// Совпадают ли два логических прямоугольника (TG_RECT inclusive).
// Нужен, чтобы при drag не перерисовывать полосу, если элемент не сдвинулся
// ни на один логический пиксель (при малом zoom мышь успевает пройти
// несколько device-пикселей внутри одного логического).
static BOOL GuRectSame(const GuRect& a, const GuRect& b)
{
	return a.left == b.left && a.top == b.top
		&& a.right == b.right && a.bottom == b.bottom;
}

// Точка внутри прямоугольника со скруглением r (границы включительные, как TG_RECT).
// x1..x2/y1..y2 — внешние границы фигуры, r — радиус углов (0 — прямые углы).
// Возвращает TRUE, если точка попадает в силуэт. Используется hit-test примитивов:
// у обычного прямоугольника достаточно GuPointInRect, а со скруглением нужно
// отсечь угловые «вырезы» — иначе клик по пустому углу выделял бы фигуру.
static BOOL GuPointInRoundRectInclusive(int x, int y, int x1, int y1, int x2, int y2, int r)
{
	if (x1 > x2 || y1 > y2)
		return FALSE;	// вывернутый/пустой прямоугольник (например, сжатый контур)
	if (x < x1 || x > x2 || y < y1 || y > y2)
		return FALSE;
	if (r <= 0)
		return TRUE;

	// Точка вне угловых квадратов r×r попадает в «средние полосы» — там силуэт
	// совпадает с прямоугольником, проверять нечего.
	const BOOL inLeft = (x < x1 + r);
	const BOOL inRight = (x > x2 - r);
	const BOOL inTop = (y < y1 + r);
	const BOOL inBottom = (y > y2 - r);
	if (!inLeft && !inRight)
		return TRUE;	// середина по X: строка целиком внутри
	if (!inTop && !inBottom)
		return TRUE;	// середина по Y: столбец целиком внутри

	// Оба признака — точка в угловой зоне: сверяем с дугой угла. Центр дуги
	// совпадает с центром соответствующего углового квадрата r×r.
	const int ccx = inLeft ? (x1 + r) : (x2 - r);
	const int ccy = inTop ? (y1 + r) : (y2 - r);
	const int dx = x - ccx;
	const int dy = y - ccy;
	return (dx * dx + dy * dy) <= r * r;
}

// Расстояние от точки (px, py) до отрезка (x1,y1)-(x2,y2) в логических пикселях.
// Нужно для hit-test линии: она может быть под любым углом, а ограничивающий
// прямоугольник слишком «щедр» (клик вдали от диагональной линии её выделял).
// Двойные координаты — только для вычисления проекции; результат сравнивается
// с допуском в пикселях.
static double GuDistanceToSegment(double px, double py,
	double x1, double y1, double x2, double y2)
{
	const double dx = x2 - x1;
	const double dy = y2 - y1;
	const double lenSq = dx * dx + dy * dy;
	double t = 0.0;
	if (lenSq > 0.0)
	{
		// Проекция точки на прямую, ограниченная концами отрезка (t = 0..1).
		t = ((px - x1) * dx + (py - y1) * dy) / lenSq;
		if (t < 0.0)
			t = 0.0;
		else if (t > 1.0)
			t = 1.0;
	}
	const double cx = x1 + t * dx;
	const double cy = y1 + t * dy;
	return sqrt((px - cx) * (px - cx) + (py - cy) * (py - cy));
}

// Попадает ли логическая точка в примитив при допуске tol (логические px).
// Проверка по ФИГУРЕ, а не по габариту (plan.md §7.3, этап 2c):
//   * Rect — прямоугольник (со скруглением radius): заливка — вся площадь,
//     только контур — кромка толщиной borderWidth;
//   * Circle — расстояние до центра: заливка — <= r, только контур — полоса r-w..r;
//   * Line — расстояние до отрезка <= w/2 (толщина откладывается перпендикулярно).
// Допуск tol — «щедрый хит» для тонких линий: он расширяет фигуру наружу и
// углубляет кромку контура, чтобы клик рядом с линией её ловил.
static BOOL GuPrimitiveHitTestPoint(const GuPrimitive& prim, int lx, int ly, int tol)
{
	const BOOL hasFill = (prim.style & GuPrimStyle_Fill) != 0;
	const int width = (int)prim.borderWidth;

	switch (prim.kind)
	{
	case GuPrim_Circle:
	{
		const int dx = lx - (int)prim.x1;
		const int dy = ly - (int)prim.y1;
		const double dist = sqrt((double)dx * (double)dx + (double)dy * (double)dy);
		const double outer = (double)prim.radius + (double)tol;
		if (hasFill)
			return dist <= outer;
		// Только контур: кольцо [r - width, r], расширенное допуском с обеих сторон.
		const double inner = (double)prim.radius - (double)width - (double)tol;
		return dist <= outer && dist >= inner;
	}
	case GuPrim_Line:
	{
		const double dist = GuDistanceToSegment(lx, ly,
			prim.x1, prim.y1, prim.x2, prim.y2);
		// Толщина откладывается перпендикулярно отрезку: половина по каждую сторону.
		return dist <= (double)width / 2.0 + (double)tol;
	}
	case GuPrim_Rect:
	default:
	{
		const GuRect rc = prim.GetBoundsRect();
		const int r = (int)prim.radius;
		// Внешний силуэт, расширенный допуском: габарит + tol, радиус + tol
		// (расширение скруглённой фигуры эквивалентно росту радиуса).
		if (!GuPointInRoundRectInclusive(lx, ly,
			(int)rc.left - tol, (int)rc.top - tol,
			(int)rc.right + tol, (int)rc.bottom + tol, r + tol))
		{
			return FALSE;
		}
		if (hasFill)
			return TRUE;
		// Только контур: попадание — кромка между силуэтом и внутренней фигурой.
		// Внутренность, углублённая на tol, уже не «кромка» — исключаем.
		const int inset = width + tol;
		const int innerR = (r > inset) ? (r - inset) : 0;
		return !GuPointInRoundRectInclusive(lx, ly,
			(int)rc.left + inset, (int)rc.top + inset,
			(int)rc.right - inset, (int)rc.bottom - inset, innerR);
	}
	}
}

// Логические точки ручек примитива. Для Rect и Circle — четыре угла описанного
// прямоугольника (порядок kCornerNW/NE/SW/SE, как у элемента): тяга угла меняет
// пару границ, у круга — радиус. Для Line — два конца. У Image ручек нет:
// размеры примитива-картинки задаёт изображение (read only), двигать можно
// только перемещением.
// out — массив не менее 4 точек; возвращает число заполненных (0, 2 или 4).
static int GuPrimitiveHandlePoints(const GuPrimitive& prim, CPoint out[4])
{
	// Изображение с назначенной картинкой размером не редактируется (размер
	// равен размеру картинки). Изображение БЕЗ картинки — заглушка произвольного
	// размера, поэтому у него ручки как у прямоугольника.
	if (prim.kind == GuPrim_Image && !GuImageIsNone(prim.imageIndex))
		return 0;
	if (prim.kind == GuPrim_Line)
	{
		out[0] = CPoint((int)prim.x1, (int)prim.y1);
		out[1] = CPoint((int)prim.x2, (int)prim.y2);
		return 2;
	}
	const GuRect rc = prim.GetBoundsRect();
	out[0] = CPoint((int)rc.left, (int)rc.top);
	out[1] = CPoint((int)rc.right, (int)rc.top);
	out[2] = CPoint((int)rc.left, (int)rc.bottom);
	out[3] = CPoint((int)rc.right, (int)rc.bottom);
	return 4;
}

// «Угол» для формы курсора по ручке примитива. Для Rect и Circle ручка уже
// угловая и возвращается как есть. У линии ручки — концы отрезка (0/1), и форма
// курсора должна отражать НАПРАВЛЕНИЕ отрезка от другого конца: диагональ «\» —
// NWSE, «/» — NESW. Иначе конец одной и той же линии всегда показывал бы
// изменение размера по одной диагонали, в том числе когда линия перпендикулярна ей.
static int GuPrimitiveCursorCorner(const GuPrimitive& prim, int handle)
{
	if (prim.kind != GuPrim_Line || handle < 0)
		return handle;

	const int px = (handle == 0) ? (int)prim.x1 : (int)prim.x2;
	const int py = (handle == 0) ? (int)prim.y1 : (int)prim.y2;
	const int ox = (handle == 0) ? (int)prim.x2 : (int)prim.x1;
	const int oy = (handle == 0) ? (int)prim.y2 : (int)prim.y1;
	const int dx = px - ox;
	const int dy = py - oy;
	// dx * dy >= 0 — конец правее/ниже либо левее/выше другого: диагональ «\».
	// Возвращаем 0/1 — это значения CChildView::kCornerNW / kCornerNE (свободная
	// функция не имеет доступа к приватным членам класса, но числа совпадают).
	return (dx * dy >= 0) ? 0 : 1;
}

// Габарит, который примитив РЕАЛЬНО занимает на кадре (TG_RECT inclusive).
// У прямоугольника и круга контур растёт внутрь (§2.12), поэтому хватает
// GetBoundsRect. Линия исключение: DrawLine рисует пучок параллельных Брезенхемов
// со смещением -width/2 … width-1-width/2 по МЕНЬШЕЙ оси разброса, то есть растр
// выходит за габарит. Используется и отрисовкой выделения, и инвалидацией.
static void GuPrimitiveDrawnBounds(const GuPrimitive& prim, GuRect& bounds)
{
	bounds = prim.GetBoundsRect();
	if (prim.kind != GuPrim_Line)
		return;
	const int width = (int)prim.borderWidth;
	if (width <= 1 || (prim.style & GuPrimStyle_Border) == 0)
		return;

	// Та же арифметика, что в GuPrimDrawLine: half — в отрицательную сторону,
	// last — в положительную (для чётной ширины центральной линии нет).
	const int half = width / 2;
	const int last = (width - 1) - half;
	const int dx = abs((int)prim.x2 - (int)prim.x1);
	const int dy = abs((int)prim.y2 - (int)prim.y1);
	if (prim.x1 == prim.x2)
	{
		// Вертикальная линия: толщина по X.
		bounds.left = (INT16)((int)bounds.left - half);
		bounds.right = (INT16)((int)bounds.right + last);
	}
	else if (prim.y1 == prim.y2)
	{
		// Горизонтальная линия: толщина по Y.
		bounds.top = (INT16)((int)bounds.top - half);
		bounds.bottom = (INT16)((int)bounds.bottom + last);
	}
	else if (dx >= dy)
	{
		bounds.top = (INT16)((int)bounds.top - half);
		bounds.bottom = (INT16)((int)bounds.bottom + last);
	}
	else
	{
		bounds.left = (INT16)((int)bounds.left - half);
		bounds.right = (INT16)((int)bounds.right + last);
	}
}

// Совпадают ли два примитива по всем полям (включая стиль и цвета).
// Нужно, чтобы drag не инвалидировал полосу и не помечал документ изменённым,
// когда мышь прошла несколько device-пикселей внутри одного логического.
static BOOL GuPrimitiveSame(const GuPrimitive& a, const GuPrimitive& b)
{
	return a.kind == b.kind && a.style == b.style && a.flags == b.flags
		&& a.borderWidth == b.borderWidth && a.radius == b.radius
		&& a.colorFill == b.colorFill && a.colorBorder == b.colorBorder
		&& a.x1 == b.x1 && a.y1 == b.y1 && a.x2 == b.x2 && a.y2 == b.y2
		&& a.imageIndex == b.imageIndex;
}

// Привязать ОДНО значение к ближайшей линии сетки (шаг step > 1), в том числе
// отрицательное: у привязки концов линии и радиуса круга координаты бывают < 0
// во время перетаскивания, а деление отрицательных в C++ округляет к нулю и
// «ближайшая» линия получалась бы неверной (-5 при шаге 10 → 0 вместо -10).
static int GuSnapValueToGrid(int value, int step)
{
	if (step <= 1)
		return value;
	if (value >= 0)
		return ((value + step / 2) / step) * step;
	return -(((-value) + step / 2) / step) * step;
}

// Конструктор: стартовый зум 200 %, ничего не тащим, панорама в нуле.
CChildView::CChildView()
	: m_activeTool(ToolSelect)
	, m_drawingPrimitive(FALSE)
	, m_drawingDragged(FALSE)
	, m_drawStartClient(0, 0)
	, m_drawStartX(0)
	, m_drawStartY(0)
	, m_drawCurX(0)
	, m_drawCurY(0)
	, m_zoomPercent(200)
	, m_dragMode(DragNone)
	, m_dragElementIndex(-1)
	, m_dragResizeCorner(-1)
	, m_dragPrimitiveIndex(-1)
	, m_dragPrimitiveHandle(-1)
	, m_dragGroupLocked(FALSE)
	, m_dragCollapseOnClick(FALSE)
	, m_dragClickedElement(-1)
	, m_dragActivated(FALSE)
	, m_canvasCursorValid(FALSE)
	, m_canvasCursorX(0)
	, m_canvasCursorY(0)
	, m_hoverResizeCorner(-1)
	, m_hCursorArrow(::LoadCursor(NULL, IDC_ARROW))
	, m_hCursorNWSE(::LoadCursor(NULL, IDC_SIZENWSE))
	, m_hCursorNESW(::LoadCursor(NULL, IDC_SIZENESW))
	, m_hCursorPan(::LoadCursor(NULL, IDC_SIZEALL))
	, m_panX(0)
	, m_panY(0)
	, m_middlePanActive(FALSE)
	, m_frameOldBmp(NULL)
	, m_frameBits(NULL)
	, m_frameWidth(0)
	, m_frameHeight(0)
	, m_freezeActive(FALSE)
	, m_freezeOldBmp(NULL)
	, m_freezeBits(NULL)
	, m_freezeWidth(0)
	, m_freezeHeight(0)
{
}

CChildView::~CChildView()
{
	// Снимок заморозки мог остаться от незавершённого drag разделителя,
	// постоянный буфер кадра — от последней отрисовки.
	ReleaseFreezeFrame();
	ReleaseFrameBuffer();
}


BEGIN_MESSAGE_MAP(CChildView, CWnd)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_SIZE()
	ON_WM_DESTROY()
	ON_WM_MOUSEWHEEL()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_RBUTTONDOWN()
	ON_WM_MBUTTONDOWN()
	ON_WM_MBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_MOUSELEAVE()
	ON_WM_SETCURSOR()
	ON_WM_KEYDOWN()
	ON_WM_GETDLGCODE()
	ON_COMMAND(ID_PROJECT_ADD_ELEMENT, &CChildView::OnProjectAddElement)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_ADD_ELEMENT, &CChildView::OnUpdateProjectAddElement)
	ON_COMMAND(ID_PROJECT_ADD_SCREEN, &CChildView::OnProjectAddScreen)
	ON_COMMAND(ID_PROJECT_DELETE_SCREEN, &CChildView::OnProjectDeleteScreen)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_DELETE_SCREEN, &CChildView::OnUpdateProjectDeleteScreen)
	ON_COMMAND(ID_PROJECT_PREV_SCREEN, &CChildView::OnProjectPrevScreen)
	ON_COMMAND(ID_PROJECT_NEXT_SCREEN, &CChildView::OnProjectNextScreen)
	ON_COMMAND(ID_PROJECT_DELETE_ELEMENT, &CChildView::OnProjectDeleteElement)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_DELETE_ELEMENT, &CChildView::OnUpdateProjectDeleteElement)
	ON_COMMAND(ID_PROJECT_COPY_STYLE, &CChildView::OnProjectCopyStyle)
	ON_COMMAND(ID_PROJECT_PASTE_STYLE, &CChildView::OnProjectPasteStyle)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_COPY_STYLE, &CChildView::OnUpdateProjectCopyStyle)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_PASTE_STYLE, &CChildView::OnUpdateProjectPasteStyle)
	// Главное меню «Правка»: буфер элемента (пока только слой «Элементы»).
	ON_COMMAND(ID_EDIT_CUT, &CChildView::OnEditCut)
	ON_COMMAND(ID_EDIT_COPY, &CChildView::OnEditCopy)
	ON_COMMAND(ID_EDIT_PASTE, &CChildView::OnEditPaste)
	ON_UPDATE_COMMAND_UI(ID_EDIT_CUT, &CChildView::OnUpdateEditCut)
	ON_UPDATE_COMMAND_UI(ID_EDIT_COPY, &CChildView::OnUpdateEditCopy)
	ON_UPDATE_COMMAND_UI(ID_EDIT_PASTE, &CChildView::OnUpdateEditPaste)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_PREV_SCREEN, &CChildView::OnUpdateProjectPrevScreen)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_NEXT_SCREEN, &CChildView::OnUpdateProjectNextScreen)
	// Панель «Инструменты»: Выделение и 5 инструментов рисования примитивов фона.
	ON_COMMAND_RANGE(ID_TOOL_SELECT, ID_TOOL_PRIM_IMAGE, &CChildView::OnToolCommand)
	ON_UPDATE_COMMAND_UI_RANGE(ID_TOOL_SELECT, ID_TOOL_PRIM_IMAGE, &CChildView::OnUpdateToolCommand)
	// Панель «Элементы»: порядок отрисовки.
	ON_COMMAND_RANGE(ID_PROJECT_ORDER_ELEMENT_BACK, ID_PROJECT_ORDER_ELEMENT_TOFRONT, &CChildView::OnProjectOrderElement)
	ON_UPDATE_COMMAND_UI_RANGE(ID_PROJECT_ORDER_ELEMENT_BACK, ID_PROJECT_ORDER_ELEMENT_TOFRONT, &CChildView::OnUpdateProjectOrderElement)
	// Панель «Фон»: дублировать/удалить, стиль, порядок отрисовки примитивов.
	ON_COMMAND(ID_PROJECT_DUPLICATE_PRIMITIVE, &CChildView::OnProjectDuplicatePrimitive)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_DUPLICATE_PRIMITIVE, &CChildView::OnUpdateProjectDuplicatePrimitive)
	ON_COMMAND(ID_PROJECT_DELETE_PRIMITIVE, &CChildView::OnProjectDeletePrimitive)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_DELETE_PRIMITIVE, &CChildView::OnUpdateProjectDeletePrimitive)
	ON_COMMAND(ID_PROJECT_COPY_PRIM_STYLE, &CChildView::OnProjectCopyPrimitiveStyle)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_COPY_PRIM_STYLE, &CChildView::OnUpdateProjectCopyPrimitiveStyle)
	ON_COMMAND(ID_PROJECT_PASTE_PRIM_STYLE, &CChildView::OnProjectPastePrimitiveStyle)
	ON_UPDATE_COMMAND_UI(ID_PROJECT_PASTE_PRIM_STYLE, &CChildView::OnUpdateProjectPastePrimitiveStyle)
	ON_COMMAND_RANGE(ID_PROJECT_ORDER_PRIMITIVE_BACK, ID_PROJECT_ORDER_PRIMITIVE_TOFRONT, &CChildView::OnProjectOrderPrimitive)
	ON_UPDATE_COMMAND_UI_RANGE(ID_PROJECT_ORDER_PRIMITIVE_BACK, ID_PROJECT_ORDER_PRIMITIVE_TOFRONT, &CChildView::OnUpdateProjectOrderPrimitive)
END_MESSAGE_MAP()


// Снять копию клиента холста для показа во время перетаскивания разделителя панелей.
//
// Зачем: при drag ширина холста меняется на каждом движении мыши, а полная
// отрисовка (сетка + элементы + lcd_ui-текст) слишком дорога для десятков кадров
// в секунду. Отключать перерисовку (SetRedraw(FALSE)) нельзя: незакрытые пиксели
// показывает фон родителя (COLOR_3DFACE, светло-серый) — холст «исчезает» до
// конца перетаскивания. Поэтому запоминаем готовый кадр и выводим его со сдвигом.
//
// Параметров и возвращаемого значения нет: при невозможности снять снимок
// (нет окна/памяти) заморозка просто не включается — холст будет перерисовываться
// обычным путём.
void CChildView::BeginSplitterFreeze()
{
	if (m_freezeActive || !GetSafeHwnd())
		return;

	CRect client;
	GetClientRect(&client);
	if (client.IsRectEmpty())
		return;

	// Снимок по размеру текущего клиента. Рисуем кадр в память тем же кодом, что и
	// OnPaint, а не читаем окно через BitBlt: чтение из window-DC зависит от DWM и
	// перекрытий и могло вернуть пустое/чужое содержимое.
	//
	// Снимок — 32-битный DIB: в него DrawDesignCanvas пишет раскрытый логический
	// растр напрямую в память (fixes.md 2.1), поэтому у снимка нужен указатель на
	// пиксели, а не обычный совместимый битмап.
	ReleaseFreezeFrame();

	CClientDC screenDC(this);
	if (!m_freezeDC.CreateCompatibleDC(&screenDC))
		return;

	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = client.Width();
	bmi.bmiHeader.biHeight = -client.Height();	// top-down
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void* bits = NULL;
	HBITMAP hbm = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (hbm == NULL || bits == NULL)
	{
		if (hbm != NULL)
			::DeleteObject(hbm);
		m_freezeDC.DeleteDC();
		return;
	}

	m_freezeBmp.Attach(hbm);
	m_freezeBits = reinterpret_cast<DWORD*>(bits);
	// В DC должен быть выбран наш битмап (CBitmap без владельца-DC сам не встанет).
	m_freezeOldBmp = m_freezeDC.SelectObject(&m_freezeBmp);
	m_freezeWidth = client.Width();
	m_freezeHeight = client.Height();

	DrawDesignCanvas(m_freezeDC, m_freezeBits, m_freezeWidth, m_freezeHeight);
	m_freezeActive = TRUE;
}

// Освободить GDI-объекты заморозки: сначала вернуть DC прежний битмап,
// иначе DeleteDC с чужим выбранным битмапом — утечка/ошибка GDI.
void CChildView::ReleaseFreezeFrame()
{
	if (m_freezeDC.GetSafeHdc() != NULL && m_freezeOldBmp != NULL)
		m_freezeDC.SelectObject(m_freezeOldBmp);
	m_freezeOldBmp = NULL;

	if (m_freezeBmp.GetSafeHandle() != NULL)
		m_freezeBmp.DeleteObject();
	if (m_freezeDC.GetSafeHdc() != NULL)
		m_freezeDC.DeleteDC();

	m_freezeBits = NULL;
	m_freezeWidth = 0;
	m_freezeHeight = 0;
}

// Снять заморозку: освободить снимок и один раз перерисовать холст целиком.
void CChildView::EndSplitterFreeze()
{
	if (!m_freezeActive)
		return;
	m_freezeActive = FALSE;
	ReleaseFreezeFrame();
	Invalidate(FALSE);
	// Кадр нужен сразу: после отпускания кнопки разделителя холст не должен
	// показывать пустую область до следующего WM_PAINT.
	UpdateWindow();
}

// Подготовить постоянный буфер кадра размера width×height.
//
// Буфер нужен, потому что OnPaint вызывается десятки раз в секунду при drag,
// панорамировании и движении разделителя: создавать на каждый кадр CDC+CBitmap
// размером клиента — это десятки мегабайт аллокаций в секунду и рост нагрузки
// на менеджер GDI-объектов. Здесь объекты создаются один раз и живут до смены
// размера клиента (OnSize → ReleaseFrameBuffer).
//
// Параметры: width/height — размер клиентской области, px (> 0).
// Возвращает TRUE, если буфер готов к рисованию; FALSE — создать не удалось
// (нет памяти/DC), тогда вызывающий рисует напрямую в DC окна.
BOOL CChildView::EnsureFrameBuffer(int width, int height)
{
	if (width <= 0 || height <= 0)
		return FALSE;

	// Размер тот же — пересоздавать нечего (самый частый случай).
	if (m_frameBmp.GetSafeHandle() != NULL
		&& m_frameWidth == width && m_frameHeight == height)
		return TRUE;

	ReleaseFrameBuffer();

	CClientDC screenDC(this);
	if (!m_frameDC.CreateCompatibleDC(&screenDC))
		return FALSE;

	// Именно DIB-секция, а не CreateCompatibleBitmap: в её пиксели ChildView
	// напрямую раскрывает логический растр (m_logicalSurface), не вызывая GDI
	// на каждый логический пиксель. GDI (сетка, подложка, рамка, выделение)
	// рисует в этот же DC — DIB для него обычная поверхность.
	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height;	// top-down: строка 0 — верхняя
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void* bits = NULL;
	HBITMAP hbm = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (hbm == NULL || bits == NULL)
	{
		if (hbm != NULL)
			::DeleteObject(hbm);
		m_frameDC.DeleteDC();
		return FALSE;
	}

	m_frameBmp.Attach(hbm);
	m_frameBits = reinterpret_cast<DWORD*>(bits);
	// В DC обязательно выбрать наш битмап, иначе рисование уйдёт в тот, что
	// достался от CreateCompatibleDC (1×1 монохромный).
	m_frameOldBmp = m_frameDC.SelectObject(&m_frameBmp);
	m_frameWidth = width;
	m_frameHeight = height;

	// Содержимое нового битмапа не определено. Заливаем фон целиком: если первый
	// кадр окажется частичным (инвалидирован небольшой прямоугольник), в остальной
	// области буфера не должно остаться мусора, который мог бы попасть на экран
	// при последующем объединении областей.
	m_frameDC.FillSolidRect(0, 0, width, height, kCanvasBackColor);
	return TRUE;
}

// Освободить постоянный буфер кадра. Сначала возвращаем DC прежний битмап —
// DeleteDC с чужим выбранным битмапом даёт утечку GDI-объектов.
void CChildView::ReleaseFrameBuffer()
{
	if (m_frameDC.GetSafeHdc() != NULL && m_frameOldBmp != NULL)
		m_frameDC.SelectObject(m_frameOldBmp);
	m_frameOldBmp = NULL;

	if (m_frameBmp.GetSafeHandle() != NULL)
		m_frameBmp.DeleteObject();
	if (m_frameDC.GetSafeHdc() != NULL)
		m_frameDC.DeleteDC();

	m_frameBits = NULL;
	m_frameWidth = 0;
	m_frameHeight = 0;
}

// Собрать логические прямоугольники, которые элемент реально занимает на кадре.
//
// Параметры: scr — экран элемента (NULL — ничего не добавляется); index — индекс
// элемента на экране; outRects — массив не менее kMaxVisualRects элементов.
// Возвращает число заполненных прямоугольников (0..kMaxVisualRects).
//
// Почему недостаточно GetPosition() и GetTextPosition(): рендер lcd_ui центрирует
// надпись по её ПОЛНОЙ ширине (MeasureTextWidth) и не урезает до rectWidth, поэтому
// при выравнивании Center/Right надпись выходит за область текста. То же с фоном-BMP:
// он рисуется целиком от левого верхнего угла элемента и может быть больше него.
// Если инвалидировать только «официальные» прямоугольники, после перетаскивания
// от этих частей остаются следы на прежнем месте (визуальный баг).
int CChildView::CollectElementVisualRects(const GuScreen* scr, int index, GuRect outRects[kMaxVisualRects])
{
	if (scr == NULL || outRects == NULL || index < 0)
		return 0;
	const GuElement* elem = scr->GetElement((size_t)index);
	if (elem == NULL)
		return 0;

	int count = 0;

	// 1. Границы элемента: заливка/рамка/скругление рисуются в GetPosition().
	const GuRect& pos = elem->GetPosition();
	outRects[count++] = pos;

	// 2. Область текста как таковая (в режиме «Весь элемент» она совпадает с
	// элементом, но может быть задана и отдельно — за пределами рамки).
	// Пустую/вывернутую (right < left при нулевой ширине) не добавляем: такой
	// прямоугольник испортил бы объединение и потерял бы всю инвалидацию.
	const GuRect textRect = elem->GetTextPosition();
	if (textRect.right >= textRect.left && textRect.bottom >= textRect.top)
		outRects[count++] = textRect;

	// Состояние предпросмотра из группы «Дизайн» — то же, что берёт DrawElements,
	// и с той же поправкой на options.repaintonpress (Pressed без флага → Enabled).
	const GuVisualState vis = elem->GetPreviewVisualState(scr->GetElementDesignPreviewState(index));
	const GuBgPaint bgPaint = elem->GetBgPaint();

	// 3. Реально занятые глифы. Для lcd_ui спрашиваем точные границы у того же
	// раскладчика, что и в отрисовке; для GDI-пути DrawText с DT_END_ELLIPSIS
	// подрезает строку по области текста, поэтому области текста достаточно.
	const CString& label = elem->GetTextUtf8();
	if (!label.IsEmpty())
	{
		GuProject& project = GuGetProject();
		const GuFont drawFont = project.ResolveElementDrawFont(elem, scr);
		const GuLcdUiFontBitmap* pLcdFont = project.GetFontBitmapForDraw(drawFont);
		if (pLcdFont != NULL && project.IsFontSelectionEnabled())
		{
			// Опции должны совпадать с DrawElements: TransBack при фоне не «Заливка»
			// (на границы глифов это не влияет, но пусть ветки не расходятся).
			UINT16 lcdOpt = GuLcdUiText_Regular;
			if (bgPaint != GuBgPaint_Fill)
				lcdOpt = GuLcdUiText_TransBack;

			GuRect glyphRect;
			if (GuLcdUiText::MeasureDrawnRect(
				*pLcdFont, label, textRect,
				elem->GetTextAlignH(), elem->GetTextAlignV(), lcdOpt,
				(int)project.GetDisplayWidth(), (int)project.GetDisplayHeight(),
				glyphRect))
			{
				outRects[count++] = glyphRect;
			}
		}
	}

	// 4. Фон-BMP: как на МК рисуется целиком, от левого верхнего угла элемента,
	// без обрезки по рамке элемента (отсекается только краем дисплея).
	if (bgPaint == GuBgPaint_Image)
	{
		// Индекс записи в таблице IMAGE (.guip v17); байты берутся из той же таблицы.
		const UINT16 imageIndex = elem->GetBgImageIndexForVisualState(vis);
		if (!GuImageIsNone(imageIndex))
		{
			GuProject& project = GuGetProject();
			const GuElementBgBmp* pBgBmp = NULL;
			const GuImageResource* pImage = project.GetResources().GetImage(imageIndex);
			if (pImage != NULL)
				GuElementBgBmpCache::GetOrLoad(imageIndex, pImage->m_bytes,
					project.GetResourcesRevision(), pBgBmp);
			if (pBgBmp != NULL && pBgBmp->IsLoaded())
			{
				// GetWidth/Height — UINT32; в INT16 TG_RECT реалистичные растры влезают,
				// но пределы ограничиваем, чтобы не получить переполнение.
				const UINT32 imgW = min(pBgBmp->GetWidth(), 0x7FFF);
				const UINT32 imgH = min(pBgBmp->GetHeight(), 0x7FFF);
				GuRect bmpRect;
				bmpRect.left = pos.left;
				bmpRect.top = pos.top;
				bmpRect.right = (INT16)min((int)pos.left + (int)imgW - 1, 0x7FFF);
				bmpRect.bottom = (INT16)min((int)pos.top + (int)imgH - 1, 0x7FFF);
				outRects[count++] = bmpRect;
			}
		}
	}

	return count;
}

// Инвалидировать объединение логических прямоугольников (fixes.md 2.2).
//
// Параметры: rects — массив прямоугольников (TG_RECT inclusive), count — их число.
// Возвращаемого значения нет.
//
// Почему массивом: передаются все прямоугольники, которые элемент занимает на
// кадре (CollectElementVisualRects) — и в прежнем, и в новом положении: при
// перетаскивании элемент «уезжает» из старого места, значит стереть его нужно и там.
// Почему запас kHandleSizePx: пунктирная рамка и квадратные ручки рисуются вокруг
// границ элемента (ручка центрирована на углу), без запаса остались бы «хвосты»
// от прошлого положения выделения.
void CChildView::InvalidateLogicalBand(const GuRect* rects, int count)
{
	if (rects == NULL || count <= 0)
		return;

	// Объединение в device-координатах: LogicalToDevice учитывает zoom и панораму.
	CRect band;
	BOOL hasBand = FALSE;
	for (int i = 0; i < count; ++i)
	{
		CRect rc;
		LogicalToDevice(rects[i], rc);
		if (!hasBand)
		{
			band = rc;
			hasBand = TRUE;
		}
		else
			band.UnionRect(&band, &rc);
	}
	if (!hasBand)
		return;

	band.InflateRect(kHandleSizePx, kHandleSizePx);

	// За пределами клиента перерисовывать нечего.
	CRect client;
	GetClientRect(&client);
	band.IntersectRect(&band, &client);
	if (!band.IsRectEmpty())
		InvalidateRect(&band, FALSE);
}

// Перерисовать полосу «было + стало» после правки геометрии элемента.
//
// Параметры: scr — экран, на котором лежит элемент; index — его индекс на экране;
// beforeRects/beforeCount — снимок CollectElementVisualRects ДО правки.
// Возвращаемого значения нет.
//
// В одну полосу складываются прямоугольники прежнего и нового положения: элемент
// нужно стереть там, где он был, и нарисовать там, где он стал. Вызывать сразу
// ПОСЛЕ SetPosition — тогда «стало» собирается по уже обновлённой модели, а кадр
// ещё показывает старое состояние.
void CChildView::InvalidateElementVisualChange(const GuScreen* scr, int index,
	const GuRect* beforeRects, int beforeCount)
{
	GuRect afterRects[kMaxVisualRects];
	const int afterCount = CollectElementVisualRects(scr, index, afterRects);

	// Полосы собираются по факту: нулевые/вывернутые прямоугольники (например,
	// отсутствующий текст или фон-BMP) в массив не добавляются, поэтому band не
	// содержит «пустышек» в (0,0).
	GuRect band[kMaxVisualRects * 2];
	int bandCount = 0;
	for (int i = 0; i < beforeCount; ++i)
		band[bandCount++] = beforeRects[i];
	for (int i = 0; i < afterCount; ++i)
		band[bandCount++] = afterRects[i];
	InvalidateLogicalBand(band, bandCount);
}

// Собрать логические прямоугольники, которые примитив реально занимает на кадре.
//
// Параметры: scr — экран примитива (NULL — ничего не добавляется); index — индекс
// примитива; outRects — массив не менее kMaxVisualRects элементов.
// Возвращает число заполненных прямоугольников (0..kMaxVisualRects).
//
// Обычно одна полоса: у фигуры всё изображение укладывается в габарит. У линии
// габарит расширяется на смещение толщины (GuPrimitiveDrawnBounds) — иначе после
// перетаскивания от толстого отрезка остаются «хвосты» на прежнем месте.
//
// Текст — исключение: DrawStringInRect центрирует надпись по ПОЛНОЙ измеренной
// ширине (не урезая до региона) и переносит по экрану, поэтому глифы могут выйти
// за габарит вправо/вниз. Для него добавляется вторая полоса — MeasureDrawnRect
// из того же кэша раскладки, что и отрисовка (fixes.md 2.5).
int CChildView::CollectPrimitiveVisualRects(const GuScreen* scr, int index, GuRect outRects[kMaxVisualRects])
{
	if (scr == NULL || outRects == NULL || index < 0)
		return 0;
	const GuPrimitive* prim = scr->GetPrimitive((size_t)index);
	if (prim == NULL)
		return 0;

	GuPrimitiveDrawnBounds(*prim, outRects[0]);

	if (prim->kind == GuPrim_Text && !prim->text.IsEmpty())
	{
		const GuProject& roProject = GuGetProject();
		const GuFont drawFont = roProject.ResolvePrimitiveDrawFont(prim, scr);
		const GuLcdUiFontBitmap* pFont = roProject.GetFontBitmapForDraw(drawFont);
		if (pFont != NULL && roProject.IsFontSelectionEnabled())
		{
			GuRect glyphs;
			if (GuLcdUiText::MeasureDrawnRect(*pFont, prim->text, prim->GetBoundsRect(),
					prim->alignH, prim->alignV, GuLcdUiText_Regular,
					(int)roProject.GetDisplayWidth(), (int)roProject.GetDisplayHeight(), glyphs))
			{
				outRects[1] = glyphs;
				return 2;
			}
		}
	}
	return 1;
}

// Перерисовать полосу «было + стало» после правки геометрии примитива.
// beforeRects/beforeCount — снимок CollectPrimitiveVisualRects ДО правки; после
// правки прямоугольник собирается заново. Вызывать сразу ПОСЛЕ записи в модель.
void CChildView::InvalidatePrimitiveVisualChange(const GuScreen* scr, int index,
	const GuRect* beforeRects, int beforeCount)
{
	GuRect afterRects[kMaxVisualRects];
	const int afterCount = CollectPrimitiveVisualRects(scr, index, afterRects);

	GuRect band[kMaxVisualRects * 2];
	int bandCount = 0;
	for (int i = 0; i < beforeCount; ++i)
		band[bandCount++] = beforeRects[i];
	for (int i = 0; i < afterCount; ++i)
		band[bandCount++] = afterRects[i];
	InvalidateLogicalBand(band, bandCount);
}

// Регистрация класса окна холста: двойные клики и собственная перерисовка по размеру.
BOOL CChildView::PreCreateWindow(CREATESTRUCT& cs)
{
	if (!CWnd::PreCreateWindow(cs))
		return FALSE;

	cs.dwExStyle |= WS_EX_CLIENTEDGE;
	cs.style &= ~WS_BORDER;
	cs.lpszClass = AfxRegisterWndClass(CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS,
		::LoadCursor(NULL, IDC_ARROW), reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1), NULL);

	return TRUE;
}

// Холст сам хочет получать стрелки и символьный ввод (Delete и т.п.).
UINT CChildView::OnGetDlgCode()
{
	return DLGC_WANTARROWS | DLGC_WANTCHARS | CWnd::OnGetDlgCode();
}

// Задать масштаб холста с ограничением kZoomMinPercent..kZoomMaxPercent.
// Перерисовка выполняется целиком, панорама пересчитывается под новый размер.
void CChildView::SetZoomPercent(int percent)
{
	if (percent < kZoomMinPercent)
		percent = kZoomMinPercent;
	if (percent > kZoomMaxPercent)
		percent = kZoomMaxPercent;
	if (m_zoomPercent == percent)
		return;
	m_zoomPercent = percent;
	ClampPan();
	Invalidate(FALSE);
	RefreshDesignStatusBar();
}

// Попросить главное окно обновить панели строки состояния.
void CChildView::RefreshDesignStatusBar()
{
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->UpdateDesignStatusBar();
}

// После изменения геометрии элемента обновляем статусбар и панель свойств
// (панель показывает X/Y/Ш/В, они могли измениться при drag).
void CChildView::NotifyElementGeometryChanged()
{
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->UpdateDesignStatusBar();
		pFrame->SyncPropertiesPaneGeometry();
	}
}

// Логические координаты курсора для статусбара.
// Возвращает FALSE, если курсор ушёл за пределы дисплея (или данных нет).
BOOL CChildView::GetCanvasCursor(int& logicalX, int& logicalY) const
{
	if (!m_canvasCursorValid)
		return FALSE;
	logicalX = m_canvasCursorX;
	logicalY = m_canvasCursorY;
	return TRUE;
}

// Определить угол/ручку выделенного объекта под курсором (для формы курсора).
// При активном изменении размера фиксируем ручку, за которую взялись.
void CChildView::UpdateHoverResizeHandle(CPoint clientPt)
{
	int hot = -1;
	// В режиме рисования фигуры ручки выделенного объекта не «горячие»: клик
	// создаёт примитив, а не изменяет размер.
	if (m_activeTool != ToolSelect || m_drawingPrimitive)
	{
		m_hoverResizeCorner = -1;
		return;
	}
	if (m_dragMode == DragResizeCorner)
	{
		// Тянем ручку — курсор не должен «перескакивать» на форму другой ручки,
		// пока кнопка нажата.
		if (IsPrimitiveDragActive())
		{
			const GuScreen* scr = GuGetProject().GetActiveScreen();
			const GuPrimitive* prim = (scr != NULL)
				? scr->GetPrimitive((size_t)m_dragPrimitiveIndex) : NULL;
			hot = (prim != NULL)
				? GuPrimitiveCursorCorner(*prim, m_dragPrimitiveHandle)
				: m_dragPrimitiveHandle;
		}
		else
			hot = m_dragResizeCorner;
	}
	else
	{
		const GuProject& project = GuGetProject();
		const GuScreen* scr = project.GetActiveScreen();
		if (project.GetActiveLayer() == GuCanvasLayer_Elements)
		{
			const int sel = project.GetSelectedElementIndex();
			// В слое «Фон» элементы не имеют ручек (см. OnLButtonDown): курсор не
			// должен показывать изменение размера для неактивного слоя.
			// У группы ручек изменения размера нет — курсор остаётся стрелкой.
			if (sel >= 0 && scr != NULL && project.GetSelectedElementCount() == 1)
			{
				const GuElement* elem = scr->GetElement((size_t)sel);
				if (elem != NULL && !scr->GetElementDesignLocked((size_t)sel))
					hot = HitTestResizeHandle(clientPt, elem->GetPosition());
			}
		}
		else
		{
			// Слой «Фон»: ручки выделенного примитива — по его виду.
			const int sel = project.GetSelectedPrimitiveIndex();
			if (sel >= 0 && scr != NULL)
			{
				const GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
				if (prim != NULL && !prim->IsLocked())
					hot = GuPrimitiveCursorCorner(*prim, HitTestPrimitiveHandle(clientPt, *prim));
			}
		}
	}
	m_hoverResizeCorner = hot;
}

// Включить уведомление WM_MOUSELEAVE: без него холст не узнает,
// что курсор ушёл, и в статусбаре останутся старые координаты.
void CChildView::EnableMouseLeaveTracking()
{
	TRACKMOUSEEVENT tme;
	memset(&tme, 0, sizeof(tme));
	tme.cbSize = sizeof(tme);
	tme.dwFlags = TME_LEAVE;
	tme.hwndTrack = m_hWnd;
	TrackMouseEvent(&tme);
}

// Пересчитать логические координаты курсора по точке клиента.
// Вне дисплея координаты помечаются недействительными.
void CChildView::UpdateCanvasCursorFromPoint(CPoint clientPt)
{
	int lx = 0;
	int ly = 0;
	if (ClientToLogical(clientPt, lx, ly))
	{
		m_canvasCursorValid = TRUE;
		m_canvasCursorX = lx;
		m_canvasCursorY = ly;
	}
	else
		m_canvasCursorValid = FALSE;
}

// Размер дисплея на экране в пикселях при текущем масштабе.
void CChildView::GetDeviceSize(int& devW, int& devH) const
{
	const GuProject& project = GuGetProject();
	devW = MulDiv((int)project.GetDisplayWidth(), m_zoomPercent, 100);
	devH = MulDiv((int)project.GetDisplayHeight(), m_zoomPercent, 100);
}

// Ограничить панораму так, чтобы холст не уезжал из клиентской области.
// Если холст меньше клиента — он центрируется (пан = 0).
void CChildView::ClampPan()
{
	CRect client;
	GetClientRect(&client);
	int devW = 0;
	int devH = 0;
	GetDeviceSize(devW, devH);

	// Положение левого верхнего угла дисплея при нулевой панораме.
	const int dx0 = client.left + (client.Width() - devW) / 2;
	const int dy0 = client.top + (client.Height() - devH) / 2;
	const int m = kPanEdgeMarginPx;
	const int clientW = client.Width();
	const int clientH = client.Height();

	// Холст + m с каждой стороны целиком в клиенте — только центр, без пана
	if (devW + 2 * m <= clientW)
		m_panX = 0;
	else
	{
		// Противоположная стороне сдвига граница останавливает пан на зазоре m
		const int dxLo = client.left + m;
		const int dxHi = client.right - devW - m;
		const int dxClampLo = (dxLo < dxHi) ? dxLo : dxHi;
		const int dxClampHi = (dxLo < dxHi) ? dxHi : dxLo;
		int dx = dx0 + m_panX;
		if (dx < dxClampLo)
			dx = dxClampLo;
		else if (dx > dxClampHi)
			dx = dxClampHi;
		m_panX = dx - dx0;
	}

	// То же по вертикали.
	if (devH + 2 * m <= clientH)
		m_panY = 0;
	else
	{
		const int dyLo = client.top + m;
		const int dyHi = client.bottom - devH - m;
		const int dyClampLo = (dyLo < dyHi) ? dyLo : dyHi;
		const int dyClampHi = (dyLo < dyHi) ? dyHi : dyLo;
		int dy = dy0 + m_panY;
		if (dy < dyClampLo)
			dy = dyClampLo;
		else if (dy > dyClampHi)
			dy = dyClampHi;
		m_panY = dy - dy0;
	}
}

// Сдвинуть панораму на (deltaX, deltaY) пикселей клиента и перерисовать.
void CChildView::AddPan(int deltaX, int deltaY)
{
	m_panX += deltaX;
	m_panY += deltaY;
	ClampPan();
	Invalidate(FALSE);
}

// Прямоугольник дисплея на клиенте: центрируется и смещается панорамой.
void CChildView::GetDeviceRect(CRect& rectDevice) const
{
	CRect client;
	GetClientRect(&client);

	int devW = 0;
	int devH = 0;
	GetDeviceSize(devW, devH);

	const int x = client.left + (client.Width() - devW) / 2 + m_panX;
	const int y = client.top + (client.Height() - devH) / 2 + m_panY;
	rectDevice.SetRect(x, y, x + devW, y + devH);
}

// Точка клиента → логические координаты дисплея.
// Возвращает FALSE, если точка вне дисплея проекта.
BOOL CChildView::ClientToLogical(const CPoint& clientPt, int& lx, int& ly) const
{
	CRect device;
	GetDeviceRect(device);
	if (!device.PtInRect(clientPt))
		return FALSE;
	// Обратное к LogicalToDevicePoint преобразование: делим на зум.
	lx = MulDiv(clientPt.x - device.left, 100, m_zoomPercent);
	ly = MulDiv(clientPt.y - device.top, 100, m_zoomPercent);
	const GuProject& project = GuGetProject();
	if (lx < 0 || ly < 0)
		return FALSE;
	if (lx >= (int)project.GetDisplayWidth() || ly >= (int)project.GetDisplayHeight())
		return FALSE;
	return TRUE;
}

// Логическая точка → экранная точка клиента.
void CChildView::LogicalToDevicePoint(int logicalX, int logicalY, int& deviceX, int& deviceY) const
{
	CRect device;
	GetDeviceRect(device);
	deviceX = device.left + MulDiv(logicalX, m_zoomPercent, 100);
	deviceY = device.top + MulDiv(logicalY, m_zoomPercent, 100);
}

// Логический прямоугольник (TG_RECT inclusive) → CRect для GDI.
// Правая/нижняя границы в CRect исключительные, поэтому добавляем +1 пиксель.
void CChildView::LogicalToDevice(const GuRect& logical, CRect& deviceRc) const
{
	int l = 0;
	int t = 0;
	LogicalToDevicePoint((int)logical.left, (int)logical.top, l, t);
	CRect device;
	GetDeviceRect(device);
	// TG_RECT inclusive; GDI Rectangle — right/bottom exclusive.
	const int r = device.left + MulDiv((int)logical.right + 1, m_zoomPercent, 100);
	const int b = device.top + MulDiv((int)logical.bottom + 1, m_zoomPercent, 100);
	deviceRc.SetRect(l, t, r, b);
}

// Элемент под логической точкой: перебор от последнего к первому,
// чтобы верхние (нарисованные позже) элементы имели приоритет.
// Возвращает индекс элемента или -1.
int CChildView::HitTestElement(int lx, int ly) const
{
	// Только чтение: константный аксессор (неконстантный GetActiveScreen()
	// вызывает EnsureDefaultScreen() и мутировал бы проект во время отрисовки).
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return -1;
	for (int i = (int)scr->GetElementCount() - 1; i >= 0; --i)
	{
		const GuElement* elem = scr->GetElement((size_t)i);
		if (elem == NULL)
			continue;
		// Проверка как TGUI_PointInRect (границы включительные).
		if (GuPointInRect(lx, ly, elem->GetPosition()))
			return i;
	}
	return -1;
}

// Экранные координаты четырёх углов прямоугольника (для ручек и рамки).
// Ручки ставятся по внутренним пикселям, чтобы не выходить за границу холста.
void CChildView::LogicalToDeviceCornerPoints(const GuRect& logical, int corners[4][2]) const
{
	CRect rc;
	LogicalToDevice(logical, rc);
	const int r = max(rc.left, rc.right - 1);
	const int b = max(rc.top, rc.bottom - 1);
	corners[0][0] = rc.left;
	corners[0][1] = rc.top;
	corners[1][0] = r;
	corners[1][1] = rc.top;
	corners[2][0] = rc.left;
	corners[2][1] = b;
	corners[3][0] = r;
	corners[3][1] = b;
}

// Какая угловая ручка под точкой клиента; -1 — ни одна.
// Ручка — квадрат kHandleSizePx вокруг угла.
int CChildView::HitTestResizeHandle(const CPoint& clientPt, const GuRect& logical) const
{
	int corners[4][2];
	LogicalToDeviceCornerPoints(logical, corners);
	const int half = kHandleSizePx / 2;
	for (int i = 0; i < 4; ++i)
	{
		CRect handle(
			corners[i][0] - half, corners[i][1] - half,
			corners[i][0] - half + kHandleSizePx, corners[i][1] - half + kHandleSizePx);
		if (handle.PtInRect(clientPt))
			return i;
	}
	return -1;
}

// Допуск попадания мышью в примитив в ЛОГИЧЕСКИХ пикселях под текущий зум.
// Порог задан в device-пикселях (kHitTolerancePx), потому что ощущаться он должен
// одинаково при любом масштабе: при 200 % 5 экранных пикселей — 2.5 логических,
// при 25 % — 20. Минимум 1 логический пиксель: при большом зуме MulDiv даёт 1.
int CChildView::HitToleranceLogicalPx() const
{
	const int tol = MulDiv(kHitTolerancePx, 100, max(1, m_zoomPercent));
	return max(1, tol);
}

// Примитив фона под логической точкой; -1 — нет.
// Перебор от последнего к первому: поздний примитив нарисован выше, он и должен
// получать клик (порядок вектора = порядок перекрытия, §2.1). При совпадении
// допусков двух фигур верхний выигрывает — это и есть приоритет по z.
int CChildView::HitTestPrimitive(int lx, int ly) const
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return -1;
	const int tol = HitToleranceLogicalPx();
	for (int i = (int)scr->GetPrimitiveCount() - 1; i >= 0; --i)
	{
		const GuPrimitive* prim = scr->GetPrimitive((size_t)i);
		if (prim == NULL)
			continue;
		if (GuPrimitiveHitTestPoint(*prim, lx, ly, tol))
			return i;
	}
	return -1;
}

// Ручка примитива под точкой клиента; -1 — ни одна.
// Логические точки ручек переводятся в экранные тем же помощником, что и у
// элемента (LogicalToDevicePoint), поэтому квадрат kHandleSizePx совпадает с
// нарисованным. У линии точек две — концевые.
int CChildView::HitTestPrimitiveHandle(const CPoint& clientPt, const GuPrimitive& prim) const
{
	CPoint pts[4];
	const int count = GuPrimitiveHandlePoints(prim, pts);
	const int half = kHandleSizePx / 2;
	for (int i = 0; i < count; ++i)
	{
		int dx = 0;
		int dy = 0;
		LogicalToDevicePoint(pts[i].x, pts[i].y, dx, dy);
		CRect handle(dx - half, dy - half, dx - half + kHandleSizePx, dy - half + kHandleSizePx);
		if (handle.PtInRect(clientPt))
			return i;
	}
	return -1;
}

// Нарисовать одну квадратную ручку с центром (cx, cy) и заданным цветом заливки.
void CChildView::DrawHandle(CDC& dc, int cx, int cy, COLORREF color) const
{
	const int half = kHandleSizePx / 2;
	dc.FillSolidRect(cx - half, cy - half, kHandleSizePx, kHandleSizePx, color);
}

// Заливка и рамка элемента в логических px position; пишутся в растр дисплея,
// а на холст попадают раскрытием растра — те же device-блоки, что у lcd_ui-текста.
//
// Сплошной фон (fillPattern == GuLogicalFill_Solid) рисуется портом растеризаторов
// МК — теми же GuPrim* функциями, что и примитивы фона, и той же парой, которой
// tgui рисует кнопку (DrawFillRect / DrawFillRoundRect). Поэтому превью и МК
// совпадают пиксель в пиксель, включая толщину рамки и скругление.
//
// Шахматка «прозрачности» — редакторская заглушка (когда фон-BMP не загрузился),
// на МК её нет: рисуется попиксельной маской и полупрозрачна на ~70 %
// (alpha ≈ 30 %), чтобы сквозь неё были видны слои и элементы ниже.
void CChildView::DrawElementFillAndBorder(GuLogicalSurface& surface, const GuRect& logicalOuter,
	int cornerRadiusLogical, int borderWidthLogical, COLORREF fillCr, COLORREF borderCr,
	GuLogicalFillPattern fillPattern) const
{
	if (fillPattern == GuLogicalFill_Solid)
	{
		// Границы включительные (TG_RECT), как у FillRect/DrawRect в библиотеке.
		const int x1 = (int)logicalOuter.left;
		const int y1 = (int)logicalOuter.top;
		const int x2 = (int)logicalOuter.right;
		const int y2 = (int)logicalOuter.bottom;
		if (x2 < x1 || y2 < y1)
			return;

		const int r = (cornerRadiusLogical > 0) ? cornerRadiusLogical : 0;
		if (r > 0)
		{
			// Скруглённые углы: та же пара, что у DrawFillRoundRect в библиотеке.
			if (borderWidthLogical > 0)
				GuPrimDrawFillRoundRect(surface, x1, y1, x2, y2, r,
					borderWidthLogical, fillCr, borderCr);
			else
				GuPrimFillRoundRect(surface, x1, y1, x2, y2, r, fillCr);
		}
		else
		{
			// Прямые углы: DrawFillRect, иначе одна заливка.
			if (borderWidthLogical > 0)
				GuPrimDrawFillRect(surface, x1, y1, x2, y2,
					borderWidthLogical, fillCr, borderCr);
			else
				GuPrimFillRect(surface, x1, y1, x2, y2, fillCr);
		}
		return;
	}

	GuDrawRoundRectFillBorderLogical(
		surface,
		logicalOuter,
		cornerRadiusLogical,
		borderWidthLogical,
		fillCr,
		borderCr,
		fillPattern);
}

// Нарисовать примитивы фона активного экрана и вывести растр в кадр.
//
// Примитивы — это фон экрана, поэтому они рисуются ПЕРВЫМИ: подложка «Дизайн»
// (редакторский макет) ложится поверх них, а сетка и элементы — ещё выше (§2.3).
// Сетка рисуется в device-координатах поверх кадра, элементы выводятся позже,
// поэтому вызов стоит в DrawDesignCanvas ДО подложки и сетки. Иначе примитивы
// попали бы в кадр внутри DrawElements — то есть поверх сетки.
//
// Кэша нет: растр пересобирается каждый кадр теми же FillPixel/FillRun, что и
// элементы, а растеризаторы берутся из GuPrimRaster (порт ili9341, §5.4).
void CChildView::DrawPrimitives(CDC& dc, const CRect& device, DWORD* targetBits, int targetWidth, int targetHeight)
{
	// Константный аксессор: в отрисовке нельзя создавать экран (fixes.md P3.25).
	const GuProject& roProject = GuGetProject();
	const GuScreen* scr = roProject.GetActiveScreen();
	if (scr == NULL || scr->GetPrimitiveCount() == 0)
		return;

	// Растр — ровно размер дисплея проекта; при смене размера пересоздаётся.
	if (!m_logicalSurface.EnsureSize(
		(int)roProject.GetDisplayWidth(), (int)roProject.GetDisplayHeight()))
	{
		return;		// нет памяти: как и элементы, примитивы вывести нечем
	}
	m_logicalSurface.Clear();

	// Порядок вектора = порядок перекрытия: поздний примитив рисуется поверх.
	for (size_t i = 0; i < scr->GetPrimitiveCount(); ++i)
	{
		const GuPrimitive* prim = scr->GetPrimitive(i);
		if (prim == NULL)
			continue;

		// Изображение — не фигура: пиксели берутся из ресурса IMAGE проекта
		// (тот же кэш GDI+ → RGB565, что у фона элемента) и рисуются от левого
		// верхнего угла (x1, y1) в натуральном размере, с обрезкой краем дисплея.
		// Нет картинки/декодирование не удалось — полупрозрачная (на ~70 %)
		// шахматка-заглушка в габарите; смешивается в FlushLogicalSurface.
		if (prim->kind == GuPrim_Image)
		{
			const GuImageResource* pImage =
				roProject.GetResources().GetImage(prim->imageIndex);
			const GuElementBgBmp* pBmp = NULL;
			if (pImage != NULL)
			{
				GuElementBgBmpCache::GetOrLoad(prim->imageIndex, pImage->m_bytes,
					roProject.GetResourcesRevision(), pBmp);
			}
			if (pBmp != NULL && pBmp->IsLoaded())
			{
				GuDrawElementBgBmpLogical(m_logicalSurface,
					(int)prim->x1, (int)prim->y1, *pBmp);
			}
			else
			{
				const GuRect rc = prim->GetBoundsRect();
				GuDrawRoundRectFillBorderLogical(m_logicalSurface, rc, 0, 0,
					RGB(255, 255, 255), RGB(255, 255, 255),
					GuLogicalFill_TransparencyChecker);
			}
			continue;
		}

		// Текст — не фигура: заливается регион цветом фона, затем надпись
		// печатается портом _tgui_DrawStringInRect (выравнивание и переносы —
		// как на МК). Шрифт берётся из таблицы проекта с тем же каскадом
		// «элемент → экран → TG_CONFIG → первый шрифт», что у элемента.
		if (prim->kind == GuPrim_Text)
		{
			const GuRect rc = prim->GetBoundsRect();
			const COLORREF backCr = GuRgb565ToColorRef(prim->colorFill);
			const COLORREF textCr = GuRgb565ToColorRef(prim->colorBorder);

			// Фон региона заливается всегда — даже с пустой надписью: на МК
			// это непрозрачный прямоугольник примитива.
			GuPrimFillRect(m_logicalSurface, (int)rc.left, (int)rc.top,
				(int)rc.right, (int)rc.bottom, backCr);

			if (!prim->text.IsEmpty())
			{
				// Дефолтный проект (const-аксессор) не годится: нужен растр шрифта.
				GuProject& project = GuGetProject();
				const GuFont drawFont = project.ResolvePrimitiveDrawFont(prim, scr);
				const GuLcdUiFontBitmap* pFont = project.GetFontBitmapForDraw(drawFont);
				if (pFont != NULL && project.IsFontSelectionEnabled())
				{
					// Opt без ALIGN*: выравнивание уже учтено DrawStringInRect
					// (tx/ty считает ComputeTextOrigin), как в прошивке.
					GuLcdUiText::DrawStringInRect(
						m_logicalSurface, *pFont, prim->text, rc,
						prim->alignH, prim->alignV,
						GuLcdUiText_Regular, textCr, backCr);
				}
				else
				{
					// Шрифта нет — как у элемента: GDI в device-координатах,
					// предварительно выведя уже нарисованные примитивы.
					FlushLogicalSurface(dc, device, targetBits, targetWidth, targetHeight, FALSE);
					CRect trc;
					LogicalToDevice(rc, trc);
					const int oldBk = dc.SetBkMode(TRANSPARENT);
					COLORREF oldTx = dc.SetTextColor(textCr);
					UINT dt = DT_NOPREFIX | DT_WORDBREAK;
					switch (prim->alignH)
					{
					case GuAlignH_Center: dt |= DT_CENTER; break;
					case GuAlignH_Right:  dt |= DT_RIGHT; break;
					default:              dt |= DT_LEFT; break;
					}
					switch (prim->alignV)
					{
					case GuAlignV_Center: dt |= DT_VCENTER | DT_SINGLELINE; break;
					case GuAlignV_Bottom: dt |= DT_BOTTOM | DT_SINGLELINE; break;
					default:              dt |= DT_TOP; break;
					}
					dc.DrawText(prim->text, &trc, dt);
					dc.SetTextColor(oldTx);
					dc.SetBkMode(oldBk);
				}
			}
			continue;
		}

		GuPrimDrawPrimitive(m_logicalSurface, *prim);
	}

	FlushLogicalSurface(dc, device, targetBits, targetWidth, targetHeight, FALSE);
}

// Нарисовать элементы активного экрана с учётом designPreviewState каждого.
//
// Элементы рисуются в m_logicalSurface — растр логического размера дисплея
// (fixes.md 2.1). Все пиксели «не нарисовано» прозрачны, поэтому элементы с
// прозрачным фоном не закрывают подложку и сетку, уже нарисованные в кадре.
//
// Если каталог шрифтов не загружен (или файла шрифта нет), текст рисуется GDI
// в device-координатах. Чтобы порядок слоёв не менялся, перед такой надписью
// накопленный растр выводится в кадр и очищается: следующая надпись ляжет
// поверх уже выведенных элементов, как и раньше.
void CChildView::DrawElements(CDC& dc, const CRect& device, DWORD* targetBits, int targetWidth, int targetHeight)
{
	// Активный экран берём через КОНСТАНТНЫЙ аксессор: неконстантный GetActiveScreen()
	// вызывает EnsureDefaultScreen() и создавал бы экран прямо в отрисовке (fixes.md P3.25).
	// Создание экрана остаётся в командах (проект всегда инициализируется с экраном).
	const GuProject& roProject = GuGetProject();
	const GuScreen* scr = roProject.GetActiveScreen();
	if (scr == NULL)
		return;

	// В активном слое «Фон» элементы полупрозрачны — видны примитивы под ними
	// (plan.md §7.3). Примитивы этот флаг не используют: на МК они
	// непрозрачны (см. FlushLogicalSurface).
	const BOOL halfBlendElements =
		(roProject.GetActiveLayer() == GuCanvasLayer_Background);

	// Растр — ровно размер дисплея проекта; при смене размера пересоздаётся.
	if (!m_logicalSurface.EnsureSize(
		(int)roProject.GetDisplayWidth(), (int)roProject.GetDisplayHeight()))
	{
		return;		// нет памяти: как и буфер кадра, элементы вывести нечем
	}
	m_logicalSurface.Clear();

	for (size_t i = 0; i < scr->GetElementCount(); ++i)
	{
		const GuElement* elem = scr->GetElement(i);
		if (elem == NULL)
			continue;
		// Состояние предпросмотра из группы «Дизайн» хранится у каждого элемента.
		// GetPreviewVisualState учитывает options.repaintonpress: при выключенном
		// флаге нажатие на МК не перерисовывает кнопку, поэтому «Pressed» рисуется
		// цветами Enabled — иначе превью расходилось бы с железом.
		const GuVisualState vis = elem->GetPreviewVisualState(scr->GetElementDesignPreviewState(i));
		// Заливка без обводки (рамка только у выделенного — DrawSelection).
		const GuBgPaint bgPaint = elem->GetBgPaint();
		if (bgPaint == GuBgPaint_Fill)
		{
			const COLORREF fillCr = GuRgb565ToColorRef(elem->GetBackColorForVisualState(vis));
			const COLORREF borderCr = GuRgb565ToColorRef(elem->GetBorderColorForVisualState(vis));
			DrawElementFillAndBorder(m_logicalSurface, elem->GetPosition(),
				(int)elem->GetCornerRadius(), (int)elem->GetBorderWidth(),
				fillCr, borderCr, GuLogicalFill_Solid);
		}
		else if (bgPaint == GuBgPaint_Image)
		{
			// Как BGP_IMAGE на МК: BMP от левого верхнего угла position, без рамки и скругления.
			GuProject& project = GuGetProject();
			// Индекс записи в таблице IMAGE (.guip v17), kGuImageNone — фона нет.
			const UINT16 imageIndex = elem->GetBgImageIndexForVisualState(vis);
			const GuElementBgBmp* pBgBmp = NULL;
			if (!GuImageIsNone(imageIndex))
			{
				const GuImageResource* pImage = project.GetResources().GetImage(imageIndex);
				if (pImage != NULL)
					GuElementBgBmpCache::GetOrLoad(imageIndex, pImage->m_bytes,
						project.GetResourcesRevision(), pBgBmp);
			}
			if (pBgBmp != NULL && pBgBmp->IsLoaded())
			{
				const GuRect& pos = elem->GetPosition();
				GuDrawElementBgBmpLogical(
					m_logicalSurface,
					(int)pos.left,
					(int)pos.top,
					*pBgBmp);
			}
			else
			{
				// Картинки для состояния нет — полупрозрачная (на ~70 %) шахматка:
				// смешивается с уже нарисованными элементами (FillRunBlend) и слоями
				// кадра (FlushLogicalSurface), поэтому видно всё, что лежит ниже.
				const COLORREF fillCr = GuRgb565ToColorRef(elem->GetBackColorForVisualState(vis));
				const COLORREF borderCr = GuRgb565ToColorRef(elem->GetBorderColorForVisualState(vis));
				DrawElementFillAndBorder(m_logicalSurface, elem->GetPosition(),
					(int)elem->GetCornerRadius(), 0,
					fillCr, borderCr, GuLogicalFill_TransparencyChecker);
			}
		}
		else if (bgPaint == GuBgPaint_Screen)
		{
			// Прозрачный фон экрана: только подложка под текст при необходимости (пока без заливки).
		}

		// Текст рисуется в области GetTextPosition() — она может совпадать
		// с элементом («Весь элемент») или быть задана отдельно.
		const CString& label = elem->GetTextUtf8();
		if (!label.IsEmpty())
		{
			GuProject& project = GuGetProject();
			const GuFont drawFont = project.ResolveElementDrawFont(elem, scr);
			const GuLcdUiFontBitmap* pLcdFont = project.GetFontBitmapForDraw(drawFont);
			COLORREF tx = GuRgb565ToColorRef(elem->GetTextColorForVisualState(vis));
			COLORREF backCr = GuRgb565ToColorRef(elem->GetBackColorForVisualState(vis));
			{
				static int s_drawTracePassesLeft = 3;
				if (s_drawTracePassesLeft > 0)
				{
					--s_drawTracePassesLeft;
					CString labelShort = label;
					if (labelShort.GetLength() > 40)
						labelShort = labelShort.Left(40) + _T("...");
					const BOOL useLcd = (pLcdFont != NULL && project.IsFontSelectionEnabled());
					GuFileTraceWriteF(
						_T("[draw] elem[%u] fontResolve=%u catalogOn=%d bitmap=%s text=\"%s\""),
						(unsigned)i,
						(unsigned)drawFont,
						(int)project.IsFontSelectionEnabled(),
						useLcd ? _T("lcd_ui") : _T("GDI"),
						(LPCTSTR)labelShort);
					if (!useLcd)
					{
						GuFileTraceWriteF(
							_T("[draw]   GDI reason: pLcdFont=%s GuFontIsUnset=%d"),
							pLcdFont != NULL ? _T("ok") : _T("NULL"),
							(int)GuFontIsUnset(drawFont));
					}
				}
			}
			if (pLcdFont != NULL && project.IsFontSelectionEnabled())
			{
				UINT16 lcdOpt = GuLcdUiText_Regular;
				if (bgPaint != GuBgPaint_Fill)
					lcdOpt = GuLcdUiText_TransBack;
				GuLcdUiText::DrawStringInRect(
					m_logicalSurface,
					*pLcdFont,
					label,
					elem->GetTextPosition(),
					elem->GetTextAlignH(),
					elem->GetTextAlignV(),
					lcdOpt,
					tx,
					backCr);
			}
			else
			{
				// GDI-текст рисуется в кадр в device-координатах (как раньше):
				// сначала выводим все элементы, нарисованные до него.
				FlushLogicalSurface(dc, device, targetBits, targetWidth, targetHeight,
					halfBlendElements);

				CRect trc;
				LogicalToDevice(elem->GetTextPosition(), trc);
				const int oldBk = dc.SetBkMode(TRANSPARENT);
				COLORREF oldTx = dc.SetTextColor(tx);
				UINT dt = DT_NOPREFIX | DT_END_ELLIPSIS | DT_WORD_ELLIPSIS;
				switch (elem->GetTextAlignH())
				{
				case GuAlignH_Center: dt |= DT_CENTER; break;
				case GuAlignH_Right:  dt |= DT_RIGHT; break;
				default:              dt |= DT_LEFT; break;
				}
				switch (elem->GetTextAlignV())
				{
				case GuAlignV_Center: dt |= DT_VCENTER | DT_SINGLELINE; break;
				case GuAlignV_Bottom: dt |= DT_BOTTOM | DT_SINGLELINE; break;
				default:              dt |= DT_TOP | DT_SINGLELINE; break;
				}
				dc.DrawText(label, &trc, dt);
				dc.SetTextColor(oldTx);
				dc.SetBkMode(oldBk);
			}
		}
	}

	// Вывести всё, что осталось нарисованным после последнего GDI-текста.
	FlushLogicalSurface(dc, device, targetBits, targetWidth, targetHeight,
		halfBlendElements);
}

// Пунктирная рамка выделения и (для одиночного выбора) четыре ручки по углам.
// showHandles = FALSE — элемент в группе: рамка рисуется, ручки изменения размера нет.
void CChildView::DrawSelection(CDC& dc, const GuRect& logical, BOOL lockedFixed, BOOL showHandles)
{
	CRect rc;
	LogicalToDevice(logical, rc);

	// Пунктирная рамка без заливки (NULL_BRUSH), чтобы не закрывать элемент.
	const COLORREF selColor = (lockedFixed != FALSE) ? RGB(110, 110, 110) : RGB(0, 0, 200);
	CPen penSel(PS_DOT, 1, selColor);
	CPen* pOldPen = dc.SelectObject(&penSel);
	CBrush* pNullBrush = CBrush::FromHandle((HBRUSH)GetStockObject(NULL_BRUSH));
	CBrush* pOldBrush = dc.SelectObject(pNullBrush);
	dc.Rectangle(&rc);
	dc.SelectObject(pOldBrush);
	dc.SelectObject(pOldPen);

	if (!showHandles)
		return;

	int corners[4][2];
	LogicalToDeviceCornerPoints(logical, corners);
	for (int i = 0; i < 4; ++i)
		DrawHandle(dc, corners[i][0], corners[i][1], selColor);
}

// Выделение примитива фона: пунктирная рамка по габариту фигуры и ручки по виду.
// Рамка строится по GuPrimitiveDrawnBounds — у толстой линии она охватывает весь
// растр, иначе ручки/рамка «резали» бы линию посередине.
// Ручки: Rect и Circle — четыре угловые по описанному прямоугольнику, Line — две
// концевые: четыре угловых квадрата kHandleSizePx перекрыли бы полоску 1–2 px.
void CChildView::DrawPrimitiveSelection(CDC& dc, const GuPrimitive& prim)
{
	GuRect bounds;
	GuPrimitiveDrawnBounds(prim, bounds);

	CRect rc;
	LogicalToDevice(bounds, rc);

	// Зафиксированный примитив — серым, как зафиксированный элемент.
	const COLORREF selColor = prim.IsLocked() ? RGB(110, 110, 110) : RGB(0, 0, 200);
	CPen penSel(PS_DOT, 1, selColor);
	CPen* pOldPen = dc.SelectObject(&penSel);
	CBrush* pNullBrush = CBrush::FromHandle((HBRUSH)GetStockObject(NULL_BRUSH));
	CBrush* pOldBrush = dc.SelectObject(pNullBrush);
	dc.Rectangle(&rc);
	dc.SelectObject(pOldBrush);
	dc.SelectObject(pOldPen);

	CPoint pts[4];
	const int count = GuPrimitiveHandlePoints(prim, pts);
	for (int i = 0; i < count; ++i)
	{
		int dx = 0;
		int dy = 0;
		LogicalToDevicePoint(pts[i].x, pts[i].y, dx, dy);
		DrawHandle(dc, dx, dy, selColor);
	}
}

// Полная отрисовка холста: серый фон, дисплей, примитивы фона, подложка «Дизайн»,
// сетка, элементы, выделение, рамка.
//
// Порядок слоёв: примитивы — это часть фона экрана, поэтому они идут первыми,
// подложка (редакторский макет для сверки) ложится поверх них, сетка и элементы —
// ещё выше. Подложка и сетка рисуются в кадр до элементов. Элементы рисуются в
// логический растр и затем раскрываются в кадр — их «прозрачные» пиксели
// (alpha = 0) не закрывают то, что уже нарисовано ниже (fixes.md 2.1).
void CChildView::DrawDesignCanvas(CDC& dc, DWORD* targetBits, int targetWidth, int targetHeight)
{
	CRect client;
	GetClientRect(&client);

	// Фон вокруг дисплея — нейтральный серый.
	dc.FillSolidRect(&client, kCanvasBackColor);

	CRect device;
	GetDeviceRect(device);
	if (device.IsRectEmpty())
		return;

	// Фон дисплея — цвет активного экрана (TG_SCREEN::backcolor).
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	COLORREF displayFill = RGB(255, 255, 255);
	if (scr != NULL)
		displayFill = GuRgb565ToColorRef(scr->GetBackColor());
	dc.FillSolidRect(&device, displayFill);

	// Фоновое изображение экрана — часть фона и первый слой после backcolor.
	// Рисуется как _tgui_DrawCimgBackground на МК (plan.md §7.3):
	// от (0,0) в НАТУРАЛЬНОМ размере (масштабируется только зум канвы), остаток
	// обрезается краем дисплея. Подложка «Дизайн» ведёт себя иначе — она
	// растягивается под размер дисплея, путать эти два слоя нельзя.
	if (scr != NULL)
	{
		const UINT16 bgImageIndex = scr->GetBgImageIndex();
		const GuImageResource* pBgImage = project.GetResources().GetImage(bgImageIndex);
		if (pBgImage != NULL)
		{
			GuDrawScreenBgImage(
				dc.GetSafeHdc(),
				device,
				bgImageIndex,
				pBgImage->m_bytes,
				project.GetResourcesRevision(),
				m_zoomPercent);
		}
	}

	// Примитивы фона — часть фона экрана (как фоновое изображение): рисуются в
	// логический растр и выводятся в кадр первыми (plan.md §7.3).
	DrawPrimitives(dc, device, targetBits, targetWidth, targetHeight);

	// Подложка «Дизайн» — редакторский слой для сверки: это макет экрана целиком,
	// поэтому она ложится ПОВЕРХ фона (примитивов), но под сеткой и элементами.
	// Не в export tgui. После E4.5 подложка — встроенный ресурс: индекс + байты
	// из таблицы UNDERLAY, кэш ключуется «индекс + ревизия таблицы ресурсов»
	// (plan.md §7.4). Порядок важен: примитивы уже выведены FlushLogicalSurface,
	// а подложка — GDI-AlphaBlend поверх кадра.
	if (scr != NULL)
	{
		const UINT16 underlayIndex = scr->GetDesignUnderlayIndex();
		const GuImageResource* pUnderlay =
			project.GetResources().GetUnderlay(underlayIndex);
		if (pUnderlay != NULL)
		{
			GuDrawScreenDesignUnderlay(
				dc.GetSafeHdc(),
				device,
				underlayIndex,
				pUnderlay->m_bytes,
				project.GetResourcesRevision(),
				scr->GetDesignUnderlayTransparency(),
				scr->IsDesignUnderlayDisabled());
		}
	}

	// Сетка рисуется только при включённом флаге «Вид → Сетка → Показать».
	if (project.IsGridVisible())
	{
		const int gridLogical = max(1, (int)project.GetGridSize());
		const int dispW = (int)project.GetDisplayWidth();
		const int dispH = (int)project.GetDisplayHeight();
		CPen penGrid(PS_SOLID, 1, RGB(220, 220, 220));
		CPen* pOldPen = dc.SelectObject(&penGrid);

		// Линии сетки: та же формула device = origin + MulDiv(logical, zoom, 100), что и у элементов.
		// Шаг в device-пикселях накапливал ошибку округления при zoom != 100 %.
		for (int lx = gridLogical; lx < dispW; lx += gridLogical)
		{
			const int x = device.left + MulDiv(lx, m_zoomPercent, 100);
			dc.MoveTo(x, device.top);
			dc.LineTo(x, device.bottom);
		}
		for (int ly = gridLogical; ly < dispH; ly += gridLogical)
		{
			const int y = device.top + MulDiv(ly, m_zoomPercent, 100);
			dc.MoveTo(device.left, y);
			dc.LineTo(device.right, y);
		}

		dc.SelectObject(pOldPen);
	}

	// Элементы в логическом растре и вывод растра в кадр (device-координаты).
	DrawElements(dc, device, targetBits, targetWidth, targetHeight);

	// Выделение рисуем последним, поверх всех элементов. В модели выделены либо
	// элементы (один или группа, слой «Элементы»), либо примитив фона (смена слоя
	// снимает выделение), поэтому ветки взаимоисключающие. У группы рисуются
	// пунктирные рамки всех выбранных элементов без ручек изменения размера.
	const std::vector<int>& selected = project.GetSelectedElementIndices();
	if (scr != NULL && project.GetSelectionKind() == GuSelection_Element && !selected.empty())
	{
		const BOOL multi = (selected.size() > 1);
		for (size_t k = 0; k < selected.size(); ++k)
		{
			const int idx = selected[k];
			const GuElement* elem = scr->GetElement((size_t)idx);
			if (elem == NULL)
				continue;
			DrawSelection(dc, elem->GetPosition(), scr->GetElementDesignLocked((size_t)idx),
				multi ? FALSE : TRUE);
		}
	}
	const int primSel = project.GetSelectedPrimitiveIndex();
	if (primSel >= 0 && scr != NULL)
	{
		const GuPrimitive* prim = scr->GetPrimitive((size_t)primSel);
		if (prim != NULL)
			DrawPrimitiveSelection(dc, *prim);
	}

	// Предпросмотр фигуры, которую сейчас тянут инструментом рисования (пунктир
	// по будущей геометрии). Рисуется поверх всего, до рамки дисплея.
	DrawPrimitiveDrawPreview(dc);

	// Рамка дисплея — тёмная линия в 2 px.
	CPen penFrame(PS_SOLID, 2, RGB(40, 40, 40));
	CPen* pOldPen = dc.SelectObject(&penFrame);
	CBrush* pNullBrush = CBrush::FromHandle((HBRUSH)GetStockObject(NULL_BRUSH));
	CBrush* pOldBrush = dc.SelectObject(pNullBrush);
	dc.Rectangle(&device);
	dc.SelectObject(pOldBrush);
	dc.SelectObject(pOldPen);
}

// Таблица границ логических пикселей в device-координатах (fixes.md 2.1).
//
// out[i] — левая device-граница логического пикселя i, i = 0..count;
// out[count] — правый край последнего пикселя. Строится один раз на кадр:
// MulDiv на каждый пиксель в цикле вывода — лишняя арифметика, а формула
// origin + MulDiv(i, zoom, 100) должна совпадать с LogicalToDevice, иначе
// границы блоков разъедутся с hit-test/выделением.
// Масштаб намеренно не зависит от DPI: 100% = 1 логический пиксель дисплея
// на 1 физический пиксель экрана (см. fixes.md 2.1, «DPI и резкость»).
static void GuBuildPixelMap(std::vector<int>& out, int count, int origin, int zoomPercent)
{
	out.resize((size_t)count + 1);
	for (int i = 0; i <= count; ++i)
		out[i] = origin + MulDiv(i, zoomPercent, 100);
	// При малом масштабе (25%) соседние границы могут совпасть — такой
	// пиксель даёт нулевую ширину и при выводе пропускается (как и раньше).
}

// Вывести нарисованные пиксели логического растра в буфер кадра.
//
// Параметры: dc — DC буфера кадра (для GetClipBox), device — прямоугольник
// дисплея в device-координатах, targetBits — пиксели буфера (top-down 32bpp DIB)
// размера targetWidth × targetHeight. Если буфер не DIB (targetBits == NULL),
// растр просто очищается: вывести его без прямой записи в память нечем.
//
// Пишутся только пиксели с alpha != 0: непрозрачные (alpha = 0xFF) заменяют
// пиксель кадра (или смешиваются 50/50 при halfBlend), полупрозрачные
// (0 < alpha < 0xFF, например шахматка «прозрачности») смешиваются с уже
// нарисованным в кадре пикселем — сквозь них видны фон, примитивы, подложка
// и сетка. Область ограничивается клипом dc (частичная инвалидация) и видимой
// частью дисплея, поэтому раскрывается не весь растр, а только нужные
// строки/столбцы.
void CChildView::FlushLogicalSurface(CDC& dc, const CRect& device, DWORD* targetBits, int targetWidth, int targetHeight,
	BOOL halfBlend)
{
	const int lcdW = m_logicalSurface.GetWidth();
	const int lcdH = m_logicalSurface.GetHeight();

	// Нечего выводить (растр не создан) или некуда (буфер не DIB) — только очистка.
	if (targetBits == NULL || lcdW <= 0 || lcdH <= 0)
	{
		m_logicalSurface.Clear();
		return;
	}

	CRect clip;
	dc.GetClipBox(&clip);
	clip.IntersectRect(&clip, CRect(0, 0, targetWidth, targetHeight));
	CRect vis;
	if (!vis.IntersectRect(&clip, &device))
	{
		m_logicalSurface.Clear();
		return;
	}

	const int zoom = max(1, m_zoomPercent);
	std::vector<int> xMap;
	std::vector<int> yMap;
	GuBuildPixelMap(xMap, lcdW, device.left, zoom);
	GuBuildPixelMap(yMap, lcdH, device.top, zoom);

	// В активном слое «Фон» элементы рисуются полупрозрачными (≈50 %), чтобы был
	// виден фон под ними (plan.md §7.3). Смешиваем с пикселем, который
	// УЖЕ лежит в кадре, а не с backcolor: под элементом могут быть примитивы и
	// подложка. Растр после вывода очищается, поэтому затемнение применяется ровно
	// один раз на пиксель, хотя FlushLogicalSurface вызывается из кадра несколько раз.
	// Примитивы фона через этот же путь НЕ затемняются (halfBlend = FALSE у их
	// вызова): на МК они непрозрачны, полупрозрачность — признак неактивного слоя.
	// GDI-фолбэк текста (нет шрифта/индекса) затемнением не покрыт — он рисуется
	// напрямую в кадр; расхождение мелкое и только в редком случае.
	const BOOL blendElements = halfBlend;

	// Диапазон логических пикселей, пересекающих видимую часть. Границы таблицы
	// монотонны, поэтому достаточно отбросить пустые блоки по краям.
	int lx0 = 0;
	while (lx0 < lcdW && xMap[lx0 + 1] <= vis.left)
		++lx0;
	int lx1 = lcdW;
	while (lx1 > 0 && xMap[lx1 - 1] >= vis.right)
		--lx1;
	int ly0 = 0;
	while (ly0 < lcdH && yMap[ly0 + 1] <= vis.top)
		++ly0;
	int ly1 = lcdH;
	while (ly1 > 0 && yMap[ly1 - 1] >= vis.bottom)
		--ly1;

	for (int ly = ly0; ly < ly1; ++ly)
	{
		const int dy0 = max(yMap[ly], vis.top);
		const int dy1 = min(yMap[ly + 1], vis.bottom);
		if (dy1 <= dy0)
			continue;

		const DWORD* srcRow = m_logicalSurface.GetRow(ly);
		if (srcRow == NULL)
			continue;

		for (int lx = lx0; lx < lx1; ++lx)
		{
			const DWORD px = srcRow[lx];
			// Alpha: 0 — пиксель не рисовался (пропуск), 0xFF — непрозрачный,
			// промежуточный — полупрозрачный (шахматка «прозрачности»).
			const int alpha = (int)((px >> 24) & 0xFF);
			if (alpha == 0)
				continue;

			const int dx0 = max(xMap[lx], vis.left);
			const int dx1 = min(xMap[lx + 1], vis.right);
			if (dx1 <= dx0)
				continue;

			// В кадр пишем только RGB: alpha-канал у обычного битмапа не используется,
			// а ненулевой alpha мог бы включить альфа-смешивание в GDI+.
			const DWORD rgb = px & 0x00FFFFFFu;
			const int w = dx1 - dx0;
			for (int dy = dy0; dy < dy1; ++dy)
			{
				DWORD* dst = targetBits + (size_t)dy * (size_t)targetWidth + (size_t)dx0;
				if (alpha == 0xFF && !blendElements)
				{
					for (int i = 0; i < w; ++i)
						dst[i] = rgb;
				}
				else if (alpha == 0xFF)
				{
					// Half-and-half без деления: (dst + src) >> 1 по каналам.
					for (int i = 0; i < w; ++i)
					{
						const DWORD old = dst[i] & 0x00FFFFFFu;
						dst[i] = ((rgb >> 1) & 0x007F7F7Fu) + ((old >> 1) & 0x007F7F7Fu);
					}
				}
				else
				{
					// Полупрозрачный пиксель: смешиваем с тем, что уже в кадре.
					// Вес источника — alpha / 255; в слое «Фон» (blendElements)
					// вклад элемента дополнительно ослабляется вдвое (≈ 50 %).
					const int srcW = blendElements ? ((alpha + 1) >> 1) : alpha;
					const int dstW = 255 - srcW;
					const int sr = (int)((rgb >> 16) & 0xFFu);
					const int sg = (int)((rgb >> 8) & 0xFFu);
					const int sb = (int)(rgb & 0xFFu);
					for (int i = 0; i < w; ++i)
					{
						const DWORD old = dst[i] & 0x00FFFFFFu;
						const int dr = (int)((old >> 16) & 0xFFu);
						const int dg = (int)((old >> 8) & 0xFFu);
						const int db = (int)(old & 0xFFu);
						const DWORD r = (DWORD)((sr * srcW + dr * dstW + 127) / 255);
						const DWORD g = (DWORD)((sg * srcW + dg * dstW + 127) / 255);
						const DWORD b = (DWORD)((sb * srcW + db * dstW + 127) / 255);
						dst[i] = (r << 16) | (g << 8) | b;
					}
				}
			}
		}
	}

	m_logicalSurface.Clear();
}

// Отрисовка в постоянный буфер кадра с переносом на экран одним BitBlt.
//
// Рисуется ТОЛЬКО та полоса, которую запросила инвалидация (GetClipBox), и она же
// переносится на экран: остальные пиксели окна уже содержат актуальный кадр, а при
// перетаскивании элемента инвалидируется лишь полоса вокруг него (см.
// InvalidateLogicalBand), а не весь холст.
void CChildView::OnPaint()
{
	CPaintDC dc(this);

	CRect client;
	GetClientRect(&client);
	if (client.IsRectEmpty())
		return;

	// Пока тянут разделитель панелей — выводим замороженный кадр вместо полной
	// отрисовки (см. BeginSplitterFreeze). Сдвиг (client - snapshot) / 2 возвращает
	// снимок ровно на место, где дисплей был бы после настоящей перерисовки:
	// он центрируется в клиенте, значит при приросте клиента на Δ он сдвигается
	// на Δ/2.
	//
	// Почему серый фон заливается ТОЛЬКО в полосах, не закрытых снимком:
	// заливка всего клиента и затем BitBlt снимка дают промежуточный кадр
	// «всё светло-серое», который монитор успевает показать — отсюда лёгкое
	// мерцание холста при каждом движении мыши. Здесь область снимка не
	// перезаписывается вообще: 0..4 узкие полосы по краям + один BitBlt.
	if (m_freezeActive && m_freezeBmp.GetSafeHandle() != NULL)
	{
		const int dx = (client.Width() - m_freezeWidth) / 2;
		const int dy = (client.Height() - m_freezeHeight) / 2;

		// Прямоугольник снимка в координатах клиента и его видимая часть
		// (снимок может вылезти за клиент при сужении окна).
		CRect dst(dx, dy, dx + m_freezeWidth, dy + m_freezeHeight);
		CRect vis;
		const BOOL hasVisible = vis.IntersectRect(&dst, &client) != FALSE;

		// Пустая видимая часть — снимок целиком вне клиента, просто фон.
		if (!hasVisible)
		{
			dc.FillSolidRect(&client, kCanvasBackColor);
			return;
		}

		// Полосы фона вокруг снимка; нулевые/отрицательные пропускаем.
		// Верх и низ — на всю ширину клиента, бока — только между ними.
		if (vis.top > client.top)
			dc.FillSolidRect(client.left, client.top,
				client.Width(), vis.top - client.top, kCanvasBackColor);
		if (vis.bottom < client.bottom)
			dc.FillSolidRect(client.left, vis.bottom,
				client.Width(), client.bottom - vis.bottom, kCanvasBackColor);
		if (vis.left > client.left)
			dc.FillSolidRect(client.left, vis.top,
				vis.left - client.left, vis.Height(), kCanvasBackColor);
		if (vis.right < client.right)
			dc.FillSolidRect(vis.right, vis.top,
				client.right - vis.right, vis.Height(), kCanvasBackColor);

		// Один BitBlt: снимок ставится со сдвигом центра и обрезается по видимой части.
		dc.BitBlt(vis.left, vis.top, vis.Width(), vis.Height(),
			&m_freezeDC, vis.left - dx, vis.top - dy, SRCCOPY);
		return;
	}

	// Область перерисовки. При полной инвалидации это весь клиент, при частичной
	// (drag элемента) — лишь полоса; на неё же ограничивается и рисование.
	CRect clip;
	dc.GetClipBox(&clip);
	clip.IntersectRect(&clip, &client);
	if (clip.IsRectEmpty())
		return;

	// Постоянный буфер: создаётся один раз на размер клиента, а не на каждый WM_PAINT.
	if (!EnsureFrameBuffer(client.Width(), client.Height()))
	{
		// Буфер не создался (мало памяти) — рисуем напрямую в DC окна.
		// targetBits == NULL: логический растр выводить некуда, элементы
		// останутся только GDI-текстом (без каталога шрифтов).
		DrawDesignCanvas(dc, NULL, 0, 0);
		return;
	}

	// Ограничиваем рисование полосой: вне неё перерисовывать не нужно, а
	// DrawDesignCanvas начинает с заливки фона, поэтому «обрезанный» кадр
	// получается корректным.
	const int savedDc = m_frameDC.SaveDC();
	m_frameDC.IntersectClipRect(&clip);
	DrawDesignCanvas(m_frameDC, m_frameBits, client.Width(), client.Height());
	m_frameDC.RestoreDC(savedDc);

	dc.BitBlt(clip.left, clip.top, clip.Width(), clip.Height(),
		&m_frameDC, clip.left, clip.top, SRCCOPY);
}

// Фон не стираем: OnPaint рисует всё сам (чтобы не было мерцания).
BOOL CChildView::OnEraseBkgnd(CDC* /*pDC*/)
{
	return TRUE;
}

// Пересчитать панораму при изменении размера холста.
// Перерисовка нужна всегда: во время drag разделителя она дешёвая (вывод
// замороженного снимка со сдвигом), без неё на месте холста был бы фон родителя.
void CChildView::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	ClampPan();

	// Постоянный буфер кадра привязан к размеру клиента — при смене размера
	// освобождаем, иначе держали бы битмап неправильного размера (EnsureFrameBuffer
	// в OnPaint пересоздаст его под новый клиент). Если размер не изменился
	// (лишний WM_SIZE), буфер не трогаем: пересоздание — это аллокация на 4K-окне
	// в десятки мегабайт.
	if (cx != m_frameWidth || cy != m_frameHeight)
		ReleaseFrameBuffer();

	Invalidate(FALSE);
}

// Окно уничтожается: освобождаем GDI-объекты до разрушения HWND.
void CChildView::OnDestroy()
{
	ReleaseFreezeFrame();
	ReleaseFrameBuffer();
	CWnd::OnDestroy();
}

// Колесо мыши: Ctrl — зум, Shift — горизонтальный пан, без модификаторов — вертикальный.
BOOL CChildView::OnMouseWheel(UINT nFlags, short zDelta, CPoint pt)
{
	if (nFlags & MK_CONTROL)
	{
		ScreenToClient(&pt);
		const int step = (zDelta > 0) ? 25 : -25;
		SetZoomPercent(m_zoomPercent + step);
		return TRUE;
	}

	ScreenToClient(&pt);
	const int scrollPx = MulDiv((int)zDelta, kPanWheelStepPx, 120);	// 120 — один щелчок
	if (nFlags & MK_SHIFT)
		AddPan(scrollPx, 0);
	else
		AddPan(0, scrollPx);
	return TRUE;
}

// Запомнить состояние элемента в начале перетаскивания.
// Дальнейшие перемещения считаются относительно этой стартовой геометрии,
// поэтому ошибка округления не накапливается.
void CChildView::BeginDrag(DragMode mode, int elementIndex, int cornerIndex,
	const CPoint& clientPt, BOOL collapseOnClick)
{
	m_dragMode = mode;
	m_dragElementIndex = elementIndex;
	m_dragResizeCorner = cornerIndex;
	// Одновременно тянется только один объект: примитивы и элементы живут в разных
	// слоях, поэтому ветки состояния взаимоисключающие.
	m_dragPrimitiveIndex = -1;
	m_dragPrimitiveHandle = -1;
	m_dragStartClient = clientPt;
	// Перетаскивание ещё НЕ началось: сначала мышь должна пройти kDragThresholdPx
	// (см. UpdateDrag). Иначе достаточно одного WM_MOUSEMOVE — и элемент с
	// включённой привязкой к сетке перескакивает на ближайшие линии сетки.
	m_dragActivated = FALSE;
	m_dragGroupLocked = FALSE;
	m_dragCollapseOnClick = FALSE;
	m_dragClickedElement = elementIndex;
	m_dragElementIndices.clear();
	m_dragStartElementRects.clear();

	GuProject& project = GuGetProject();
	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
	{
		m_dragMode = DragNone;
		return;
	}
	GuElement* elem = scr->GetElement((size_t)elementIndex);
	if (elem == NULL)
	{
		m_dragMode = DragNone;
		return;
	}

	if (mode == DragResizeCorner)
	{
		// Изменение размера — только одиночный незафиксированный элемент.
		if (scr->GetElementDesignLocked((size_t)elementIndex))
		{
			m_dragMode = DragNone;
			return;
		}
		m_dragStartRect = elem->GetPosition();
		m_dragStartGroupBounds = elem->GetPosition();
		m_dragElementIndices.assign(1, elementIndex);
		m_dragStartElementRects.push_back(elem->GetPosition());
		SetCapture();
		return;
	}

	// Перемещение: если элемент входит в групповое выделение — тянем всю группу.
	// Иначе двигаем только этот элемент (выделение уже схлопнуто в него вызывающим).
	std::vector<int> use;
	if (project.GetSelectionKind() == GuSelection_Element
		&& project.GetSelectedElementCount() > 1
		&& project.IsElementSelected(elementIndex))
	{
		use = project.GetSelectedElementIndices();
	}
	else
	{
		use.assign(1, elementIndex);
	}

	// Снимок геометрии всех тянемых элементов и общий габарит группы.
	BOOL haveBounds = FALSE;
	GuRect bounds(0, 0, 0, 0);
	for (size_t i = 0; i < use.size(); ++i)
	{
		const int idx = use[i];
		GuElement* e = scr->GetElement((size_t)idx);
		if (e == NULL)
			continue;
		const GuRect& rc = e->GetPosition();
		m_dragElementIndices.push_back(idx);
		m_dragStartElementRects.push_back(rc);
		if (scr->GetElementDesignLocked((size_t)idx))
			m_dragGroupLocked = TRUE;
		if (!haveBounds)
		{
			bounds = rc;
			haveBounds = TRUE;
		}
		else
		{
			if (rc.left < bounds.left) bounds.left = rc.left;
			if (rc.top < bounds.top) bounds.top = rc.top;
			if (rc.right > bounds.right) bounds.right = rc.right;
			if (rc.bottom > bounds.bottom) bounds.bottom = rc.bottom;
		}
	}
	if (m_dragElementIndices.empty())
	{
		m_dragMode = DragNone;
		return;
	}
	m_dragStartGroupBounds = bounds;
	m_dragStartRect = elem->GetPosition();
	// Схлопывание выделения при клике без движения — только для группы.
	m_dragCollapseOnClick = (collapseOnClick && m_dragElementIndices.size() > 1) ? TRUE : FALSE;
	SetCapture();
}

// Пересчитать геометрию элемента по текущему положению курсора.
// Перемещение: смещение → привязка к сетке → клэмп внутрь дисплея (сдвигом).
// Изменение размера: подвижные границы от якоря → привязка к сетке → края дисплея →
// ограничение якорем и минимальным размером (без нормализации, см. ветку ниже).
void CChildView::UpdateDrag(const CPoint& clientPt)
{
	if (m_dragMode == DragNone)
		return;
	if (!IsPrimitiveDragActive() && m_dragElementIndex < 0)
		return;

	// Порог активации: пока курсор не ушёл от точки нажатия на kDragThresholdPx,
	// это всё ещё клик/выделение, а не перетаскивание — геометрию объекта не
	// трогаем вовсе (в том числе не привязываем к сетке). Проверяется по каждой
	// оси отдельно, в физических пикселях клиента: при zoom 25 % два экранных
	// пикселя — меньше одного логического, поэтому порог в логических пикселях
	// не давал бы никакой защиты на малом масштабе.
	if (!m_dragActivated)
	{
		const int devDx = clientPt.x - m_dragStartClient.x;
		const int devDy = clientPt.y - m_dragStartClient.y;
		if (max(abs(devDx), abs(devDy)) < kDragThresholdPx)
			return;
		m_dragActivated = TRUE;
	}

	// Примитивы фона считаются своей функцией: у них нет текста/фона-BMP, зато
	// геометрия зависит от вида (круг хранит центр и радиус, линия — два конца).
	if (IsPrimitiveDragActive())
	{
		UpdatePrimitiveDrag(clientPt);
		return;
	}

	GuProject& project = GuGetProject();
	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL || m_dragElementIndices.empty())
		return;

	// Зафиксированный в группе блокирует перемещение: порог уже пройден
	// (m_dragActivated = TRUE, поэтому отпускание не схлопнет выделение),
	// но модель не меняется.
	if (m_dragGroupLocked)
		return;

	// Стартовая точка в логических координатах (нужна для вычисления смещения).
	int startLx = 0, startLy = 0;
	if (!ClientToLogical(m_dragStartClient, startLx, startLy))
		return;

	// Текущая точка считаем без проверки границ дисплея: элемент можно «дотянуть»
	// до края и дальше клэмп приведёт его сам.
	CRect device;
	GetDeviceRect(device);
	const int curLxFull = MulDiv(clientPt.x - device.left, 100, m_zoomPercent);
	const int curLyFull = MulDiv(clientPt.y - device.top, 100, m_zoomPercent);
	const int dx = curLxFull - startLx;
	const int dy = curLyFull - startLy;

	if (m_dragMode == DragMove)
	{
		// Полосы «до» по всем элементам группы: нужны для частичной инвалидации
		// (union старого и нового), иначе останутся следы надписей/фонов.
		std::vector<GuRect> bandBefore;
		bandBefore.reserve(m_dragElementIndices.size() * kMaxVisualRects);
		for (size_t i = 0; i < m_dragElementIndices.size(); ++i)
		{
			GuRect br[kMaxVisualRects];
			const int bc = CollectElementVisualRects(scr, m_dragElementIndices[i], br);
			for (int j = 0; j < bc; ++j)
				bandBefore.push_back(br[j]);
		}

		// Общий габарит группы двигается целиком: привязка к сетке по его левому
		// верхнему углу и клэмп всей группы, затем один сдвиг на все элементы —
		// так взаимные расстояния внутри группы не «плывут».
		GuRect moved = m_dragStartGroupBounds;
		moved.left = (INT16)((int)m_dragStartGroupBounds.left + dx);
		moved.top = (INT16)((int)m_dragStartGroupBounds.top + dy);
		moved.right = (INT16)((int)m_dragStartGroupBounds.right + dx);
		moved.bottom = (INT16)((int)m_dragStartGroupBounds.bottom + dy);
		if (project.IsGridSnapEnabled())
			GuRectSnapMove(moved, (int)project.GetGridSize());
		GuRectClampToDisplay(moved, project.GetDisplayWidth(), project.GetDisplayHeight());

		const int shiftX = (int)moved.left - (int)m_dragStartGroupBounds.left;
		const int shiftY = (int)moved.top - (int)m_dragStartGroupBounds.top;
		if (shiftX == 0 && shiftY == 0)
			return;

		BOOL anyChanged = FALSE;
		for (size_t i = 0; i < m_dragElementIndices.size(); ++i)
		{
			GuElement* e = scr->GetElement((size_t)m_dragElementIndices[i]);
			if (e == NULL)
				continue;
			GuRect rc = m_dragStartElementRects[i];
			rc.left = (INT16)((int)rc.left + shiftX);
			rc.top = (INT16)((int)rc.top + shiftY);
			rc.right = (INT16)((int)rc.right + shiftX);
			rc.bottom = (INT16)((int)rc.bottom + shiftY);
			GuRectClampToDisplay(rc, project.GetDisplayWidth(), project.GetDisplayHeight());
			if (!GuRectSame(e->GetPosition(), rc))
			{
				e->SetPosition(rc);
				anyChanged = TRUE;
			}
		}
		if (!anyChanged)
			return;

		const BOOL wasModified = project.IsModified();
		project.SetModified(TRUE);

		std::vector<GuRect> band = bandBefore;
		for (size_t i = 0; i < m_dragElementIndices.size(); ++i)
		{
			GuRect ar[kMaxVisualRects];
			const int ac = CollectElementVisualRects(scr, m_dragElementIndices[i], ar);
			for (int j = 0; j < ac; ++j)
				band.push_back(ar[j]);
		}
		if (!band.empty())
			InvalidateLogicalBand(&band[0], (int)band.size());

		RefreshDesignStatusBar();
		if (!wasModified)
		{
			CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
			if (pFrame != NULL)
				pFrame->UpdateWindowTitle();
		}
		return;
	}

	// Изменение размера — только одиночный элемент (ручек у группы нет).
	GuElement* elem = scr->GetElement((size_t)m_dragElementIndex);
	if (elem == NULL)
		return;

	// Прямоугольники, которые элемент занимает на кадре ДО правки.
	GuRect beforeRects[kMaxVisualRects];
	const int beforeCount = CollectElementVisualRects(scr, m_dragElementIndex, beforeRects);

	GuRect rc = m_dragStartRect;
	if (m_dragMode == DragResizeCorner)
	{
		// Изменение размера: ЯКОРНЫЙ (противоположный) угол неподвижен.
		//
		// Почему не «двигать границы + нормализация»: если потянуть NW-угол за правую
		// сторону, после GuRectNormalize границы менялись местами, элемент зеркально
		// «перепрыгивал» на другую сторону якоря, а подгонка минимального размера
		// сдвигала уже не ту границу — прямоугольник ещё и уезжал.
		// Здесь подвижные границы только приближаются к якорю, но никогда его не
		// переходят, поэтому инверсии нет и нормализация не нужна.
		int newLeft = m_dragStartRect.left;
		int newTop = m_dragStartRect.top;
		int newRight = m_dragStartRect.right;
		int newBottom = m_dragStartRect.bottom;
		switch (m_dragResizeCorner)
		{
		case kCornerNW:
			newLeft = (int)m_dragStartRect.left + dx;
			newTop = (int)m_dragStartRect.top + dy;
			break;
		case kCornerNE:
			newRight = (int)m_dragStartRect.right + dx;
			newTop = (int)m_dragStartRect.top + dy;
			break;
		case kCornerSW:
			newLeft = (int)m_dragStartRect.left + dx;
			newBottom = (int)m_dragStartRect.bottom + dy;
			break;
		case kCornerSE:
		default:
			newRight = (int)m_dragStartRect.right + dx;
			newBottom = (int)m_dragStartRect.bottom + dy;
			break;
		}

		// Границы дисплея (включительно) и минимальный размер в px.
		// У включительного TG_RECT размер = right - left + 1, поэтому при неподвижном
		// правом крае минимальный левый край = right - minSize + 1 (и наоборот).
		const int maxX = (int)project.GetDisplayWidth() - 1;
		const int maxY = (int)project.GetDisplayHeight() - 1;

		// Минимальный размер элемента — 1 px, как в property grid. От сетки он
		// не зависит: при включённой привязке подвижные границы уже выровнены
		// GuRectSnapResizeCorner, и жёсткий минимум = шаг сетки не давал бы сделать
		// элемент уже шага мышью, хотя панель свойств позволяла 1 px.
		const int minSize = 1;

		// 1) Прямоугольник для привязки к сетке — только подвижные границы.
		rc.left = (INT16)newLeft;
		rc.top = (INT16)newTop;
		rc.right = (INT16)newRight;
		rc.bottom = (INT16)newBottom;
		if (project.IsGridSnapEnabled())
			GuRectSnapResizeCorner(rc, (int)project.GetGridSize(), m_dragResizeCorner);

		// 2) Ограничение краями дисплея (сетка могла сдвинуть границу за край).
		// Для resize нельзя пользоваться GuRectClampToDisplay: он СДВИГАЕТ весь
		// прямоугольник, то есть утащил бы и неподвижный якорный угол.
		rc.left = (INT16)max(0, min((int)rc.left, maxX));
		rc.right = (INT16)max(0, min((int)rc.right, maxX));
		rc.top = (INT16)max(0, min((int)rc.top, maxY));
		rc.bottom = (INT16)max(0, min((int)rc.bottom, maxY));

		// 3) Не даём подвижным границам перейти якорь (и выдержать минимальный размер).
		// Только СЖАТИЕ к якорю — якорные right/bottom (или left/top) не трогаем.
		switch (m_dragResizeCorner)
		{
		case kCornerNW:
			if ((int)rc.left > (int)rc.right - minSize + 1)
				rc.left = (INT16)max(0, (int)rc.right - minSize + 1);
			if ((int)rc.top > (int)rc.bottom - minSize + 1)
				rc.top = (INT16)max(0, (int)rc.bottom - minSize + 1);
			break;
		case kCornerNE:
			if ((int)rc.right < (int)rc.left + minSize - 1)
				rc.right = (INT16)min(maxX, (int)rc.left + minSize - 1);
			if ((int)rc.top > (int)rc.bottom - minSize + 1)
				rc.top = (INT16)max(0, (int)rc.bottom - minSize + 1);
			break;
		case kCornerSW:
			if ((int)rc.left > (int)rc.right - minSize + 1)
				rc.left = (INT16)max(0, (int)rc.right - minSize + 1);
			if ((int)rc.bottom < (int)rc.top + minSize - 1)
				rc.bottom = (INT16)min(maxY, (int)rc.top + minSize - 1);
			break;
		case kCornerSE:
		default:
			if ((int)rc.right < (int)rc.left + minSize - 1)
				rc.right = (INT16)min(maxX, (int)rc.left + minSize - 1);
			if ((int)rc.bottom < (int)rc.top + minSize - 1)
				rc.bottom = (INT16)min(maxY, (int)rc.top + minSize - 1);
			break;
		}
	}

	elem->SetPosition(rc);
	// Заголовок окна обновляем только при ПЕРВОМ изменении документа (появляется «*»):
	// SetWindowText на каждый WM_MOUSEMOVE во время drag — десятки вызовов в секунду
	// ради неизменного текста (fixes.md P3.25). Дальнейшие изменения заголовка
	// приходят из команд (сохранение, загрузка и т.п.).
	const BOOL wasModified = project.IsModified();
	project.SetModified(TRUE);

	// Частичная инвалидация вместо Invalidate(FALSE) (fixes.md 2.2): перерисовывается
	// только полоса, где элемент был или стал, — включая вылезающую за область текста
	// надпись и фон-BMP. Если геометрия не изменилась ни на один логический пиксель
	// (мелкое движение мыши при малом zoom), не инвалидируем вовсе — кадр тот же.
	if (!GuRectSame(beforeRects[0], rc))
		InvalidateElementVisualChange(scr, m_dragElementIndex, beforeRects, beforeCount);

	RefreshDesignStatusBar();
	if (!wasModified)
	{
		CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrame != NULL)
			pFrame->UpdateWindowTitle();
	}
}

// Начать перетаскивание/изменение размера примитива фона.
// mode — DragMove или DragResizeCorner; primitiveIndex — индекс в активном экране;
// handleIndex — индекс ручки (у Rect/Circle угол, у Line конец), -1 при перемещении;
// clientPt — точка нажатия в клиентских координатах.
// Зафиксированный примитив не тянется: захват мыши не ставится, drag не активен.
void CChildView::BeginPrimitiveDrag(DragMode mode, int primitiveIndex, int handleIndex,
	const CPoint& clientPt)
{
	m_dragMode = mode;
	m_dragPrimitiveIndex = primitiveIndex;
	m_dragPrimitiveHandle = handleIndex;
	// Снимаем состояние элемента: одновременно активно только одно перетаскивание.
	m_dragElementIndex = -1;
	m_dragResizeCorner = -1;
	m_dragStartClient = clientPt;
	// Порог сдвига тот же, что у элемента: клик-выделение не «прыгает» на сетку.
	m_dragActivated = FALSE;

	GuScreen* scr = GuGetProject().GetActiveScreen();
	if (scr == NULL)
		return;
	const GuPrimitive* prim = scr->GetPrimitive((size_t)primitiveIndex);
	if (prim == NULL || prim->IsLocked())
		return;
	// Снимок на начало: перемещения считаются от него, поэтому ошибка округления
	// не накапливается, а уменьшение прямоугольника не «съедает» скругление.
	m_dragStartPrim = *prim;
	SetCapture();
}

// Пересчитать геометрию перетаскиваемого примитива.
//
// Перемещение — общий для всех видов путь: привязываем габарит к сетке, клэмпим
// его к дисплею и переносим полученный сдвиг на геометрию фигуры. Так размер
// сохраняется у всех видов, а у линии двигаются оба конца одинаково.
// Изменение размера зависит от вида:
//   * Rect — как у элемента: якорный угол неподвижен, подвижные границы не
//     переходят его, минимум 1 px;
//   * Circle — радиус по расстоянию Чебышёва от центра до курсора;
//   * Line — двигается выбранный конец, второй остаётся (меняется длина/наклон).
void CChildView::UpdatePrimitiveDrag(const CPoint& clientPt)
{
	GuProject& project = GuGetProject();
	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return;
	GuPrimitive* prim = scr->GetPrimitive((size_t)m_dragPrimitiveIndex);
	if (prim == NULL)
		return;

	// Габарит ДО правки — для частичной инвалидации (у линии он уже расширен
	// на толщину, см. CollectPrimitiveVisualRects).
	GuRect beforeRects[kMaxVisualRects];
	const int beforeCount = CollectPrimitiveVisualRects(scr, m_dragPrimitiveIndex, beforeRects);

	// Стартовая точка в логических координатах; она всегда на примитиве, поэтому
	// ClientToLogical не может отказать (страховка на смену экрана/зума).
	int startLx = 0;
	int startLy = 0;
	if (!ClientToLogical(m_dragStartClient, startLx, startLy))
		return;

	// Текущую точку считаем без проверки границ дисплея: объект можно «дотянуть»
	// до края, а дальше его остановит клэмп/валидация.
	CRect device;
	GetDeviceRect(device);
	const int curLx = MulDiv(clientPt.x - device.left, 100, m_zoomPercent);
	const int curLy = MulDiv(clientPt.y - device.top, 100, m_zoomPercent);
	const int dx = curLx - startLx;
	const int dy = curLy - startLy;

	const int maxX = (int)project.GetDisplayWidth() - 1;
	const int maxY = (int)project.GetDisplayHeight() - 1;
	const int gridStep = (int)project.GetGridSize();
	const BOOL snap = project.IsGridSnapEnabled() && gridStep > 1;

	// Все правки — от снимка, а не от текущего состояния: так результат не
	// зависит от числа WM_MOUSEMOVE и совпадает при «туда-обратно».
	GuPrimitive next = m_dragStartPrim;

	if (m_dragMode == DragMove)
	{
		const GuRect startBounds = m_dragStartPrim.GetBoundsRect();
		GuRect moved = startBounds;
		moved.left = (INT16)((int)startBounds.left + dx);
		moved.top = (INT16)((int)startBounds.top + dy);
		moved.right = (INT16)((int)startBounds.right + dx);
		moved.bottom = (INT16)((int)startBounds.bottom + dy);

		// Привязка двигает только левый верхний угол габарита; клэмп сохраняет
		// размер и не даёт уехать за дисплей (как у элемента).
		if (snap)
			GuRectSnapMove(moved, gridStep);
		GuRectClampToDisplay(moved, project.GetDisplayWidth(), project.GetDisplayHeight());

		// Фактический сдвиг — по уже прижатому прямоугольнику. Иначе у края
		// дисплея фигура «сплющилась» бы: dx остался бы больше, чем поместилось.
		const int shiftX = (int)moved.left - (int)startBounds.left;
		const int shiftY = (int)moved.top - (int)startBounds.top;
		if (shiftX != 0 || shiftY != 0)
		{
			if (next.kind == GuPrim_Circle)
			{
				// У круга двигается только центр: x2/y2 в модели не используются.
				next.x1 = (INT16)((int)next.x1 + shiftX);
				next.y1 = (INT16)((int)next.y1 + shiftY);
			}
			else
			{
				// Rect — оба угла; Line — оба конца.
				next.x1 = (INT16)((int)next.x1 + shiftX);
				next.y1 = (INT16)((int)next.y1 + shiftY);
				next.x2 = (INT16)((int)next.x2 + shiftX);
				next.y2 = (INT16)((int)next.y2 + shiftY);
			}
		}
	}
	else if (m_dragMode == DragResizeCorner)
	{
		// Размеры изображения С КАРТИНКОЙ задаёт картинка (read only): resize не
		// применяется. Без картинки (заглушка) размер меняется как у прямоугольника
		// (ветка else ниже).
		if (next.kind == GuPrim_Image && !GuImageIsNone(next.imageIndex))
			return;
		if (next.kind == GuPrim_Circle)
		{
			// Вершина описанного квадрата отстоит от центра ровно на радиус по
			// обеим осям, поэтому радиус — максимум из |dx| и |dy| (Чебышёв).
			const int cx = (int)m_dragStartPrim.x1;
			const int cy = (int)m_dragStartPrim.y1;
			int r = max(abs(curLx - cx), abs(curLy - cy));
			if (snap)
				r = GuSnapValueToGrid(r, gridStep);
			if (r < 1)
				r = 1;
			// Описанный квадрат обязан лежать на дисплее целиком (§5.6).
			const int maxRadius = min(min(cx, cy), min(maxX - cx, maxY - cy));
			if (maxRadius < 1)
				return;
			if (r > maxRadius)
				r = maxRadius;
			next.radius = (UINT16)r;
		}
		else if (next.kind == GuPrim_Line)
		{
			// Двигается тот конец, за ручку которого взялись; второй неподвижен.
			int nx = curLx;
			int ny = curLy;
			if (snap)
			{
				nx = GuSnapValueToGrid(nx, gridStep);
				ny = GuSnapValueToGrid(ny, gridStep);
			}
			nx = max(0, min(nx, maxX));
			ny = max(0, min(ny, maxY));
			if (m_dragPrimitiveHandle == 0)
			{
				next.x1 = (INT16)nx;
				next.y1 = (INT16)ny;
			}
			else
			{
				next.x2 = (INT16)nx;
				next.y2 = (INT16)ny;
			}
		}
		else
		{
			// Rect: тот же алгоритм, что у элемента (см. UpdateDrag), но стартовая
			// геометрия — снимок примитива. Якорный угол неподвижен, подвижные
			// границы только приближаются к якорю — нормализация не нужна.
			const GuRect startBounds = m_dragStartPrim.GetBoundsRect();
			int newLeft = (int)startBounds.left;
			int newTop = (int)startBounds.top;
			int newRight = (int)startBounds.right;
			int newBottom = (int)startBounds.bottom;
			switch (m_dragPrimitiveHandle)
			{
			case kCornerNW:
				newLeft = (int)startBounds.left + dx;
				newTop = (int)startBounds.top + dy;
				break;
			case kCornerNE:
				newRight = (int)startBounds.right + dx;
				newTop = (int)startBounds.top + dy;
				break;
			case kCornerSW:
				newLeft = (int)startBounds.left + dx;
				newBottom = (int)startBounds.bottom + dy;
				break;
			case kCornerSE:
			default:
				newRight = (int)startBounds.right + dx;
				newBottom = (int)startBounds.bottom + dy;
				break;
			}

			// 1) Привязка к сетке — только подвижные границы.
			GuRect rc((INT16)newLeft, (INT16)newTop, (INT16)newRight, (INT16)newBottom);
			if (snap)
				GuRectSnapResizeCorner(rc, gridStep, m_dragPrimitiveHandle);

			// 2) Края дисплея (сетка могла вывести границу за край). Для resize
			// нельзя звать GuRectClampToDisplay: он сдвинул бы и якорный угол.
			rc.left = (INT16)max(0, min((int)rc.left, maxX));
			rc.right = (INT16)max(0, min((int)rc.right, maxX));
			rc.top = (INT16)max(0, min((int)rc.top, maxY));
			rc.bottom = (INT16)max(0, min((int)rc.bottom, maxY));

			// 3) Подвижные границы не переходят якорь; минимум 1 px (как в
			// property grid и у элемента).
			const int minSize = 1;
			switch (m_dragPrimitiveHandle)
			{
			case kCornerNW:
				if ((int)rc.left > (int)rc.right - minSize + 1)
					rc.left = (INT16)max(0, (int)rc.right - minSize + 1);
				if ((int)rc.top > (int)rc.bottom - minSize + 1)
					rc.top = (INT16)max(0, (int)rc.bottom - minSize + 1);
				break;
			case kCornerNE:
				if ((int)rc.right < (int)rc.left + minSize - 1)
					rc.right = (INT16)min(maxX, (int)rc.left + minSize - 1);
				if ((int)rc.top > (int)rc.bottom - minSize + 1)
					rc.top = (INT16)max(0, (int)rc.bottom - minSize + 1);
				break;
			case kCornerSW:
				if ((int)rc.left > (int)rc.right - minSize + 1)
					rc.left = (INT16)max(0, (int)rc.right - minSize + 1);
				if ((int)rc.bottom < (int)rc.top + minSize - 1)
					rc.bottom = (INT16)min(maxY, (int)rc.top + minSize - 1);
				break;
			case kCornerSE:
			default:
				if ((int)rc.right < (int)rc.left + minSize - 1)
					rc.right = (INT16)min(maxX, (int)rc.left + minSize - 1);
				if ((int)rc.bottom < (int)rc.top + minSize - 1)
					rc.bottom = (INT16)min(maxY, (int)rc.top + minSize - 1);
				break;
			}

			next.x1 = rc.left;
			next.y1 = rc.top;
			next.x2 = rc.right;
			next.y2 = rc.bottom;

			// Скругление из снимка, ограниченное половиной меньшей стороны:
			// временное уменьшение не «съедает» радиус насовсем.
			const int rw = (int)rc.right - (int)rc.left + 1;
			const int rh = (int)rc.bottom - (int)rc.top + 1;
			const int half = min(rw, rh) / 2;
			next.radius = (UINT16)min((int)m_dragStartPrim.radius, half);
		}
	}

	// Общая нормализация: клэмп геометрии в дисплей, radius/borderWidth по
	// инвариантам §5.6, у линии принудительный style = Border.
	GuPrimitiveValidateAndClamp(next, project.GetDisplayWidth(), project.GetDisplayHeight());

	// Геометрия не изменилась ни на пиксель (мелкое движение при малом зуме) —
	// кадр тот же, документ не «изменён».
	if (GuPrimitiveSame(next, *prim))
		return;

	*prim = next;
	const BOOL wasModified = project.IsModified();
	project.SetModified(TRUE);

	InvalidatePrimitiveVisualChange(scr, m_dragPrimitiveIndex, beforeRects, beforeCount);
	RefreshDesignStatusBar();
	if (!wasModified)
	{
		CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrame != NULL)
			pFrame->UpdateWindowTitle();
	}
}

// Завершить перетаскивание: освободить мышь, сбросить режим,
// перерисовать полосу элемента и синхронизировать панель свойств.
void CChildView::EndDrag(const CPoint& clientPt)
{
	UNREFERENCED_PARAMETER(clientPt);
	if (m_dragMode == DragNone)
		return;

	if (GetCapture() == this)
		ReleaseCapture();

	// Последнее положение объекта: рамка выделения и ручки рисуются вокруг него,
	// поэтому перерисовываем полосу с запасом (см. InvalidateLogicalBand) —
	// полный кадр холста для этого не нужен (fixes.md 2.2). Ветки взаимоисключающие:
	// элемент и примитив живут в разных слоях. Для группы — объединяем полосы
	// всех перетаскиваемых элементов.
	const GuScreen* scr = GuGetProject().GetActiveScreen();
	if (scr != NULL && IsPrimitiveDragActive())
	{
		GuRect band[kMaxVisualRects];
		const int bandCount = CollectPrimitiveVisualRects(scr, m_dragPrimitiveIndex, band);
		InvalidateLogicalBand(band, bandCount);
	}
	else if (scr != NULL && !m_dragElementIndices.empty())
	{
		std::vector<GuRect> band;
		band.reserve(m_dragElementIndices.size() * kMaxVisualRects);
		for (size_t i = 0; i < m_dragElementIndices.size(); ++i)
		{
			GuRect br[kMaxVisualRects];
			const int bc = CollectElementVisualRects(scr, m_dragElementIndices[i], br);
			for (int j = 0; j < bc; ++j)
				band.push_back(br[j]);
		}
		if (!band.empty())
			InvalidateLogicalBand(&band[0], (int)band.size());
	}

	// Клик без движения по элементу внутри группы (без Ctrl) схлопывает
	// выделение в этот элемент; при состоявшемся перетаскивании группа остаётся.
	const BOOL collapse = (!m_dragActivated && m_dragCollapseOnClick
		&& m_dragMode == DragMove && m_dragClickedElement >= 0);
	const int clickedElement = m_dragClickedElement;

	m_dragMode = DragNone;
	m_dragElementIndex = -1;
	m_dragResizeCorner = -1;
	m_dragPrimitiveIndex = -1;
	m_dragPrimitiveHandle = -1;
	m_dragActivated = FALSE;
	m_dragGroupLocked = FALSE;
	m_dragCollapseOnClick = FALSE;
	m_dragClickedElement = -1;
	m_dragElementIndices.clear();
	m_dragStartElementRects.clear();

	if (collapse)
	{
		GuProject& project = GuGetProject();
		project.SetSelectedElementIndex(clickedElement);
		Invalidate(FALSE);
		RefreshDesignStatusBar();
		CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrame != NULL)
			pFrame->RefreshPropertiesPane();	// и синхронизация дерева
		return;
	}
	NotifyElementGeometryChanged();
}

// Сдвинуть выделенный элемент клавиатурой (стрелки на холсте).
//
// Параметры: dx, dy — смещение в ЛОГИЧЕСКИХ пикселях дисплея; dy > 0 — вниз
// (ось Y экрана). При snapToGrid = TRUE значимы только ЗНАКИ dx/dy (направление
// стрелки), при FALSE — величина смещения (±1 px со стрелки без Shift).
// Возвращает TRUE, если клавиша обработана (есть выбранный незафиксированный
// элемент, в том числе когда он упёрся в край дисплея и не сдвинулся), и FALSE —
// двигать нечего, клавишу можно отдать дальше.
//
// Без Shift (snapToGrid = FALSE) элемент двигается ровно на dx/dy, и включённая
// в проекте привязка (IsGridSnapEnabled) тут НЕ действует: она про перетаскивание
// мышью, а иначе элемент, стоящий вне сетки, нельзя было бы сдвинуть на 1 px.
// С Shift (snapToGrid = TRUE) левый верхний угол встаёт на ближайшую линию сетки
// СТОРОНЫ движения (GuRectSnapMoveDirection): left = 13 при шаге 10 → 20 по стрелке
// вправо и 10 по стрелке влево. Размер при перемещении не меняется, а
// GuRectClampToDisplay лишь сдвигает прямоугольник внутрь дисплея.
BOOL CChildView::NudgeSelectedElement(int dx, int dy, BOOL snapToGrid)
{
	if (dx == 0 && dy == 0)
		return FALSE;

	GuProject& project = GuGetProject();
	GuScreen* scr = project.GetActiveScreen();
	const std::vector<int>& selected = project.GetSelectedElementIndices();
	if (scr == NULL || selected.empty())
		return FALSE;
	// Стрелки двигают элементы только в активном слое «Элементы» (строгий режим
	// §2.5): в слое «Фон» элемент не редактируется, даже если остался выделенным
	// программно (например, командой «Добавить элемент» в неактивной ветке).
	if (project.GetActiveLayer() != GuCanvasLayer_Elements)
		return FALSE;

	// Зафиксированный элемент (или любой зафиксированный в группе) не двигается —
	// как и при drag.
	if (project.HasLockedSelectedElement())
		return FALSE;

	// Собираем элементы группы и её объединённый габарит: привязка/клэмп считаются
	// по группе целиком, затем один сдвиг применяется всем (взаимные расстояния
	// внутри группы сохраняются).
	std::vector<GuElement*> elems;
	elems.reserve(selected.size());
	BOOL haveBounds = FALSE;
	GuRect bounds(0, 0, 0, 0);
	for (size_t i = 0; i < selected.size(); ++i)
	{
		GuElement* e = scr->GetElement((size_t)selected[i]);
		if (e == NULL)
			return FALSE;
		elems.push_back(e);
		const GuRect& rc = e->GetPosition();
		if (!haveBounds)
		{
			bounds = rc;
			haveBounds = TRUE;
		}
		else
		{
			if (rc.left < bounds.left) bounds.left = rc.left;
			if (rc.top < bounds.top) bounds.top = rc.top;
			if (rc.right > bounds.right) bounds.right = rc.right;
			if (rc.bottom > bounds.bottom) bounds.bottom = rc.bottom;
		}
	}
	if (elems.empty())
		return FALSE;

	// Полосы, которые группа занимает ДО правки, — для частичной инвалидации.
	std::vector<GuRect> bandBefore;
	bandBefore.reserve(selected.size() * kMaxVisualRects);
	for (size_t i = 0; i < selected.size(); ++i)
	{
		GuRect br[kMaxVisualRects];
		const int bc = CollectElementVisualRects(scr, selected[i], br);
		for (int j = 0; j < bc; ++j)
			bandBefore.push_back(br[j]);
	}

	// Шаг сетки ≤ 1 px делает привязку бессмысленной (линии идут через пиксель),
	// поэтому в этом случае (как и без Shift) — обычный сдвиг.
	const int gridStep = (int)project.GetGridSize();
	GuRect moved = bounds;
	if (snapToGrid && gridStep > 1)
	{
		// Направление по каждой оси: знак смещения, 0 — ось не двигается.
		const int dirX = (dx > 0) ? 1 : ((dx < 0) ? -1 : 0);
		const int dirY = (dy > 0) ? 1 : ((dy < 0) ? -1 : 0);
		GuRectSnapMoveDirection(moved, gridStep, dirX, dirY);
	}
	else
	{
		moved.left = (INT16)((int)moved.left + dx);
		moved.top = (INT16)((int)moved.top + dy);
		moved.right = (INT16)((int)moved.right + dx);
		moved.bottom = (INT16)((int)moved.bottom + dy);
	}
	GuRectClampToDisplay(moved, project.GetDisplayWidth(), project.GetDisplayHeight());

	const int shiftX = (int)moved.left - (int)bounds.left;
	const int shiftY = (int)moved.top - (int)bounds.top;
	// Упёрлись в край дисплея — геометрия не изменилась. Клавишу всё равно считаем
	// обработанной: иначе она ушла бы в CWnd::OnKeyDown и, например, стрелка
	// «прокрутила» бы что-то ещё.
	if (shiftX == 0 && shiftY == 0)
		return TRUE;

	for (size_t i = 0; i < elems.size(); ++i)
	{
		GuRect rc = elems[i]->GetPosition();
		rc.left = (INT16)((int)rc.left + shiftX);
		rc.top = (INT16)((int)rc.top + shiftY);
		rc.right = (INT16)((int)rc.right + shiftX);
		rc.bottom = (INT16)((int)rc.bottom + shiftY);
		GuRectClampToDisplay(rc, project.GetDisplayWidth(), project.GetDisplayHeight());
		elems[i]->SetPosition(rc);
	}

	// Заголовок окна обновляем только при ПЕРВОМ изменении документа (появляется
	// «*») — как в UpdateDrag: SetWindowText на каждое нажатие стрелки не нужен.
	const BOOL wasModified = project.IsModified();
	project.SetModified(TRUE);

	// Объединяем полосы «было + стало» всех элементов группы.
	std::vector<GuRect> band = bandBefore;
	for (size_t i = 0; i < selected.size(); ++i)
	{
		GuRect ar[kMaxVisualRects];
		const int ac = CollectElementVisualRects(scr, selected[i], ar);
		for (int j = 0; j < ac; ++j)
			band.push_back(ar[j]);
	}
	if (!band.empty())
		InvalidateLogicalBand(&band[0], (int)band.size());
	NotifyElementGeometryChanged();

	if (!wasModified)
	{
		CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrame != NULL)
			pFrame->UpdateWindowTitle();
	}
	return TRUE;
}

// Сдвинуть выделенный примитив стрелками (слой «Фон»).
//
// Правила совпадают с элементом (см. NudgeSelectedElement): без Shift — ровно на
// dx/dy логических пикселей, с Shift — на ближайшую линию сетки В СТОРОНУ движения
// (GuRectSnapMoveDirection) привязкой габарита; шаг сетки ≤ 1 px приравнивается к
// обычному сдвигу. Перемещение — единый путь для всех видов: привязывается и
// клэмпится габарит, а полученный сдвиг переносится на геометрию фигуры (у линии
// двигаются оба конца, у круга — центр).
// Возвращает TRUE, если клавиша обработана (в том числе когда примитив упёрся в
// край дисплея и геометрия не изменилась); FALSE — двигать нечего.
BOOL CChildView::NudgeSelectedPrimitive(int dx, int dy, BOOL snapToGrid)
{
	if (dx == 0 && dy == 0)
		return FALSE;

	GuProject& project = GuGetProject();
	// В слое «Элементы» примитивы не редактируются (строгий режим §2.5).
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return FALSE;

	GuScreen* scr = project.GetActiveScreen();
	const int sel = project.GetSelectedPrimitiveIndex();
	if (scr == NULL || sel < 0)
		return FALSE;
	GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
	if (prim == NULL || prim->IsLocked())
		return FALSE;

	// Габарит ДО правки — для частичной инвалидации (линия с толщиной).
	GuRect beforeRects[kMaxVisualRects];
	const int beforeCount = CollectPrimitiveVisualRects(scr, sel, beforeRects);

	const int gridStep = (int)project.GetGridSize();
	const GuRect startBounds = prim->GetBoundsRect();
	GuRect moved = startBounds;
	if (snapToGrid && gridStep > 1)
	{
		// Направление по осям: знак смещения, 0 — ось не двигается.
		const int dirX = (dx > 0) ? 1 : ((dx < 0) ? -1 : 0);
		const int dirY = (dy > 0) ? 1 : ((dy < 0) ? -1 : 0);
		GuRectSnapMoveDirection(moved, gridStep, dirX, dirY);
	}
	else
	{
		moved.left = (INT16)((int)moved.left + dx);
		moved.top = (INT16)((int)moved.top + dy);
		moved.right = (INT16)((int)moved.right + dx);
		moved.bottom = (INT16)((int)moved.bottom + dy);
	}
	GuRectClampToDisplay(moved, project.GetDisplayWidth(), project.GetDisplayHeight());

	const int shiftX = (int)moved.left - (int)startBounds.left;
	const int shiftY = (int)moved.top - (int)startBounds.top;
	// Упёрлись в край дисплея — клавиша всё равно обработана: иначе стрелка ушла
	// бы дальше и, например, прокрутила что-то ещё.
	if (shiftX == 0 && shiftY == 0)
		return TRUE;

	GuPrimitive next = *prim;
	if (next.kind == GuPrim_Circle)
	{
		next.x1 = (INT16)((int)next.x1 + shiftX);
		next.y1 = (INT16)((int)next.y1 + shiftY);
	}
	else
	{
		next.x1 = (INT16)((int)next.x1 + shiftX);
		next.y1 = (INT16)((int)next.y1 + shiftY);
		next.x2 = (INT16)((int)next.x2 + shiftX);
		next.y2 = (INT16)((int)next.y2 + shiftY);
	}
	GuPrimitiveValidateAndClamp(next, project.GetDisplayWidth(), project.GetDisplayHeight());

	if (GuPrimitiveSame(next, *prim))
		return TRUE;

	*prim = next;

	const BOOL wasModified = project.IsModified();
	project.SetModified(TRUE);

	InvalidatePrimitiveVisualChange(scr, sel, beforeRects, beforeCount);
	NotifyElementGeometryChanged();

	if (!wasModified)
	{
		CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrame != NULL)
			pFrame->UpdateWindowTitle();
	}
	return TRUE;
}

// --- Инструменты рисования примитивов фона (панель «Инструменты») ---

// Вид примитива, который рисует инструмент; для ToolSelect — прямоугольник
// (значение не используется, вызывающий проверяет инструмент заранее).
static GuPrimitiveKind GuToolPrimitiveKind(CChildView::CanvasTool tool)
{
	switch (tool)
	{
	case CChildView::ToolPrimCircle: return GuPrim_Circle;
	case CChildView::ToolPrimLine:   return GuPrim_Line;
	case CChildView::ToolPrimText:   return GuPrim_Text;
	case CChildView::ToolPrimImage:  return GuPrim_Image;
	case CChildView::ToolPrimRect:
	default:                         return GuPrim_Rect;
	}
}

// Выбрать инструмент холста. Инструмент фигуры недоступен в слое «Элементы»
// (слой автоматически не переключается — это делает только дерево); активная
// протяжка при смене инструмента отменяется без создания примитива.
void CChildView::SetActiveTool(CanvasTool tool)
{
	if (tool < ToolSelect || tool >= ToolCount)
		return;
	const GuProject& project = GuGetProject();
	if (tool != ToolSelect && project.GetActiveLayer() != GuCanvasLayer_Background)
		return;
	if (m_activeTool == tool)
		return;
	if (m_drawingPrimitive)
	{
		m_drawingPrimitive = FALSE;
		m_drawingDragged = FALSE;
		if (GetCapture() == this)
			ReleaseCapture();
	}
	m_activeTool = tool;
	m_hoverResizeCorner = -1;
	Invalidate(FALSE);
}

// Сбросить инструмент на «Выделение» (Esc, смена слоя в дереве).
// Возвращает TRUE, если до вызова был активен инструмент фигуры.
BOOL CChildView::CancelActiveTool()
{
	if (m_activeTool == ToolSelect)
		return FALSE;
	if (m_drawingPrimitive)
	{
		m_drawingPrimitive = FALSE;
		m_drawingDragged = FALSE;
		if (GetCapture() == this)
			ReleaseCapture();
	}
	m_activeTool = ToolSelect;
	m_hoverResizeCorner = -1;
	Invalidate(FALSE);
	return TRUE;
}

// Точка протяжки в логических координатах: при включённой привязке к сетке —
// ближайшая линия сетки, затем клэмп в границы дисплея (0..W-1, 0..H-1).
BOOL CChildView::GetDrawPoint(int rawLx, int rawLy, int& snappedX, int& snappedY) const
{
	if (m_activeTool == ToolSelect)
		return FALSE;
	const GuProject& project = GuGetProject();
	const int maxX = max(0, (int)project.GetDisplayWidth() - 1);
	const int maxY = max(0, (int)project.GetDisplayHeight() - 1);
	int x = rawLx;
	int y = rawLy;
	if (project.IsGridSnapEnabled() && project.GetGridSize() > 1)
	{
		const int step = (int)project.GetGridSize();
		x = GuSnapValueToGrid(x, step);
		y = GuSnapValueToGrid(y, step);
	}
	snappedX = max(0, min(x, maxX));
	snappedY = max(0, min(y, maxY));
	return TRUE;
}

// Начать протяжку активным инструментом в логической точке нажатия.
void CChildView::BeginPrimitiveDraw(const CPoint& clientPt, int logicalX, int logicalY)
{
	if (m_activeTool == ToolSelect
		|| GuGetProject().GetActiveLayer() != GuCanvasLayer_Background)
		return;
	m_drawingPrimitive = TRUE;
	m_drawingDragged = FALSE;
	m_drawStartClient = clientPt;
	m_drawStartX = logicalX;
	m_drawStartY = logicalY;
	m_drawCurX = logicalX;
	m_drawCurY = logicalY;
	m_hoverResizeCorner = -1;
	SetCapture();
}

// Обновить текущую точку протяжки; пунктирный предпросмотр появляется после
// прохождения порога kDragThresholdPx (до этого — обычный клик).
void CChildView::UpdatePrimitiveDraw(const CPoint& clientPt)
{
	if (!m_drawingPrimitive)
		return;
	if (!m_drawingDragged)
	{
		const int devDx = clientPt.x - m_drawStartClient.x;
		const int devDy = clientPt.y - m_drawStartClient.y;
		if (max(abs(devDx), abs(devDy)) < kDragThresholdPx)
			return;
		m_drawingDragged = TRUE;
	}
	// Текущая точка — без проверки границ дисплея: при клэмпе/привязке она
	// ограничится GetDrawPoint, но курсор может уйти за край.
	CRect device;
	GetDeviceRect(device);
	m_drawCurX = MulDiv(clientPt.x - device.left, 100, m_zoomPercent);
	m_drawCurY = MulDiv(clientPt.y - device.top, 100, m_zoomPercent);
	Invalidate(FALSE);
}

// Завершить протяжку: клик без движения — примитив дефолтного размера в точке
// нажатия; протяжка — примитив по геометрии (с привязкой к сетке и клэмпом).
// Инструмент остаётся активным (можно рисовать следующие).
void CChildView::FinishPrimitiveDraw(const CPoint& clientPt)
{
	if (!m_drawingPrimitive)
		return;
	if (GetCapture() == this)
		ReleaseCapture();
	const BOOL dragged = m_drawingDragged;
	const int startX = m_drawStartX;
	const int startY = m_drawStartY;
	m_drawingPrimitive = FALSE;
	m_drawingDragged = FALSE;

	GuProject& project = GuGetProject();
	if (m_activeTool == ToolSelect || project.GetActiveLayer() != GuCanvasLayer_Background)
	{
		Invalidate(FALSE);
		return;
	}
	const GuPrimitiveKind kind = GuToolPrimitiveKind(m_activeTool);

	if (!dragged)
	{
		// Клик без протяжки — дефолтный примитив в точке клика (подтверждение
		// пользовательской отрисовки и обновление UI — внутри AddNewPrimitiveAt).
		AddNewPrimitiveAt(kind, startX, startY);
		Invalidate(FALSE);
		return;
	}

	if (!ConfirmAddPrimitiveAllowed())
	{
		Invalidate(FALSE);
		return;
	}

	// Конечная точка — по отпусканию кнопки (последний WM_MOUSEMOVE мог быть раньше).
	CRect device;
	GetDeviceRect(device);
	const int rawCurX = MulDiv(clientPt.x - device.left, 100, m_zoomPercent);
	const int rawCurY = MulDiv(clientPt.y - device.top, 100, m_zoomPercent);
	int sx = 0, sy = 0, cx = 0, cy = 0;
	if (!GetDrawPoint(startX, startY, sx, sy) || !GetDrawPoint(rawCurX, rawCurY, cx, cy))
	{
		Invalidate(FALSE);
		return;
	}

	const size_t screenIndex = project.GetActiveScreenIndex();
	const size_t newIndex = project.InsertPrimitiveFromDragOnScreen(
		screenIndex, kind, sx, sy, cx, cy, (size_t)-1);
	Invalidate(FALSE);
	if (newIndex == (size_t)-1)
		return;

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyPrimitiveAdded(screenIndex, newIndex);
		pFrame->RefreshAfterSelectionChange();
	}
	else
		RefreshDesignStatusBar();
}

// Подтверждение добавления первого примитива в экран с пользовательской
// функцией отрисовки (та же проверка и текст, что в контекстном меню дерева:
// первый примитив заменит пользовательскую _callpaint на декорную).
BOOL CChildView::ConfirmAddPrimitiveAllowed() const
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return FALSE;
	if (!scr->RequiresGeneratedPaint()
		&& scr->GetCallPaintKind() == GuScreenFunc_Custom
		&& !scr->GetCustomCallPaintName().IsEmpty())
	{
		CString msg;
		msg.Format(
			_T("В экране «%s» задана своя функция отрисовки «%s».\n\n")
			_T("Примитивы фона печатает декорная функция «%s»: появление\n")
			_T("первого примитива заменит пользовательскую функцию.\n\n")
			_T("Добавить примитив?"),
			(LPCTSTR)scr->GetName(),
			(LPCTSTR)scr->GetCustomCallPaintName(),
			(LPCTSTR)scr->MakeDecorPaintName());
		if (AfxMessageBox(msg, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
			return FALSE;
	}
	return TRUE;
}

// Создать примитив дефолтного размера в логической точке (клик инструментом без
// протяжки или «Добавить примитив» контекстного меню фона). Для изображения —
// квадрат kNewPrimitiveSize без картинки (заглушка-шахматка): MakeDefaultPrimitive
// для Image назначил бы первую картинку и взял её размер, а нам нужен дефолтный
// размер без картинки до её назначения.
BOOL CChildView::AddNewPrimitiveAt(GuPrimitiveKind kind, int logicalX, int logicalY)
{
	if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Background)
		return FALSE;
	if (!ConfirmAddPrimitiveAllowed())
		return FALSE;
	GuProject& project = GuGetProject();
	const size_t screenIndex = project.GetActiveScreenIndex();
	size_t newIndex = (size_t)-1;
	if (kind == GuPrim_Image)
	{
		const int sz = GuProject::kNewPrimitiveSize;
		int x1 = logicalX - sz / 2;
		int y1 = logicalY - sz / 2;
		// Как у MakeDefaultPrimitive: левый верхний угол квадрата — к сетке.
		if (project.IsGridSnapEnabled() && project.GetGridSize() > 1)
		{
			const int step = (int)project.GetGridSize();
			x1 = GuSnapValueToGrid(x1, step);
			y1 = GuSnapValueToGrid(y1, step);
		}
		newIndex = project.InsertPrimitiveFromDragOnScreen(screenIndex, kind,
			x1, y1, x1 + sz - 1, y1 + sz - 1, (size_t)-1);
	}
	else
	{
		newIndex = project.AddPrimitiveOnActiveScreen(kind, logicalX, logicalY, (size_t)-1);
	}
	if (newIndex == (size_t)-1)
		return FALSE;

	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyPrimitiveAdded(screenIndex, newIndex);
		pFrame->RefreshAfterSelectionChange();
	}
	else
		RefreshDesignStatusBar();
	return TRUE;
}

// Пунктирный предпросмотр будущей фигуры при протяжке (только после прохождения
// порога). Геометрия считается теми же правилами, что при создании: старт/финиш
// через GetDrawPoint (привязка к сетке + клэмп), круг — по меньшей стороне.
void CChildView::DrawPrimitiveDrawPreview(CDC& dc) const
{
	if (!m_drawingPrimitive || !m_drawingDragged || m_activeTool == ToolSelect)
		return;
	int sx = 0, sy = 0, cx = 0, cy = 0;
	if (!GetDrawPoint(m_drawStartX, m_drawStartY, sx, sy)
		|| !GetDrawPoint(m_drawCurX, m_drawCurY, cx, cy))
	{
		return;
	}
	const GuPrimitiveKind kind = GuToolPrimitiveKind(m_activeTool);

	CPen pen(PS_DOT, 1, RGB(0, 0, 200));
	CPen* pOldPen = dc.SelectObject(&pen);
	CBrush* pNullBrush = CBrush::FromHandle((HBRUSH)GetStockObject(NULL_BRUSH));
	CBrush* pOldBrush = dc.SelectObject(pNullBrush);

	if (kind == GuPrim_Line)
	{
		int dx1 = 0, dy1 = 0, dx2 = 0, dy2 = 0;
		LogicalToDevicePoint(sx, sy, dx1, dy1);
		LogicalToDevicePoint(cx, cy, dx2, dy2);
		dc.MoveTo(dx1, dy1);
		dc.LineTo(dx2, dy2);
	}
	else if (kind == GuPrim_Circle)
	{
		// Тот же расчёт, что в GuProject::InsertPrimitiveFromDragOnScreen.
		const int left = min(sx, cx);
		const int right = max(sx, cx);
		const int top = min(sy, cy);
		const int bottom = max(sy, cy);
		const int d = min(right - left + 1, bottom - top + 1);
		int r = (d - 1) / 2;
		if (r < 1)
			r = 1;
		const int ccx = (left + right) / 2;
		const int ccy = (top + bottom) / 2;
		GuRect rc((INT16)(ccx - r), (INT16)(ccy - r),
			(INT16)(ccx + r), (INT16)(ccy + r));
		CRect dev;
		LogicalToDevice(rc, dev);
		dc.Ellipse(&dev);
	}
	else
	{
		const int left = min(sx, cx);
		const int right = max(sx, cx);
		const int top = min(sy, cy);
		const int bottom = max(sy, cy);
		GuRect rc((INT16)left, (INT16)top, (INT16)right, (INT16)bottom);
		CRect dev;
		LogicalToDevice(rc, dev);
		dc.Rectangle(&dev);
	}

	dc.SelectObject(pOldBrush);
	dc.SelectObject(pOldPen);
}

// Команды панели «Инструменты»: ID_TOOL_* идут подряд (Select, Rect, Circle,
// Line, Text, Image) — преобразование в CanvasTool по разности id.
void CChildView::OnToolCommand(UINT nID)
{
	if (nID < ID_TOOL_SELECT || nID > ID_TOOL_PRIM_IMAGE)
		return;
	const CanvasTool tool = (CanvasTool)(int)(nID - ID_TOOL_SELECT);
	SetActiveTool(tool);
}

// Доступность: «Выделение» активно всегда (в обоих слоях); инструменты фигур
// только в слое «Фон» (в «Элементах» погашены, слой не переключается).
void CChildView::OnUpdateToolCommand(CCmdUI* pCmdUI)
{
	if (pCmdUI == NULL || pCmdUI->m_nID < ID_TOOL_SELECT || pCmdUI->m_nID > ID_TOOL_PRIM_IMAGE)
		return;
	const CanvasTool tool = (CanvasTool)(int)(pCmdUI->m_nID - ID_TOOL_SELECT);
	const BOOL bg = (GuGetProject().GetActiveLayer() == GuCanvasLayer_Background);
	if (tool == ToolSelect)
	{
		pCmdUI->Enable(TRUE);
		pCmdUI->SetRadio(m_activeTool == ToolSelect);
	}
	else
	{
		pCmdUI->Enable(bg);
		pCmdUI->SetRadio(bg && m_activeTool == tool);
	}
}

// Клик левой кнопкой (слой «Элементы»):
//   1) ручка выделенного элемента → изменение размера;
//   2) попадание в элемент → выделение и перемещение;
//   3) пустое место → снять выделение.
// В слое «Фон» та же последовательность работает для примитивов —
// OnLButtonDownBackground (этап 2c).
void CChildView::OnLButtonDown(UINT nFlags, CPoint point)
{
	SetFocus();
	GuProject& project = GuGetProject();

	int lx = 0, ly = 0;
	const BOOL inDevice = ClientToLogical(point, lx, ly);

	// Активный инструмент рисования фигуры: обычные выделение/перемещение/ручки
	// не работают, клик/протяжка создаёт примитив фона. Вне дисплея — ничего.
	if (m_activeTool != ToolSelect)
	{
		if (project.GetActiveLayer() == GuCanvasLayer_Background && inDevice)
			BeginPrimitiveDraw(point, lx, ly);
		CWnd::OnLButtonDown(nFlags, point);
		return;
	}

	// Строгий режим слоя (plan.md §7.3): в слое «Фон» элементы не
	// участвуют в hit-test — ни выделение, ни ручки resize, зато участвуют
	// примитивы. Ветка фона вынесена отдельно, чтобы не раздувать общий код.
	if (project.GetActiveLayer() == GuCanvasLayer_Background)
	{
		OnLButtonDownBackground(point, lx, ly, inDevice);
		CWnd::OnLButtonDown(nFlags, point);
		return;
	}

	int hit = -1;
	if (inDevice)
		hit = HitTestElement(lx, ly);

	const BOOL ctrlDown = (nFlags & MK_CONTROL) != 0;

	// Сначала проверяем ручки выделенного элемента: они приоритетнее перемещения.
	// Ручки есть только у одиночного выделения (групповой resize не поддерживается).
	const int sel = project.GetSelectedElementIndex();
	const int selCountBefore = project.GetSelectedElementCount();
	const BOOL hadMultiBefore = (selCountBefore > 1);
	GuScreen* activeScr = project.GetActiveScreen();

	// Геометрия текущего выделения ДО смены: после выделения другого элемента
	// старую рамку с ручками и надпись нужно стереть, новую — нарисовать.
	// Перерисовываем только эти полосы, а не весь холст (fixes.md 2.2).
	GuRect oldSelRects[kMaxVisualRects];
	int oldSelCount = 0;

	if (sel >= 0 && activeScr != NULL && selCountBefore == 1)
	{
		const GuElement* selElem = activeScr->GetElement((size_t)sel);
		if (selElem != NULL)
		{
			oldSelCount = CollectElementVisualRects(activeScr, sel, oldSelRects);
			if (!activeScr->GetElementDesignLocked((size_t)sel))
			{
				const int corner = HitTestResizeHandle(point, selElem->GetPosition());
				if (corner >= 0)
				{
					BeginDrag(DragResizeCorner, sel, corner, point);
					return;
				}
			}
		}
	}

	if (hit >= 0)
	{
		// Ctrl+клик — добавить/убрать элемент в множественном выделении.
		// Перетаскивание по Ctrl+клику не начинается (жест — только выбор).
		if (ctrlDown)
		{
			project.ToggleElementSelection(hit);
			Invalidate(FALSE);
			RefreshDesignStatusBar();
			CMainFrame* pFrameCtrl = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
			if (pFrameCtrl != NULL)
				pFrameCtrl->RefreshPropertiesPane();
			return;
		}

		// Клик без Ctrl по элементу, уже входящему в группу: сохраняем группу
		// (чтобы её можно было перетащить); если движение не началось, EndDrag
		// схлопнет выделение в этот элемент.
		if (hadMultiBefore && project.IsElementSelected(hit))
		{
			BeginDrag(DragMove, hit, -1, point, TRUE);
			return;
		}

		// Выбрали один элемент: выделяем; перемещение — только если не зафиксирован.
		// Прежняя группа при этом заменяется одиночным выделением.
		project.SetSelectedElementIndex(hit);
		const GuElement* hitElem = activeScr->GetElement((size_t)hit);
		if (hitElem != NULL && !activeScr->GetElementDesignLocked((size_t)hit))
			BeginDrag(DragMove, hit, -1, point);

		if (hadMultiBefore)
		{
			// Из группы в одиночный выбор — перерисовать весь кадр (рамок было много).
			Invalidate(FALSE);
		}
		else if (hit != sel)
		{
			// Полоса = прежнее выделение (если было) + новое: элементы заполняются
			// по факту, чтобы не инвалидировать «пустой» прямоугольник в (0,0).
			GuRect band[kMaxVisualRects * 2];
			int bandCount = 0;
			for (int i = 0; i < oldSelCount; ++i)
				band[bandCount++] = oldSelRects[i];
			bandCount += CollectElementVisualRects(
				activeScr, hit, &band[bandCount]);
			InvalidateLogicalBand(band, bandCount);
		}

		RefreshDesignStatusBar();
		CMainFrame* pFrameSel = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrameSel != NULL)
			pFrameSel->RefreshPropertiesPane();
		return;
	}

	// Клик мимо элементов — снимаем выделение: стереть нужно только старую рамку
	// (для группы рамок было много — перерисовываем кадр целиком).
	project.ClearSelection();
	if (hadMultiBefore)
		Invalidate(FALSE);
	else if (oldSelCount > 0)
		InvalidateLogicalBand(oldSelRects, oldSelCount);
	RefreshDesignStatusBar();
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshPropertiesPane();
	CWnd::OnLButtonDown(nFlags, point);
}

// Клик левой кнопкой в слое «Фон» (plan.md §7.3).
//
// Порядок тот же, что у элементов:
//   1) ручка выделенного примитива → изменение размера (у Line — конец);
//   2) попадание в примитив → выделение и перемещение;
//   3) пустое место → снять выделение.
// inDevice/lx/ly — точка в логических координатах дисплея; inDevice = FALSE,
// если курсор вне дисплея (тогда попадания в примитив быть не может).
void CChildView::OnLButtonDownBackground(CPoint point, int lx, int ly, BOOL inDevice)
{
	GuProject& project = GuGetProject();
	GuScreen* scr = project.GetActiveScreen();

	// Выделение ДО смены: старую рамку/ручки нужно стереть, если выбор переедет.
	const int sel = project.GetSelectedPrimitiveIndex();
	GuRect oldSelRects[kMaxVisualRects];
	int oldSelCount = 0;

	// 1) Ручки выделенного примитива — приоритетнее перемещения (они на его краю,
	//    и попадание в ручку иначе означало бы «начать перемещение»).
	if (scr != NULL && sel >= 0)
	{
		oldSelCount = CollectPrimitiveVisualRects(scr, sel, oldSelRects);
		const GuPrimitive* selPrim = scr->GetPrimitive((size_t)sel);
		if (selPrim != NULL && !selPrim->IsLocked())
		{
			const int handle = HitTestPrimitiveHandle(point, *selPrim);
			if (handle >= 0)
			{
				BeginPrimitiveDrag(DragResizeCorner, sel, handle, point);
				return;
			}
		}
	}

	// 2) Попадание в примитив (по фигуре, а не по габариту). Выделяем; перемещать
	//    можно только незафиксированный — зафиксированный не тянется.
	int hit = -1;
	if (inDevice && scr != NULL)
		hit = HitTestPrimitive(lx, ly);

	if (hit >= 0)
	{
		project.SelectPrimitive(hit);
		const GuPrimitive* hitPrim = scr->GetPrimitive((size_t)hit);
		if (hitPrim != NULL && !hitPrim->IsLocked())
			BeginPrimitiveDrag(DragMove, hit, -1, point);

		// Выделение не изменилось — перерисовывать нечего (дальше работает drag).
		if (hit != sel)
		{
			GuRect band[kMaxVisualRects * 2];
			int bandCount = 0;
			for (int i = 0; i < oldSelCount; ++i)
				band[bandCount++] = oldSelRects[i];
			bandCount += CollectPrimitiveVisualRects(scr, hit, &band[bandCount]);
			InvalidateLogicalBand(band, bandCount);
		}

		RefreshDesignStatusBar();
		CMainFrame* pFrameSel = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrameSel != NULL)
			pFrameSel->RefreshPropertiesPane();
		return;
	}

	// 3) Клик мимо примитивов — снимаем выделение, стираем только старую рамку.
	project.ClearSelection();
	if (oldSelCount > 0)
		InvalidateLogicalBand(oldSelRects, oldSelCount);
	RefreshDesignStatusBar();
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshPropertiesPane();
}

// Отпускание левой кнопки завершает активное перетаскивание.
void CChildView::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (m_drawingPrimitive)
	{
		FinishPrimitiveDraw(point);
		CWnd::OnLButtonUp(nFlags, point);
		return;
	}
	if (m_dragMode != DragNone)
		EndDrag(point);
	CWnd::OnLButtonUp(nFlags, point);
}

// Правая кнопка мыши на холсте: меню зависит от активного слоя и объекта
// под курсором (plan.md §7.3):
//   * слой «Элементы», клик мимо элементов — меню экрана;
//   * слой «Элементы», клик по элементу — меню элемента;
//   * слой «Фон» — меню фона/примитива (ещё не реализовано).
void CChildView::OnRButtonDown(UINT nFlags, CPoint point)
{
	SetFocus();

	// Во время перетаскивания/панорамирования меню не показываем: модальный
	// цикл TrackPopupMenu конфликтует с SetCapture и пересчётом геометрии.
	if (m_dragMode != DragNone || m_middlePanActive)
		return;

	GuProject& project = GuGetProject();

	// Точка в логических координатах дисплея; inDevice = FALSE — вне дисплея
	// (тогда элемент создаётся в центре, а не в «серой» области вокруг).
	int lx = 0;
	int ly = 0;
	const BOOL inDevice = ClientToLogical(point, lx, ly);

	// Во время протяжки инструментом фигуры меню не показываем.
	if (m_drawingPrimitive)
		return;

	// Слой «Фон»: меню примитива (правый клик по примитиву) или меню фона
	// (правый клик мимо) — по аналогии с меню экрана/элемента слоя «Элементы».
	if (project.GetActiveLayer() != GuCanvasLayer_Elements)
	{
		if (inDevice)
		{
			const int primHit = HitTestPrimitive(lx, ly);
			if (primHit >= 0)
			{
				ShowCanvasPrimitiveContextMenu(primHit, point);
				return;
			}
		}
		ShowCanvasBackgroundContextMenu(point, lx, ly, inDevice);
		return;
	}

	// Клик по элементу — меню элемента (он же станет выделенным).
	if (inDevice)
	{
		const int hit = HitTestElement(lx, ly);
		if (hit >= 0)
		{
			ShowCanvasElementContextMenu(hit, point);
			return;
		}
	}

	ShowCanvasScreenContextMenu(point, lx, ly, inDevice);
}

// Показать контекстное меню экрана.
// clientPt — точка нажатия в координатах клиента (позиция меню), logicalX/logicalY —
// её логические координаты; inDevice = FALSE, если точка вне дисплея — тогда новый
// элемент ставится в центр дисплея.
// Галочки сетки ставятся по текущему состоянию проекта, а сами команды
// выполняют обработчики главного меню: так контекстное меню и «Вид → Сетка»
// не расходятся ни в поведении, ни в пометке документа изменённым.
// Локальный id «Вставить скопированный элемент»: в главном меню такой команды нет,
// пункт обрабатывается сразу после TrackPopupMenu (как команды меню элемента).
static const UINT kCanvasScreenCmdPasteElement = 1;

void CChildView::ShowCanvasScreenContextMenu(const CPoint& clientPt, int logicalX, int logicalY, BOOL inDevice)
{
	const GuProject& project = GuGetProject();

	CMenu menu;
	if (!menu.CreatePopupMenu())
		return;

	menu.AppendMenu(MF_STRING, ID_PROJECT_ADD_ELEMENT, _T("Вставить новый элемент"));
	// «Вставить скопированный элемент» — новый элемент из буфера «Копировать»
	// (в элементном меню вставка нелогична: вставка создаёт объект на экране,
	// а не меняет элемент под курсором). Буфер пуст — пункт погашен.
	menu.AppendMenu(MF_STRING | (project.HasElementClipboard() ? 0 : MF_GRAYED),
		kCanvasScreenCmdPasteElement, _T("Вставить скопированный элемент"));
	menu.AppendMenu(MF_SEPARATOR);

	// Подменю «Сетка»: пункты дублируют «Вид → Сетка» главного меню.
	CMenu gridMenu;
	if (!gridMenu.CreatePopupMenu())
		return;
	gridMenu.AppendMenu(MF_STRING | (project.IsGridVisible() ? MF_CHECKED : 0),
		ID_VIEW_GRID_SHOW, _T("Показать"));
	gridMenu.AppendMenu(MF_STRING | (project.IsGridSnapEnabled() ? MF_CHECKED : 0),
		ID_VIEW_GRID_SNAP, _T("Привязка"));
	// «Размер...» — не флаг, а диалог (как в главном меню), поэтому без галочки:
	// галочка означала бы состояние, которого у шага сетки нет. Текущий шаг
	// показываем в подписи, чтобы не открывать диалог ради проверки.
	CString sizeLabel;
	sizeLabel.Format(_T("Размер... (%u px)"), project.GetGridSize());
	gridMenu.AppendMenu(MF_STRING, ID_VIEW_GRID_SIZE, sizeLabel);
	// Detach передаёт владение подменю родительскому menu; иначе деструктор
	// CMenu уничтожил бы вложенное меню раньше, чем оно перестанет быть нужно.
	menu.AppendMenu(MF_POPUP, (UINT_PTR)gridMenu.Detach(), _T("Сетка"));

	CPoint screenPt = clientPt;
	ClientToScreen(&screenPt);
	// Меню должно получить фокус, иначе оно не закроется по клику вне его.
	SetForegroundWindow();

	// TPM_RETURNCMD: TrackPopupMenu сам возвращает выбранную команду и не
	// отправляет WM_COMMAND — выполняем её ниже явно.
	const UINT cmd = (UINT)menu.TrackPopupMenu(
		TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
		screenPt.x, screenPt.y, this);
	menu.DestroyMenu();

	if (cmd == 0)
		return;

	if (cmd == ID_PROJECT_ADD_ELEMENT)
	{
		// Точка вставки — место правого клика. GetCursorPos здесь уже не годится:
		// после закрытия меню курсор стоит на выбранном пункте, а не на холсте.
		const GuProject& projectNow = GuGetProject();
		int centerX = (int)projectNow.GetDisplayWidth() / 2;
		int centerY = (int)projectNow.GetDisplayHeight() / 2;
		if (inDevice)
		{
			centerX = logicalX;
			centerY = logicalY;
		}
		AddNewElementAt(centerX, centerY);
		return;
	}

	if (cmd == kCanvasScreenCmdPasteElement)
	{
		// Точка вставки — тот же правый клик на экране; вне дисплея — центр дисплея.
		GuProject& projectNow = GuGetProject();
		int centerX = (int)projectNow.GetDisplayWidth() / 2;
		int centerY = (int)projectNow.GetDisplayHeight() / 2;
		if (inDevice)
		{
			centerX = logicalX;
			centerY = logicalY;
		}
		PasteElementAt(centerX, centerY);
		return;
	}

	// Сетка: выполняем те же обработчики, что у главного меню — они ставят
	// SetModified, перерисовывают холст и обновляют заголовок окна.
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->SendMessage(WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
}

// --- Команды контекстного меню элемента на холсте ---
//
// Отдельные идентификаторы нужны потому, что эти действия есть только в этом меню:
// у главного меню своих команд для состояния/фиксации/порядка нет. TrackPopupMenu
// вызывается с TPM_RETURNCMD, поэтому ON_COMMAND-обработчики не требуются —
// команда разбирается сразу после закрытия меню (как у меню дерева).
static const UINT kCanvasElemCmdStateFirst = 1;		// «Enabled» = 1 + GuVisualState_En
static const UINT kCanvasElemCmdStateLast = kCanvasElemCmdStateFirst + GuVisualState_Count - 1;
static const UINT kCanvasElemCmdLocked = 10;		// «Зафиксирован» (флаг группы «Дизайн»)
static const UINT kCanvasElemCmdOrderForward = 20;	// на одну строку ниже в дереве
static const UINT kCanvasElemCmdOrderBackward = 21;	// на одну строку выше в дереве
static const UINT kCanvasElemCmdOrderToFront = 22;	// в конец списка (поверх всех)
static const UINT kCanvasElemCmdOrderToBack = 23;	// в начало списка (под всеми)
static const UINT kCanvasElemCmdDuplicate = 25;		// дублировать (копия за исходным)
static const UINT kCanvasElemCmdCopyStyle = 26;		// копировать стиль в буфер проекта
static const UINT kCanvasElemCmdPasteStyle = 27;	// вставить стиль из буфера проекта
static const UINT kCanvasElemCmdCopyElement = 28;	// копировать элемент в буфер проекта
static const UINT kCanvasElemCmdCutElement = 29;	// копировать в буфер и удалить элемент
static const UINT kCanvasElemCmdDelete = 30;		// удалить (с подтверждением)

// Показать контекстное меню элемента (правый клик по элементу в слое «Элементы»).
//
// elementIndex — элемент под курсором; clientPt — точка нажатия в координатах
// клиента (в ней открывается меню). Перед показом элемент становится выделенным:
// команды меню и панель свойств должны относиться к объекту ПОД КУРСОРОМ, а не
// к тому, что был выбран раньше (как правый клик по узлу дерева).
//
// Пункты:
//   * «Состояние отображения» — radio-пункты Enabled/Pressed/Disabled/Active:
//     то же свойство, что «Дизайн → Состояние отображения» панели свойств;
//   * «Зафиксирован» — галочка, дублирует «Дизайн → Зафиксирован»;
//   * «Порядок» — сдвиг в порядке отрисовки (порядок вектора = порядок отрисовки:
//     верхняя строка дерева рисуется первой и лежит НИЖЕ остальных);
//   * «Дублировать элемент» — копия сразу за исходным (как в дереве);
//   * «Копировать стиль» / «Вставить стиль» — перенос визуальных настроек элемента
//     через сессионный буфер GuProject (в зафиксированный элемент вставка погашена);
//   * «Копировать» / «Вырезать» — копия всего элемента в отдельный буфер GuProject
//     (пункт «Вставить скопированный элемент» живёт в контекстном меню экрана и по Ctrl+V);
//     «Вырезать» копирует снимок и удаляет элемент (зафиксированный не вырезается);
//   * «Удалить элемент» — с тем же диалогом, что контекстное меню дерева
//     (GuConfirmDeleteElement).
void CChildView::ShowCanvasElementContextMenu(int elementIndex, const CPoint& clientPt)
{
	GuProject& project = GuGetProject();
	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL || elementIndex < 0)
		return;

	// Правый клик по элементу, входящему в групповое выделение, группу НЕ
	// сбрасывает: меню относится ко всей группе. По остальным — как раньше,
	// элемент под курсором становится единственным выделенным.
	const BOOL groupClick = (project.GetSelectionKind() == GuSelection_Element
		&& project.GetSelectedElementCount() > 1 && project.IsElementSelected(elementIndex));

	// Индекс в size_t: элемент — часть модели экрана, индекс уже проверен моделью.
	const size_t sel = (size_t)elementIndex;

	if (!groupClick && project.GetSelectedElementIndex() != elementIndex)
	{
		project.SetSelectedElementIndex(elementIndex);
		CMainFrame* pFrameSel = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrameSel != NULL)
			pFrameSel->RefreshAfterSelectionChange();
		// Свежий указатель на экран: перестройка панели свойств не меняет состав
		// экранов, но указатель, взятый до — источника лишних предположений.
		scr = project.GetActiveScreen();
		if (scr == NULL)
			return;
	}

	// Список объектов, к которым относится меню: группа или один элемент.
	std::vector<int> targetIndices;
	if (groupClick)
		targetIndices = project.GetSelectedElementIndices();
	else
		targetIndices.assign(1, elementIndex);
	const BOOL isGroup = (targetIndices.size() > 1);

	const size_t count = scr->GetElementCount();
	// «Зафиксирован» разрешает правку только группы «Дизайн» (одиночный элемент).
	// Для группы: любой зафиксированный блокирует все операции, кроме снятия/
	// установки самого флага «Зафиксирован».
	BOOL anyLocked = FALSE;
	BOOL allLocked = TRUE;
	for (size_t gi = 0; gi < targetIndices.size(); ++gi)
	{
		const BOOL lk = scr->GetElementDesignLocked((size_t)targetIndices[gi]);
		if (lk) anyLocked = TRUE;
		else allLocked = FALSE;
	}
	if (targetIndices.empty())
		allLocked = FALSE;
	const BOOL locked = anyLocked;	// для одиночного элемента совпадает с его флагом

	// Текущее состояние предпросмотра: у группы показываем галочку, только если
	// оно одинаково у всех; при смешанном — ни одна radio-точка не ставится.
	const GuVisualState state = scr->GetElementDesignPreviewState(sel);
	BOOL stateCommon = TRUE;
	for (size_t gi = 1; gi < targetIndices.size(); ++gi)
	{
		if (scr->GetElementDesignPreviewState((size_t)targetIndices[gi]) != state)
		{
			stateCommon = FALSE;
			break;
		}
	}
	// Порядок: для группы пошаговые «Вперёд/Назад» не используются (только на
	// передний/задний план); крайние позиции проверяются по составу выделения.
	const BOOL canMoveUp = (!isGroup && sel > 0);
	const BOOL canMoveDown = (!isGroup && sel + 1 < count);
	BOOL canToBack = (sel > 0);
	BOOL canToFront = (sel + 1 < count);
	if (isGroup)
	{
		const size_t groupCount = targetIndices.size();
		BOOL allBottom = TRUE;
		BOOL allTop = TRUE;
		for (size_t i = 0; i < count; ++i)
		{
			const BOOL isSel = (project.IsElementSelected((int)i) != FALSE);
			if (i < groupCount && !isSel)
				allBottom = FALSE;
			if (i >= count - groupCount && !isSel)
				allTop = FALSE;
		}
		canToBack = !allBottom;
		canToFront = !allTop;
	}

	CMenu menu;
	if (!menu.CreatePopupMenu())
		return;

	// 1) «Состояние отображения»: id = kCanvasElemCmdStateFirst + GuVisualState.
	// Для группы пункты гаснут, если в ней есть зафиксированный.
	CMenu stateMenu;
	if (!stateMenu.CreatePopupMenu())
		return;
	const UINT stateFlags = MF_STRING | ((isGroup && anyLocked) ? MF_GRAYED : 0);
	for (int vs = GuVisualState_En; vs < GuVisualState_Count; ++vs)
	{
		stateMenu.AppendMenu(stateFlags,
			kCanvasElemCmdStateFirst + (UINT)vs,
			GuVisualStateDisplayName((GuVisualState)vs));
	}
	// Radio-галочка у текущего состояния (у группы — только при общем значении).
	if (stateCommon)
	{
		stateMenu.CheckMenuRadioItem(kCanvasElemCmdStateFirst, kCanvasElemCmdStateLast,
			kCanvasElemCmdStateFirst + (UINT)state, MF_BYCOMMAND);
	}
	menu.AppendMenu(MF_POPUP, (UINT_PTR)stateMenu.Detach(), GU_PROP_STR_DESIGN_PREVIEW_STATE);

	// 2) «Зафиксирован» — тот же флаг, что «Дизайн → Зафиксирован» в панели свойств.
	// У группы галочка — когда зафиксированы все; действие применяется ко всем.
	menu.AppendMenu(MF_STRING | (allLocked ? MF_CHECKED : 0),
		kCanvasElemCmdLocked, GU_PROP_STR_DESIGN_LOCKED);
	menu.AppendMenu(MF_SEPARATOR);

	// 3) «Порядок»: «Вперёд/Назад» доступны только одиночному элементу;
	// «На передний/задний план» работают и для группы (стабильной перестановкой).
	CMenu orderMenu;
	if (!orderMenu.CreatePopupMenu())
		return;
	orderMenu.AppendMenu(MF_STRING | (canMoveDown ? 0 : MF_GRAYED),
		kCanvasElemCmdOrderForward, _T("Вперёд"));
	orderMenu.AppendMenu(MF_STRING | (canMoveUp ? 0 : MF_GRAYED),
		kCanvasElemCmdOrderBackward, _T("Назад"));
	orderMenu.AppendMenu(MF_STRING | (canToFront ? 0 : MF_GRAYED),
		kCanvasElemCmdOrderToFront, _T("На передний план"));
	orderMenu.AppendMenu(MF_STRING | (canToBack ? 0 : MF_GRAYED),
		kCanvasElemCmdOrderToBack, _T("На задний план"));
	menu.AppendMenu(MF_POPUP, (UINT_PTR)orderMenu.Detach(), _T("Порядок"));
	menu.AppendMenu(MF_SEPARATOR);

	// 4) «Копировать стиль» / «Вставить стиль». Копирование — только одиночному
	// элементу; вставка доступна и группе (стиль применяется ко всем выделенным),
	// если буфер не пуст и в группе нет зафиксированного.
	const BOOL canPasteStyle = (project.HasStyleClipboard() && !locked);
	menu.AppendMenu(MF_STRING | (isGroup ? MF_GRAYED : 0),
		kCanvasElemCmdCopyStyle, _T("Копировать стиль"));
	menu.AppendMenu(MF_STRING | (canPasteStyle ? 0 : MF_GRAYED),
		kCanvasElemCmdPasteStyle, _T("Вставить стиль"));
	menu.AppendMenu(MF_SEPARATOR);

	// 4a) «Копировать» / «Вырезать» — для группы погашены (как и «Дублировать»).
	menu.AppendMenu(MF_STRING | (isGroup ? MF_GRAYED : 0),
		kCanvasElemCmdCopyElement, _T("Копировать"));
	menu.AppendMenu(MF_STRING | ((isGroup || locked) ? MF_GRAYED : 0),
		kCanvasElemCmdCutElement, _T("Вырезать"));

	// 5) «Дублировать элемент» — только одиночный объект.
	menu.AppendMenu(MF_SEPARATOR);
	menu.AppendMenu(MF_STRING | (isGroup ? MF_GRAYED : 0),
		kCanvasElemCmdDuplicate, _T("Дублировать элемент"));
	// «Удалить»: у группы — «Удалить выбранные элементы (N)»; блокируется, если
	// в группе есть зафиксированный (у одиночного — если он зафиксирован).
	CString deleteLabel;
	if (isGroup)
		deleteLabel.Format(_T("Удалить выбранные элементы (%d)"), (int)targetIndices.size());
	else
		deleteLabel = _T("Удалить элемент");
	menu.AppendMenu(MF_STRING | (locked ? MF_GRAYED : 0),
		kCanvasElemCmdDelete, deleteLabel);

	CPoint screenPt = clientPt;
	ClientToScreen(&screenPt);
	// Меню должно получить фокус, иначе оно не закроется по клику вне его.
	SetForegroundWindow();

	// TPM_RETURNCMD: TrackPopupMenu сам возвращает выбранную команду и не
	// отправляет WM_COMMAND — разбираем её ниже.
	const UINT cmd = (UINT)menu.TrackPopupMenu(
		TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
		screenPt.x, screenPt.y, this);
	menu.DestroyMenu();

	if (cmd == 0)
		return;

	// Групповое удаление идёт общим путём с клавишей Delete: подтверждение,
	// уведомления дерева и снятие выделения — в OnProjectDeleteElement.
	if (isGroup && cmd == kCanvasElemCmdDelete)
	{
		OnProjectDeleteElement();
		return;
	}

	// Модель могла измениться, пока меню было открыто (других правок в модальном
	// цикле нет, но экран/выделение берём заново — по тому же принципу, что и в дереве).
	GuProject& projectNow = GuGetProject();
	GuScreen* scrNow = projectNow.GetActiveScreen();
	if (scrNow == NULL)
		return;
	const size_t screenIndex = projectNow.GetActiveScreenIndex();
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	// TRUE — модели нужен полный кадр и обновление панелей после команды.
	BOOL changed = FALSE;

	if (cmd >= kCanvasElemCmdStateFirst && cmd <= kCanvasElemCmdStateLast)
	{
		// Для группы с зафиксированным состояние не правится (пункты погашены).
		if (!(isGroup && anyLocked))
		{
			// Состояние предпросмотра: холст через GetPreviewVisualState выведет элемент
			// цветами выбранного состояния (Pressed без options.repaintonpress — Enabled).
			const GuVisualState newState = (GuVisualState)(int)(cmd - kCanvasElemCmdStateFirst);
			for (size_t gi = 0; gi < targetIndices.size(); ++gi)
				scrNow->SetElementDesignPreviewState((size_t)targetIndices[gi], newState);
			projectNow.SetModified(TRUE);
			changed = TRUE;
		}
	}
	else if (cmd == kCanvasElemCmdLocked)
	{
		const BOOL newLocked = isGroup ? (allLocked ? FALSE : TRUE) : (!locked);
		for (size_t gi = 0; gi < targetIndices.size(); ++gi)
			scrNow->SetElementDesignLocked((size_t)targetIndices[gi], newLocked);
		projectNow.SetModified(TRUE);
		changed = TRUE;
	}
	else if (cmd >= kCanvasElemCmdOrderForward && cmd <= kCanvasElemCmdOrderToBack)
	{
		if (isGroup)
		{
			// Группе доступны только крайние позиции; взаимный порядок сохраняется.
			BOOL moved = FALSE;
			if (cmd == kCanvasElemCmdOrderToFront)
				moved = projectNow.MoveSelectedElementsToFront();
			else if (cmd == kCanvasElemCmdOrderToBack)
				moved = projectNow.MoveSelectedElementsToBack();
			if (moved)
			{
				if (pFrame != NULL)
					pFrame->GetDesignHost().GetProjectTree().OnElementOrderChanged(screenIndex);
				changed = TRUE;
			}
		}
		else
		{
			// Позиция вставки в модели (см. GuScreen::MoveElementToSlot): «вперёд» —
			// сразу за следующим элементом, «назад» — на место предыдущего, «на передний
			// план» — в конец списка (slot == count), «на задний» — в начало (slot == 0).
			const size_t curCount = scrNow->GetElementCount();
			size_t slot = (size_t)-1;
			if (cmd == kCanvasElemCmdOrderForward)
				slot = (sel + 1 < curCount) ? sel + 2 : (size_t)-1;
			else if (cmd == kCanvasElemCmdOrderBackward)
				slot = (sel > 0) ? sel - 1 : (size_t)-1;
			else if (cmd == kCanvasElemCmdOrderToFront)
				slot = (sel + 1 < curCount) ? curCount : (size_t)-1;
			else
				slot = (sel > 0) ? 0 : (size_t)-1;

			// MoveElement сам пересчитает индекс выделения — перемещённый элемент
			// останется выделенным, поэтому `sel` после вызова не используется.
			if (slot != (size_t)-1 && projectNow.MoveElement(screenIndex, sel, slot))
			{
				// Порядок узлов дерева приводим к модели (из меню холста дерево о нём не знает).
				if (pFrame != NULL)
					pFrame->GetDesignHost().GetProjectTree().OnElementOrderChanged(screenIndex);
				changed = TRUE;
			}
		}
	}
	else if (!isGroup && cmd == kCanvasElemCmdDuplicate)
	{
		// Копия вставляется сразу за исходным и становится выделенной
		// (GuProject::DuplicateElement пересчитывает выделение на копию).
		const size_t newIndex = projectNow.DuplicateElement(screenIndex, sel);
		if (newIndex != (size_t)-1)
		{
			if (pFrame != NULL)
				pFrame->GetDesignHost().NotifyElementAdded(screenIndex, newIndex);
			changed = TRUE;
		}
	}
	else if (!isGroup && cmd == kCanvasElemCmdCopyStyle)
	{
		// Снимок живёт в проекте; модель не меняется, перерисовка не нужна.
		projectNow.CopyElementStyle(screenIndex, sel);
	}
	else if (cmd == kCanvasElemCmdPasteStyle)
	{
		// Стиль применяется к выделенному элементу или ко всей выделенной группе;
		// имя, геометрия, текст, функции и «Дизайн» остаются прежними (см. GuElementStyle).
		if (projectNow.PasteElementStyleToSelectedElements())
			changed = TRUE;
	}
	else if (!isGroup && cmd == kCanvasElemCmdCopyElement)
	{
		// Снимок живёт в проекте; модель не меняется, перерисовка не нужна.
		projectNow.CopyElement(screenIndex, sel);
	}
	else if (!isGroup && cmd == kCanvasElemCmdCutElement)
	{
		// Снимок в буфер (как «Копировать»), затем удаление без подтверждения:
		// элемент сохранён в буфере. Зафиксированный элемент не вырезается.
		if (!scrNow->GetElementDesignLocked(sel))
		{
			projectNow.CopyElement(screenIndex, sel);
			if (projectNow.DeleteElement(screenIndex, sel))
			{
				if (pFrame != NULL)
					pFrame->GetDesignHost().NotifyElementRemoved(screenIndex, sel);
				changed = TRUE;
			}
		}
	}
	else if (!isGroup && cmd == kCanvasElemCmdDelete)
	{
		// Тот же диалог, что у контекстного меню дерева; после удаления индекс
		// `sel` уже недействителен, поэтому панель строится по новому выделению.
		if (GuConfirmDeleteElement(projectNow, screenIndex, sel)
			&& projectNow.DeleteElement(screenIndex, sel))
		{
			if (pFrame != NULL)
				pFrame->GetDesignHost().NotifyElementRemoved(screenIndex, sel);
			changed = TRUE;
		}
	}

	// Холст, панель свойств, строка состояния и заголовок — по новому состоянию модели.
	if (changed && pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

// Вставить новый элемент с центром в логической точке (logicalX, logicalY).
// Элемент создаётся с дефолтным размером/стилем (GuProject::InsertElementOnScreen:
// дефолты из «Настроек GUI»), становится выделенным, дерево/холст/свойства
// обновляются. Возвращает TRUE, если элемент добавлен (FALSE — не слой «Элементы»
// или в проекте нет активного экрана).
BOOL CChildView::AddNewElementAt(int logicalX, int logicalY)
{
	// В слое «Фон» элементы не создаются (plan.md §7.3): проверка страхует
	// от вызова в обход меню (акселератор, будущий код).
	if (GuGetProject().GetActiveLayer() != GuCanvasLayer_Elements)
		return FALSE;

	const size_t newIdx = GuGetProject().AddElementOnActiveScreen(logicalX, logicalY);
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		if (newIdx != (size_t)-1)
		{
			const size_t si = GuGetProject().GetActiveScreenIndex();
			pFrame->GetDesignHost().NotifyElementAdded(si, newIdx);
		}
		pFrame->RefreshAfterSelectionChange();
	}
	else
		RefreshDesignStatusBar();
	return newIdx != (size_t)-1;
}

// Средняя кнопка — панорамирование холста: запоминаем точку и текущий пан.
void CChildView::OnMButtonDown(UINT nFlags, CPoint point)
{
	if (m_middlePanActive)
		return;
	m_middlePanActive = TRUE;
	m_middlePanStartClient = point;
	m_middlePanStartOffsetX = m_panX;
	m_middlePanStartOffsetY = m_panY;
	SetCapture();
	SetFocus();
	CWnd::OnMButtonDown(nFlags, point);
}

// Отпускание средней кнопки — выключаем панорамирование.
void CChildView::OnMButtonUp(UINT nFlags, CPoint point)
{
	if (m_middlePanActive)
	{
		m_middlePanActive = FALSE;
		if (GetCapture() == this)
			ReleaseCapture();
	}
	CWnd::OnMButtonUp(nFlags, point);
}

// Движение мыши: пан средней кнопкой, либо обновление курсора/статусбара,
// либо продолжение перетаскивания элемента.
void CChildView::OnMouseMove(UINT nFlags, CPoint point)
{
	if (m_middlePanActive && (nFlags & MK_MBUTTON))
	{
		// Панорама считается от стартового смещения — без накопления ошибки.
		m_panX = m_middlePanStartOffsetX + (point.x - m_middlePanStartClient.x);
		m_panY = m_middlePanStartOffsetY + (point.y - m_middlePanStartClient.y);
		ClampPan();
		Invalidate(FALSE);
		UpdateCanvasCursorFromPoint(point);
		RefreshDesignStatusBar();
		CWnd::OnMouseMove(nFlags, point);
		return;
	}

	EnableMouseLeaveTracking();
	UpdateCanvasCursorFromPoint(point);
	// Протяжка активным инструментом фигуры: геометрия ещё не создаётся, холст
	// показывает пунктирный предпросмотр (DrawPrimitiveDrawPreview).
	if (m_drawingPrimitive)
	{
		if (nFlags & MK_LBUTTON)
			UpdatePrimitiveDraw(point);
		RefreshDesignStatusBar();
		CWnd::OnMouseMove(nFlags, point);
		return;
	}
	UpdateHoverResizeHandle(point);
	RefreshDesignStatusBar();

	if (m_dragMode != DragNone && (nFlags & MK_LBUTTON))
		UpdateDrag(point);
	CWnd::OnMouseMove(nFlags, point);
}

// Форма курсора: панорамирование, изменение размера или стандартная стрелка.
BOOL CChildView::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	if (nHitTest == HTCLIENT && pWnd == this)
	{
		if (m_middlePanActive)
		{
			::SetCursor(m_hCursorPan);
			return TRUE;
		}
		// Активный инструмент фигуры: курсор-перекрестие (рисование протяжкой).
		if (m_activeTool != ToolSelect || m_drawingPrimitive)
		{
			::SetCursor(::LoadCursor(NULL, IDC_CROSS));
			return TRUE;
		}
		if (m_hoverResizeCorner == kCornerNW || m_hoverResizeCorner == kCornerSE)
		{
			::SetCursor(m_hCursorNWSE);
			return TRUE;
		}
		if (m_hoverResizeCorner == kCornerNE || m_hoverResizeCorner == kCornerSW)
		{
			::SetCursor(m_hCursorNESW);
			return TRUE;
		}
	}
	return CWnd::OnSetCursor(pWnd, nHitTest, message);
}

// Курсор ушёл с холста: сбрасываем «горячую» ручку и координаты в статусбаре.
void CChildView::OnMouseLeave()
{
	if (!m_middlePanActive)
		m_hoverResizeCorner = -1;
	m_canvasCursorValid = FALSE;
	RefreshDesignStatusBar();
	CWnd::OnMouseLeave();
}

// Клавиши холста:
//   Delete — удалить выделенный объект (элемент или, в слое «Фон», примитив);
//   стрелки — переместить выделенный объект (только когда фокус на холсте):
//   без Shift — ровно на 1 логический пиксель (независимо от привязки к сетке),
//   с Shift — на ближайшую линию сетки в сторону стрелки.
void CChildView::OnKeyDown(UINT nKey, UINT nRepCnt, UINT nFlags)
{
	// Esc отключает активный инструмент фигуры (возврат к «Выделению»); если
	// протяжка не завершена — отменяет её без создания примитива.
	if (nKey == VK_ESCAPE && m_activeTool != ToolSelect)
	{
		CancelActiveTool();
		return;
	}
	if (nKey == VK_DELETE && GetFocus() == this)
	{
		// Удаление по активному слою: в «Элементах» — элемент/группа, в «Фоне» —
		// выделенный примитив.
		DeleteSelectedObject();
		return;
	}

	if (nKey == VK_LEFT || nKey == VK_RIGHT || nKey == VK_UP || nKey == VK_DOWN)
	{
		// Фокус строго на холсте: если клавиша пришла из панели (дерево, ресурсы,
		// property grid), стрелки принадлежат её контролу — там своя навигация,
		// и элемент двигать нельзя. Вложенные окна сами обрабатывают стрелки через
		// DLGC_WANTARROWS, но проверка страхует от прохождения через родителя.
		if (GetFocus() == this)
		{
			// Только Shift переводит стрелки на линии сетки; без него — всегда ровно
			// 1 логический пиксель, даже при включённой привязке проекта. Почему не
			// IsGridSnapEnabled(): привязка там — свойство перетаскивания МЫШЬЮ, а
			// мелкая правка клавиатурой нужна и при включённой привязке (иначе элемент,
			// стоящий вне сетки, нельзя было бы сдвинуть на 1 px вообще).
			// IsGridVisible() тоже ни при чём: Shift ведёт по линиям сетки и при
			// скрытой сетке — важна координатная сетка, а не её отрисовка.
			const BOOL shift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;

			// Знак направления в координатах дисплея: Y растёт вниз, VK_UP — минус.
			// При привязке величина не важна (важен только знак), поэтому ±1 годится
			// для обоих режимов.
			int dx = 0;
			int dy = 0;
			if (nKey == VK_LEFT)
				dx = -1;
			else if (nKey == VK_RIGHT)
				dx = 1;
			else if (nKey == VK_UP)
				dy = -1;
			else
				dy = 1;

			if (NudgeSelectedElement(dx, dy, shift))
				return;
			// Слой «Фон»: сдвигается выделенный примитив. Ветки не конфликтуют:
			// NudgeSelectedElement в слое «Фон» сразу возвращает FALSE.
			if (NudgeSelectedPrimitive(dx, dy, shift))
				return;
		}
	}

	CWnd::OnKeyDown(nKey, nRepCnt, nFlags);
}

// «Проект → Добавить элемент»: центр нового элемента — под курсором,
// либо центр дисплея, если курсор вне холста.
// Работает только в активном слое «Элементы»: в слое «Фон» элементы не редактируются
// (plan.md §7.3), поэтому Insert/команда меню ничего не создают.
// Дублирующая проверка нужна и потому, что акселератор VK_INSERT → ID_PROJECT_ADD_ELEMENT
// приходит мимо пункта меню (пункт при этом ещё и гасится через ON_UPDATE_COMMAND_UI).
void CChildView::OnProjectAddElement()
{
	const GuProject& project = GuGetProject();
	int centerX = (int)project.GetDisplayWidth() / 2;
	int centerY = (int)project.GetDisplayHeight() / 2;

	// Точка вставки — под курсором мыши (курсор в момент нажатия Insert/пункта меню);
	// вне дисплея остаётся центр.
	CPoint cursor;
	::GetCursorPos(&cursor);
	ScreenToClient(&cursor);
	int lx = 0;
	int ly = 0;
	if (ClientToLogical(cursor, lx, ly))
	{
		centerX = lx;
		centerY = ly;
	}

	// Проверка слоя и обновление панелей — внутри AddNewElementAt (общий путь
	// с контекстным меню холста).
	AddNewElementAt(centerX, centerY);
}

// «Проект → Добавить экран».
void CChildView::OnProjectAddScreen()
{
	const size_t newScr = GuGetProject().AddScreen();
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyScreenAdded(newScr);
		pFrame->RefreshAfterSelectionChange();
	}
}

// «Проект → Удалить экран».
// Перед удалением — то же подтверждение, что и в контекстном меню дерева
// (GuConfirmDeleteScreen: с перечнем зависимых prevscreen/childscreen, fixes.md P2.16).
void CChildView::OnProjectDeleteScreen()
{
	GuProject& project = GuGetProject();
	const size_t removedScr = project.GetActiveScreenIndex();
	// Отказ пользователя или единственный экран — документ не меняем.
	if (!GuConfirmDeleteScreen(project, removedScr))
		return;
	if (!project.DeleteActiveScreen())
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyScreenRemoved(removedScr);
		pFrame->RefreshAfterSelectionChange();
	}
}

// Серый «Удалить экран», если в проекте единственный экран.
void CChildView::OnUpdateProjectDeleteScreen(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(GuGetProject().GetScreenCount() > 1);
}

// «Проект → Добавить элемент» (и акселератор Insert) доступно только в слое
// «Элементы»: в слое «Фон» создавать элементы некуда — там живут примитивы (§2.5).
// Пункт меню гаснет, а не молча игнорирует нажатие, чтобы режим был очевиден.
void CChildView::OnUpdateProjectAddElement(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(GuGetProject().GetActiveLayer() == GuCanvasLayer_Elements);
}

// «Проект → Предыдущий экран».
void CChildView::OnProjectPrevScreen()
{
	if (!GuGetProject().SelectPrevScreen())
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

// «Проект → Следующий экран».
void CChildView::OnProjectNextScreen()
{
	if (!GuGetProject().SelectNextScreen())
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

// «Проект → Удалить элемент» (и Delete на холсте).
void CChildView::OnProjectDeleteElement()
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return;

	// Групповое удаление: один диалог подтверждения на всю группу, зафиксированный
	// в группе блокирует операцию, после удаления выделение снимается полностью.
	if (project.GetSelectedElementCount() > 1)
	{
		if (project.HasLockedSelectedElement())
			return;
		const size_t siDel = project.GetActiveScreenIndex();
		const std::vector<int> indices = project.GetSelectedElementIndices();
		if (!GuConfirmDeleteElements(project, siDel, indices))
			return;
		GuProject& projectDel = GuGetProject();
		if (!projectDel.DeleteSelectedElements())
			return;
		Invalidate(FALSE);
		CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrame != NULL)
		{
			// Дерево удаляет узлы с конца: индексы выше уже удалённых не сдвигаются.
			for (int i = (int)indices.size() - 1; i >= 0; --i)
				pFrame->GetDesignHost().NotifyElementRemoved(siDel, (size_t)indices[i]);
			pFrame->RefreshAfterSelectionChange();
		}
		return;
	}

	const int sel = project.GetSelectedElementIndex();
	if (sel >= 0 && scr != NULL)
	{
		const GuElement* elem = scr->GetElement((size_t)sel);
		if (elem != NULL && scr->GetElementDesignLocked((size_t)sel))
			return;
	}
	GuProject& projectDel = GuGetProject();
	const size_t siDel = projectDel.GetActiveScreenIndex();
	const int removedElem = projectDel.GetSelectedElementIndex();
	if (!projectDel.DeleteSelectedElement())
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		if (removedElem >= 0)
			pFrame->GetDesignHost().NotifyElementRemoved(siDel, (size_t)removedElem);
		pFrame->RefreshAfterSelectionChange();
	}
}

// «Копировать стиль» выделенного элемента (Ctrl+Shift+C, контекстные меню
// холста и дерева): снимает визуальные настройки в сессионный буфер проекта.
// Читает модель, поэтому работает и для зафиксированного элемента.
void CChildView::OnProjectCopyStyle()
{
	GuProject& project = GuGetProject();
	// При групповом выделении команды стиля не работают (как и копирование/дублирование).
	if (project.GetSelectedElementCount() != 1)
		return;
	const int sel = project.GetSelectedElementIndex();
	if (sel < 0)
		return;
	project.CopyElementStyle(project.GetActiveScreenIndex(), (size_t)sel);
}

// «Вставить стиль» в выделенный элемент или группу (Ctrl+Shift+V, контекстные
// меню холста и дерева). Меняет цвета/шрифт/фон/границу и флаг «Весь элемент»,
// не трогая имя, геометрию, текст, функции, button_id/group_id, childscreen и
// «Дизайн»; у группы стиль применяется ко всем выделенным элементам.
void CChildView::OnProjectPasteStyle()
{
	GuProject& project = GuGetProject();
	if (!project.PasteElementStyleToSelectedElements())
		return;
	// Полный кадр и перестройка панели свойств: могли измениться цвета, шрифт,
	// фон-изображения и граница; имя и геометрия не менялись, дерево не трогаем.
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

// «Копировать» выделенный элемент активного экрана в буфер проекта (Ctrl+C на холсте).
// Копирует все свойства, кроме флага «Зафиксирован» (модель копирует также
// «Состояние отображения»); модель при этом не меняется.
void CChildView::CopySelectedElement()
{
	GuProject& project = GuGetProject();
	// Пока буфер элемента работает только в активном слое «Элементы» (в «Фоне»
	// выделяются примитивы, а не элементы). При групповом выделении не работает.
	if (project.GetActiveLayer() != GuCanvasLayer_Elements)
		return;
	if (project.GetSelectedElementCount() != 1)
		return;
	const int sel = project.GetSelectedElementIndex();
	const GuScreen* scr = project.GetActiveScreen();
	if (sel < 0 || scr == NULL || scr->GetElement((size_t)sel) == NULL)
		return;
	project.CopyElement(project.GetActiveScreenIndex(), (size_t)sel);
}

// «Вырезать» выделенный элемент активного экрана (Ctrl+X, «Правка → Вырезать»):
// копирует элемент в буфер тем же путём, что «Копировать», затем удаляет его без
// подтверждения (данные уже сохранены в буфере). Зафиксированный элемент не
// вырезается — как и не удаляется; слой «Фон» не участвует.
// Возвращает TRUE, если элемент скопирован и удалён.
BOOL CChildView::CutSelectedElement()
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Elements)
		return FALSE;
	if (project.GetSelectedElementCount() != 1)
		return FALSE;
	const int sel = project.GetSelectedElementIndex();
	GuScreen* scr = project.GetActiveScreen();
	if (sel < 0 || scr == NULL || scr->GetElement((size_t)sel) == NULL
		|| scr->GetElementDesignLocked((size_t)sel))
		return FALSE;

	const size_t screenIndex = project.GetActiveScreenIndex();
	project.CopyElement(screenIndex, (size_t)sel);
	if (!project.DeleteElement(screenIndex, (size_t)sel))
		return FALSE;

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyElementRemoved(screenIndex, (size_t)sel);
		pFrame->RefreshAfterSelectionChange();
	}
	else
	{
		Invalidate(FALSE);
		RefreshDesignStatusBar();
	}
	return TRUE;
}

// «Вставить» элемент из буфера с центром в логической точке (логические px дисплея).
// Новый элемент вставляется в конец списка экрана, становится выделенным; дерево
// получает новый узел, холст/свойства/заголовок обновляются.
// Возвращает TRUE, если элемент вставлен; FALSE — буфер пуст, активный слой не
// «Элементы» или модель не смогла вставить элемент.
BOOL CChildView::PasteElementAt(int logicalX, int logicalY)
{
	GuProject& project = GuGetProject();
	// Как и остальные команды создания элементов: в слое «Фон» элементы не создаются.
	if (project.GetActiveLayer() != GuCanvasLayer_Elements)
		return FALSE;
	const size_t screenIndex = project.GetActiveScreenIndex();
	const size_t newIndex = project.PasteElement(screenIndex, logicalX, logicalY);
	if (newIndex == (size_t)-1)
		return FALSE;

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyElementAdded(screenIndex, newIndex);
		pFrame->RefreshAfterSelectionChange();
	}
	else
	{
		Invalidate(FALSE);
		RefreshDesignStatusBar();
	}
	return TRUE;
}

// «Вставить» элемент из буфера в центр дисплея (меню экрана в дереве,
// Ctrl+V при курсоре вне холста).
BOOL CChildView::PasteElementAtCenter()
{
	const GuProject& project = GuGetProject();
	return PasteElementAt((int)project.GetDisplayWidth() / 2,
		(int)project.GetDisplayHeight() / 2);
}

// «Вставить» элемент из буфера под курсором (Ctrl+V с фокусом на холсте).
// Курсор переводится из экранных координат в клиентские холста: если он над
// дисплеем холста — центром нового элемента становится логическая точка под
// курсором (как пункт «Вставить скопированный элемент» по правому клику);
// если курсор вне холста/дисплея — вставка в центр дисплея.
BOOL CChildView::PasteElementAtCursor()
{
	CPoint cursor;
	::GetCursorPos(&cursor);
	ScreenToClient(&cursor);
	CRect client;
	GetClientRect(&client);
	if (client.PtInRect(cursor))
	{
		int lx = 0;
		int ly = 0;
		if (ClientToLogical(cursor, lx, ly))
			return PasteElementAt(lx, ly);
	}
	return PasteElementAtCenter();
}

// Команда «Копировать стиль» доступна, когда выделен элемент активного экрана.
void CChildView::OnUpdateProjectCopyStyle(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const int sel = project.GetSelectedElementIndex();
	const GuScreen* scr = project.GetActiveScreen();
	const BOOL canCopy = (project.GetActiveLayer() == GuCanvasLayer_Elements
		&& project.GetSelectedElementCount() == 1
		&& sel >= 0 && scr != NULL && scr->GetElement((size_t)sel) != NULL);
	pCmdUI->Enable(canCopy);
}

// Команда «Вставить стиль»: нужен непустой буфер стиля и выделенные элементы
// активного экрана без зафиксированных (у зафиксированного правится только
// группа «Дизайн»); для группы стиль применяется ко всем выделенным.
void CChildView::OnUpdateProjectPasteStyle(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	const BOOL canPaste = (project.GetActiveLayer() == GuCanvasLayer_Elements
		&& scr != NULL
		&& project.GetSelectedElementCount() > 0
		&& project.HasStyleClipboard()
		&& !project.HasLockedSelectedElement());
	pCmdUI->Enable(canPaste);
}

// Команды главного меню/панели «Правка»:
//   * «Вырезать» (Ctrl+X) — копирует выделенный объект в буфер активного слоя
//     (элемент в «Элементах», примитив в «Фоне») и удаляет его;
//   * «Копировать» (Ctrl+C) — копирует выделенный объект в буфер активного слоя;
//   * «Вставить» (Ctrl+V) — создаёт объект из буфера активного слоя (под курсором
//     на холсте, иначе в центр дисплея).
void CChildView::OnEditCut()
{
	CutSelectedObject();
}

void CChildView::OnEditCopy()
{
	CopySelectedObject();
}

void CChildView::OnEditPaste()
{
	PasteObjectAtCursor();
}

// Универсальные команды по активному слою (панель «Правка», меню, Ctrl+X/C/V).
void CChildView::CopySelectedObject()
{
	if (GuGetProject().GetActiveLayer() == GuCanvasLayer_Background)
		CopySelectedPrimitive();
	else
		CopySelectedElement();
}

BOOL CChildView::CutSelectedObject()
{
	if (GuGetProject().GetActiveLayer() == GuCanvasLayer_Background)
		return CutSelectedPrimitive();
	return CutSelectedElement();
}

BOOL CChildView::PasteObjectAtCursor()
{
	if (GuGetProject().GetActiveLayer() == GuCanvasLayer_Background)
		return PastePrimitiveAtCursor();
	return PasteElementAtCursor();
}

// Delete на холсте по активному слою (см. объявление в ChildView.h).
void CChildView::DeleteSelectedObject()
{
	if (GuGetProject().GetActiveLayer() == GuCanvasLayer_Background)
	{
		// Слой «Фон»: выделенный примитив. Зафиксированный не удаляется
		// (проверка внутри OnCanvasDeletePrimitive), подтверждение не спрашивается
		// — как у Delete элемента на холсте.
		OnCanvasDeletePrimitive();
		return;
	}
	OnProjectDeleteElement();
}

// Копировать выделенный примитив активного экрана в буфер примитивов.
// Читает модель (можно и зафиксированный); FALSE-результат не нужен — команда
// доступна только при выделенном примитиве.
void CChildView::CopySelectedPrimitive()
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return;
	const int sel = project.GetSelectedPrimitiveIndex();
	if (sel < 0)
		return;
	project.CopyPrimitive(project.GetActiveScreenIndex(), (size_t)sel);
}

// Вырезать выделенный примитив активного экрана: снимок в буфер и удаление без
// подтверждения (данные уже в буфере). Зафиксированный примитив не вырезается.
BOOL CChildView::CutSelectedPrimitive()
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return FALSE;
	const int sel = project.GetSelectedPrimitiveIndex();
	GuScreen* scr = project.GetActiveScreen();
	if (sel < 0 || scr == NULL)
		return FALSE;
	const GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
	if (prim == NULL || prim->IsLocked())
		return FALSE;
	const size_t screenIndex = project.GetActiveScreenIndex();
	if (!project.CopyPrimitive(screenIndex, (size_t)sel))
		return FALSE;
	if (!project.DeletePrimitive(screenIndex, (size_t)sel))
		return FALSE;

	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyPrimitiveRemoved(screenIndex, (size_t)sel);
		pFrame->RefreshAfterSelectionChange();
	}
	return TRUE;
}

// Вставить примитив из буфера с центром габарита в логической точке.
BOOL CChildView::PastePrimitiveAt(int logicalX, int logicalY)
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return FALSE;
	const size_t screenIndex = project.GetActiveScreenIndex();
	const size_t newIndex = project.PastePrimitive(screenIndex, logicalX, logicalY);
	if (newIndex == (size_t)-1)
		return FALSE;

	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyPrimitiveAdded(screenIndex, newIndex);
		pFrame->RefreshAfterSelectionChange();
	}
	else
		RefreshDesignStatusBar();
	return TRUE;
}

// Вставить примитив из буфера в центр дисплея.
BOOL CChildView::PastePrimitiveAtCenter()
{
	const GuProject& project = GuGetProject();
	return PastePrimitiveAt((int)project.GetDisplayWidth() / 2,
		(int)project.GetDisplayHeight() / 2);
}

// Вставить примитив из буфера под курсором (правила как у PasteElementAtCursor).
BOOL CChildView::PastePrimitiveAtCursor()
{
	CPoint cursor;
	::GetCursorPos(&cursor);
	ScreenToClient(&cursor);
	CRect client;
	GetClientRect(&client);
	if (client.PtInRect(cursor))
	{
		int lx = 0;
		int ly = 0;
		if (ClientToLogical(cursor, lx, ly))
			return PastePrimitiveAt(lx, ly);
	}
	return PastePrimitiveAtCenter();
}

// Доступность «Правка → Копировать» по активному слою.
void CChildView::OnUpdateEditCopy(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	BOOL canCopy = FALSE;
	if (project.GetActiveLayer() == GuCanvasLayer_Background)
	{
		const int psel = project.GetSelectedPrimitiveIndex();
		canCopy = (psel >= 0 && scr != NULL && scr->GetPrimitive((size_t)psel) != NULL);
	}
	else
	{
		const int sel = project.GetSelectedElementIndex();
		canCopy = (project.GetSelectedElementCount() == 1
			&& sel >= 0 && scr != NULL && scr->GetElement((size_t)sel) != NULL);
	}
	pCmdUI->Enable(canCopy);
}

// Доступность «Правка → Вырезать» по активному слою: зафиксированный объект не
// вырезается (для примитива — его флаг, для элемента — «Зафиксирован»).
void CChildView::OnUpdateEditCut(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	BOOL canCut = FALSE;
	if (project.GetActiveLayer() == GuCanvasLayer_Background)
	{
		const int psel = project.GetSelectedPrimitiveIndex();
		if (psel >= 0 && scr != NULL)
		{
			const GuPrimitive* prim = scr->GetPrimitive((size_t)psel);
			canCut = (prim != NULL && !prim->IsLocked());
		}
	}
	else
	{
		const int sel = project.GetSelectedElementIndex();
		canCut = (project.GetSelectedElementCount() == 1
			&& sel >= 0 && scr != NULL && scr->GetElement((size_t)sel) != NULL);
		if (canCut && scr->GetElementDesignLocked((size_t)sel))
			canCut = FALSE;
	}
	pCmdUI->Enable(canCut);
}

// Доступность «Правка → Вставить»: непустой буфер активного слоя.
void CChildView::OnUpdateEditPaste(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const BOOL canPaste = (project.GetActiveLayer() == GuCanvasLayer_Background)
		? project.HasPrimitiveClipboard()
		: project.HasElementClipboard();
	pCmdUI->Enable(canPaste);
}

// Пункт «Удалить элемент» доступен только в слое «Элементы» и при выделении.
void CChildView::OnUpdateProjectDeleteElement(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	BOOL canDelete = (project.GetActiveLayer() == GuCanvasLayer_Elements
		&& project.GetSelectedElementCount() > 0);
	if (canDelete)
	{
		// Группа блокируется любым зафиксированным; одиночный — своим флагом.
		if (project.HasLockedSelectedElement())
			canDelete = FALSE;
	}
	pCmdUI->Enable(canDelete);
}

// Delete на холсте в слое «Фон»: удалить выделенный примитив.
// Без диалога — как Delete элемента на холсте (подтверждение спрашивает только
// контекстное меню/клавиша дерева). Зафиксированный примитив не удаляется.
void CChildView::OnCanvasDeletePrimitive()
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return;
	const int sel = project.GetSelectedPrimitiveIndex();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL || sel < 0)
		return;
	const GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
	if (prim == NULL || prim->IsLocked())
		return;

	const size_t screenIndex = project.GetActiveScreenIndex();
	if (!project.DeleteSelectedPrimitive())
		return;

	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyPrimitiveRemoved(screenIndex, (size_t)sel);
		pFrame->RefreshAfterSelectionChange();
	}
}

// «Предыдущий экран» доступен, если активный экран не первый.
void CChildView::OnUpdateProjectPrevScreen(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(GuGetProject().GetActiveScreenIndex() > 0);
}

// «Следующий экран» доступен, если активный экран не последний.
void CChildView::OnUpdateProjectNextScreen(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	pCmdUI->Enable(project.GetActiveScreenIndex() + 1 < project.GetScreenCount());
}

// ============================================================================
// Команды панелей «Элементы» и «Фон»: порядок отрисовки, примитивы, стиль
// ============================================================================

// Доступность команд порядка для элементов слоя «Элементы».
// Для одиночного элемента: «назад/вперёд» — если есть сосед, «на задний/
// передний план» — если элемент не первый/последний. Для группы пошаговые
// команды недоступны (как в контекстном меню холста), крайние — по составу:
// «на задний» погашен, если группа уже внизу списка, «на передний» — если вверху.
void CChildView::GetElementOrderAvailability(BOOL& canBack, BOOL& canForward,
	BOOL& canToBack, BOOL& canToFront) const
{
	canBack = canForward = canToBack = canToFront = FALSE;
	const GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Elements)
		return;
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return;
	const size_t count = scr->GetElementCount();
	const int selCount = project.GetSelectedElementCount();
	if (selCount > 1)
	{
		const size_t groupCount = (size_t)selCount;
		BOOL allBottom = TRUE;
		BOOL allTop = TRUE;
		for (size_t i = 0; i < count; ++i)
		{
			const BOOL isSel = project.IsElementSelected((int)i);
			if (i < groupCount && !isSel)
				allBottom = FALSE;
			if (i >= count - groupCount && !isSel)
				allTop = FALSE;
		}
		canToBack = !allBottom;
		canToFront = !allTop;
		return;
	}
	const int sel = project.GetSelectedElementIndex();
	if (sel < 0)
		return;
	canBack = (sel > 0);
	canForward = ((size_t)sel + 1 < count);
	canToBack = canBack;
	canToFront = canForward;
}

// Доступность команд порядка для выделенного примитива слоя «Фон».
void CChildView::GetPrimitiveOrderAvailability(BOOL& canBack, BOOL& canForward,
	BOOL& canToBack, BOOL& canToFront) const
{
	canBack = canForward = canToBack = canToFront = FALSE;
	const GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return;
	const GuScreen* scr = project.GetActiveScreen();
	const int sel = project.GetSelectedPrimitiveIndex();
	if (scr == NULL || sel < 0)
		return;
	const size_t count = scr->GetPrimitiveCount();
	canBack = (sel > 0);
	canForward = ((size_t)sel + 1 < count);
	canToBack = canBack;
	canToFront = canForward;
}

// Выполнить команду порядка выделенных элементов. Семантика позиций вставки
// совпадает с контекстным меню элемента (GuScreen::MoveElementToSlot): «вперёд» —
// сразу за следующим элементом (slot = sel + 2), «назад» — на место предыдущего
// (slot = sel - 1), «на передний план» — в конец списка, «на задний» — в начало.
// Группе доступны только крайние позиции (стабильная перестановка модели).
BOOL CChildView::PerformElementOrder(OrderAction action)
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Elements)
		return FALSE;
	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL)
		return FALSE;
	const size_t screenIndex = project.GetActiveScreenIndex();
	BOOL moved = FALSE;
	if (project.GetSelectedElementCount() > 1)
	{
		if (action == OrderToFront)
			moved = project.MoveSelectedElementsToFront();
		else if (action == OrderToBack)
			moved = project.MoveSelectedElementsToBack();
	}
	else
	{
		const int sel = project.GetSelectedElementIndex();
		if (sel < 0)
			return FALSE;
		const size_t count = scr->GetElementCount();
		size_t slot = (size_t)-1;
		if (action == OrderForward)
			slot = ((size_t)sel + 1 < count) ? (size_t)sel + 2 : (size_t)-1;
		else if (action == OrderBack)
			slot = (sel > 0) ? (size_t)(sel - 1) : (size_t)-1;
		else if (action == OrderToFront)
			slot = ((size_t)sel + 1 < count) ? count : (size_t)-1;
		else
			slot = (sel > 0) ? 0 : (size_t)-1;
		if (slot != (size_t)-1)
			moved = project.MoveElement(screenIndex, (size_t)sel, slot);
	}
	if (!moved)
		return FALSE;
	// Порядок узлов дерева приводим к модели (команда пришла не из дерева).
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->GetDesignHost().GetProjectTree().OnElementOrderChanged(screenIndex);
	return TRUE;
}

// Выполнить команду порядка выделенного примитива. Позиции вставки те же, что
// у элементов (GuScreen::MovePrimitiveToSlot): порядок вектора = порядок перекрытия.
BOOL CChildView::PerformPrimitiveOrder(OrderAction action)
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return FALSE;
	GuScreen* scr = project.GetActiveScreen();
	const int sel = project.GetSelectedPrimitiveIndex();
	if (scr == NULL || sel < 0)
		return FALSE;
	const size_t screenIndex = project.GetActiveScreenIndex();
	const size_t count = scr->GetPrimitiveCount();
	size_t slot = (size_t)-1;
	if (action == OrderForward)
		slot = ((size_t)sel + 1 < count) ? (size_t)sel + 2 : (size_t)-1;
	else if (action == OrderBack)
		slot = (sel > 0) ? (size_t)(sel - 1) : (size_t)-1;
	else if (action == OrderToFront)
		slot = ((size_t)sel + 1 < count) ? count : (size_t)-1;
	else
		slot = (sel > 0) ? 0 : (size_t)-1;
	if (slot == (size_t)-1)
		return FALSE;
	if (!project.MovePrimitive(screenIndex, (size_t)sel, slot))
		return FALSE;
	// Ветка «Фон» в дереве перестраивается по модели.
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->GetDesignHost().GetProjectTree().OnPrimitiveOrderChanged(screenIndex);
	return TRUE;
}

// Команды порядка панели «Элементы» (ID_PROJECT_ORDER_ELEMENT_*).
void CChildView::OnProjectOrderElement(UINT nID)
{
	OrderAction action = OrderBack;
	switch (nID)
	{
	case ID_PROJECT_ORDER_ELEMENT_BACK:    action = OrderBack; break;
	case ID_PROJECT_ORDER_ELEMENT_FWD:     action = OrderForward; break;
	case ID_PROJECT_ORDER_ELEMENT_TOBACK:  action = OrderToBack; break;
	case ID_PROJECT_ORDER_ELEMENT_TOFRONT: action = OrderToFront; break;
	default: return;
	}
	if (!PerformElementOrder(action))
		return;
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
	Invalidate(FALSE);
}

// Доступность кнопок порядка панели «Элементы».
void CChildView::OnUpdateProjectOrderElement(CCmdUI* pCmdUI)
{
	BOOL canBack = FALSE, canForward = FALSE, canToBack = FALSE, canToFront = FALSE;
	GetElementOrderAvailability(canBack, canForward, canToBack, canToFront);
	BOOL can = FALSE;
	switch (pCmdUI->m_nID)
	{
	case ID_PROJECT_ORDER_ELEMENT_BACK:    can = canBack; break;
	case ID_PROJECT_ORDER_ELEMENT_FWD:     can = canForward; break;
	case ID_PROJECT_ORDER_ELEMENT_TOBACK:  can = canToBack; break;
	case ID_PROJECT_ORDER_ELEMENT_TOFRONT: can = canToFront; break;
	default: break;
	}
	pCmdUI->Enable(can);
}

// Дублировать выделенный примитив (вставляется сразу за исходным, становится
// выделенным; дерево получает новый узел). Доступно и для зафиксированного:
// копия фиксацию не наследует (GuProject::DuplicatePrimitive снимает флаг).
void CChildView::DuplicateSelectedPrimitive()
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return;
	const int sel = project.GetSelectedPrimitiveIndex();
	if (sel < 0)
		return;
	const size_t screenIndex = project.GetActiveScreenIndex();
	const size_t newIndex = project.DuplicatePrimitive(screenIndex, (size_t)sel);
	if (newIndex == (size_t)-1)
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyPrimitiveAdded(screenIndex, newIndex);
		pFrame->RefreshAfterSelectionChange();
	}
	else
		RefreshDesignStatusBar();
}

// Удалить выделенный примитив с подтверждением (контекстное меню холста —
// по аналогии с «Удалить элемент» в меню элемента).
void CChildView::DeleteSelectedPrimitiveWithConfirm()
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return;
	const int sel = project.GetSelectedPrimitiveIndex();
	const GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL || sel < 0)
		return;
	const GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
	if (prim == NULL || prim->IsLocked())
		return;
	if (AfxMessageBox(_T("Удалить примитив?"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
		return;
	const size_t screenIndex = project.GetActiveScreenIndex();
	if (!project.DeletePrimitive(screenIndex, (size_t)sel))
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
	{
		pFrame->GetDesignHost().NotifyPrimitiveRemoved(screenIndex, (size_t)sel);
		pFrame->RefreshAfterSelectionChange();
	}
}

// Команда «Дублировать» панели «Фон».
void CChildView::OnProjectDuplicatePrimitive()
{
	DuplicateSelectedPrimitive();
}

void CChildView::OnUpdateProjectDuplicatePrimitive(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	const int sel = project.GetSelectedPrimitiveIndex();
	const BOOL can = (project.GetActiveLayer() == GuCanvasLayer_Background
		&& sel >= 0 && scr != NULL && scr->GetPrimitive((size_t)sel) != NULL);
	pCmdUI->Enable(can);
}

// Команда «Удалить» панели «Фон»: без подтверждения, как Delete на холсте и
// «Проект → Удалить элемент» для элемента (подтверждение — в контекстных меню/дереве).
void CChildView::OnProjectDeletePrimitive()
{
	OnCanvasDeletePrimitive();
}

void CChildView::OnUpdateProjectDeletePrimitive(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	const int sel = project.GetSelectedPrimitiveIndex();
	BOOL can = (project.GetActiveLayer() == GuCanvasLayer_Background
		&& sel >= 0 && scr != NULL);
	if (can)
	{
		const GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
		if (prim == NULL || prim->IsLocked())
			can = FALSE;
	}
	pCmdUI->Enable(can);
}

// Команда «Копировать стиль» панели «Фон» (у изображения стиля нет).
void CChildView::OnProjectCopyPrimitiveStyle()
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return;
	const int sel = project.GetSelectedPrimitiveIndex();
	if (sel < 0)
		return;
	project.CopyPrimitiveStyle(project.GetActiveScreenIndex(), (size_t)sel);
}

void CChildView::OnUpdateProjectCopyPrimitiveStyle(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	const int sel = project.GetSelectedPrimitiveIndex();
	BOOL can = (project.GetActiveLayer() == GuCanvasLayer_Background
		&& sel >= 0 && scr != NULL);
	if (can)
	{
		const GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
		if (prim == NULL || prim->kind == GuPrim_Image)
			can = FALSE;
	}
	pCmdUI->Enable(can);
}

// Команда «Вставить стиль» панели «Фон»: только примитив того же вида, что в
// буфере, незафиксированный; у изображения стиля нет.
void CChildView::OnProjectPastePrimitiveStyle()
{
	GuProject& project = GuGetProject();
	if (project.GetActiveLayer() != GuCanvasLayer_Background)
		return;
	const int sel = project.GetSelectedPrimitiveIndex();
	if (sel < 0)
		return;
	if (!project.PastePrimitiveStyle(project.GetActiveScreenIndex(), (size_t)sel))
		return;
	Invalidate(FALSE);
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

void CChildView::OnUpdateProjectPastePrimitiveStyle(CCmdUI* pCmdUI)
{
	const GuProject& project = GuGetProject();
	const GuScreen* scr = project.GetActiveScreen();
	const int sel = project.GetSelectedPrimitiveIndex();
	BOOL can = (project.GetActiveLayer() == GuCanvasLayer_Background
		&& sel >= 0 && scr != NULL
		&& project.HasPrimitiveStyleClipboard());
	if (can)
	{
		const GuPrimitive* prim = scr->GetPrimitive((size_t)sel);
		if (prim == NULL || prim->IsLocked() || prim->kind == GuPrim_Image
			|| prim->kind != project.GetPrimitiveStyleClipboard().kind)
			can = FALSE;
	}
	pCmdUI->Enable(can);
}

// Команды порядка панели «Фон» (ID_PROJECT_ORDER_PRIMITIVE_*).
void CChildView::OnProjectOrderPrimitive(UINT nID)
{
	OrderAction action = OrderBack;
	switch (nID)
	{
	case ID_PROJECT_ORDER_PRIMITIVE_BACK:    action = OrderBack; break;
	case ID_PROJECT_ORDER_PRIMITIVE_FWD:     action = OrderForward; break;
	case ID_PROJECT_ORDER_PRIMITIVE_TOBACK:  action = OrderToBack; break;
	case ID_PROJECT_ORDER_PRIMITIVE_TOFRONT: action = OrderToFront; break;
	default: return;
	}
	if (!PerformPrimitiveOrder(action))
		return;
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
	Invalidate(FALSE);
}

void CChildView::OnUpdateProjectOrderPrimitive(CCmdUI* pCmdUI)
{
	BOOL canBack = FALSE, canForward = FALSE, canToBack = FALSE, canToFront = FALSE;
	GetPrimitiveOrderAvailability(canBack, canForward, canToBack, canToFront);
	BOOL can = FALSE;
	switch (pCmdUI->m_nID)
	{
	case ID_PROJECT_ORDER_PRIMITIVE_BACK:    can = canBack; break;
	case ID_PROJECT_ORDER_PRIMITIVE_FWD:     can = canForward; break;
	case ID_PROJECT_ORDER_PRIMITIVE_TOBACK:  can = canToBack; break;
	case ID_PROJECT_ORDER_PRIMITIVE_TOFRONT: can = canToFront; break;
	default: break;
	}
	pCmdUI->Enable(can);
}

// ============================================================================
// Контекстное меню холста в слое «Фон»
// ============================================================================

// Локальные id меню пустого фона (TPM_RETURNCMD — обработчики WM_COMMAND не нужны).
static const UINT kCanvasBgCmdAddFirst = 1;		// + GuPrimitiveKind (1..5)
static const UINT kCanvasBgCmdPaste = 20;		// вставить скопированный примитив

// Меню пустого места в слое «Фон»: «Добавить примитив ▸ 5 видов» (тип ставится
// в точку правого клика или центр дисплея), «Вставить скопированный примитив» и
// подменю «Сетка» — команды сетки отправляются в CMainFrame, как у меню экрана.
void CChildView::ShowCanvasBackgroundContextMenu(const CPoint& clientPt, int logicalX, int logicalY, BOOL inDevice)
{
	const GuProject& project = GuGetProject();
	CMenu menu;
	if (!menu.CreatePopupMenu())
		return;

	CMenu addMenu;
	if (!addMenu.CreatePopupMenu())
		return;
	addMenu.AppendMenu(MF_STRING, kCanvasBgCmdAddFirst + (UINT)GuPrim_Rect, _T("Прямоугольник"));
	addMenu.AppendMenu(MF_STRING, kCanvasBgCmdAddFirst + (UINT)GuPrim_Circle, _T("Круг"));
	addMenu.AppendMenu(MF_STRING, kCanvasBgCmdAddFirst + (UINT)GuPrim_Line, _T("Линия"));
	addMenu.AppendMenu(MF_STRING, kCanvasBgCmdAddFirst + (UINT)GuPrim_Text, _T("Текст"));
	addMenu.AppendMenu(MF_STRING, kCanvasBgCmdAddFirst + (UINT)GuPrim_Image, _T("Изображение"));
	menu.AppendMenu(MF_POPUP, (UINT_PTR)addMenu.Detach(), _T("Добавить примитив"));

	menu.AppendMenu(MF_STRING | (project.HasPrimitiveClipboard() ? 0 : MF_GRAYED),
		kCanvasBgCmdPaste, _T("Вставить скопированный примитив"));
	menu.AppendMenu(MF_SEPARATOR);

	// Подменю «Сетка» — то же, что в меню экрана слоя «Элементы».
	CMenu gridMenu;
	if (!gridMenu.CreatePopupMenu())
		return;
	gridMenu.AppendMenu(MF_STRING | (project.IsGridVisible() ? MF_CHECKED : 0),
		ID_VIEW_GRID_SHOW, _T("Показать"));
	gridMenu.AppendMenu(MF_STRING | (project.IsGridSnapEnabled() ? MF_CHECKED : 0),
		ID_VIEW_GRID_SNAP, _T("Привязка"));
	CString sizeLabel;
	sizeLabel.Format(_T("Размер... (%u px)"), project.GetGridSize());
	gridMenu.AppendMenu(MF_STRING, ID_VIEW_GRID_SIZE, sizeLabel);
	menu.AppendMenu(MF_POPUP, (UINT_PTR)gridMenu.Detach(), _T("Сетка"));

	CPoint screenPt = clientPt;
	ClientToScreen(&screenPt);
	SetForegroundWindow();
	const UINT cmd = (UINT)menu.TrackPopupMenu(
		TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
		screenPt.x, screenPt.y, this);
	menu.DestroyMenu();
	if (cmd == 0)
		return;

	if (cmd >= kCanvasBgCmdAddFirst
		&& cmd < kCanvasBgCmdAddFirst + (UINT)GuPrim_KindCount)
	{
		const GuProject& projectNow = GuGetProject();
		int px = (int)projectNow.GetDisplayWidth() / 2;
		int py = (int)projectNow.GetDisplayHeight() / 2;
		if (inDevice)
		{
			px = logicalX;
			py = logicalY;
		}
		AddNewPrimitiveAt((GuPrimitiveKind)(int)(cmd - kCanvasBgCmdAddFirst), px, py);
		return;
	}
	if (cmd == kCanvasBgCmdPaste)
	{
		const GuProject& projectNow = GuGetProject();
		int px = (int)projectNow.GetDisplayWidth() / 2;
		int py = (int)projectNow.GetDisplayHeight() / 2;
		if (inDevice)
		{
			px = logicalX;
			py = logicalY;
		}
		PastePrimitiveAt(px, py);
		return;
	}
	// Команды сетки — через обработчики главного меню (как у меню экрана).
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->SendMessage(WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
}

// Локальные id меню примитива.
static const UINT kCanvasPrimCmdLocked = 1;		// «Зафиксирован» (флаг примитива)
static const UINT kCanvasPrimCmdOrderBack = 10;		// на шаг назад
static const UINT kCanvasPrimCmdOrderForward = 11;	// на шаг вперёд
static const UINT kCanvasPrimCmdOrderToBack = 12;	// на задний план
static const UINT kCanvasPrimCmdOrderToFront = 13;	// на передний план
static const UINT kCanvasPrimCmdCopyStyle = 20;		// копировать стиль
static const UINT kCanvasPrimCmdPasteStyle = 21;	// вставить стиль
static const UINT kCanvasPrimCmdCopy = 22;			// копировать в буфер примитивов
static const UINT kCanvasPrimCmdCut = 23;			// копировать в буфер и удалить
static const UINT kCanvasPrimCmdDuplicate = 24;		// дублировать
static const UINT kCanvasPrimCmdDelete = 25;		// удалить (с подтверждением)

// Контекстное меню примитива слоя «Фон» (правый клик по примитиву).
// Перед показом примитив становится выделенным (команды и панель свойств — к
// объекту под курсором). Пункты по аналогии с меню элемента: «Зафиксирован»,
// «Порядок», «Копировать/Вставить стиль» (только для одного вида), «Копировать/
// Вырезать», «Дублировать примитив», «Удалить примитив».
void CChildView::ShowCanvasPrimitiveContextMenu(int primitiveIndex, const CPoint& clientPt)
{
	GuProject& project = GuGetProject();
	GuScreen* scr = project.GetActiveScreen();
	if (scr == NULL || primitiveIndex < 0
		|| scr->GetPrimitive((size_t)primitiveIndex) == NULL)
	{
		return;
	}
	if (project.GetSelectedPrimitiveIndex() != primitiveIndex)
	{
		project.SelectPrimitive(primitiveIndex);
		CMainFrame* pFrameSel = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
		if (pFrameSel != NULL)
			pFrameSel->RefreshAfterSelectionChange();
		scr = project.GetActiveScreen();
		if (scr == NULL)
			return;
	}

	const GuPrimitive* prim = scr->GetPrimitive((size_t)primitiveIndex);
	if (prim == NULL)
		return;
	const BOOL locked = prim->IsLocked();
	const BOOL isImage = (prim->kind == GuPrim_Image);

	BOOL canBack = FALSE, canForward = FALSE, canToBack = FALSE, canToFront = FALSE;
	GetPrimitiveOrderAvailability(canBack, canForward, canToBack, canToFront);
	const BOOL canPasteStyle = (!locked && !isImage
		&& project.HasPrimitiveStyleClipboard()
		&& project.GetPrimitiveStyleClipboard().kind == prim->kind);

	CMenu menu;
	if (!menu.CreatePopupMenu())
		return;

	// «Зафиксирован» — тот же флаг, что «Примитив → Зафиксирован» в свойствах.
	menu.AppendMenu(MF_STRING | (locked ? MF_CHECKED : 0),
		kCanvasPrimCmdLocked, _T("Зафиксирован"));
	menu.AppendMenu(MF_SEPARATOR);

	CMenu orderMenu;
	if (!orderMenu.CreatePopupMenu())
		return;
	orderMenu.AppendMenu(MF_STRING | (canForward ? 0 : MF_GRAYED),
		kCanvasPrimCmdOrderForward, _T("На шаг вперёд"));
	orderMenu.AppendMenu(MF_STRING | (canBack ? 0 : MF_GRAYED),
		kCanvasPrimCmdOrderBack, _T("На шаг назад"));
	orderMenu.AppendMenu(MF_STRING | (canToFront ? 0 : MF_GRAYED),
		kCanvasPrimCmdOrderToFront, _T("На передний план"));
	orderMenu.AppendMenu(MF_STRING | (canToBack ? 0 : MF_GRAYED),
		kCanvasPrimCmdOrderToBack, _T("На задний план"));
	menu.AppendMenu(MF_POPUP, (UINT_PTR)orderMenu.Detach(), _T("Порядок"));
	menu.AppendMenu(MF_SEPARATOR);

	menu.AppendMenu(MF_STRING | (isImage ? MF_GRAYED : 0),
		kCanvasPrimCmdCopyStyle, _T("Копировать стиль"));
	menu.AppendMenu(MF_STRING | (canPasteStyle ? 0 : MF_GRAYED),
		kCanvasPrimCmdPasteStyle, _T("Вставить стиль"));
	menu.AppendMenu(MF_SEPARATOR);

	menu.AppendMenu(MF_STRING, kCanvasPrimCmdCopy, _T("Копировать"));
	menu.AppendMenu(MF_STRING | (locked ? MF_GRAYED : 0),
		kCanvasPrimCmdCut, _T("Вырезать"));
	menu.AppendMenu(MF_SEPARATOR);
	menu.AppendMenu(MF_STRING, kCanvasPrimCmdDuplicate, _T("Дублировать примитив"));
	menu.AppendMenu(MF_STRING | (locked ? MF_GRAYED : 0),
		kCanvasPrimCmdDelete, _T("Удалить примитив"));

	CPoint screenPt = clientPt;
	ClientToScreen(&screenPt);
	SetForegroundWindow();
	const UINT cmd = (UINT)menu.TrackPopupMenu(
		TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
		screenPt.x, screenPt.y, this);
	menu.DestroyMenu();
	if (cmd == 0)
		return;

	if (cmd == kCanvasPrimCmdCut)
	{
		CutSelectedPrimitive();
		return;
	}
	if (cmd == kCanvasPrimCmdDuplicate)
	{
		DuplicateSelectedPrimitive();
		return;
	}
	if (cmd == kCanvasPrimCmdDelete)
	{
		DeleteSelectedPrimitiveWithConfirm();
		return;
	}

	// Остальные команды — по свежему состоянию модели (как в меню элемента).
	GuProject& projectNow = GuGetProject();
	GuScreen* scrNow = projectNow.GetActiveScreen();
	const int sel = projectNow.GetSelectedPrimitiveIndex();
	if (scrNow == NULL || sel < 0 || scrNow->GetPrimitive((size_t)sel) == NULL)
		return;
	const size_t screenIndex = projectNow.GetActiveScreenIndex();
	BOOL changed = FALSE;
	if (cmd == kCanvasPrimCmdLocked)
	{
		GuPrimitive* primNow = scrNow->GetPrimitive((size_t)sel);
		primNow->flags ^= kGuPrimitiveFlagLocked;
		projectNow.SetModified(TRUE);
		changed = TRUE;
	}
	else if (cmd == kCanvasPrimCmdOrderBack)
		changed = PerformPrimitiveOrder(OrderBack);
	else if (cmd == kCanvasPrimCmdOrderForward)
		changed = PerformPrimitiveOrder(OrderForward);
	else if (cmd == kCanvasPrimCmdOrderToBack)
		changed = PerformPrimitiveOrder(OrderToBack);
	else if (cmd == kCanvasPrimCmdOrderToFront)
		changed = PerformPrimitiveOrder(OrderToFront);
	else if (cmd == kCanvasPrimCmdCopyStyle)
		projectNow.CopyPrimitiveStyle(screenIndex, (size_t)sel);
	else if (cmd == kCanvasPrimCmdPasteStyle)
		changed = projectNow.PastePrimitiveStyle(screenIndex, (size_t)sel);
	else if (cmd == kCanvasPrimCmdCopy)
		projectNow.CopyPrimitive(screenIndex, (size_t)sel);

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (changed && pFrame != NULL)
	{
		Invalidate(FALSE);
		pFrame->RefreshAfterSelectionChange();
	}
}
