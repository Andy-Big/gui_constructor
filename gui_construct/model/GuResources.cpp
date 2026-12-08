// GuResources.cpp : таблицы встроенных ресурсов проекта (шрифты, изображения, подложки).

#include "stdafx.h"
#include "GuResources.h"

namespace
{

// Глобальный счётчик ревизий таблиц ресурсов.
// Ревизия обязана быть уникальной среди ВСЕХ когда-либо существовавших таблиц:
// статические кэши растров (фон элемента, подложка, миниатюры) живут дольше
// документа, и при загрузке другого .guip ревизия не должна совпасть со старой,
// иначе кэш отдал бы чужой растр.
UINT32 s_resourcesRevisionCounter = 0;

} // namespace

// ---------------------------------------------------------------------------
// GuImageTable
// ---------------------------------------------------------------------------

void GuImageTable::Clear()
{
	m_items.clear();
}

const GuImageResource* GuImageTable::Get(size_t index) const
{
	if (index >= m_items.size())
		return NULL;
	return &m_items[index];
}

GuImageResource* GuImageTable::Get(size_t index)
{
	if (index >= m_items.size())
		return NULL;
	return &m_items[index];
}

// Сравнение имён без учёта регистра: имена задаёт импорт, но пользователь может
// импортировать тот же файл повторно, и «Btn-Ok» / «btn_ok» — один ресурс.
int GuImageTable::IndexOf(const CString& name) const
{
	for (size_t i = 0; i < m_items.size(); ++i)
	{
		if (m_items[i].m_name.CompareNoCase(name) == 0)
			return (int)i;
	}
	return -1;
}

size_t GuImageTable::Add(const GuImageResource& item)
{
	m_items.push_back(item);
	return m_items.size() - 1;
}

void GuImageTable::Replace(size_t index, const GuImageResource& item)
{
	if (index >= m_items.size())
		return;
	m_items[index] = item;
}

BOOL GuImageTable::Remove(size_t index)
{
	if (index >= m_items.size())
		return FALSE;
	m_items.erase(m_items.begin() + (ptrdiff_t)index);
	return TRUE;
}

// ---------------------------------------------------------------------------
// GuProjectResources
// ---------------------------------------------------------------------------

GuProjectResources::GuProjectResources()
{
	// Не 0: «ревизии нет» не должно совпадать с первой реальной таблицей.
	m_revision = ++s_resourcesRevisionCounter;
}

void GuProjectResources::Clear()
{
	m_fonts.clear();
	m_images.Clear();
	m_underlays.Clear();
	BumpRevision();
}

void GuProjectResources::BumpRevision()
{
	m_revision = ++s_resourcesRevisionCounter;
}

const GuFontResource* GuProjectResources::GetFont(size_t index) const
{
	if (index >= m_fonts.size())
		return NULL;
	return &m_fonts[index];
}

const GuLcdUiFontBitmap* GuProjectResources::GetFontBitmap(size_t index) const
{
	const GuFontResource* font = GetFont(index);
	if (font == NULL || !font->m_bitmap.IsLoaded())
		return NULL;
	return &font->m_bitmap;
}

int GuProjectResources::IndexOfFont(const CString& name) const
{
	for (size_t i = 0; i < m_fonts.size(); ++i)
	{
		if (m_fonts[i].m_name.CompareNoCase(name) == 0)
			return (int)i;
	}
	return -1;
}

size_t GuProjectResources::AddFont(const GuFontResource& font)
{
	m_fonts.push_back(font);
	BumpRevision();
	return m_fonts.size() - 1;
}

void GuProjectResources::ReplaceFont(size_t index, const GuLcdUiFontBitmap& bitmap)
{
	if (index >= m_fonts.size())
		return;
	// Присваивание растра выдаёт новую версию содержимого (GuLcdUiFontBitmap::Assign),
	// поэтому кэш раскладки текста не переиспользует старые позиции глифов.
	m_fonts[index].m_bitmap = bitmap;
	BumpRevision();
}

BOOL GuProjectResources::RemoveFont(size_t index)
{
	if (index >= m_fonts.size())
		return FALSE;
	m_fonts.erase(m_fonts.begin() + (ptrdiff_t)index);
	BumpRevision();
	return TRUE;
}

size_t GuProjectResources::AddImage(const GuImageResource& image)
{
	const size_t index = m_images.Add(image);
	BumpRevision();
	return index;
}

void GuProjectResources::ReplaceImage(size_t index, const GuImageResource& image)
{
	m_images.Replace(index, image);
	BumpRevision();
}

BOOL GuProjectResources::RemoveImage(size_t index)
{
	if (!m_images.Remove(index))
		return FALSE;
	BumpRevision();
	return TRUE;
}

size_t GuProjectResources::AddUnderlay(const GuImageResource& underlay)
{
	const size_t index = m_underlays.Add(underlay);
	BumpRevision();
	return index;
}

void GuProjectResources::ReplaceUnderlay(size_t index, const GuImageResource& underlay)
{
	m_underlays.Replace(index, underlay);
	BumpRevision();
}

BOOL GuProjectResources::RemoveUnderlay(size_t index)
{
	if (!m_underlays.Remove(index))
		return FALSE;
	BumpRevision();
	return TRUE;
}
