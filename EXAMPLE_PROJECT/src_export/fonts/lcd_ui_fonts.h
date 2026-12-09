// lcd_ui_fonts.h : сгенерировано gui_construct (E5).
// Ручная правка будет перезаписана при следующем экспорте.
// Здесь только шрифты, используемые проектом; порядок и значения
// макросов GUIFNT_* детерминированы (сортировка по имени).
#ifndef GUI_GENERATED_LCDUI_FONTS_H
#define GUI_GENERATED_LCDUI_FONTS_H

#include <stdint.h>

typedef uint8_t LCDUI_FONT_TYPE;

typedef struct
{
	const uint16_t	*width;	// ширины глифов (по символу)
	const uint8_t	*data;	// упакованные строки глифов
	const uint8_t	height;	// высота глифа, px
	const uint16_t	symcount;
} LCDUI_FONT;

#define GUIFNT_FONT_FNT11		(LCDUI_FONT_TYPE)0
#define GUIFNT_FONT_FNT12		(LCDUI_FONT_TYPE)1
#define GUIFNT_FONT_FNT12BOLD		(LCDUI_FONT_TYPE)2
#define GUIFNT_FONT_FNT14		(LCDUI_FONT_TYPE)3
#define GUIFNT_FONT_FNT14BOLD		(LCDUI_FONT_TYPE)4
#define GUIFNT_FONT_FNT18BOLD		(LCDUI_FONT_TYPE)5
#define GUIFNT_FONT_FNT24BOLD		(LCDUI_FONT_TYPE)6
#define GUIFNT_FONT_FNT48NUM1_LCD		(LCDUI_FONT_TYPE)7

// Таблицы шрифтов (только используемые).
extern LCDUI_FONT	font_font_fnt11;
extern LCDUI_FONT	font_font_fnt12;
extern LCDUI_FONT	font_font_fnt12bold;
extern LCDUI_FONT	font_font_fnt14;
extern LCDUI_FONT	font_font_fnt14bold;
extern LCDUI_FONT	font_font_fnt18bold;
extern LCDUI_FONT	font_font_fnt24bold;
extern LCDUI_FONT	font_font_fnt48num1_lcd;

#endif // GUI_GENERATED_LCDUI_FONTS_H
