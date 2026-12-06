// GuTguiConfig.cpp : дефолты TG_CONFIG для нового проекта.

#include "stdafx.h"
#include "GuTguiConfig.h"
#include "GuRgb565.h"

GuTguiConfig::GuTguiConfig()
{
	ApplyFirmwareDefaults();
}

// Палитра и шрифты как в TGUI_Init() (tgui.cpp эталона laser_z).
void GuTguiConfig::ApplyFirmwareDefaults()
{
	m_scrTextColor = GuRgb565FromColor24(0x00272E);
	m_scrBackColor = GuRgb565FromColor24(0x000000);
	m_scrFont = kGuFontUnset;

	m_btnTextColorEn = GuRgb565FromColor24(0xEDF479);
	m_btnTextColorPress = GuRgb565FromColor24(0xFFFCC5);
	m_btnTextColorDis = GuRgb565FromColor24(0x626262);
	m_btnTextColorAct = GuRgb565FromColor24(0xFFFCC5);

	m_btnBackColorEn = GuRgb565FromColor24(0x335258);
	m_btnBackColorPress = GuRgb565FromColor24(0x55868F);
	m_btnBackColorDis = GuRgb565FromColor24(0x3F3F3F);
	m_btnBackColorAct = GuRgb565FromColor24(0x55868F);

	m_btnBorderColorEn = GuRgb565FromColor24(0x468B99);
	m_btnBorderColorPress = GuRgb565FromColor24(0x76BBC8);
	m_btnBorderColorDis = GuRgb565FromColor24(0x3F3F3F);
	m_btnBorderColorAct = GuRgb565FromColor24(0x76BBC8);

	m_btnFont = kGuFontUnset;
	m_btnCornerRadius = 3;
	m_btnBorderWidth = 1;

	m_mbTextFont = kGuFontUnset;
	m_mbCaptFont = kGuFontUnset;
	m_mbTextColor = GuRgb565FromColor24(0x000000);
	m_mbBoxBackColor = GuRgb565FromColor24(0xEEEEEE);
	m_mbCaptTextColor = GuRgb565FromColor24(0xFFFFFF);
	m_mbCaptBackColor = GuRgb565FromColor24(0x006BA7);
}