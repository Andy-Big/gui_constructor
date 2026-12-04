#include "stdafx.h"
#include "GuElement.h"
#include "GuRgb565.h"

GuElement::GuElement()
{
	m_position = GuRect(0, 0, 19, 19);
	m_textPosition = m_position;
	ApplyDefaultStyle();
}

void GuElement::ApplyDefaultStyle()
{
	m_textUtf8.Empty();
	m_font = GuFont_H14;
	m_bgPaint = GuBgPaint_Fill;
	m_alignH = GuAlignH_Center;
	m_alignV = GuAlignV_Center;
	m_buttonId = 0;
	m_groupId = 0;

	m_textColorEn = GuRgb565FromColor24(0x00272E);
	m_textColorPress = GuRgb565FromColor24(0x8080FF);
	m_textColorDis = GuRgb565FromColor24(0x404040);
	m_textColorAct = GuRgb565FromColor24(0x8080FF);
	m_backColorEn = GuRgb565FromColor24(0xA6BFCB);
	m_backColorPress = GuRgb565FromColor24(0xA6BFCB);
	m_backColorDis = GuRgb565FromColor24(0xCBCBCB);
	m_backColorAct = GuRgb565FromColor24(0xA6BFCB);

	m_bgImageEn.Empty();
	m_bgImagePress.Empty();
	m_bgImageDis.Empty();
	m_bgImageAct.Empty();
}

void GuElement::SetPosition(const GuRect& rc)
{
	m_position = rc;
}

void GuElement::SetTextPosition(const GuRect& rc)
{
	m_textPosition = rc;
}

void GuElement::SetTextUtf8(const CString& text)
{
	m_textUtf8 = text;
}

void GuElement::SetFont(GuFont font)
{
	if (font >= 0 && font < GuFont_Count)
		m_font = font;
}

void GuElement::SetBgPaint(GuBgPaint mode)
{
	if (mode >= GuBgPaint_None && mode <= GuBgPaint_Image)
		m_bgPaint = mode;
}

void GuElement::SetTextAlignH(GuTextAlignH align)
{
	if (align >= GuAlignH_Left && align <= GuAlignH_Right)
		m_alignH = align;
}

void GuElement::SetTextAlignV(GuTextAlignV align)
{
	if (align >= GuAlignV_Top && align <= GuAlignV_Bottom)
		m_alignV = align;
}

void GuElement::SetButtonId(UINT8 id)
{
	m_buttonId = id;
}

void GuElement::SetGroupId(INT8 id)
{
	m_groupId = id;
}

void GuElement::SyncAfterNewPlacement()
{
	m_textPosition = m_position;
	ApplyDefaultStyle();
}