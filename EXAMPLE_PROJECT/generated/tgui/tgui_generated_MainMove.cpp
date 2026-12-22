// Сгенерировано gui_construct (E6). Ручная правка будет перезаписана.
// Экран «MainMove»: массивы кнопок и инициализация TG_SCREEN/TG_BUTTON.
#include "tgui_generated_MainMove.h"
#include "tgui_generated.h"
#include "tgui_defaultfuncs.h"
#include <string.h>
#include "ili9341.h"
// Дисплей прошивки: фон/декор рисуется примитивами библиотеки.
extern LcdILI9341 devLcd;

// Кнопки экрана: порядок = порядок отрисовки (верхний — последним).
// При 0 кнопок размер массива 1: C++ не допускает массив нулевого размера.
TG_BUTTON tguiScrMainMoveButtons[TG_BTN_CNT_SCREEN_MAINMOVE > 0 ? TG_BTN_CNT_SCREEN_MAINMOVE : 1];
TG_SCREEN tguiScreenMainMove;

// Примитивы фона экрана «MainMove» в порядке отрисовки (нижний — первым).
static const TguiGeneratedPrimitive tguiScrMainMoveDecor[] =
{
	{ 2, 2, 2, 0, 0x328B, 0x6B8E, 238, 0, 238, 180, NULL, 0xFF, 0, 0, NULL },
	{ 2, 2, 2, 0, 0x328B, 0x6B8E, 0, 180, 319, 180, NULL, 0xFF, 0, 0, NULL },
	{ 3, 1, 0, 0, 0xEF5B, 0x3A8A, 30, 6, 134, 25, (char*)"ДВИЖЕНИЕ", GUIFNT_FONT_FNT18, 1, 0, NULL },
	{ 4, 1, 0, 0, 0x328B, 0x4453, 6, 13, 25, 167, NULL, 0xFF, 0, 0, (const uint8_t*)img_levels },
};

// Отрисовка экрана «MainMove»: фон, декор, затем кнопки.
// Повторяет _tgui_DefaultScreenPaint, но фон-картинка рисуется через
// _tgui_DrawCimg((uint8_t*)thisscr->bgimagename, 0, 0), а декор — до кнопок.
void _tgui_MainMoveScreenPaint(void *tguiobj, void *param)
{
	TG_SCREEN *thisscr = (TG_SCREEN*)tguiobj;
	uint16_t oldcolor;
	uint16_t oldbackcolor;
	LCDUI_FONT_TYPE oldfont;
	uint8_t i;

	(void)param;

	oldcolor = devLcd.GetCurrentColor();
	oldbackcolor = devLcd.GetCurrentBackColor();
	oldfont = devLcd.GetCurrentFont();

	if (thisscr->bgimagename != NULL)
	{
		// Фон-картинка: cimg-массив из images/<name>.cpp, от (0, 0), без заливки.
		_tgui_DrawCimg((uint8_t*)thisscr->bgimagename, 0, 0);
	}
	else
	{
		// Фон экрана: Fill* красит bgcolor, а не frcolor (как в прошивке).
		devLcd.SetBackColor(thisscr->backcolor);
		devLcd.FillRect(0, 0, devLcd.GetScreenWidth() - 1, devLcd.GetScreenHeight() - 1);
	}

	// Декор — часть фона, поэтому до кнопок.
	TGUI_GeneratedDrawDecor(tguiScrMainMoveDecor, (uint16_t)(sizeof(tguiScrMainMoveDecor) / sizeof(tguiScrMainMoveDecor[0])));

	for (i = 0; i < thisscr->btns_count; i++)
	{
		if (thisscr->buttons[i].funcs._call_paint != NULL)
			thisscr->buttons[i].funcs._call_paint(&(thisscr->buttons[i]), 0);
		thisscr->buttons[i].options.needrepaint = 0;
	}

	devLcd.SetColor(oldcolor);
	devLcd.SetBackColor(oldbackcolor);
	devLcd.SetFont(oldfont);
}

// Заполнить экран «MainMove» значениями проекта.
// Вызывается из TGUI_InitGenerated(); повторный вызов безопасен.
void _tgui_Generated_MainMoveInit(void)
{
	TG_SCREEN *tgs = &tguiScreenMainMove;

	memset(tgs, 0, sizeof(TG_SCREEN));

	tgs->prevscreen = NULL;
	tgs->btns_count = (uint8_t)TG_BTN_CNT_SCREEN_MAINMOVE;
	tgs->buttons = tguiScrMainMoveButtons;
	tgs->font = GUIFNT_FONT_FNT12;
	tgs->textcolor = LCD_RGB(0x002429);
	tgs->backcolor = LCD_RGB(0xEFEBDE);
	tgs->bgimagename = NULL;
	tgs->funcs._callpaint = _tgui_MainMoveScreenPaint;
	tgs->funcs._process = _tgui_DefaultScreenProcess;

	// indCoord
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_INDCOORD];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 35;
		tgb->position.top = 40;
		tgb->position.right = 229;
		tgb->position.bottom = 97;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"216.3";
		tgb->textposition.left = 35;
		tgb->textposition.top = 40;
		tgb->textposition.right = 228;
		tgb->textposition.bottom = 97;
		tgb->font = GUIFNT_FONT_FNT48NUM1_LCD;
		tgb->textcolor_en = LCD_RGB(0x006500);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0xCECECE);
		tgb->backcolor_press = LCD_RGB(0xEFEBDE);
		tgb->backcolor_dis = LCD_RGB(0xEFEBDE);
		tgb->backcolor_act = LCD_RGB(0xEFEBDE);
		tgb->btnbordercolor_en = LCD_RGB(0x636563);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 3;
		tgb->border_width = 1;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 0;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_RIGHT;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = indCoord_ProcessFunc;
	}

	// btnA
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_BTNA];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 9;
		tgb->position.top = 187;
		tgb->position.right = 104;
		tgb->position.bottom = 229;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"Меню";
		tgb->textposition.left = 9;
		tgb->textposition.top = 187;
		tgb->textposition.right = 104;
		tgb->textposition.bottom = 229;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x9CBED6);
		tgb->backcolor_press = LCD_RGB(0x004D84);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x003542);
		tgb->btnbordercolor_press = LCD_RGB(0x292D29);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = btnAPressFunc;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnB
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_BTNB];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 115;
		tgb->position.top = 187;
		tgb->position.right = 210;
		tgb->position.bottom = 229;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"Шаг";
		tgb->textposition.left = 115;
		tgb->textposition.top = 187;
		tgb->textposition.right = 210;
		tgb->textposition.bottom = 229;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x9CBED6);
		tgb->backcolor_press = LCD_RGB(0x004D84);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x003542);
		tgb->btnbordercolor_press = LCD_RGB(0x292D29);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = btnB_PressFunc;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnC
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_BTNC];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 219;
		tgb->position.top = 187;
		tgb->position.right = 314;
		tgb->position.bottom = 229;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"СТОП";
		tgb->textposition.left = 219;
		tgb->textposition.top = 187;
		tgb->textposition.right = 314;
		tgb->textposition.bottom = 229;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0xFFFFFF);
		tgb->textcolor_press = LCD_RGB(0x000000);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x7B0400);
		tgb->backcolor_press = LCD_RGB(0xFF4142);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x292D29);
		tgb->btnbordercolor_press = LCD_RGB(0x292D29);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = btnC_PressFunc;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnSpeed
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_BTNSPEED];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 35;
		tgb->position.top = 120;
		tgb->position.right = 128;
		tgb->position.bottom = 169;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"30 мм/с";
		tgb->textposition.left = 35;
		tgb->textposition.top = 120;
		tgb->textposition.right = 128;
		tgb->textposition.bottom = 169;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x9CBED6);
		tgb->backcolor_press = LCD_RGB(0x004D84);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x003542);
		tgb->btnbordercolor_press = LCD_RGB(0x292D29);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = btnSpeed_PressFunc;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = btnSpeed_ProcessFunc;
	}

	// btnStep
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_BTNSTEP];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 137;
		tgb->position.top = 120;
		tgb->position.right = 230;
		tgb->position.bottom = 169;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"5 мм";
		tgb->textposition.left = 137;
		tgb->textposition.top = 120;
		tgb->textposition.right = 230;
		tgb->textposition.bottom = 169;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x9CBED6);
		tgb->backcolor_press = LCD_RGB(0x004D84);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x003542);
		tgb->btnbordercolor_press = LCD_RGB(0x292D29);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = btnStep_PressFunc;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = btnStep_ProcessFunc;
	}

	// btnUp
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_BTNUP];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 244;
		tgb->position.top = 8;
		tgb->position.right = 311;
		tgb->position.bottom = 60;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"UP";
		tgb->textposition.left = 244;
		tgb->textposition.top = 8;
		tgb->textposition.right = 311;
		tgb->textposition.bottom = 60;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0xEFEBCE);
		tgb->textcolor_press = LCD_RGB(0x001C84);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x21597B);
		tgb->backcolor_press = LCD_RGB(0x42AEFF);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x292D29);
		tgb->btnbordercolor_press = LCD_RGB(0x292D29);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = btnUp_PressFunc;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnDown
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_BTNDOWN];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 244;
		tgb->position.top = 118;
		tgb->position.right = 311;
		tgb->position.bottom = 170;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"DOWN";
		tgb->textposition.left = 244;
		tgb->textposition.top = 118;
		tgb->textposition.right = 311;
		tgb->textposition.bottom = 170;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0xEFEBCE);
		tgb->textcolor_press = LCD_RGB(0x001C84);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x21597B);
		tgb->backcolor_press = LCD_RGB(0x42AEFF);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x292D29);
		tgb->btnbordercolor_press = LCD_RGB(0x292D29);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = btnDown_PressFunc;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnAbs
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_BTNABS];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 244;
		tgb->position.top = 67;
		tgb->position.right = 311;
		tgb->position.bottom = 109;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"ABS";
		tgb->textposition.left = 244;
		tgb->textposition.top = 67;
		tgb->textposition.right = 311;
		tgb->textposition.bottom = 109;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0xFFFFFF);
		tgb->textcolor_press = LCD_RGB(0x000000);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x006500);
		tgb->backcolor_press = LCD_RGB(0x00D700);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x292D29);
		tgb->btnbordercolor_press = LCD_RGB(0x292D29);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = btnAbs_PressFunc;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = btnAbs_ProcessFunc;
	}

	// level4
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_LEVEL4];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = (char*)img_levelred;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 6;
		tgb->position.top = 13;
		tgb->position.right = 25;
		tgb->position.bottom = 31;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = NULL;
		tgb->textposition.left = 6;
		tgb->textposition.top = 13;
		tgb->textposition.right = 25;
		tgb->textposition.bottom = 31;
		tgb->font = GUIFNT_FONT_FNT12;
		tgb->textcolor_en = LCD_RGB(0xEFF77B);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x31515A);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 0;
		tgb->border_width = 0;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 1;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_IMAGE;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = level4_ProcessFunc;
	}

	// level3
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_LEVEL3];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = (char*)img_levelgreen;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 6;
		tgb->position.top = 59;
		tgb->position.right = 25;
		tgb->position.bottom = 77;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = NULL;
		tgb->textposition.left = 6;
		tgb->textposition.top = 59;
		tgb->textposition.right = 25;
		tgb->textposition.bottom = 77;
		tgb->font = GUIFNT_FONT_FNT12;
		tgb->textcolor_en = LCD_RGB(0xEFF77B);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x31515A);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 0;
		tgb->border_width = 0;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 1;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_IMAGE;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = level3_ProcessFunc;
	}

	// level2
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_LEVEL2];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = (char*)img_levelgreen;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 6;
		tgb->position.top = 104;
		tgb->position.right = 25;
		tgb->position.bottom = 122;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = NULL;
		tgb->textposition.left = 6;
		tgb->textposition.top = 104;
		tgb->textposition.right = 25;
		tgb->textposition.bottom = 122;
		tgb->font = GUIFNT_FONT_FNT12;
		tgb->textcolor_en = LCD_RGB(0xEFF77B);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x31515A);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 0;
		tgb->border_width = 0;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 1;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_IMAGE;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = level2_ProcessFunc;
	}

	// level1
	{
		TG_BUTTON *tgb = &tguiScrMainMoveButtons[TG_BTN_MAINMOVE_LEVEL1];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = (char*)img_levelred;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 6;
		tgb->position.top = 149;
		tgb->position.right = 25;
		tgb->position.bottom = 167;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = NULL;
		tgb->textposition.left = 6;
		tgb->textposition.top = 149;
		tgb->textposition.right = 25;
		tgb->textposition.bottom = 167;
		tgb->font = GUIFNT_FONT_FNT12;
		tgb->textcolor_en = LCD_RGB(0xEFF77B);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x31515A);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 0;
		tgb->border_width = 0;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 1;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_IMAGE;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = level1_ProcessFunc;
	}

}
