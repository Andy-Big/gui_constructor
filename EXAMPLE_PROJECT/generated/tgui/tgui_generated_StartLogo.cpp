// Сгенерировано gui_construct (E6). Ручная правка будет перезаписана.
// Экран «StartLogo»: массивы кнопок и инициализация TG_SCREEN/TG_BUTTON.
#include "tgui_generated_StartLogo.h"
#include "tgui_generated.h"
#include "tgui_defaultfuncs.h"
#include <string.h>
#include "ili9341.h"
// Дисплей прошивки: фон/декор рисуется примитивами библиотеки.
extern LcdILI9341 devLcd;

// Кнопки экрана: порядок = порядок отрисовки (верхний — последним).
// При 0 кнопок размер массива 1: C++ не допускает массив нулевого размера.
TG_BUTTON tguiScrStartLogoButtons[TG_BTN_CNT_SCREEN_STARTLOGO > 0 ? TG_BTN_CNT_SCREEN_STARTLOGO : 1];
TG_SCREEN tguiScreenStartLogo;

// Примитивы фона экрана «StartLogo» в порядке отрисовки (нижний — первым).
static const TguiGeneratedPrimitive tguiScrStartLogoDecor[] =
{
	{ 3, 1, 0, 0, 0xE71A, 0x1187, 135, 92, 184, 111, (char*)"v1.0", GUIFNT_FONT_FNT18, 1, 1, NULL },
	{ 3, 1, 0, 0, 0xE71A, 0x0000, 80, 168, 169, 187, (char*)"Загрузка", GUIFNT_FONT_FNT18, 1, 1, NULL },
	{ 0, 2, 2, 15, 0x328B, 0x8800, 30, 20, 289, 129, NULL, 0xFF, 0, 0, NULL },
	{ 4, 1, 0, 0, 0x328B, 0x4453, 70, 40, 253, 82, NULL, 0xFF, 0, 0, (const uint8_t*)img_logoname },
};

// Отрисовка экрана «StartLogo»: фон, декор, затем кнопки.
// Повторяет _tgui_DefaultScreenPaint, но фон-картинка рисуется через
// _tgui_DrawCimg((uint8_t*)thisscr->bgimagename, 0, 0), а декор — до кнопок.
void _tgui_StartLogoScreenPaint(void *tguiobj, void *param)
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
	TGUI_GeneratedDrawDecor(tguiScrStartLogoDecor, (uint16_t)(sizeof(tguiScrStartLogoDecor) / sizeof(tguiScrStartLogoDecor[0])));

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

// Заполнить экран «StartLogo» значениями проекта.
// Вызывается из TGUI_InitGenerated(); повторный вызов безопасен.
void _tgui_Generated_StartLogoInit(void)
{
	TG_SCREEN *tgs = &tguiScreenStartLogo;

	memset(tgs, 0, sizeof(TG_SCREEN));

	tgs->prevscreen = NULL;
	tgs->btns_count = (uint8_t)TG_BTN_CNT_SCREEN_STARTLOGO;
	tgs->buttons = tguiScrStartLogoButtons;
	tgs->font = GUIFNT_FONT_FNT12;
	tgs->textcolor = LCD_RGB(0x002429);
	tgs->backcolor = LCD_RGB(0xE6E3D6);
	tgs->bgimagename = NULL;
	tgs->funcs._callpaint = _tgui_StartLogoScreenPaint;
	tgs->funcs._process = _tgui_DefaultScreenProcess;

	// LoadAnim
	{
		TG_BUTTON *tgb = &tguiScrStartLogoButtons[TG_BTN_STARTLOGO_LOADANIM];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = NULL;
		tgb->bgimagename_press = NULL;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = 0;
		tgb->group_id = 0;
		tgb->position.left = 167;
		tgb->position.top = 168;
		tgb->position.right = 291;
		tgb->position.bottom = 187;
		tgb->parentscreen = tgs;
		tgb->childscreen = NULL;
		tgb->text = (char*)".";
		tgb->textposition.left = 167;
		tgb->textposition.top = 168;
		tgb->textposition.right = 291;
		tgb->textposition.bottom = 187;
		tgb->font = GUIFNT_FONT_FNT18;
		tgb->textcolor_en = LCD_RGB(0x000000);
		tgb->textcolor_press = LCD_RGB(0xFFFFC5);
		tgb->textcolor_dis = LCD_RGB(0x636163);
		tgb->textcolor_act = LCD_RGB(0xFFFFC5);
		tgb->backcolor_en = LCD_RGB(0xE6E3D6);
		tgb->backcolor_press = LCD_RGB(0x52868C);
		tgb->backcolor_dis = LCD_RGB(0x3A3D3A);
		tgb->backcolor_act = LCD_RGB(0x52868C);
		tgb->btnbordercolor_en = LCD_RGB(0x428A9C);
		tgb->btnbordercolor_press = LCD_RGB(0x73BACE);
		tgb->btnbordercolor_dis = LCD_RGB(0x3A3D3A);
		tgb->btnbordercolor_act = LCD_RGB(0x73BACE);
		tgb->corner_radius = 3;
		tgb->border_width = 0;
		// options.active/pressed/disabled — начальное состояние из свойства
		// «Состояние отображения» элемента (взаимоисключающие значения 0/1).
		tgb->options.active = 0;
		tgb->options.pressed = 0;
		tgb->options.disabled = 0;
		// options.needrepaint — служебный флаг выполнения, остаётся 0 после memset.
		tgb->options.repaintonpress = 1;
		tgb->options.bgpaint = BGP_FILL;
		tgb->textoptions.textalign_h = HTA_LEFT;
		tgb->textoptions.textalign_v = VTA_CENTER;
		tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
		tgb->funcs._call_press = NULL;
		tgb->funcs._call_longpress = NULL;
		tgb->funcs._call_process = LoadAnim_ProcessFunc;
	}

}
