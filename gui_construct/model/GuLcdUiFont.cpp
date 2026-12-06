// GuLcdUiFont.cpp : метрики глифов lcd_ui (порт ili9341.cpp).

#include "stdafx.h"
#include "GuLcdUiFont.h"

GuLcdUiFontBitmap::GuLcdUiFontBitmap()
	: m_height(0)
	, m_symCount(0)
	, m_loaded(FALSE)
{
}

void GuLcdUiFontBitmap::Clear()
{
	m_width.clear();
	m_data.clear();
	m_height = 0;
	m_symCount = 0;
	m_loaded = FALSE;
}

BOOL GuLcdUiFontBitmap::Assign(
	std::vector<UINT16>& width, std::vector<UINT8>& data, UINT8 height, UINT16 symCount)
{
	Clear();
	if (width.empty() || data.empty() || height == 0 || symCount == 0)
		return FALSE;
	if (symCount > width.size())
		symCount = (UINT16)width.size();
	m_width.swap(width);
	m_data.swap(data);
	m_height = height;
	m_symCount = symCount;
	m_loaded = TRUE;
	return TRUE;
}

UINT16 GuLcdUiFontBitmap::GetCharWidth(UINT8 ansiCode) const
{
	if (!m_loaded)
		return 0;
	UINT8 c = ansiCode;
	if (c < 32)
		return 0;
	if (c > 126)
		c = (UINT8)(c - 65);
	c = (UINT8)(c - 32);
	if (c >= m_symCount)
		return 0;
	const UINT16 res = m_width[c];
	if (res & 0x8000)
		return m_width[(res & 0x7FFF)];
	return res;
}

const UINT8* GuLcdUiFontBitmap::GetCharData(UINT8 ansiCode) const
{
	if (!m_loaded)
		return NULL;
	UINT8 c = ansiCode;
	if (c < 32)
		return NULL;
	if (c > 126)
		c = (UINT8)(c - 65);
	c = (UINT8)(c - 32);
	if (c >= m_symCount)
		return NULL;

	UINT16 c1 = m_width[c];
	if (c1 & 0x8000)
		c = (UINT8)(c1 & 0x7FFF);

	const UINT16 ch = m_height;
	int i = 0;
	int ptr = 0;
	int bits = 0;
	const int line_bits = (int)ch;
	for (i = 0; i < c; ++i)
	{
		if (m_width[i] & 0x8000)
			continue;
		bits = m_width[i] * line_bits;
		ptr += bits >> 3;
		if (bits & 0x07)
			ptr++;
	}
	if (ptr < 0 || ptr >= (int)m_data.size())
		return NULL;
	return &m_data[(size_t)ptr];
}