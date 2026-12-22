// Сгенерировано gui_construct (E6). Ручная правка будет перезаписана.
// Экран «StartLogo»: макросы кнопок и объявления generated-структур.
#ifndef GUI_GENERATED_STARTLOGO_H
#define GUI_GENERATED_STARTLOGO_H

#include "tgui.h"
#include "lcd_ui_fonts.h"

// Число кнопок экрана (TG_SCREEN::btns_count, UINT8).
#define TG_BTN_CNT_SCREEN_STARTLOGO 1

// Индексы кнопок в массиве tguiScr<Screen>Buttons[] (порядок отрисовки).
enum
{
	TG_BTN_STARTLOGO_LOADANIM = 0,	// LoadAnim (button_id = 0)
};

extern TG_BUTTON	tguiScrStartLogoButtons[];
extern TG_SCREEN	tguiScreenStartLogo;

void _tgui_Generated_StartLogoInit(void);

// Отрисовка экрана: фон (цвет или cimg) → примитивы декора → кнопки.
void _tgui_StartLogoScreenPaint(void *tguiobj, void *param);

#endif // GUI_GENERATED_STARTLOGO_H
