// GuPropertyUiStrings.h : идентификаторы и макросы подписей панели свойств.
//
// Подписи вынесены из GuPropertiesPane.cpp в отдельный модуль, чтобы вся
// пользовательская терминология лежала в одном месте (UTF-8 с BOM).

#pragma once

// Подписи property grid — литералы в GuPropertyUiStrings.cpp (UTF-8 BOM).

// Идентификатор подписи; значение совпадает с порядком в GuPropUiStr().
enum GuPropUiId
{
	GuPropUi_Element = 0,	// заголовок строки «Элемент»
	GuPropUi_PickHint,		// подсказка «выберите элемент»
	GuPropUi_Position,		// группа «Позиция»
	GuPropUi_Width,			// «Ширина»
	GuPropUi_Height,		// «Высота»
	GuPropUi_Text,			// «Значение» (UTF-8, addparameter)
	GuPropUi_TextDesc,		// описание свойства значения
	GuPropUi_TextPosition,	// группа «Текст»
	GuPropUi_TextFullElement,	// флаг «Весь элемент»
	GuPropUi_TextFullDesc,	// описание флага «Весь элемент»
	GuPropUi_Font,			// «Шрифт»
	GuPropUi_BgPaint,		// «Тип фона» (bgpaint)
	GuPropUi_AlignH,		// «Выравнивание (г)»
	GuPropUi_AlignV,		// «Выравнивание (в)»
	GuPropUi_TextColors,	// (не используется как группа; см. TextColor*)
	GuPropUi_TextColorEn,	// «Цвет Enabled»
	GuPropUi_TextColorPress,	// «Цвет Pressed»
	GuPropUi_TextColorDis,	// «Цвет Disabled»
	GuPropUi_TextColorAct,	// «Цвет Active»
	GuPropUi_BackColors,	// группа «Фон»
	GuPropUi_BackColorEn,	// «Цвет Enabled» (фон)
	GuPropUi_BackColorPress,
	GuPropUi_BackColorDis,
	GuPropUi_BackColorAct,
	GuPropUi_BmpGroup,		// (не используется как группа)
	GuPropUi_BmpImageEn,	// «Изображение Enabled»
	GuPropUi_BmpImagePress,
	GuPropUi_BmpImageDis,
	GuPropUi_BmpImageAct,
	GuPropUi_BmpFileFilter,	// фильтр диалога выбора BMP
	GuPropUi_DesignGroup,	// группа «Дизайн» (только редактор)
	GuPropUi_DesignPreviewState,	// «Состояние отображения»
	GuPropUi_DesignPreviewDesc,	// описание предпросмотра
	GuPropUi_DesignLocked,		// «Зафиксирован»
	GuPropUi_DesignLockedDesc,	// описание фиксации
	GuPropUi_DesignElementName,	// «Имя» элемента
	GuPropUi_DesignElementNameDesc,
	GuPropUi_ScreenGroup,		// группа свойств активного экрана
	GuPropUi_ScreenName,		// имя экрана
	GuPropUi_ScreenNameDesc,	// описание имени экрана
	GuPropUi_ScreenTextColor,	// цвет текста экрана
	GuPropUi_ScreenBackColor,	// цвет фона экрана
	GuPropUi_ScreenBgImage,		// фоновое изображение экрана
	GuPropUi_ScreenCustomProcess,	// имя кастомного _process
	GuPropUi_ScreenCustomProcessDesc,
};

// Вернуть текст подписи; для неизвестного id — пустая строка.
LPCTSTR GuPropUiStr(GuPropUiId id);

#define GU_PROP_STR_ELEMENT         GuPropUiStr(GuPropUi_Element)
#define GU_PROP_STR_PICK_HINT       GuPropUiStr(GuPropUi_PickHint)
#define GU_PROP_STR_POSITION        GuPropUiStr(GuPropUi_Position)
#define GU_PROP_STR_WIDTH           GuPropUiStr(GuPropUi_Width)
#define GU_PROP_STR_HEIGHT          GuPropUiStr(GuPropUi_Height)
#define GU_PROP_STR_TEXT            GuPropUiStr(GuPropUi_Text)
#define GU_PROP_STR_TEXT_DESC       GuPropUiStr(GuPropUi_TextDesc)
#define GU_PROP_STR_TEXT_POSITION   GuPropUiStr(GuPropUi_TextPosition)
#define GU_PROP_STR_TEXT_FULL_ELEMENT GuPropUiStr(GuPropUi_TextFullElement)
#define GU_PROP_STR_TEXT_FULL_DESC  GuPropUiStr(GuPropUi_TextFullDesc)
#define GU_PROP_STR_FONT            GuPropUiStr(GuPropUi_Font)
#define GU_PROP_STR_BG_PAINT        GuPropUiStr(GuPropUi_BgPaint)
#define GU_PROP_STR_ALIGN_H         GuPropUiStr(GuPropUi_AlignH)
#define GU_PROP_STR_ALIGN_V         GuPropUiStr(GuPropUi_AlignV)
#define GU_PROP_STR_TEXT_COLORS     GuPropUiStr(GuPropUi_TextColors)
#define GU_PROP_STR_TEXT_COLOR_EN       GuPropUiStr(GuPropUi_TextColorEn)
#define GU_PROP_STR_TEXT_COLOR_PRESS    GuPropUiStr(GuPropUi_TextColorPress)
#define GU_PROP_STR_TEXT_COLOR_DIS      GuPropUiStr(GuPropUi_TextColorDis)
#define GU_PROP_STR_TEXT_COLOR_ACT      GuPropUiStr(GuPropUi_TextColorAct)
#define GU_PROP_STR_BACK_GROUP      GuPropUiStr(GuPropUi_BackColors)
#define GU_PROP_STR_BACK_COLORS     GU_PROP_STR_BACK_GROUP
#define GU_PROP_STR_BACK_COLOR_EN       GuPropUiStr(GuPropUi_BackColorEn)
#define GU_PROP_STR_BACK_COLOR_PRESS    GuPropUiStr(GuPropUi_BackColorPress)
#define GU_PROP_STR_BACK_COLOR_DIS      GuPropUiStr(GuPropUi_BackColorDis)
#define GU_PROP_STR_BACK_COLOR_ACT      GuPropUiStr(GuPropUi_BackColorAct)
#define GU_PROP_STR_BMP_GROUP       GuPropUiStr(GuPropUi_BmpGroup)
#define GU_PROP_STR_BMP_IMAGE_EN        GuPropUiStr(GuPropUi_BmpImageEn)
#define GU_PROP_STR_BMP_IMAGE_PRESS      GuPropUiStr(GuPropUi_BmpImagePress)
#define GU_PROP_STR_BMP_IMAGE_DIS        GuPropUiStr(GuPropUi_BmpImageDis)
#define GU_PROP_STR_BMP_IMAGE_ACT        GuPropUiStr(GuPropUi_BmpImageAct)
#define GU_PROP_STR_BMP_FILE_FILTER GuPropUiStr(GuPropUi_BmpFileFilter)
#define GU_PROP_STR_DESIGN_GROUP    GuPropUiStr(GuPropUi_DesignGroup)
#define GU_PROP_STR_DESIGN_PREVIEW_STATE GuPropUiStr(GuPropUi_DesignPreviewState)
#define GU_PROP_STR_DESIGN_PREVIEW_DESC GuPropUiStr(GuPropUi_DesignPreviewDesc)
#define GU_PROP_STR_DESIGN_LOCKED       GuPropUiStr(GuPropUi_DesignLocked)
#define GU_PROP_STR_DESIGN_LOCKED_DESC  GuPropUiStr(GuPropUi_DesignLockedDesc)
#define GU_PROP_STR_DESIGN_ELEMENT_NAME GuPropUiStr(GuPropUi_DesignElementName)
#define GU_PROP_STR_DESIGN_ELEMENT_NAME_DESC GuPropUiStr(GuPropUi_DesignElementNameDesc)
#define GU_PROP_STR_SCREEN_GROUP        GuPropUiStr(GuPropUi_ScreenGroup)
#define GU_PROP_STR_SCREEN_NAME         GuPropUiStr(GuPropUi_ScreenName)
#define GU_PROP_STR_SCREEN_NAME_DESC    GuPropUiStr(GuPropUi_ScreenNameDesc)
#define GU_PROP_STR_SCREEN_TEXT_COLOR   GuPropUiStr(GuPropUi_ScreenTextColor)
#define GU_PROP_STR_SCREEN_BACK_COLOR   GuPropUiStr(GuPropUi_ScreenBackColor)
#define GU_PROP_STR_SCREEN_BG_IMAGE     GuPropUiStr(GuPropUi_ScreenBgImage)
#define GU_PROP_STR_SCREEN_CUSTOM_PROCESS GuPropUiStr(GuPropUi_ScreenCustomProcess)
#define GU_PROP_STR_SCREEN_CUSTOM_PROCESS_DESC GuPropUiStr(GuPropUi_ScreenCustomProcessDesc)
