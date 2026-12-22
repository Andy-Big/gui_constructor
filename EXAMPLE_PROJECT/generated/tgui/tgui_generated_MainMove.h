// Сгенерировано gui_construct (E6). Ручная правка будет перезаписана.
// Экран «MainMove»: макросы кнопок и объявления generated-структур.
#ifndef GUI_GENERATED_MAINMOVE_H
#define GUI_GENERATED_MAINMOVE_H

#include "tgui.h"
#include "lcd_ui_fonts.h"

// Число кнопок экрана (TG_SCREEN::btns_count, UINT8).
#define TG_BTN_CNT_SCREEN_MAINMOVE 13

// Индексы кнопок в массиве tguiScr<Screen>Buttons[] (порядок отрисовки).
enum
{
	TG_BTN_MAINMOVE_INDCOORD = 0,	// indCoord (button_id = 0)
	TG_BTN_MAINMOVE_BTNA = 1,	// btnA (button_id = 0)
	TG_BTN_MAINMOVE_BTNB = 2,	// btnB (button_id = 0)
	TG_BTN_MAINMOVE_BTNC = 3,	// btnC (button_id = 0)
	TG_BTN_MAINMOVE_BTNSPEED = 4,	// btnSpeed (button_id = 0)
	TG_BTN_MAINMOVE_BTNSTEP = 5,	// btnStep (button_id = 0)
	TG_BTN_MAINMOVE_BTNUP = 6,	// btnUp (button_id = 0)
	TG_BTN_MAINMOVE_BTNDOWN = 7,	// btnDown (button_id = 0)
	TG_BTN_MAINMOVE_BTNABS = 8,	// btnAbs (button_id = 0)
	TG_BTN_MAINMOVE_LEVEL4 = 9,	// level4 (button_id = 0)
	TG_BTN_MAINMOVE_LEVEL3 = 10,	// level3 (button_id = 0)
	TG_BTN_MAINMOVE_LEVEL2 = 11,	// level2 (button_id = 0)
	TG_BTN_MAINMOVE_LEVEL1 = 12,	// level1 (button_id = 0)
};

extern TG_BUTTON	tguiScrMainMoveButtons[];
extern TG_SCREEN	tguiScreenMainMove;

void _tgui_Generated_MainMoveInit(void);

// Отрисовка экрана: фон (цвет или cimg) → примитивы декора → кнопки.
void _tgui_MainMoveScreenPaint(void *tguiobj, void *param);

#endif // GUI_GENERATED_MAINMOVE_H
