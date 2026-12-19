// tgui_generated.h : сгенерировано gui_construct (E5).
// Ручная правка будет перезаписана при следующем экспорте.
// Общие объявления generated-набора tgui: экраны, декор и инициализация.
#ifndef GUI_GENERATED_TGUI_H
#define GUI_GENERATED_TGUI_H

#include <stdint.h>
#include "tgui.h"

// Примитив фона экрана в сгенерированном виде (декоративный слой).
// kind: 0 — прямоугольник, 1 — круг, 2 — линия, 3 — текст;
// style: бит 0 — заливка, бит 1 — контур; цвета — RGB565.
// Текст: text — UTF-8 надпись (NULL у фигур), font — GUIFNT_*, alignH/alignV
// соответствуют HTA_*/VTA_* и передаются в _tgui_DrawStringInRect.
typedef struct
{
	uint8_t	kind;
	uint8_t	style;
	uint16_t	borderWidth;	// толщина контура/линии, px
	uint16_t	radius;		// скругление Rect или радиус Circle, px
	uint16_t	colorFill;	// RGB565 заливки
	uint16_t	colorBorder;	// RGB565 контура/линии
	int16_t	x1;
	int16_t	y1;
	int16_t	x2;
	int16_t	y2;
	const char *text;	// надпись текста (kind 3), UTF-8; у фигур NULL
	uint8_t	font;		// индекс шрифта (GUIFNT_*), 0xFF — не задан
	uint8_t	alignH;		// HTA_LEFT/HTA_CENTER/HTA_RIGHT
	uint8_t	alignV;		// VTA_TOP/VTA_CENTER/VTA_BOTTOM
} TguiGeneratedPrimitive;

// Экраны проекта (порядок — порядок проекта).
extern TG_SCREEN	tguiScreenMainMove;
extern TG_BUTTON	tguiScrMainMoveButtons[];
extern TG_SCREEN	tguiScreenStartLogo;
extern TG_BUTTON	tguiScrStartLogoButtons[];

// Инициализация экранов (заполнение структур значениями проекта).
void _tgui_Generated_MainMoveInit(void);
void _tgui_Generated_StartLogoInit(void);

// Применить настройки GUI проекта к tguiDefaultConfig (вызвать в TGUI_Init
// после memset(tgc, 0, ...) и до настройки message box).
void TGUI_ApplyGeneratedConfig(void);
// Инициализировать все сгенерированные экраны (после TGUI_ApplyGeneratedConfig).
void TGUI_InitGenerated(void);

// Нарисовать примитивы декора в порядке массива (нижний — первым).
void TGUI_GeneratedDrawDecor(const TguiGeneratedPrimitive *items, uint16_t count);

// Пользовательские обработчики (реализация — tgui_generated_*funcs.cpp).
void indCoord_ProcessFunc(void *tguiobj, void *param);
void btnSpeed_ProcessFunc(void *tguiobj, void *param);
void btnSpeed_PressFunc(void *tguiobj, void *param);
void btnStep_ProcessFunc(void *tguiobj, void *param);
void btnStep_PressFunc(void *tguiobj, void *param);
void btnUp_PressFunc(void *tguiobj, void *param);
void btnDown_PressFunc(void *tguiobj, void *param);
void btnAbs_ProcessFunc(void *tguiobj, void *param);
void btnAbs_PressFunc(void *tguiobj, void *param);
void btnAPressFunc(void *tguiobj, void *param);
void btnB_PressFunc(void *tguiobj, void *param);
void btnC_PressFunc(void *tguiobj, void *param);
void LoadAnim_ProcessFunc(void *tguiobj, void *param);

#endif // GUI_GENERATED_TGUI_H
