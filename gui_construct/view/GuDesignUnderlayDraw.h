// GuDesignUnderlayDraw.h : полупрозрачная подложка экрана на холсте (только редактор).
//
// После E4.5 подложка — ВСТРОЕННЫЙ ресурс .guip (секция UNDERLAY): вместо пути
// вызывающий передаёт индекс записи и её байты, а кэши ключуются «индекс + ревизия
// таблицы ресурсов» (plan.md §7.4).

#pragma once

#include <vector>

// Нарисовать подложку в прямоугольник дисплея (device-пиксели).
// underlayIndex — индекс записи в таблице UNDERLAY, kGuImageNone — ничего не рисовать;
// bytes — байты изображения (PNG/BMP/JPG как есть, без перекодирования);
// resourcesRevision — GuProject::GetResourcesRevision() (часть ключа кэшей);
// transparencyPercent: 0 — непрозрачно, 100 — невидима; disabled — не рисовать.
//
// Внутри — один AlphaBlend подготовленного ARGB-битмапа (fixes.md 2.4): масштаб под
// размер deviceRect и прозрачность кэшируются по ключу «индекс + ревизия +
// прозрачность + размер дисплея», поэтому на кадр не остаётся ни GDI+ DrawImage,
// ни ColorMatrix. Прямой путь DrawImage используется только если подготовленный
// растр слишком велик для памяти (zoom 400–800 % на большом дисплее).
void GuDrawScreenDesignUnderlay(
	HDC hdc,
	const CRect& deviceRect,
	UINT16 underlayIndex,
	const std::vector<BYTE>& bytes,
	UINT32 resourcesRevision,
	int transparencyPercent,
	BOOL disabled);

// Полностью сбросить кэши подложки: декодированные изображения (по индексу +
// ревизии таблицы) и единственный подготовленный ARGB-битмап (fixes.md 2.4).
// Вызывается при закрытии/смене проекта; в обычной работе не нужен — кэши сами
// проверяют ключ при каждом кадре.
void GuDesignUnderlayClearCache();

// Инициализация/завершение GDI+ (вызов из InitInstance/ExitInstance приложения).
BOOL GuDesignUnderlayInitGdiplus();
void GuDesignUnderlayShutdownGdiplus();
