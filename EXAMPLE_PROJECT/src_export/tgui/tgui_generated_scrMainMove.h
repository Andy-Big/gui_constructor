// Сгенерировано gui_construct (E5). Ручная правка будет перезаписана.
// Экран «scrMainMove»: макросы кнопок и объявления generated-структур.
#ifndef GUI_GENERATED_SCRMAINMOVE_H
#define GUI_GENERATED_SCRMAINMOVE_H

#include "tgui.h"
#include "lcd_ui_fonts.h"

// Число кнопок экрана (TG_SCREEN::btns_count, UINT8).
#define TG_BTN_CNT_SCREEN_SCRMAINMOVE 10

// Индексы кнопок в массиве tguiScr<Screen>Buttons[] (порядок отрисовки).
enum
{
	TG_BTN_SCRMAINMOVE_INDCOORD = 0,	// indCoord (button_id = 0)
	TG_BTN_SCRMAINMOVE_INDCOORD_1 = 1,	// indCoord_1 (button_id = 0)
	TG_BTN_SCRMAINMOVE_BTNSPEED = 2,	// btnSpeed (button_id = 0)
	TG_BTN_SCRMAINMOVE_BTNSTEP = 3,	// btnStep (button_id = 0)
	TG_BTN_SCRMAINMOVE_BTNUP = 4,	// btnUp (button_id = 0)
	TG_BTN_SCRMAINMOVE_BTNDOWN = 5,	// btnDown (button_id = 0)
	TG_BTN_SCRMAINMOVE_BTNABS = 6,	// btnAbs (button_id = 0)
	TG_BTN_SCRMAINMOVE_BTNA = 7,	// btnA (button_id = 0)
	TG_BTN_SCRMAINMOVE_BTNB = 8,	// btnB (button_id = 0)
	TG_BTN_SCRMAINMOVE_BTNC = 9,	// btnC (button_id = 0)
};

extern TG_BUTTON	tguiScrscrMainMoveButtons[];
extern TG_SCREEN	tguiScreenscrMainMove;

void _tgui_Generated_scrMainMoveInit(void);

// Отрисовка экрана с декором: фон → примитивы декора → кнопки.
void _tgui_scrMainMoveScreenPaint(void *tguiobj, void *param);

#endif // GUI_GENERATED_SCRMAINMOVE_H
