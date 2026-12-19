// lcd_ui_fonts.h : сгенерировано gui_construct (E5).
// Ручная правка будет перезаписана при следующем экспорте.
// Здесь только шрифты, используемые проектом; порядок и значения
// макросов GUIFNT_* детерминированы (сортировка по имени).
#ifndef GUI_GENERATED_LCDUI_FONTS_H
#define GUI_GENERATED_LCDUI_FONTS_H

#include <stdint.h>
#include <stddef.h>	// NULL для _GetFontByID

typedef uint8_t LCDUI_FONT_TYPE;

typedef struct
{
	const uint16_t	*width;	// ширины глифов (по символу)
	const uint8_t	*data;	// упакованные строки глифов
	const uint8_t	height;	// высота глифа, px
	const uint16_t	symcount;
} LCDUI_FONT;

#define GUIFNT_FONT_FNT12		(LCDUI_FONT_TYPE)0
#define GUIFNT_FONT_FNT12BOLD		(LCDUI_FONT_TYPE)1
#define GUIFNT_FONT_FNT14		(LCDUI_FONT_TYPE)2
#define GUIFNT_FONT_FNT14BOLD		(LCDUI_FONT_TYPE)3
#define GUIFNT_FONT_FNT18		(LCDUI_FONT_TYPE)4
#define GUIFNT_FONT_FNT18BOLD		(LCDUI_FONT_TYPE)5
#define GUIFNT_FONT_FNT24		(LCDUI_FONT_TYPE)6
#define GUIFNT_FONT_FNT24BOLD		(LCDUI_FONT_TYPE)7
#define GUIFNT_FONT_FNT36		(LCDUI_FONT_TYPE)8
#define GUIFNT_FONT_FNT48NUM1_LCD		(LCDUI_FONT_TYPE)9

// Таблицы шрифтов (только используемые).
extern LCDUI_FONT	font_font_fnt12;
extern LCDUI_FONT	font_font_fnt12bold;
extern LCDUI_FONT	font_font_fnt14;
extern LCDUI_FONT	font_font_fnt14bold;
extern LCDUI_FONT	font_font_fnt18;
extern LCDUI_FONT	font_font_fnt18bold;
extern LCDUI_FONT	font_font_fnt24;
extern LCDUI_FONT	font_font_fnt24bold;
extern LCDUI_FONT	font_font_fnt36;
extern LCDUI_FONT	font_font_fnt48num1_lcd;

// Растр шрифта по его идентификатору из generated (GUIFNT_*).
// NULL — идентификатор не входит в экспортированный набор шрифтов.
inline LCDUI_FONT *_GetFontByID(LCDUI_FONT_TYPE id)
{
	switch (id)
	{
		case GUIFNT_FONT_FNT12:
			return &font_font_fnt12;
		case GUIFNT_FONT_FNT12BOLD:
			return &font_font_fnt12bold;
		case GUIFNT_FONT_FNT14:
			return &font_font_fnt14;
		case GUIFNT_FONT_FNT14BOLD:
			return &font_font_fnt14bold;
		case GUIFNT_FONT_FNT18:
			return &font_font_fnt18;
		case GUIFNT_FONT_FNT18BOLD:
			return &font_font_fnt18bold;
		case GUIFNT_FONT_FNT24:
			return &font_font_fnt24;
		case GUIFNT_FONT_FNT24BOLD:
			return &font_font_fnt24bold;
		case GUIFNT_FONT_FNT36:
			return &font_font_fnt36;
		case GUIFNT_FONT_FNT48NUM1_LCD:
			return &font_font_fnt48num1_lcd;
		default:
			return NULL;
	}
}

#endif // GUI_GENERATED_LCDUI_FONTS_H
