// Сгенерировано gui_construct (E5). Ручная правка будет перезаписана.
// Экран «scrMainMove»: макросы кнопок и объявления generated-структур.
#ifndef GUI_GENERATED_SCRMAINMOVE_H
#define GUI_GENERATED_SCRMAINMOVE_H

#include "tgui.h"
#include "lcd_ui_fonts.h"

// Число кнопок экрана (TG_SCREEN::btns_count, UINT8).
#define TG_BTN_CNT_SCREEN_SCRMAINMOVE 10

// Идентификаторы кнопок экрана (TG_BUTTON::button_id).
#define TG_BTN_SCRMAINMOVE_INDCOORD 0	// indCoord
#define TG_BTN_SCRMAINMOVE_INDCOORD_1 0	// indCoord_1
#define TG_BTN_SCRMAINMOVE_BTNSPEED 0	// btnSpeed
#define TG_BTN_SCRMAINMOVE_BTNSTEP 0	// btnStep
#define TG_BTN_SCRMAINMOVE_BTNUP 0	// btnUp
#define TG_BTN_SCRMAINMOVE_BTNDOWN 0	// btnDown
#define TG_BTN_SCRMAINMOVE_BTNABS 0	// btnAbs
#define TG_BTN_SCRMAINMOVE_BTNA 0	// btnA
#define TG_BTN_SCRMAINMOVE_BTNB 0	// btnB
#define TG_BTN_SCRMAINMOVE_BTNC 0	// btnC

extern TG_BUTTON	tguiScrscrMainMoveButtons[];
extern TG_SCREEN	tguiScreenscrMainMove;

void _tgui_Generated_scrMainMoveInit(void);

// Отрисовка экрана с декором: фон → примитивы декора → кнопки.
void _tgui_scrMainMoveScreenPaint(void *tguiobj, void *param);

#endif // GUI_GENERATED_SCRMAINMOVE_H
