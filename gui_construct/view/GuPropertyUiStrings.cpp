// GuPropertyUiStrings.cpp : русские подписи панели свойств.
//
// Модуль собран в UTF-8 с BOM (правило AGENTS.md п.7): компилятор VS2012
// иначе прочитает кириллицу как CP1251 и в окне появятся «кракозябры».

#include "stdafx.h"
#include "GuPropertyUiStrings.h"

// Вернуть подпись по идентификатору; неизвестный id даёт пустую строку.
LPCTSTR GuPropUiStr(GuPropUiId id)
{
	switch (id)
	{
	case GuPropUi_Element:
		return _T("Элемент");
	case GuPropUi_PickHint:
		return _T("Выберите элемент на холсте");
	case GuPropUi_Position:
		return _T("Позиция (X, Y, Ш, В)");
	case GuPropUi_Width:
		return _T("Ширина");
	case GuPropUi_Height:
		return _T("Высота");
	case GuPropUi_Text:
		return _T("Текст (UTF-8)");
	case GuPropUi_TextDesc:
		return _T("Строка addparameter на МК");
	case GuPropUi_TextPosition:
		return _T("Положение текста (X, Y отн. элемента)");
	case GuPropUi_TextFullElement:
		return _T("Весь элемент");
	case GuPropUi_TextFullDesc:
		return _T("Область текста совпадает с элементом");
	case GuPropUi_Font:
		return _T("Шрифт");
	case GuPropUi_BgPaint:
		return _T("Фон (bgpaint)");
	case GuPropUi_AlignH:
		return _T("Выравнивание (г)");
	case GuPropUi_AlignV:
		return _T("Выравнивание (в)");
	case GuPropUi_TextColors:
		return _T("Цвета текста (RGB565)");
	case GuPropUi_BackColors:
		return _T("Цвета фона (RGB565)");
	case GuPropUi_BmpGroup:
		return _T("BMP (имя файла / ref)");
	case GuPropUi_BmpFileFilter:
		return _T("Изображения (*.bmp)|*.bmp|Все файлы (*.*)|*.*||");
	default:
		return _T("");
	}
}
