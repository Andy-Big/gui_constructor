// GuLcdUiFont.cpp : метрики глифов lcd_ui (порт ili9341.cpp).

#include "stdafx.h"
#include "GuLcdUiFont.h"

namespace
{

// Глобальный счётчик версий растров. Делает m_revision уникальной среди ВСЕХ
// когда-либо созданных экземпляров (включая новые на месте старых), поэтому кэш
// раскладки текста может ключеваться одной ревизией без адреса объекта.
UINT32 s_fontRevisionCounter = 0;

} // namespace

GuLcdUiFontBitmap::GuLcdUiFontBitmap()
	: m_height(0)
	, m_symCount(0)
	, m_loaded(FALSE)
	, m_revision(0)
{
}

void GuLcdUiFontBitmap::Clear()
{
	m_width.clear();
	m_data.clear();
	m_glyphOffset.clear();
	m_height = 0;
	m_symCount = 0;
	m_loaded = FALSE;
	// Новая версия содержимого: старые раскладки текста по этому растру больше
	// не должны попадать из кэша (fixes.md 2.5).
	m_revision = ++s_fontRevisionCounter;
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

	// Таблица смещений глифов: раньше GetCharData для каждого символа заново суммировал
	// width[] с нуля (O(n) на символ, O(n²) на строку). Строим один раз при загрузке:
	// m_glyphOffset[i] — байтовое смещение битов глифа i в m_data.
	// Размер глифа в байтах = ceil(width * height / 8) — та же формула, что была в
	// GetCharData (bits >> 3 плюс байт на неполный остаток). Записи с флагом 0x8000 —
	// синонимы: они не занимают байтов в data и ссылаются на другой индекс.
	m_glyphOffset.assign((size_t)m_symCount, 0);
	UINT32 offset = 0;
	for (size_t i = 0; i < (size_t)m_symCount; ++i)
	{
		m_glyphOffset[i] = offset;
		const UINT16 glyphWidth = m_width[i];
		if (glyphWidth & 0x8000)
			continue;
		const UINT32 bits = (UINT32)glyphWidth * (UINT32)m_height;
		offset += (bits + 7u) / 8u;
	}

	m_loaded = TRUE;
	return TRUE;
}

// Индекс символа в таблице ширин (нумерация как на МК: печатные ASCII 32..126 идут
// подряд, коды больше 126 сдвигаются на 65 вниз — так устроены таблицы lcd_ui).
// Возвращает -1, если символа нет в таблице.
int GuLcdUiFontBitmap::LookupSymbolIndex(UINT8 ansiCode) const
{
	if (ansiCode < 32)
		return -1;
	UINT8 c = ansiCode;
	if (c > 126)
		c = (UINT8)(c - 65);
	c = (UINT8)(c - 32);
	if (c >= m_symCount)
		return -1;
	return (int)c;
}

UINT16 GuLcdUiFontBitmap::GetCharWidth(UINT8 ansiCode) const
{
	if (!m_loaded)
		return 0;
	const int index = LookupSymbolIndex(ansiCode);
	if (index < 0)
		return 0;
	// Старший бит ширины — признак синонима: значение ссылается на другой индекс таблицы.
	const UINT16 res = m_width[(size_t)index];
	if (res & 0x8000)
	{
		const UINT16 target = (UINT16)(res & 0x7FFF);
		if (target >= m_symCount)
			return 0;	// битый исходник: ссылка за пределы таблицы
		return m_width[target];
	}
	return res;
}

const UINT8* GuLcdUiFontBitmap::GetCharData(UINT8 ansiCode) const
{
	if (!m_loaded)
		return NULL;
	int index = LookupSymbolIndex(ansiCode);
	if (index < 0)
		return NULL;

	// Синоним: биты берутся у глифа-цели (его же смещение из таблицы).
	const UINT16 c1 = m_width[(size_t)index];
	if (c1 & 0x8000)
	{
		index = (int)(c1 & 0x7FFF);	// UINT16 & 0x7FFF — значение всегда неотрицательное
		if (index >= (int)m_symCount)
			return NULL;
	}

	// O(1) вместо прежнего суммирования ширин от начала таблицы.
	const UINT32 offset = m_glyphOffset[(size_t)index];
	if (offset >= (UINT32)m_data.size())
		return NULL;
	// Глиф должен целиком лежать в m_data: отрисовка (view/GuLcdUiText.cpp DrawGlyph)
	// читает ceil(w*h/8) байт по этому указателю без собственных проверок, поэтому
	// укороченный/битый массив данных иначе дал бы чтение за концом вектора.
	const UINT16 glyphWidth = (UINT16)(m_width[(size_t)index] & 0x7FFF);
	const size_t glyphBytes = ((size_t)glyphWidth * (size_t)m_height + 7u) / 8u;
	if ((size_t)offset + glyphBytes > m_data.size())
		return NULL;
	return &m_data[(size_t)offset];
}
