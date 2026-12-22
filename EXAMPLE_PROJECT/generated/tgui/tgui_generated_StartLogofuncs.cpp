// Сгенерировано gui_construct (E6). Файл создаётся ОДИН РАЗ:
// экспорт его не перезаписывает — реализуйте обработчики здесь.
#include "tgui_generated_StartLogo.h"
#include "tgui_generated_StartLogofuncs.h"
#include "tgui_defaultfuncs.h"

char LoadAnim_Symbols[32];


void LoadAnim_ProcessFunc(void *tguiobj, void *param)
{
	(void)tguiobj;
	(void)param;

	TG_BUTTON *tgb = &tguiScrStartLogoButtons[TG_BTN_STARTLOGO_LOADANIM];

	if (tgb->text != LoadAnim_Symbols)
	{
		strcpy(LoadAnim_Symbols, ".");
		tgb->text = LoadAnim_Symbols;
	}
	else
	{
		// Меняем символ прогресса загрузки
		strcat(LoadAnim_Symbols, ".");
		tgb->text = LoadAnim_Symbols;
	}
	tgb->options.needrepaint = true;

	_tgui_DefaultButtonProcess(tguiobj, param);
}

