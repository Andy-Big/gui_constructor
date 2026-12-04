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
	GuPropUi_Text,			// «Текст (UTF-8)»
	GuPropUi_TextDesc,		// описание свойства текста
	GuPropUi_TextPosition,	// группа «Положение текста»
	GuPropUi_TextFullElement,	// флаг «Весь элемент»
	GuPropUi_TextFullDesc,	// описание флага «Весь элемент»
	GuPropUi_Font,			// «Шрифт»
	GuPropUi_BgPaint,		// «Фон (bgpaint)»
	GuPropUi_AlignH,		// «Выравнивание (г)»
	GuPropUi_AlignV,		// «Выравнивание (в)»
	GuPropUi_TextColors,	// группа «Цвета текста»
	GuPropUi_BackColors,	// группа «Цвета фона»
	GuPropUi_BmpGroup,		// группа BMP-фонов
	GuPropUi_BmpFileFilter,	// фильтр диалога выбора BMP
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
#define GU_PROP_STR_BACK_COLORS     GuPropUiStr(GuPropUi_BackColors)
#define GU_PROP_STR_BMP_GROUP       GuPropUiStr(GuPropUi_BmpGroup)
#define GU_PROP_STR_BMP_FILE_FILTER GuPropUiStr(GuPropUi_BmpFileFilter)
