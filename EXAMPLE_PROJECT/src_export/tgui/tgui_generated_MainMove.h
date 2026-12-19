// Сгенерировано gui_construct (E5). Ручная правка будет перезаписана.
// Экран «MainMove»: макросы кнопок и объявления generated-структур.
#ifndef GUI_GENERATED_MAINMOVE_H
#define GUI_GENERATED_MAINMOVE_H

#include "tgui.h"
#include "lcd_ui_fonts.h"

// Число кнопок экрана (TG_SCREEN::btns_count, UINT8).
#define TG_BTN_CNT_SCREEN_MAINMOVE 9

// Индексы кнопок в массиве tguiScr<Screen>Buttons[] (порядок отрисовки).
enum
{
	TG_BTN_MAINMOVE_INDCOORD = 0,	// indCoord (button_id = 0)
	TG_BTN_MAINMOVE_BTNSPEED = 1,	// btnSpeed (button_id = 0)
	TG_BTN_MAINMOVE_BTNSTEP = 2,	// btnStep (button_id = 0)
	TG_BTN_MAINMOVE_BTNUP = 3,	// btnUp (button_id = 0)
	TG_BTN_MAINMOVE_BTNDOWN = 4,	// btnDown (button_id = 0)
	TG_BTN_MAINMOVE_BTNABS = 5,	// btnAbs (button_id = 0)
	TG_BTN_MAINMOVE_BTNA = 6,	// btnA (button_id = 0)
	TG_BTN_MAINMOVE_BTNB = 7,	// btnB (button_id = 0)
	TG_BTN_MAINMOVE_BTNC = 8,	// btnC (button_id = 0)
};

extern TG_BUTTON	tguiScrMainMoveButtons[];
extern TG_SCREEN	tguiScreenMainMove;

void _tgui_Generated_MainMoveInit(void);

// Отрисовка экрана с декором: фон → примитивы декора → кнопки.
void _tgui_MainMoveScreenPaint(void *tguiobj, void *param);

#endif // GUI_GENERATED_MAINMOVE_H
