// GuScreen.h : экран проекта (аналог TG_SCREEN) — имя и набор элементов.

#pragma once

#include <vector>
#include "GuElement.h"
#include "GuTypes.h"

// Поля группы «Дизайн» для одного элемента (хранятся отдельно от GuElement — см. m_elementDesign).
struct GuElementDesignData
{
	GuVisualState previewState;	// предпросмотр цветов на холсте
	BYTE          locked;			// 1 — зафиксирован в редакторе, 0 — нет

	GuElementDesignData();
};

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

	// --- Группа «Дизайн» (параллельно m_elements, тот же индекс) ---

	GuVisualState GetElementDesignPreviewState(size_t index) const;
	void SetElementDesignPreviewState(size_t index, GuVisualState state);
	BOOL GetElementDesignLocked(size_t index) const;
	void SetElementDesignLocked(size_t index, BOOL locked);
	// Сброс «Дизайн» для нового элемента: Enabled, не зафиксирован.
	void ResetElementDesignDefaults(size_t index);
	// Данные «Дизайн» для сериализации; индекс должен быть валиден.
	const GuElementDesignData& GetElementDesignData(size_t index) const;
	GuElementDesignData& GetElementDesignData(size_t index);

	// Имя элемента: уникальность на экране (для группы «Дизайн» и export).
	// exceptIndex — индекс, который не учитывается (текущий элемент); (size_t)-1 — ни один.
	BOOL IsElementNameTaken(const CString& name, size_t exceptIndex) const;
	// Подобрать свободное имя element_N (N с 1).
	CString AllocateDefaultElementName() const;
	// Сделать desired уникальным: при коллизии добавляет _1, _2, … к базе desired.
	CString MakeUniqueElementName(const CString& desired, size_t selfIndex) const;
	// Записать имя элементу с проверкой уникальности; возвращает итоговую строку.
	CString SetElementNameUnique(size_t index, const CString& desired);

private:
	// Инвариант: m_elementDesign.size() == m_elements.size().
	void EnsureDesignSizeSync();

	CString m_name;							// имя экрана (UTF-16 в памяти, UTF-8 в .guip)
	std::vector<GuElement> m_elements;		// элементы экрана в порядке отрисовки
	std::vector<GuElementDesignData> m_elementDesign;	// «Дизайн» по индексу элемента
};
