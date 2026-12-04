#include "stdafx.h"
#include "GuPropertyUiStrings.h"

LPCTSTR GuPropUiStr(GuPropUiId id)
{
	switch (id)
	{
	case GuPropUi_Element:
		return _T("Элемент");
	case GuPropUi_PickHint:
		return _T("Выберите элемент на холсте");
	case GuPropUi_Position:
		return _T("Позиция");
	case GuPropUi_Text:
		return _T("Текст (UTF-8)");
	case GuPropUi_TextDesc:
		return _T("Строка addparameter на МК");
	case GuPropUi_TextPosition:
		return _T("Положение текста");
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