// Сгенерировано gui_construct (E5). Ручная правка будет перезаписана.
// Экран «scrMainMove»: массивы кнопок и инициализация TG_SCREEN/TG_BUTTON.
#include "tgui_generated_scrMainMove.h"
#include "tgui_generated.h"
#include "tgui_defaultfuncs.h"
#include <string.h>
#include "ili9341.h"
// Дисплей прошивки: декор рисуется примитивами библиотеки.
extern LcdILI9341 devLcd;

// Кнопки экрана: порядок = порядок отрисовки (верхний — последним).
// При 0 кнопок размер массива 1: C++ не допускает массив нулевого размера.
TG_BUTTON tguiScrscrMainMoveButtons[TG_BTN_CNT_SCREEN_SCRMAINMOVE > 0 ? TG_BTN_CNT_SCREEN_SCRMAINMOVE : 1];
TG_SCREEN tguiScreenscrMainMove;

// Примитивы фона экрана «scrMainMove» в порядке отрисовки (нижний — первым).
static const TguiGeneratedPrimitive tguiScrscrMainMoveButtonsDecor[] =
{
	{ 0, 1, 1, 14, 0xE77D, 0x4453, 0, 0, 319, 239 },
	{ 2, 2, 1, 0, 0x328B, 0x9535, 238, 0, 238, 180 },
	{ 2, 2, 1, 0, 0x328B, 0x9535, 0, 180, 319, 180 },
};

// Отрисовка экрана «scrMainMove»: фон, декор, затем кнопки.
// Повторяет _tgui_DefaultScreenPaint, но между фоном и кнопками печатает
// примитивы фона; bgimagename до E6 не выгружается (NULL).
void _tgui_scrMainMoveScreenPaint(void *tguiobj, void *param)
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

	// Фон экрана: Fill* красит bgcolor, а не frcolor (как в прошивке).
	devLcd.SetBackColor(thisscr->backcolor);
	devLcd.FillRect(0, 0, devLcd.GetScreenWidth() - 1, devLcd.GetScreenHeight() - 1);

	// Декор — часть фона, поэтому до кнопок.
	TGUI_GeneratedDrawDecor(tguiScrscrMainMoveButtonsDecor, (uint16_t)(sizeof(tguiScrscrMainMoveButtonsDecor) / sizeof(tguiScrscrMainMoveButtonsDecor[0])));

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

// Заполнить экран «scrMainMove» значениями проекта.
// Вызывается из TGUI_InitGenerated(); повторный вызов безопасен.
void _tgui_Generated_scrMainMoveInit(void)
{
	TG_SCREEN *tgs = &tguiScreenscrMainMove;

	memset(tgs, 0, sizeof(TG_SCREEN));

	tgs->prevscreen = NULL;
	tgs->btns_count = (uint8_t)TG_BTN_CNT_SCREEN_SCRMAINMOVE;
	tgs->buttons = tguiScrscrMainMoveButtons;
	tgs->font = GUIFNT_FONT_FNT12;
	tgs->textcolor = LCD_RGB(0x002429);
	tgs->backcolor = LCD_RGB(0x000000);
	// tgs->bgimagename = NULL: изображения не выгружаются до E6 (memset).
	tgs->funcs._callpaint = _tgui_scrMainMoveScreenPaint;
	tgs->funcs._process = _tgui_DefaultScreenProcess;

	// indCoord
	{
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_INDCOORD];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 40;
		tgb->position.top = 52;
		tgb->position.right = 209;
		tgb->position.bottom = 101;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"-217.4";
		tgb->textposition.left = 40;
		tgb->textposition.top = 52;
		tgb->textposition.right = 209;
		tgb->textposition.bottom = 101;
		tgb->font = GUIFNT_FONT_FNT48NUM1_LCD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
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
		tgb->corner_radius = 3;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_NONE;
		tgb->textoptions.textalign_h = HTA_RIGHT;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// indCoord_1
	{
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_INDCOORD_1];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 45;
		tgb->position.top = 5;
		tgb->position.right = 144;
		tgb->position.bottom = 24;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"Движение";
		tgb->textposition.left = 45;
		tgb->textposition.top = 5;
		tgb->textposition.right = 144;
		tgb->textposition.bottom = 24;
		tgb->font = GUIFNT_FONT_FNT18BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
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
		tgb->corner_radius = 3;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_NONE;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnSpeed
	{
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_BTNSPEED];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 56;
		tgb->position.top = 120;
		tgb->position.right = 139;
		tgb->position.bottom = 169;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"30 мм/с";
		tgb->textposition.left = 56;
		tgb->textposition.top = 120;
		tgb->textposition.right = 139;
		tgb->textposition.bottom = 169;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0xB5CAD6);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnStep
	{
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_BTNSTEP];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 149;
		tgb->position.top = 120;
		tgb->position.right = 232;
		tgb->position.bottom = 169;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"5 мм";
		tgb->textposition.left = 149;
		tgb->textposition.top = 120;
		tgb->textposition.right = 232;
		tgb->textposition.bottom = 169;
		tgb->font = GUIFNT_FONT_FNT18BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0xB5CAD6);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnUp
	{
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_BTNUP];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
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
		tgb->font = GUIFNT_FONT_FNT12BOLD;
		tgb->textcolor_en = LCD_RGB(0xC5E7EF);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x8486E6);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = btnUp_PressFunc;
		tgb->funcs._call_longpress = btnUp_LongpressFunc;
		tgb->funcs._call_process = btnUp_ProcessFunc;
	}

	// btnDown
	{
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_BTNDOWN];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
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
		tgb->font = GUIFNT_FONT_FNT12BOLD;
		tgb->textcolor_en = LCD_RGB(0xC5E7EF);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x8486E6);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnAbs
	{
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_BTNABS];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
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
		tgb->font = GUIFNT_FONT_FNT24BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0x94D28C);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnA
	{
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_BTNA];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 9;
		tgb->position.top = 187;
		tgb->position.right = 104;
		tgb->position.bottom = 229;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"(A) Режим";
		tgb->textposition.left = 9;
		tgb->textposition.top = 187;
		tgb->textposition.right = 104;
		tgb->textposition.bottom = 229;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0xCEDBDE);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x9CAEB5);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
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
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_BTNB];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 115;
		tgb->position.top = 187;
		tgb->position.right = 210;
		tgb->position.bottom = 229;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"(B) Скор.";
		tgb->textposition.left = 115;
		tgb->textposition.top = 187;
		tgb->textposition.right = 210;
		tgb->textposition.bottom = 229;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0x003D4A);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0xCEDBDE);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x9CAEB5);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

	// btnC
	{
		TG_BUTTON *tgb = &tguiScrscrMainMoveButtons[TG_BTN_SCRMAINMOVE_BTNC];
		memset(tgb, 0, sizeof(TG_BUTTON));
		// bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 219;
		tgb->position.top = 187;
		tgb->position.right = 314;
		tgb->position.bottom = 229;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)"(C) СТОП";
		tgb->textposition.left = 219;
		tgb->textposition.top = 187;
		tgb->textposition.right = 314;
		tgb->textposition.bottom = 229;
		tgb->font = GUIFNT_FONT_FNT14BOLD;
		tgb->textcolor_en = LCD_RGB(0xFFFFFF);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0xA56563);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x9CAEB5);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 10;
		tgb->border_width = 1;
		// options: active/pressed/disabled/needrepaint — состояние выполнения,
		// в generated не присваиваются (остаются 0 после memset).
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_CENTER;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = _tgui_DefaultButtonProcess;
	}

}
