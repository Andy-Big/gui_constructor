// GuDesignUnderlayDraw.h : полупрозрачная подложка экрана на холсте (только редактор).

#pragma once

// Нарисовать подложку в прямоугольник дисплея (device-пиксели).
// transparencyPercent: 0 — непрозрачно, 100 — невидима; disabled — не рисовать.
//
// Внутри — один AlphaBlend подготовленного ARGB-битмапа (fixes.md 2.4): масштаб под
// размер deviceRect и прозрачность кэшируются по ключу «путь + ftLastWriteTime +
// прозрачность + размер дисплея», поэтому на кадр не остаётся ни GDI+ DrawImage,
// ни ColorMatrix. Прямой путь DrawImage используется только если подготовленный
// растр слишком велик для памяти (zoom 400–800 % на большом дисплее).
void GuDrawScreenDesignUnderlay(
	HDC hdc,
	const CRect& deviceRect,
	LPCTSTR imagePath,
	int transparencyPercent,
	BOOL disabled);

// Полностью сбросить кэши подложки: декодированные изображения (по пути +
// ftLastWriteTime) и единственный подготовленный ARGB-битмап (fixes.md 2.4).
// В обычной работе не нужен: кэши сами проверяют ключ при каждом кадре.
void GuDesignUnderlayClearCache();

// Инициализация/завершение GDI+ (вызов из InitInstance/ExitInstance приложения).
BOOL GuDesignUnderlayInitGdiplus();
void GuDesignUnderlayShutdownGdiplus();
