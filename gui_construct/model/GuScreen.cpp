// GuScreen.cpp : реализация экрана проекта.

#include "stdafx.h"
#include "GuScreen.h"
#include "GuRgb565.h"

// Дефолты группы «Дизайн» для нового узла.
GuElementDesignData::GuElementDesignData()
	: previewState(GuVisualState_En)
	, locked(0)
{
}

// Новый экран: имя по умолчанию, элементов нет, стиль — как у tgui Main Screen.
GuScreen::GuScreen()
	: m_name(_T("Screen_1"))
{
	ApplyDefaultScreenStyle();
}

// Дефолты экрана из tgui.cpp (TG_CONFIG scr* / scrfont H14).
void GuScreen::ApplyDefaultScreenStyle()
{
	m_backColor = GuRgb565FromColor24(0x648E62);
	m_textColor = GuRgb565FromColor24(0x00272E);
	m_font = kGuFontUnset;
	m_bgImage.Empty();
	m_callPaintKind = GuScreenFunc_Default;
	m_callProcessKind = GuScreenFunc_Default;
	m_customCallPaintName.Empty();
	m_customCallProcessName.Empty();
	m_prevScreenName.Empty();
	m_designUnderlayPath.Empty();
	m_designUnderlayTransparency = kDefaultDesignUnderlayTransparency;
	m_designUnderlayDisabled = TRUE;
}

void GuScreen::SetDesignUnderlayTransparency(int percent)
{
	if (percent < 0)
		percent = 0;
	if (percent > 100)
		percent = 100;
	m_designUnderlayTransparency = percent;
}

void GuScreen::SetCallPaintKind(GuScreenFuncKind kind)
{
	if (kind < GuScreenFunc_Default || kind >= GuScreenFunc_Count)
		kind = GuScreenFunc_Default;
	m_callPaintKind = kind;
}

void GuScreen::SetCallProcessKind(GuScreenFuncKind kind)
{
	if (kind < GuScreenFunc_Default || kind >= GuScreenFunc_Count)
		kind = GuScreenFunc_Default;
	m_callProcessKind = kind;
}

// Задать имя экрана (переименование).
void GuScreen::SetName(const CString& name)
{
	m_name = name;
}

// Элемент по индексу для изменения; NULL — индекс вне диапазона.
GuElement* GuScreen::GetElement(size_t index)
{
	if (index >= m_elements.size())
		return NULL;
	return &m_elements[index];
}

// Элемент по индексу только для чтения; NULL — индекс вне диапазона.
const GuElement* GuScreen::GetElement(size_t index) const
{
	if (index >= m_elements.size())
		return NULL;
	return &m_elements[index];
}

// Проверка согласованности векторов элементов и «Дизайн» (отладочная страховка).
void GuScreen::EnsureDesignSizeSync()
{
	ASSERT(m_elementDesign.size() == m_elements.size());
}

// Добавить элемент в конец списка (то есть поверх остальных).
// Параллельно добавляется запись «Дизайн» с дефолтами. Возвращает индекс.
size_t GuScreen::AddElement()
{
	return InsertElement(m_elements.size());
}

// Вставить элемент в позицию insertIndex (0..count; больше count — в конец).
// Параллельно вставляется запись «Дизайн» с дефолтами. Возвращает индекс.
size_t GuScreen::InsertElement(size_t insertIndex)
{
	if (insertIndex > m_elements.size())
		insertIndex = m_elements.size();
	const ptrdiff_t pos = (ptrdiff_t)insertIndex;
	m_elements.insert(m_elements.begin() + pos, GuElement());
	m_elementDesign.insert(m_elementDesign.begin() + pos, GuElementDesignData());
	EnsureDesignSizeSync();
	return insertIndex;
}

// Удалить элемент по индексу; FALSE — такого индекса нет.
// Внимание: индексы элементов после удалённого сдвигаются на единицу.
BOOL GuScreen::RemoveElement(size_t index)
{
	if (index >= m_elements.size())
		return FALSE;
	m_elements.erase(m_elements.begin() + index);
	m_elementDesign.erase(m_elementDesign.begin() + index);
	EnsureDesignSizeSync();
	return TRUE;
}

// Переместить элемент на позицию вставки slotIndex (0..count, см. GuScreen.h).
// Алгоритм: запоминаем элемент и его «Дизайн», удаляем с исходного места,
// вставляем в новое. Позиция для вставки пересчитывается после erase: если
// элемент переезжает вниз (fromIndex < slotIndex), индексы ниже исходного
// сдвигаются на -1, поэтому целевой индекс уменьшается на единицу.
// Возвращает новый индекс элемента или (size_t)-1, если порядок не изменился.
size_t GuScreen::MoveElementToSlot(size_t fromIndex, size_t slotIndex)
{
	const size_t count = m_elements.size();
	// Исходный индекс должен существовать, позиция вставки — от 0 до count включительно.
	if (fromIndex >= count || slotIndex > count)
		return (size_t)-1;
	// Вставка на своё же место или сразу за собой порядок не меняет.
	if (slotIndex == fromIndex || slotIndex == fromIndex + 1)
		return (size_t)-1;

	// Целевой индекс в списке ПОСЛЕ удаления перемещаемого элемента.
	size_t toIndex = slotIndex;
	if (fromIndex < slotIndex)
		--toIndex;

	// Копии (не ссылки): erase/insert меняют вектор и инвалидируют ссылки.
	GuElement moved = m_elements[fromIndex];
	GuElementDesignData movedDesign = m_elementDesign[fromIndex];
	m_elements.erase(m_elements.begin() + fromIndex);
	m_elementDesign.erase(m_elementDesign.begin() + fromIndex);
	m_elements.insert(m_elements.begin() + toIndex, moved);
	m_elementDesign.insert(m_elementDesign.begin() + toIndex, movedDesign);
	EnsureDesignSizeSync();
	return toIndex;
}

GuVisualState GuScreen::GetElementDesignPreviewState(size_t index) const
{
	if (index >= m_elementDesign.size())
		return GuVisualState_En;
	return m_elementDesign[index].previewState;
}

void GuScreen::SetElementDesignPreviewState(size_t index, GuVisualState state)
{
	if (index >= m_elementDesign.size())
		return;
	if (state >= GuVisualState_En && state < GuVisualState_Count)
		m_elementDesign[index].previewState = state;
}

BOOL GuScreen::GetElementDesignLocked(size_t index) const
{
	if (index >= m_elementDesign.size())
		return FALSE;
	return m_elementDesign[index].locked != 0;
}

void GuScreen::SetElementDesignLocked(size_t index, BOOL locked)
{
	if (index >= m_elementDesign.size())
		return;
	m_elementDesign[index].locked = (locked != FALSE) ? 1 : 0;
}

void GuScreen::ResetElementDesignDefaults(size_t index)
{
	if (index >= m_elementDesign.size())
		return;
	m_elementDesign[index].previewState = GuVisualState_En;
	m_elementDesign[index].locked = 0;
}

const GuElementDesignData& GuScreen::GetElementDesignData(size_t index) const
{
	ASSERT(index < m_elementDesign.size());
	return m_elementDesign[index];
}

GuElementDesignData& GuScreen::GetElementDesignData(size_t index)
{
	ASSERT(index < m_elementDesign.size());
	return m_elementDesign[index];
}

// Проверить, занято ли имя другим элементом на этом экране.
BOOL GuScreen::IsElementNameTaken(const CString& name, size_t exceptIndex) const
{
	if (name.IsEmpty())
		return FALSE;
	for (size_t i = 0; i < m_elements.size(); ++i)
	{
		if (i == exceptIndex)
			continue;
		const GuElement* elem = GetElement(i);
		if (elem != NULL && elem->GetElementName() == name)
			return TRUE;
	}
	return FALSE;
}

// Сгенерировать свободное имя element_1, element_2, …
CString GuScreen::AllocateDefaultElementName() const
{
	for (int n = 1; n < 1000000; ++n)
	{
		CString cand;
		cand.Format(_T("element_%d"), n);
		if (!IsElementNameTaken(cand, (size_t)-1))
			return cand;
	}
	return _T("element_1");
}

// При конфликте добавляет _1, _2, … к строке desired (после Trim).
CString GuScreen::MakeUniqueElementName(const CString& desired, size_t selfIndex) const
{
	CString base = desired;
	base.Trim();
	if (base.IsEmpty())
		base = _T("element");
	if (!IsElementNameTaken(base, selfIndex))
		return base;
	for (int n = 1; n < 1000000; ++n)
	{
		CString cand;
		cand.Format(_T("%s_%d"), (LPCTSTR)base, n);
		if (!IsElementNameTaken(cand, selfIndex))
			return cand;
	}
	return base;
}

// Установить имя с автоматической уникализацией; возвращает записанное значение.
CString GuScreen::SetElementNameUnique(size_t index, const CString& desired)
{
	GuElement* elem = GetElement(index);
	if (elem == NULL)
		return CString();
	const CString unique = MakeUniqueElementName(desired, index);
	elem->SetElementName(unique);
	return unique;
}