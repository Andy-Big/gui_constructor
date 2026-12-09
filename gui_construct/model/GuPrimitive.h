// GuPrimitive.h : графический примитив фона экрана (декоративный слой).
//
// Примитив — часть ФОНА экрана, а не объект интерфейса (todo_primitives.md §2.1):
// у него нет текста, состояний en/press/dis/act, button_id, group_id и funcs.*.
// Элементы всегда рисуются поверх примитивов (§2.2), поэтому отдельного z-порядка
// между слоями нет.
//
// Запись упакована в 20 байт (.guip v18, §2.8): геометрия хранится четырьмя INT16,
// а не GuRect, потому что круг и произвольный наклонный отрезок в прямоугольник
// не укладываются. Для выделения/ручек/клэмпа/инвалидации прямоугольник считается
// ПРОИЗВОДНЫМ (GetBoundsRect) — дублировать его в файле нельзя, иначе рассинхрон.

#pragma once

#include "GuTypes.h"

// Вид фигуры. От него зависят набор полей в панели свойств, вид ручек,
// алгоритм hit-test и выбор функции печати (todo_primitives.md §2.12).
//
// Видов ровно три (решение 2026-12-09): скруглённый прямоугольник — это
// GuPrim_Rect с radius > 0, а не отдельный вид. Поэтому в UI вид примитива
// показывается только для чтения (§5.7): сменить его у готового объекта нельзя.
//
// Значения — часть формата .guip v18: Rect = 0, Circle = 1, Line = 2.
enum GuPrimitiveKind : UINT8
{
	GuPrim_Rect = 0,		// прямоугольник; radius > 0 — скруглённые углы
	GuPrim_Circle = 1,		// круг: центр (x1, y1) + radius
	GuPrim_Line = 2,		// отрезок, в т.ч. наклонный (хранение концов)
	GuPrim_KindCount		// число известных видов (не значение в файле)
};

// Способ рисования: что печатать — заливку, контур или и то и другое.
// Биты, чтобы сочетание Fill | Border было одним значением style.
enum GuPrimStyle : UINT8
{
	GuPrimStyle_Fill = 0x01,	// заливка цветом colorFill   (bgcolor на МК)
	GuPrimStyle_Border = 0x02	// контур цветом colorBorder  (frcolor на МК)
};

// Бит flags: примитив зафиксирован в редакторе (не двигается и не правится).
static const UINT8 kGuPrimitiveFlagLocked = 0x01;

// Один графический примитив фона экрана. Поля идут в порядке записи .guip v18
// (GuipPrimitiveRecordV18), поэтому структуру можно копировать в файл как есть.
struct GuPrimitive
{
	UINT8  kind;			// GuPrimitiveKind
	UINT8  style;			// GuPrimStyle: Fill | Border (у Line всегда Border)
	UINT8  flags;			// бит 0 — зафиксирован (kGuPrimitiveFlagLocked)
	UINT8  reserved;		// зарезервировано, 0

	UINT16 borderWidth;		// толщина контура (у Line — толщина линии), px
	UINT16 radius;			// Rect — скругление углов (0 — прямые углы);
							// Circle — радиус круга, px; Line — всегда 0
	UINT16 colorFill;		// RGB565 заливки (bgcolor на МК)
	UINT16 colorBorder;		// RGB565 контура/линии (frcolor на МК)

	// Геометрия; смысл зависит от kind (todo_primitives.md §2.12):
	//   Rect — углы (нормализованные),
	//   Circle — (x1, y1) центр, радиус в radius, x2/y2 не используются (0),
	//   Line — два конца (порядок и наклон произвольные).
	INT16  x1;
	INT16  y1;
	INT16  x2;
	INT16  y2;

	// Новый примитив: прямоугольник с заливкой и контуром 1 px, без скругления.
	// Цвета по умолчанию нулевые (чёрный); конкретные цвета/геометрию задаёт
	// вызывающий (GuProject::MakeDefaultPrimitive или загрузка файла).
	GuPrimitive();

	// Прямоугольник, который примитив занимает на дисплее (TG_RECT, включительные
	// границы). Для Rect — собственная геометрия, для Circle — описанный квадрат,
	// для Line — ограничивающий прямоугольник отрезка.
	// У толстой линии растр выходит за этот прямоугольник: DrawLine смещает
	// параллельные Брезенхемы на -width/2 … width-1-width/2 (см. §5.4), поэтому
	// инвалидация расширяет полосу отдельно.
	GuRect GetBoundsRect() const;

	// TRUE — примитив зафиксирован (флаг kGuPrimitiveFlagLocked).
	BOOL IsLocked() const { return (flags & kGuPrimitiveFlagLocked) != 0; }

	// TRUE — у прямоугольника есть скругление (radius > 0). У Circle и Line
	// всегда FALSE: печать идёт «прямоугольными»/«линейными» функциями.
	BOOL IsRoundedRect() const { return kind == GuPrim_Rect && radius > 0; }
};

// Подпись вида примитива для дерева проекта и панели свойств:
// «Прямоугольник», «Круг», «Линия». Неизвестный вид — «(примитив)».
LPCTSTR GuPrimitiveKindDisplayName(GuPrimitiveKind kind);

// Проверить примитив по инвариантам todo_primitives.md §5.6 и привести геометрию
// к допустимому виду:
//   * нормализация углов у Rect и клэмп к дисплею displayWidth×displayHeight;
//   * у Rect — radius <= min(w, h) / 2;
//   * у Circle — radius >= 1 и описанный квадрат целиком внутри дисплея;
//   * у Line — radius = 0, style = Border, оба конца внутри дисплея;
//   * при style & Border — 1 <= borderWidth (для Line — дополнительно <= 255);
//   * reserved всегда 0.
// Возвращает FALSE, если запись нельзя исправить и её нужно отбросить:
// неизвестный kind, style == 0 (примитив не рисует ничего) или круг, который
// не помещается на дисплее (radius не может быть >= 1).
BOOL GuPrimitiveValidateAndClamp(GuPrimitive& prim, UINT displayWidth, UINT displayHeight);
