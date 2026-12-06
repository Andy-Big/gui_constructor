// GuDesignUnderlayDraw.h : полупрозрачная подложка экрана на холсте (только редактор).

#pragma once

// Нарисовать подложку в прямоугольник дисплея (device-пиксели).
// transparencyPercent: 0 — непрозрачно, 100 — невидима; disabled — не рисовать.
void GuDrawScreenDesignUnderlay(
	HDC hdc,
	const CRect& deviceRect,
	LPCTSTR imagePath,
	int transparencyPercent,
	BOOL disabled);

// Сбросить кэш изображения (после смены пути или файла на диске).
void GuDesignUnderlayClearCache();

// Инициализация/завершение GDI+ (вызов из InitInstance/ExitInstance приложения).
BOOL GuDesignUnderlayInitGdiplus();
void GuDesignUnderlayShutdownGdiplus();