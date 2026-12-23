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
	case GuPropUi_BorderGroup:
		return _T("Граница");
	case GuPropUi_CornerRadius:
		return _T("Радиус скругления");
	case GuPropUi_BorderWidth:
		return _T("Толщина границы");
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
		return _T("Цвета на холсте и начальное состояние кнопки в export (options.active/pressed/disabled)");
	case GuPropUi_DesignLocked:
		return _T("Зафиксирован");
	case GuPropUi_DesignLockedDesc:
		return _T("Без перемещения и правки свойств; в .guip, не в export");
	case GuPropUi_DesignElementName:
		return _T("Имя");
	case GuPropUi_DesignElementNameDesc:
		return _T("Идентификатор C: [A-Za-z_][A-Za-z0-9_]*; уникален на экране");
	case GuPropUi_ScreenGroup:
		return _T("Экран");
	case GuPropUi_ScreenName:
		return _T("Имя");
	case GuPropUi_ScreenNameDesc:
		return _T("Идентификатор C: [A-Za-z_][A-Za-z0-9_]*; уникален; для export");
	case GuPropUi_Id:
		return _T("ID");
	case GuPropUi_IdDesc:
		return _T("Вычисляемый сквозной идентификатор (назначается конструктором, только чтение)");
	case GuPropUi_ScreenTextColor:
		return _T("Цвет текста");
	case GuPropUi_ScreenBackColor:
		return _T("Цвет фона");
	case GuPropUi_ScreenBgImage:
		return _T("Изображение фона");
	case GuPropUi_PrevScreen:
		return _T("Род. экран");
	case GuPropUi_ScreenDesignGroup:
		return _T("Дизайн");
	case GuPropUi_ScreenUnderlay:
		return _T("Подложка");
	case GuPropUi_ScreenUnderlayTransparency:
		return _T("Прозрачность подложки");
	case GuPropUi_ScreenUnderlayDisable:
		return _T("Отключить подложку");
	case GuPropUi_ScreenUnderlayFileFilter:
		return _T("Изображения (*.png;*.jpg;*.jpeg;*.bmp)|*.png;*.jpg;*.jpeg;*.bmp|Все файлы (*.*)|*.*||");
	case GuPropUi_ConfigRoot:
		return _T("Настройки GUI");
	case GuPropUi_ConfigScreenGroup:
		return _T("Экран (по умолчанию)");
	case GuPropUi_ConfigButtonGroup:
		return _T("Элементы (по умолчанию)");
	case GuPropUi_ConfigBtnTextColors:
		return _T("Цвет текста");
	case GuPropUi_ConfigBtnBackColors:
		return _T("Цвет фона");
	case GuPropUi_ConfigBtnBorderColors:
		return _T("Цвет рамки");
	case GuPropUi_StateEn:
		return _T("Enabled");
	case GuPropUi_StatePress:
		return _T("Pressed");
	case GuPropUi_StateDis:
		return _T("Disabled");
	case GuPropUi_StateAct:
		return _T("Active");
	case GuPropUi_ConfigMsgBoxGroup:
		return _T("Всплывающие окна");
	case GuPropUi_ConfigMbTextFont:
		return _T("Шрифт сообщения");
	case GuPropUi_ConfigMbTextColor:
		return _T("Цвет текста сообщения");
	case GuPropUi_ConfigMbBoxBackColor:
		return _T("Цвет фона сообщения");
	case GuPropUi_ConfigMbCaptFont:
		return _T("Шрифт шапки");
	case GuPropUi_ConfigMbCaptTextColor:
		return _T("Цвет текста шапки");
	case GuPropUi_ConfigMbCaptBackColor:
		return _T("Цвет фона шапки");
	case GuPropUi_FuncsGroup:
		return _T("Функции");
	case GuPropUi_FuncPaint:
		return _T("Отрисовка");
	case GuPropUi_FuncProcess:
		return _T("Работа");
	case GuPropUi_FuncPress:
		return _T("Нажатие");
	case GuPropUi_FuncLongpress:
		return _T("Удержание");
	case GuPropUi_FuncCustomName:
		return _T("Имя функции");
	case GuPropUi_FuncCustomNameDesc:
		return _T("Идентификатор в tgui_*screenfuncs (export E5)");
	case GuPropUi_FuncPaintDecor:
		// Декор фона печатает производная функция экрана; менять режим нельзя.
		return _T("Своя (декор)");
	case GuPropUi_OtherGroup:
		return _T("Другое");
	case GuPropUi_RepaintOnPress:
		return _T("Перерисовывать при нажатии");
	case GuPropUi_RepaintOnPressDesc:
		return _T("options.repaintonpress: нажатие рисует press-цвета; выключено — вид при нажатии не меняется");
	case GuPropUi_ChildScreen:
		return _T("Дочерний экран");
	case GuPropUi_ChildScreenNone:
		return _T("Нет");
	case GuPropUi_PrimGroup:
		return _T("Примитив");
	case GuPropUi_PrimKind:
		return _T("Вид");
	case GuPropUi_PrimKindDesc:
		return _T("Только справка: вид примитива не меняется, создайте другой");
	case GuPropUi_PrimGeometry:
		return _T("Геометрия");
	case GuPropUi_PrimStyle:
		return _T("Стиль");
	case GuPropUi_PrimFillOn:
		return _T("Заливка");
	case GuPropUi_PrimBorderOn:
		return _T("Контур");
	case GuPropUi_PrimFillColor:
		return _T("Цвет заливки");
	case GuPropUi_PrimBorderColor:
		return _T("Цвет контура");
	case GuPropUi_PrimBorderWidth:
		return _T("Толщина контура");
	case GuPropUi_PrimRadius:
		return _T("Радиус");
	case GuPropUi_PrimCenterX:
		return _T("X центра");
	case GuPropUi_PrimCenterY:
		return _T("Y центра");
	case GuPropUi_PrimPointX1:
		return _T("X1");
	case GuPropUi_PrimPointY1:
		return _T("Y1");
	case GuPropUi_PrimPointX2:
		return _T("X2");
	case GuPropUi_PrimPointY2:
		return _T("Y2");
	// Линия — это одна линия: заливки и «контура» у неё нет, поэтому подписи
	// называют сам предмет, а не его часть.
	case GuPropUi_PrimLineColor:
		return _T("Цвет");
	case GuPropUi_PrimLineWidth:
		return _T("Толщина");
	// Текст — не фигура: подписи называют предмет (надпись и её фон), а не
	// «заливку/контур», которых у текстового примитива нет.
	case GuPropUi_PrimTextColor:
		return _T("Цвет текста");
	case GuPropUi_PrimBackColor:
		return _T("Цвет фона");
	case GuPropUi_PrimImage:
		return _T("Изображение");
	default:
		return _T("");
	}
}
