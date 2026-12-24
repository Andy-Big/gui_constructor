// GuProjectMemory.h : оценка памяти МК (ОЗУ/ПЗУ), занимаемой текущим проектом.
//
// Расчёт выполняется по модели .guip без экспорта и без компиляции. Единицы —
// байты 32-битного МК (Cortex-M): размеры структур tgui и генерируемых таблиц
// фиксированы (TG_SCREEN 36 Б, TG_BUTTON 104 Б, LCDUI_FONT 12 Б,
// TguiGeneratedPrimitive 32 Б, указатель 4 Б). Размер кода генерируемых функций
// оценивается по счётчикам проекта (калибровка по эталонной сборке IAR Debug);
// ядро tgui и пользовательский код в *funcs.cpp не учитываются.

#pragma once

#include <stddef.h>

class GuProject;

// Занятая память одного раздела сводки, байты.
struct GuMemoryUsage
{
	size_t m_ramBytes;		// оперативная память (RAM), байт
	size_t m_flashBytes;	// постоянная память (Flash), байт

	GuMemoryUsage() : m_ramBytes(0), m_flashBytes(0) {}
};

// Сводка по разделам generated-набора текущего проекта.
struct GuProjectMemorySummary
{
	GuMemoryUsage m_fonts;		// используемые шрифты: LCDUI_FONT (ОЗУ) + width[]/data[] (ПЗУ)
	GuMemoryUsage m_images;		// используемые IMAGE в cimg (const: только ПЗУ)
	GuMemoryUsage m_decor;		// таблицы декора (TguiGeneratedPrimitive) и строки (только ПЗУ)
	GuMemoryUsage m_lists;		// списки указателей tgui/tgui_elements.cpp (ОЗУ + инициализация)
	GuMemoryUsage m_code;		// сгенерированный код (оценка) + TG_SCREEN/TG_BUTTON в ОЗУ

	size_t m_screenCount;		// экранов в проекте
	size_t m_elementCount;		// элементов во всех экранах
	size_t m_primitiveCount;	// примитивов декора во всех экранах
	size_t m_fontCount;			// используемых шрифтов
	size_t m_imageCount;		// используемых изображений
	size_t m_stringCount;		// строковых литералов (подписи элементов + текст декора)
	size_t m_customFuncCount;	// пользовательских функций (заглушек) в расчёте кода
	size_t m_imageEstimateFails;	// изображений, для которых cimg не построен (учтены исходные байты)

	GuProjectMemorySummary()
		: m_screenCount(0)
		, m_elementCount(0)
		, m_primitiveCount(0)
		, m_fontCount(0)
		, m_imageCount(0)
		, m_stringCount(0)
		, m_customFuncCount(0)
		, m_imageEstimateFails(0)
	{
	}

	// Итого по всем разделам: ОЗУ, байт.
	size_t GetTotalRam() const
	{
		return m_fonts.m_ramBytes + m_images.m_ramBytes + m_decor.m_ramBytes
			+ m_lists.m_ramBytes + m_code.m_ramBytes;
	}
	// Итого по всем разделам: ПЗУ, байт.
	size_t GetTotalFlash() const
	{
		return m_fonts.m_flashBytes + m_images.m_flashBytes + m_decor.m_flashBytes
			+ m_lists.m_flashBytes + m_code.m_flashBytes;
	}
};

// Оценить память МК для текущего проекта.
// project — проект только для чтения; модель не изменяется.
// Возвращает сводку по разделам. Используемые изображения декодируются и
// кодируются в cimg (как при экспорте), поэтому вызов может занимать время.
GuProjectMemorySummary GuComputeProjectMemory(const GuProject& project);
