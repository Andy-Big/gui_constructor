#pragma once

// Подписи property grid — литералы в GuPropertyUiStrings.cpp (UTF-8 BOM).

enum GuPropUiId
{
	GuPropUi_Element = 0,
	GuPropUi_PickHint,
	GuPropUi_Position,
	GuPropUi_Text,
	GuPropUi_TextDesc,
	GuPropUi_TextPosition,
	GuPropUi_Font,
	GuPropUi_BgPaint,
	GuPropUi_AlignH,
	GuPropUi_AlignV,
	GuPropUi_TextColors,
	GuPropUi_BackColors,
	GuPropUi_BmpGroup,
	GuPropUi_BmpFileFilter,
};

LPCTSTR GuPropUiStr(GuPropUiId id);

#define GU_PROP_STR_ELEMENT         GuPropUiStr(GuPropUi_Element)
#define GU_PROP_STR_PICK_HINT       GuPropUiStr(GuPropUi_PickHint)
#define GU_PROP_STR_POSITION        GuPropUiStr(GuPropUi_Position)
#define GU_PROP_STR_TEXT            GuPropUiStr(GuPropUi_Text)
#define GU_PROP_STR_TEXT_DESC       GuPropUiStr(GuPropUi_TextDesc)
#define GU_PROP_STR_TEXT_POSITION   GuPropUiStr(GuPropUi_TextPosition)
#define GU_PROP_STR_FONT            GuPropUiStr(GuPropUi_Font)
#define GU_PROP_STR_BG_PAINT        GuPropUiStr(GuPropUi_BgPaint)
#define GU_PROP_STR_ALIGN_H         GuPropUiStr(GuPropUi_AlignH)
#define GU_PROP_STR_ALIGN_V         GuPropUiStr(GuPropUi_AlignV)
#define GU_PROP_STR_TEXT_COLORS     GuPropUiStr(GuPropUi_TextColors)
#define GU_PROP_STR_BACK_COLORS     GuPropUiStr(GuPropUi_BackColors)
#define GU_PROP_STR_BMP_GROUP       GuPropUiStr(GuPropUi_BmpGroup)
#define GU_PROP_STR_BMP_FILE_FILTER GuPropUiStr(GuPropUi_BmpFileFilter)