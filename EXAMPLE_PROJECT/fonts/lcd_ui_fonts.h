#ifndef __LCDUI_FONTS_H
#define __LCDUI_FONTS_H

#include "includes.h"




typedef struct
{
	const uint16_t		*width;
	const uint8_t		*data;
	const uint8_t		height;
	const uint16_t		symcount;
} LCDUI_FONT;





//==============================================================================
// Always enabled!
#define LCDUI_FONT_H12			(uint8_t)0

#define LCDUI_FONT_H11			(uint8_t)1
//#define LCDUI_FONT_H11BOLD		(uint8_t)2
//#define LCDUI_FONT_H12BOLD		(uint8_t)3
#define LCDUI_FONT_H14			(uint8_t)4
//#define LCDUI_FONT_H14BOLD		(uint8_t)5
#define LCDUI_FONT_H18			(uint8_t)6
#define LCDUI_FONT_H18BOLD		(uint8_t)7
#define LCDUI_FONT_H24			(uint8_t)8
#define LCDUI_FONT_H24BOLD		(uint8_t)9
#define LCDUI_FONT_H27NUM		(uint8_t)10
//#define LCDUI_FONT_H36			(uint8_t)11
//#define LCDUI_FONT_H36NUM		(uint8_t)12
//#define LCDUI_FONT_H170NUM_LCD	(uint8_t)13
#define LCDUI_FONT_H48NUM1_LCD	(uint8_t)14
//#define LCDUI_FONT_H36NUM_LCD		(uint8_t)15

#ifdef LCDUI_FONT_H11
  extern LCDUI_FONT		font_fnt11;
#endif
#ifdef LCDUI_FONT_H11BOLD
  extern LCDUI_FONT		font_fnt11bold;
#endif
  extern LCDUI_FONT		font_fnt12;
#ifdef LCDUI_FONT_H12BOLD
  extern LCDUI_FONT		font_fnt12bold;
#endif
#ifdef LCDUI_FONT_H14
  extern LCDUI_FONT		font_fnt14;
#endif
#ifdef LCDUI_FONT_H14BOLD
  extern LCDUI_FONT		font_fnt14bold;
#endif
#ifdef LCDUI_FONT_H18
  extern LCDUI_FONT		font_fnt18;
#endif
#ifdef LCDUI_FONT_H18BOLD
  extern LCDUI_FONT		font_fnt18bold;
#endif
#ifdef LCDUI_FONT_H24
  extern LCDUI_FONT		font_fnt24;
#endif
#ifdef LCDUI_FONT_H24BOLD
  extern LCDUI_FONT		font_fnt24bold;
#endif
#ifdef LCDUI_FONT_H27NUM
  extern LCDUI_FONT		font_fnt27num;
#endif
#ifdef LCDUI_FONT_H36
  extern LCDUI_FONT		font_fnt36;
#endif
#ifdef LCDUI_FONT_H36NUM
  extern LCDUI_FONT		font_fnt36num;
#endif
#ifdef LCDUI_FONT_H36NUM
  extern LCDUI_FONT		font_fnt36num_lcd;
#endif
#ifdef LCDUI_FONT_H170NUM_LCD
  extern LCDUI_FONT		font_fnt170num_lcd;
#endif
#ifdef LCDUI_FONT_H48NUM1_LCD
  extern LCDUI_FONT		font_fnt48num1_lcd;
#endif


typedef uint8_t		LCDUI_FONT_TYPE;



#endif