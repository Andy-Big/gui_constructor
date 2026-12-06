// GuTguiConfig.h : глобальные настройки GUI проекта (зеркало TG_CONFIG из tgui.h).
//
// Задаются в прошивке в TGUI_Init() и передаются в _tgui_*ScreenInit; в редакторе
// хранятся в GuProject и сериализуются в .guip v14+.

#pragma once

#include "GuTypes.h"

class GuTguiConfig
{
public:
	GuTguiConfig();

	// Значения по умолчанию как в TGUI_Init() эталона laser_z (без привязки к размеру LCD).
	void ApplyFirmwareDefaults();

	// --- Поля 1:1 с TG_CONFIG (единицы: RGB565, GuFont, px) ---

	UINT16 m_scrTextColor;			// scrtextcolor
	UINT16 m_scrBackColor;			// scrbackcolor
	GuFont m_scrFont;				// scrfont

	UINT16 m_btnTextColorEn;		// btntextcolor_en
	UINT16 m_btnTextColorPress;
	UINT16 m_btnTextColorDis;
	UINT16 m_btnTextColorAct;
	UINT16 m_btnBackColorEn;		// btnbackcolor_en
	UINT16 m_btnBackColorPress;
	UINT16 m_btnBackColorDis;
	UINT16 m_btnBackColorAct;
	UINT16 m_btnBorderColorEn;		// btnbordercolor_en
	UINT16 m_btnBorderColorPress;
	UINT16 m_btnBorderColorDis;
	UINT16 m_btnBorderColorAct;
	GuFont m_btnFont;				// btnfont

	UINT16 m_btnCornerRadius;		// btncorner_radius, px
	UINT16 m_btnBorderWidth;		// btnborder_width, px

	GuFont m_mbTextFont;			// mb_text_font
	GuFont m_mbCaptFont;			// mb_capt_font
	UINT16 m_mbTextColor;			// mb_text_color
	UINT16 m_mbBoxBackColor;		// mb_box_backcolor
	UINT16 m_mbCaptTextColor;		// mb_capt_textcolor
	UINT16 m_mbCaptBackColor;		// mb_capt_backcolor
};