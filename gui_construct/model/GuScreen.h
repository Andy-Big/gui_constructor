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

	// --- Поля TG_SCREEN для редактора и export (см. .guip v8) ---

	UINT16 GetBackColor() const { return m_backColor; }		// RGB565 фона экрана
	void SetBackColor(UINT16 c) { m_backColor = c; }
	UINT16 GetTextColor() const { return m_textColor; }		// RGB565 текста по умолчанию на экране
	void SetTextColor(UINT16 c) { m_textColor = c; }
	GuFont GetFont() const { return m_font; }
	void SetFont(GuFont font) { m_font = font; }
	const CString& GetBgImage() const { return m_bgImage; }	// BMP/путь → bgimagename в export
	void SetBgImage(const CString& path) { m_bgImage = path; }
	// Имя кастомной funcs._process; пусто — в export подставится _tgui_DefaultScreenProcess.
	const CString& GetCustomProcessFunc() const { return m_customProcessFunc; }
	void SetCustomProcessFunc(const CString& name) { m_customProcessFunc = name; }

	// Сбросить стиль экрана к дефолтам tgui (как TG_CONFIG / Main Screen).
	void ApplyDefaultScreenStyle();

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
	UINT16  m_backColor;					// цвет фона экрана, RGB565
	UINT16  m_textColor;					// цвет текста экрана по умолчанию, RGB565
	GuFont  m_font;							// шрифт экрана по умолчанию
	CString m_bgImage;						// фоновое изображение (путь к BMP)
	CString m_customProcessFunc;			// имя кастомного обработчика _process (UTF-8 в export)
	std::vector<GuElement> m_elements;		// элементы экрана в порядке отрисовки
	std::vector<GuElementDesignData> m_elementDesign;	// «Дизайн» по индексу элемента
};
