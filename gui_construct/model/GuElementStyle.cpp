// GuElementStyle.cpp : реализация снимка стиля элемента (буфер «Копировать/Вставить стиль»).

#include "stdafx.h"
#include "GuElementStyle.h"
#include "GuRgb565.h"

// Базовые значения — те же, что у нового элемента (GuElement::ApplyDefaultStyle):
// H14 не задан, заливка цветом, текст по центру, палитра Main Screen tgui.
GuElementStyle::GuElementStyle()
	: font(kGuFontUnset)
	, bgPaint(GuBgPaint_Fill)
	, alignH(GuAlignH_Center)
	, alignV(GuAlignV_Center)
	, textFullElement(TRUE)
	, repaintOnPress(TRUE)
	, textColorEn(GuRgb565FromColor24(0x00272E))
	, textColorPress(GuRgb565FromColor24(0x8080FF))
	, textColorDis(GuRgb565FromColor24(0x404040))
	, textColorAct(GuRgb565FromColor24(0x8080FF))
	, backColorEn(GuRgb565FromColor24(0xA6BFCB))
	, backColorPress(GuRgb565FromColor24(0xA6BFCB))
	, backColorDis(GuRgb565FromColor24(0xCBCBCB))
	, backColorAct(GuRgb565FromColor24(0xA6BFCB))
	, borderColorEn(GuRgb565FromColor24(0xA6BFCB))
	, borderColorPress(GuRgb565FromColor24(0xA6BFCB))
	, borderColorDis(GuRgb565FromColor24(0xCBCBCB))
	, borderColorAct(GuRgb565FromColor24(0xA6BFCB))
	, cornerRadius(3)
	, borderWidth(1)
	, bgImageEn(kGuImageNone)
	, bgImagePress(kGuImageNone)
	, bgImageDis(kGuImageNone)
	, bgImageAct(kGuImageNone)
{
}

// Снять копируемые настройки с элемента.
void GuElementStyle::CaptureFrom(const GuElement& element)
{
	font = element.GetFont();
	bgPaint = element.GetBgPaint();
	alignH = element.GetTextAlignH();
	alignV = element.GetTextAlignV();
	textFullElement = element.GetTextFullElement();
	repaintOnPress = element.GetRepaintOnPress();

	textColorEn = element.GetTextColorEn();
	textColorPress = element.GetTextColorPress();
	textColorDis = element.GetTextColorDis();
	textColorAct = element.GetTextColorAct();

	backColorEn = element.GetBackColorEn();
	backColorPress = element.GetBackColorPress();
	backColorDis = element.GetBackColorDis();
	backColorAct = element.GetBackColorAct();

	borderColorEn = element.GetBorderColorEn();
	borderColorPress = element.GetBorderColorPress();
	borderColorDis = element.GetBorderColorDis();
	borderColorAct = element.GetBorderColorAct();

	cornerRadius = element.GetCornerRadius();
	borderWidth = element.GetBorderWidth();

	bgImageEn = element.GetBgImageEnIndex();
	bgImagePress = element.GetBgImagePressIndex();
	bgImageDis = element.GetBgImageDisIndex();
	bgImageAct = element.GetBgImageActIndex();
}

// Применить стиль к элементу: записываются только поля снимка, остальные
// настройки цели (имя, геометрия, текст, функции, button_id/group_id/childscreen)
// не трогаются просто потому, что соответствующие сеттеры здесь не вызываются.
void GuElementStyle::ApplyTo(GuElement& element) const
{
	element.SetFont(font);
	element.SetBgPaint(bgPaint);
	element.SetTextAlignH(alignH);
	element.SetTextAlignV(alignV);
	// Флаг «Весь элемент»: TRUE растягивает область текста на элемент цели;
	// FALSE только снимает флаг, оставляя цель со своей областью текста.
	element.SetTextFullElement(textFullElement);
	element.SetRepaintOnPress(repaintOnPress);

	element.SetTextColorEn(textColorEn);
	element.SetTextColorPress(textColorPress);
	element.SetTextColorDis(textColorDis);
	element.SetTextColorAct(textColorAct);

	element.SetBackColorEn(backColorEn);
	element.SetBackColorPress(backColorPress);
	element.SetBackColorDis(backColorDis);
	element.SetBackColorAct(backColorAct);

	element.SetBorderColorEn(borderColorEn);
	element.SetBorderColorPress(borderColorPress);
	element.SetBorderColorDis(borderColorDis);
	element.SetBorderColorAct(borderColorAct);

	element.SetCornerRadius(cornerRadius);
	element.SetBorderWidth(borderWidth);

	element.SetBgImageEnIndex(bgImageEn);
	element.SetBgImagePressIndex(bgImagePress);
	element.SetBgImageDisIndex(bgImageDis);
	element.SetBgImageActIndex(bgImageAct);
}

// Сбросить ссылки на ресурсы, которых нет в таблицах текущего проекта.
void GuElementStyle::SanitizeResourceRefs(size_t fontCount, size_t imageCount)
{
	// Шрифт: допустимы 0..fontCount-1 и «не задан» (0xFF).
	if (!GuFontIsUnset(font) && (size_t)font >= fontCount)
		font = kGuFontUnset;

	// Изображения фона: допустимы 0..imageCount-1 и «нет» (0xFFFF).
	if (!GuImageIsNone(bgImageEn) && (size_t)bgImageEn >= imageCount)
		bgImageEn = kGuImageNone;
	if (!GuImageIsNone(bgImagePress) && (size_t)bgImagePress >= imageCount)
		bgImagePress = kGuImageNone;
	if (!GuImageIsNone(bgImageDis) && (size_t)bgImageDis >= imageCount)
		bgImageDis = kGuImageNone;
	if (!GuImageIsNone(bgImageAct) && (size_t)bgImageAct >= imageCount)
		bgImageAct = kGuImageNone;
}

// Сравнить два снимка по полям: используется, чтобы повторная вставка того же
// стиля не помечала документ изменённым.
BOOL GuElementStyle::SameAs(const GuElementStyle& other) const
{
	return font == other.font
		&& bgPaint == other.bgPaint
		&& alignH == other.alignH
		&& alignV == other.alignV
		&& textFullElement == other.textFullElement
		&& repaintOnPress == other.repaintOnPress
		&& textColorEn == other.textColorEn
		&& textColorPress == other.textColorPress
		&& textColorDis == other.textColorDis
		&& textColorAct == other.textColorAct
		&& backColorEn == other.backColorEn
		&& backColorPress == other.backColorPress
		&& backColorDis == other.backColorDis
		&& backColorAct == other.backColorAct
		&& borderColorEn == other.borderColorEn
		&& borderColorPress == other.borderColorPress
		&& borderColorDis == other.borderColorDis
		&& borderColorAct == other.borderColorAct
		&& cornerRadius == other.cornerRadius
		&& borderWidth == other.borderWidth
		&& bgImageEn == other.bgImageEn
		&& bgImagePress == other.bgImagePress
		&& bgImageDis == other.bgImageDis
		&& bgImageAct == other.bgImageAct;
}
