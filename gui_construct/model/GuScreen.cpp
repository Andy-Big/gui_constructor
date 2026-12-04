// GuScreen.cpp : реализация экрана проекта.

#include "stdafx.h"
#include "GuScreen.h"

// Новый экран: имя по умолчанию, элементов нет.
GuScreen::GuScreen()
	: m_name(_T("Screen_1"))
{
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

// Добавить элемент в конец списка (то есть поверх остальных).
// Возвращает индекс нового элемента.
size_t GuScreen::AddElement()
{
	m_elements.push_back(GuElement());
	return m_elements.size() - 1;
}

// Удалить элемент по индексу; FALSE — такого индекса нет.
// Внимание: индексы элементов после удалённого сдвигаются на единицу.
BOOL GuScreen::RemoveElement(size_t index)
{
	if (index >= m_elements.size())
		return FALSE;
	m_elements.erase(m_elements.begin() + index);
	return TRUE;
}
