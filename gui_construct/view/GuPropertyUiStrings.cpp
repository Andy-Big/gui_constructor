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
		return _T("Значение");
	case GuPropUi_TextDesc:
		return _T("Строка addparameter на МК");
	case GuPropUi_TextPosition:
		return _T("Текст");
	case GuPropUi_TextFullElement:
		return _T("На весь элемент");
	case GuPropUi_TextFullDesc:
		return _T("Область текста совпадает с элементом");
	case GuPropUi_Font:
		return _T("Шрифт");
	case GuPropUi_BgPaint:
		return _T("Тип фона");
	case GuPropUi_AlignH:
		return _T("Выравнивание (г)");
	case GuPropUi_AlignV:
		return _T("Выравнивание (в)");
	case GuPropUi_TextColors:
		return _T("");
	case GuPropUi_TextColorEn:
		return _T("Цвет Enabled");
	case GuPropUi_TextColorPress:
		return _T("Цвет Pressed");
	case GuPropUi_TextColorDis:
		return _T("Цвет Disabled");
	case GuPropUi_TextColorAct:
		return _T("Цвет Active");
	case GuPropUi_BackColors:
		return _T("Фон");
	case GuPropUi_BackColorEn:
		return _T("Цвет Enabled");
	case GuPropUi_BackColorPress:
		return _T("Цвет Pressed");
	case GuPropUi_BackColorDis:
		return _T("Цвет Disabled");
	case GuPropUi_BackColorAct:
		return _T("Цвет Active");
	case GuPropUi_BmpGroup:
		return _T("");
	case GuPropUi_BmpImageEn:
		return _T("Изобр. Enabled");
	case GuPropUi_BmpImagePress:
		return _T("Изобр. Pressed");
	case GuPropUi_BmpImageDis:
		return _T("Изобр. Disabled");
	case GuPropUi_BmpImageAct:
		return _T("Изобр. Active");
	case GuPropUi_BmpFileFilter:
		return _T("Изображения (*.bmp)|*.bmp|Все файлы (*.*)|*.*||");
	case GuPropUi_DesignGroup:
		return _T("Дизайн");
	case GuPropUi_DesignPreviewState:
		return _T("Состояние отображения");
	case GuPropUi_DesignPreviewDesc:
		return _T("Предпросмотр цветов на холсте; в .guip, не в export");
	case GuPropUi_DesignLocked:
		return _T("Зафиксирован");
	case GuPropUi_DesignLockedDesc:
		return _T("Без перемещения и правки свойств; в .guip, не в export");
	case GuPropUi_DesignElementName:
		return _T("Имя");
	case GuPropUi_DesignElementNameDesc:
		return _T("Уникально на экране; для export в C/C++");
	case GuPropUi_ScreenGroup:
		return _T("Экран");
	case GuPropUi_ScreenName:
		return _T("Имя");
	case GuPropUi_ScreenNameDesc:
		return _T("Отображается в списке экранов; для export в C/C++");
	case GuPropUi_ScreenTextColor:
		return _T("Цвет текста");
	case GuPropUi_ScreenBackColor:
		return _T("Цвет фона");
	case GuPropUi_ScreenBgImage:
		return _T("Изображение фона");
	case GuPropUi_ScreenCustomProcess:
		return _T("Функция process");
	case GuPropUi_ScreenCustomProcessDesc:
		return _T("Пусто — _tgui_DefaultScreenProcess; иначе имя в tgui_*funcs");
	default:
		return _T("");
	}
}
