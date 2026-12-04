#include "stdafx.h"
#include "GuScreen.h"

GuScreen::GuScreen()
	: m_name(_T("Screen_1"))
{
}

void GuScreen::SetName(const CString& name)
{
	m_name = name;
}

GuElement* GuScreen::GetElement(size_t index)
{
	if (index >= m_elements.size())
		return NULL;
	return &m_elements[index];
}

const GuElement* GuScreen::GetElement(size_t index) const
{
	if (index >= m_elements.size())
		return NULL;
	return &m_elements[index];
}

size_t GuScreen::AddElement()
{
	m_elements.push_back(GuElement());
	return m_elements.size() - 1;
}

BOOL GuScreen::RemoveElement(size_t index)
{
	if (index >= m_elements.size())
		return FALSE;
	m_elements.erase(m_elements.begin() + index);
	return TRUE;
}