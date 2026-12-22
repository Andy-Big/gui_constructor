// GuPrimitive.cpp : проверка/кламп графического примитива фона экрана.

#include "stdafx.h"
#include "GuPrimitive.h"

// Ограничить целое значение диапазоном [lo, hi].
// lo должен быть не больше hi (вызывающие это гарантируют).
static int ClampInt(int value, int lo, int hi)
{
	if (value < lo)
		return lo;
	if (value > hi)
		return hi;
	return value;
}

// Новый примитив: прямоугольник с контуром 1 px; цвета и геометрию задаёт вызывающий.
GuPrimitive::GuPrimitive()
	: kind(GuPrim_Rect)
	, style((UINT8)(GuPrimStyle_Fill | GuPrimStyle_Border))
	, flags(0)
	, reserved(0)
	, borderWidth(1)
	, radius(0)
	, colorFill(0)
	, colorBorder(0)
	, x1(0)
	, y1(0)
	, x2(0)
	, y2(0)
	, imageIndex(kGuImageNone)
	, text()
	, font(kGuFontUnset)
	, alignH(GuAlignH_Left)
	, alignV(GuAlignV_Top)
{
}

// Прямоугольник, который примитив занимает на дисплее (TG_RECT, границы включительные).
// Для круга — описанный квадрат: центр (x1, y1) и радиус radius.
// Для отрезка — ограничивающий прямоугольник; толстая линия выходит за него на
// borderWidth / 2 с каждой стороны, это учитывает вызывающий (инвалидация).
GuRect GuPrimitive::GetBoundsRect() const
{
	if (kind == GuPrim_Circle)
	{
		const int r = (int)radius;
		return GuRect(
			(INT16)((int)x1 - r), (INT16)((int)y1 - r),
			(INT16)((int)x1 + r), (INT16)((int)y1 + r));
	}
	// Rect уже нормализован валидацией; нормализация здесь страхует от
	// «вывернутой» геометрии и ничего не меняет в штатном случае.
	GuRect rc(x1, y1, x2, y2);
	GuRectNormalize(rc);
	return rc;
}

// --- Снимок визуального стиля примитива ---

// Конструктор: пустой снимок прямоугольника со стилем заливки и контура 1 px.
GuPrimitiveStyle::GuPrimitiveStyle()
	: kind((UINT8)GuPrim_Rect)
	, style((UINT8)(GuPrimStyle_Fill | GuPrimStyle_Border))
	, borderWidth(1)
	, radius(0)
	, colorFill(0)
	, colorBorder(0)
	, font(kGuFontUnset)
	, alignH(GuAlignH_Left)
	, alignV(GuAlignV_Top)
{
}

// Снять стиль с примитива: копируются только визуальные поля вида, без геометрии,
// текста надписи, фиксации и ссылки на картинку.
void GuPrimitiveStyle::CaptureFrom(const GuPrimitive& prim)
{
	kind = prim.kind;
	style = prim.style;
	borderWidth = prim.borderWidth;
	radius = prim.radius;
	colorFill = prim.colorFill;
	colorBorder = prim.colorBorder;
	// Шрифт и выравнивание имеют смысл только у текста; у остальных видов
	// оставляем дефолты, чтобы SameAs не зависел от неиспользуемых полей.
	if (prim.kind == GuPrim_Text)
	{
		font = prim.font;
		alignH = prim.alignH;
		alignV = prim.alignV;
	}
	else
	{
		font = kGuFontUnset;
		alignH = GuAlignH_Left;
		alignV = GuAlignV_Top;
	}
}

// Применить стиль к примитиву: вид и геометрия не меняются; вызывающий уже
// проверил совпадение kind и незафиксированность цели.
void GuPrimitiveStyle::ApplyTo(GuPrimitive& prim) const
{
	prim.style = style;
	prim.borderWidth = borderWidth;
	prim.radius = radius;
	prim.colorFill = colorFill;
	prim.colorBorder = colorBorder;
	if (kind == GuPrim_Text)
	{
		prim.font = font;
		prim.alignH = alignH;
		prim.alignV = alignV;
	}
}

// TRUE — все переносимые поля совпадают (вид обязан совпадать).
BOOL GuPrimitiveStyle::SameAs(const GuPrimitiveStyle& other) const
{
	if (kind != other.kind || style != other.style
		|| borderWidth != other.borderWidth || radius != other.radius
		|| colorFill != other.colorFill || colorBorder != other.colorBorder)
	{
		return FALSE;
	}
	if (kind == GuPrim_Text)
	{
		return font == other.font && alignH == other.alignH && alignV == other.alignV;
	}
	return TRUE;
}

// Подпись вида для дерева/панели свойств; неизвестный вид — нейтральное «(примитив)».
LPCTSTR GuPrimitiveKindDisplayName(GuPrimitiveKind kind)
{
	switch (kind)
	{
	case GuPrim_Rect:
		return _T("Прямоугольник");
	case GuPrim_Circle:
		return _T("Круг");
	case GuPrim_Line:
		return _T("Линия");
	case GuPrim_Text:
		return _T("Текст");
	case GuPrim_Image:
		return _T("Изображение");
	default:
		return _T("(примитив)");
	}
}

// Проверить примитив по инвариантам plan.md §7.5.4 и привести его
// к допустимому виду. Возвращает FALSE, если запись нужно отбросить.
//
// displayWidth/displayHeight — размер дисплея проекта, px. Размер не меньше 1:
// нулевые значения трактуются как 1, чтобы не делить на ноль и не получить
// отрицательный «максимальный» индекс.
BOOL GuPrimitiveValidateAndClamp(GuPrimitive& prim, UINT displayWidth, UINT displayHeight)
{
	if (prim.kind >= GuPrim_KindCount)
		return FALSE;

	const int w = (displayWidth > 0) ? (int)displayWidth : 1;
	const int h = (displayHeight > 0) ? (int)displayHeight : 1;
	const int maxX = w - 1;	// правая допустимая координата (включительно)
	const int maxY = h - 1;	// нижняя допустимая координата (включительно)

	prim.reserved = 0;
	// У отрезка заливки нет: функции FillLine в библиотеке не существует,
	// поэтому style принудительно равен Border (§2.12).
	if (prim.kind == GuPrim_Line)
		prim.style = GuPrimStyle_Border;
	// У текста нет ни контура, ни «фигуры»: весь его вид — залитый регион и
	// надпись. style = Fill делает запись валидной для общего правила «style != 0»
	// и не даёт старым/битым файлам отбросить текст как «ничего не рисует».
	if (prim.kind == GuPrim_Text)
		prim.style = GuPrimStyle_Fill;
	// У изображения нет ни фигуры, ни контура: примитив целиком занят пикселями
	// картинки. style = Fill сохраняет общее правило «style != 0», а поля
	// геометрии контура/скругления обнуляются.
	if (prim.kind == GuPrim_Image)
		prim.style = GuPrimStyle_Fill;
	// Неизвестные биты style отбрасываем, пустой style — примитив ничего не рисует.
	prim.style &= (UINT8)(GuPrimStyle_Fill | GuPrimStyle_Border);
	if (prim.style == 0)
		return FALSE;

	// --- Изображение: размер задаёт картинка, позиция прижимается к дисплею ---
	// Таблицы ресурсов в этой функции нет (индекс IMAGE проверяет GuProject),
	// поэтому здесь сохраняется уже записанный в модели размер: нормализуем углы
	// и сдвигаем прямоугольник в дисплей БЕЗ уменьшения. Картинка больше дисплея
	// обрезается краем при отрисовке, но её размеры остаются равны размеру
	// изображения (требование примитива «Изображение»).
	if (prim.kind == GuPrim_Image)
	{
		prim.radius = 0;
		prim.borderWidth = 0;
		GuRect rc(prim.x1, prim.y1, prim.x2, prim.y2);
		GuRectNormalize(rc);
		int rw = rc.Width() + 1;	// ширина включительно, px
		int rh = rc.Height() + 1;	// высота включительно, px
		// Защита от переполнения INT16 на битых координатах (реальные размеры
		// изображений ограничены 4096 px в GuElementBgBmp).
		if (rw > 0x7FFF)
			rw = 0x7FFF;
		if (rh > 0x7FFF)
			rh = 0x7FFF;
		if (rw < 1)
			rw = 1;
		if (rh < 1)
			rh = 1;
		// Если размер помещается в дисплей — сдвигаем внутрь; если больше —
		// прижимаем к левому/верхнему краю, размер не трогаем.
		const int left = (rw >= w) ? 0 : ClampInt((int)rc.left, 0, w - rw);
		const int top = (rh >= h) ? 0 : ClampInt((int)rc.top, 0, h - rh);
		prim.x1 = (INT16)left;
		prim.y1 = (INT16)top;
		prim.x2 = (INT16)(left + rw - 1);
		prim.y2 = (INT16)(top + rh - 1);
		return TRUE;
	}

	// --- Текст: регион (x1, y1)-(x2, y2) и выравнивание надписи ---
	if (prim.kind == GuPrim_Text)
	{
		// Геометрия — как у прямоугольника: нормализация углов и сдвиг внутрь
		// дисплея. Регион нужен и для выравнивания, и для заливки фона.
		GuRect rc(prim.x1, prim.y1, prim.x2, prim.y2);
		GuRectClampToDisplay(rc, (UINT)w, (UINT)h);
		prim.x1 = rc.left;
		prim.y1 = rc.top;
		prim.x2 = rc.right;
		prim.y2 = rc.bottom;

		// Ни скругления, ни толщины контура у текста нет; поля стиля остаются
		// в структуре ради общей раскладки (запись v20 их не использует).
		prim.radius = 0;
		prim.borderWidth = 0;

		// Выравнивание — те же три значения, что TEXT_ALIGN_H/V прошивки.
		// Неизвестное значение (битый файл) сводим к левому/верхнему краю.
		prim.alignH = (GuTextAlignH)ClampInt((int)prim.alignH, 0, 2);
		prim.alignV = (GuTextAlignV)ClampInt((int)prim.alignV, 0, 2);
		return TRUE;
	}

	// --- Прямоугольник: углы (radius > 0 — скруглённые) ---
	if (prim.kind == GuPrim_Rect)
	{
		// Нормализация углов и сдвиг внутрь дисплея тем же помощником, что у элементов:
		// координаты за краем нельзя ни выделить, ни перетащить, ни корректно
		// инвалидировать, поэтому кламп делается в модели (§5.1).
		GuRect rc(prim.x1, prim.y1, prim.x2, prim.y2);
		GuRectClampToDisplay(rc, (UINT)w, (UINT)h);
		prim.x1 = rc.left;
		prim.y1 = rc.top;
		prim.x2 = rc.right;
		prim.y2 = rc.bottom;

		const int rw = rc.Width() + 1;	// ширина включительно, px
		const int rh = rc.Height() + 1;	// высота включительно, px
		const int half = min(rw, rh) / 2;

		// Скругление — свойство формы, а не отдельный вид: 0 — прямые углы,
		// radius > 0 — скруглённые (печать идёт RoundRect-функциями, §2.12).
		// Верхний предел — половина меньшей стороны, иначе углы перекроют друг друга.
		prim.radius = (UINT16)ClampInt((int)prim.radius, 0, half);

		// Толщина контура действует только при style & Border; при одной заливке
		// значение хранится как есть (переключение Fill ↔ Fill|Border не теряет
		// заданную толщину, §2.12).
		if ((prim.style & GuPrimStyle_Border) != 0)
			prim.borderWidth = (UINT16)ClampInt((int)prim.borderWidth, 1, max(1, half));
		return TRUE;
	}

	// --- Круг: центр (x1, y1) и радиус radius; x2/y2 не используются ---
	if (prim.kind == GuPrim_Circle)
	{
		// Описанный квадрат 2r+1 должен целиком лежать на дисплее: cx-r >= 0 и
		// cx+r <= W-1. Следовательно r <= (min(W, H) - 1) / 2.
		const int maxRadius = min(maxX, maxY) / 2;
		if (maxRadius < 1)
			return FALSE;	// дисплей меньше 3×3 — круг не нарисовать

		prim.radius = (UINT16)ClampInt((int)prim.radius, 1, maxRadius);
		const int r = (int)prim.radius;
		prim.x1 = (INT16)ClampInt((int)prim.x1, r, maxX - r);
		prim.y1 = (INT16)ClampInt((int)prim.y1, r, maxY - r);
		prim.x2 = 0;
		prim.y2 = 0;

		if ((prim.style & GuPrimStyle_Border) != 0)
			prim.borderWidth = (UINT16)ClampInt((int)prim.borderWidth, 1, max(1, r));
		return TRUE;
	}

	// --- Отрезок: концы внутри дисплея, radius = 0 ---
	// Координаты библиотеки uint16_t (§5.5): отрицательный конец превратился бы
	// в 65535 и нарисовал линию через весь экран, поэтому кламп обязателен.
	prim.radius = 0;
	prim.x1 = (INT16)ClampInt((int)prim.x1, 0, maxX);
	prim.y1 = (INT16)ClampInt((int)prim.y1, 0, maxY);
	prim.x2 = (INT16)ClampInt((int)prim.x2, 0, maxX);
	prim.y2 = (INT16)ClampInt((int)prim.y2, 0, maxY);
	// У тонкой линии min(w, h) = 1, поэтому предел «половина меньшей стороны»
	// к ней неприменим — используется разумный предел толщины.
	prim.borderWidth = (UINT16)ClampInt((int)prim.borderWidth, 1, 255);
	return TRUE;
}
