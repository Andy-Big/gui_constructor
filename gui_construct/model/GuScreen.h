// GuScreen.h : экран проекта (аналог TG_SCREEN) — имя и набор элементов.

#pragma once

#include <vector>
#include "GuElement.h"

// Экран: имя + упорядоченный список элементов.
// Порядок в векторе = порядок отрисовки на холсте и в кодогене (последний — сверху).
class GuScreen
{
public:
	// Создать экран с именем по умолчанию "Screen_1" и без элементов.
	GuScreen();

	const CString& GetName() const { return m_name; }
	// Задать имя экрана (должно быть непустым — проверка в GuProject::SetScreenName).
	void SetName(const CString& name);

	size_t GetElementCount() const { return m_elements.size(); }
	// Элемент по индексу; NULL, если индекс вне диапазона.
	GuElement* GetElement(size_t index);
	const GuElement* GetElement(size_t index) const;

	// Добавить новый элемент и вернуть его индекс.
	size_t AddElement();
	// Удалить элемент по индексу; FALSE, если индекса нет.
	BOOL RemoveElement(size_t index);

private:
	CString m_name;						// имя экрана (UTF-16 в памяти, UTF-8 в .guip)
	std::vector<GuElement> m_elements;	// элементы экрана в порядке отрисовки
};
