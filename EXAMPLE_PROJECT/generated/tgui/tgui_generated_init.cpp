// tgui_generated_init.cpp : сгенерировано gui_construct (E6).
// Ручная правка будет перезаписана при следующем экспорте.

#include "tgui_generated.h"
#include "tgui_generated_MainMove.h"
#include "tgui_generated_StartLogo.h"
#include "tgui_defaultfuncs.h"
#include <string.h>

// Дисплей прошивки: декор рисуется теми же примитивами, что и элементы.
extern LcdILI9341 devLcd;

// Применить «Настройки GUI» проекта к глобальной TG_CONFIG.
// Вызывать в TGUI_Init() после обнуления tgc и до настройки message box.
void TGUI_ApplyGeneratedConfig(void)
{
	tguiDefaultConfig.scrtextcolor = LCD_RGB(0x002429);
	tguiDefaultConfig.scrbackcolor = LCD_RGB(0x000000);
	tguiDefaultConfig.scrfont = GUIFNT_FONT_FNT12;

	tguiDefaultConfig.btntextcolor_en = LCD_RGB(0xEFF77B);
	tguiDefaultConfig.btntextcolor_press = LCD_RGB(0xFFFFC5);
	tguiDefaultConfig.btntextcolor_dis = LCD_RGB(0x636163);
	tguiDefaultConfig.btntextcolor_act = LCD_RGB(0xFFFFC5);
	tguiDefaultConfig.btnbackcolor_en = LCD_RGB(0x31515A);
	tguiDefaultConfig.btnbackcolor_press = LCD_RGB(0x52868C);
	tguiDefaultConfig.btnbackcolor_dis = LCD_RGB(0x3A3D3A);
	tguiDefaultConfig.btnbackcolor_act = LCD_RGB(0x52868C);
	tguiDefaultConfig.btnbordercolor_en = LCD_RGB(0x428A9C);
	tguiDefaultConfig.btnbordercolor_press = LCD_RGB(0x73BACE);
	tguiDefaultConfig.btnbordercolor_dis = LCD_RGB(0x3A3D3A);
	tguiDefaultConfig.btnbordercolor_act = LCD_RGB(0x73BACE);
	tguiDefaultConfig.btnfont = GUIFNT_FONT_FNT12;
	tguiDefaultConfig.btncorner_radius = 3;
	tguiDefaultConfig.btnborder_width = 1;

	tguiDefaultConfig.mb_text_font = GUIFNT_FONT_FNT14;
	tguiDefaultConfig.mb_capt_font = GUIFNT_FONT_FNT14;
	tguiDefaultConfig.mb_text_color = LCD_RGB(0x000000);
	tguiDefaultConfig.mb_box_backcolor = LCD_RGB(0xEFEFEF);
	tguiDefaultConfig.mb_capt_textcolor = LCD_RGB(0xFFFFFF);
	tguiDefaultConfig.mb_capt_backcolor = LCD_RGB(0x0069A5);
}

// Инициализировать все сгенерированные экраны.
// Вызывать после TGUI_ApplyGeneratedConfig(); активный экран назначает прошивка.
void TGUI_InitGenerated(void)
{
	_tgui_Generated_MainMoveInit();
	_tgui_Generated_StartLogoInit();
}

// Нарисовать примитивы декора. Цвета выставляются перед каждым примитивом:
// заливка — bgcolor (SetBackColor), контур/линия — frcolor (SetColor).
// Комбинированный стиль Fill|Border использует DrawFill*: библиотека
// заливает силуэт frcolor и внутренность bgcolor (plan.md §7.5.3).
void TGUI_GeneratedDrawDecor(const TguiGeneratedPrimitive *items, uint16_t count)
{
	uint16_t i;

	for (i = 0; i < count; i++)
	{
		const TguiGeneratedPrimitive *p = &items[i];
		const uint8_t fill = (uint8_t)(p->style & 0x01);	// заливка
		const uint8_t border = (uint8_t)(p->style & 0x02);	// контур

		switch (p->kind)
		{
		case 0:	// прямоугольник; radius > 0 — скруглённые углы
			if (p->radius > 0)
			{
				if (fill && border)
				{
					devLcd.SetColor(p->colorBorder);
					devLcd.SetBackColor(p->colorFill);
					devLcd.DrawFillRoundRect(p->x1, p->y1, p->x2, p->y2, (int16_t)p->radius, p->borderWidth);
				}
				else if (fill)
				{
					devLcd.SetBackColor(p->colorFill);
					devLcd.FillRoundRect(p->x1, p->y1, p->x2, p->y2, (int16_t)p->radius);
				}
				else if (border)
				{
					devLcd.SetColor(p->colorBorder);
					devLcd.DrawRoundRect(p->x1, p->y1, p->x2, p->y2, (int16_t)p->radius, p->borderWidth);
				}
			}
			else
			{
				if (fill && border)
				{
					devLcd.SetColor(p->colorBorder);
					devLcd.SetBackColor(p->colorFill);
					devLcd.DrawFillRect(p->x1, p->y1, p->x2, p->y2, p->borderWidth);
				}
				else if (fill)
				{
					devLcd.SetBackColor(p->colorFill);
					devLcd.FillRect(p->x1, p->y1, p->x2, p->y2);
				}
				else if (border)
				{
					devLcd.SetColor(p->colorBorder);
					devLcd.DrawRect(p->x1, p->y1, p->x2, p->y2, p->borderWidth);
				}
			}
			break;

		case 1:	// круг: (x1, y1) — центр, radius — радиус
			if (fill && border)
			{
				devLcd.SetColor(p->colorBorder);
				devLcd.SetBackColor(p->colorFill);
				devLcd.DrawFillCircle(p->x1, p->y1, (int16_t)p->radius, p->borderWidth);
			}
			else if (fill)
			{
				devLcd.SetBackColor(p->colorFill);
				devLcd.FillCircle(p->x1, p->y1, (int16_t)p->radius);
			}
			else if (border)
			{
				devLcd.SetColor(p->colorBorder);
				devLcd.DrawCircle((uint16_t)p->x1, (uint16_t)p->y1, (uint16_t)p->radius, p->borderWidth);
			}
			break;

		case 2:	// линия: цвет и толщина, заливки у линии нет
			devLcd.SetColor(p->colorBorder);
			devLcd.DrawLine((uint16_t)p->x1, (uint16_t)p->y1, (uint16_t)p->x2, (uint16_t)p->y2, p->borderWidth);
			break;

		case 3:	// текст: регион заливается colorFill, надпись — colorBorder
		{
			TG_RECT trect;
			TG_TEXTOPTIONS topt;
			trect.left = p->x1;
			trect.top = p->y1;
			trect.right = p->x2;
			trect.bottom = p->y2;
			memset(&topt, 0, sizeof(topt));
			topt.textalign_h = (p->alignH == 1) ? HTA_CENTER : ((p->alignH == 2) ? HTA_RIGHT : HTA_LEFT);
			topt.textalign_v = (p->alignV == 1) ? VTA_CENTER : ((p->alignV == 2) ? VTA_BOTTOM : VTA_TOP);
			// Фон региона — непрозрачный прямоугольник примитива (как на МК).
			devLcd.SetBackColor(p->colorFill);
			devLcd.FillRect(p->x1, p->y1, p->x2, p->y2);
			devLcd.SetColor(p->colorBorder);
			devLcd.SetFont((LCDUI_FONT_TYPE)p->font);
			_tgui_DrawStringInRect((char*)p->text, &trect, &topt, LCDUI_TEXT_REGULAR);
			break;
		}

		case 4:	// изображение: массив cimg, (x1, y1) — левый верхний угол
			_tgui_DrawCimg((uint8_t*)p->image, p->x1, p->y1);
			break;

		default:
			break;
		}
	}
}
