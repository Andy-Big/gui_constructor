// GuElementStyle.h : снимок визуального стиля элемента для «Копировать/Вставить стиль».
//
// Стиль — это все настройки GuElement, КРОМЕ:
//   * имени элемента (элемент не переименовывается);
//   * группы «Дизайн» (состояние предпросмотра и фиксация — они вообще не в GuElement);
//   * геометрии элемента (позиция и размеры);
//   * значения текста;
//   * обработчиков (режимы _call_* и имена пользовательских функций);
//   * button_id, group_id, childscreen;
//   * координат и размеров области текста (из неё переносится только флаг «Весь элемент»).
//
// Снимок живёт только в памяти (буфер в GuProject), в .guip не пишется.

#pragma once

#include "GuElement.h"

// Снимок стиля элемента для операций «Копировать стиль» / «Вставить стиль».
struct GuElementStyle
{
	GuFont         font;			// индекс шрифта таблицы проекта (0xFF — не задан)
	GuBgPaint      bgPaint;			// способ заливки фона (None/Screen/Fill/Image)
	GuTextAlignH   alignH;			// горизонтальное выравнивание текста
	GuTextAlignV   alignV;			// вертикальное выравнивание текста
	BOOL           textFullElement;	// флаг «Весь элемент» (геометрия области текста не переносится)
	BOOL           repaintOnPress;	// options.repaintonpress

	UINT16 textColorEn;				// цвет текста Enabled, RGB565
	UINT16 textColorPress;			// цвет текста Pressed
	UINT16 textColorDis;			// цвет текста Disabled
	UINT16 textColorAct;			// цвет текста Active

	UINT16 backColorEn;				// цвет фона Enabled, RGB565
	UINT16 backColorPress;			// цвет фона Pressed
	UINT16 backColorDis;			// цвет фона Disabled
	UINT16 backColorAct;			// цвет фона Active

	UINT16 borderColorEn;			// цвет рамки Enabled, RGB565
	UINT16 borderColorPress;		// цвет рамки Pressed
	UINT16 borderColorDis;			// цвет рамки Disabled
	UINT16 borderColorAct;			// цвет рамки Active

	UINT16 cornerRadius;			// радиус скругления углов, px
	UINT16 borderWidth;				// толщина границы внутрь position, px

	UINT16 bgImageEn;				// индекс изображения фона Enabled (0xFFFF — нет)
	UINT16 bgImagePress;			// индекс изображения фона Pressed
	UINT16 bgImageDis;				// индекс изображения фона Disabled
	UINT16 bgImageAct;				// индекс изображения фона Active

	// Значения по умолчанию — базовый стиль нового элемента (как GuElement::ApplyDefaultStyle).
	GuElementStyle();

	// Снять копируемые настройки с элемента (все поля снимка перезаписываются).
	void CaptureFrom(const GuElement& element);

	// Применить настройки к элементу. Геометрия элемента, имя, текст, функции,
	// button_id/group_id/childscreen и группа «Дизайн» не затрагиваются.
	// При textFullElement == TRUE область текста целиком растягивается на элемент
	// (SetTextFullElement(TRUE) синхронизирует прямоугольник), при FALSE — только
	// снимается флаг, а собственные смещение и размеры области текста цели остаются.
	void ApplyTo(GuElement& element) const;

	// Проверить индексные ссылки по актуальным таблицам ресурсов проекта: шрифт вне
	// таблицы сбрасывается в «не задан» (0xFF), изображение — в «нет» (0xFFFF).
	// Нужно, потому что удаление ресурса ремапит ссылки в элементах, но не в снимке.
	void SanitizeResourceRefs(size_t fontCount, size_t imageCount);

	// TRUE — все поля снимков совпадают (вставка того же стиля не меняет модель).
	BOOL SameAs(const GuElementStyle& other) const;
};
