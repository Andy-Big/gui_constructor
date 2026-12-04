#pragma once

#include <vector>
#include "GuElement.h"

class GuScreen
{
public:
	GuScreen();

	const CString& GetName() const { return m_name; }
	void SetName(const CString& name);

	size_t GetElementCount() const { return m_elements.size(); }
	GuElement* GetElement(size_t index);
	const GuElement* GetElement(size_t index) const;

	size_t AddElement();
	BOOL RemoveElement(size_t index);

private:
	CString m_name;
	std::vector<GuElement> m_elements;
};