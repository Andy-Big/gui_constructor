#pragma once

// Бинарный формат .guip v1 (см. docs/plan.md §7.2).

#pragma pack(push, 1)

struct GuipFileHeader
{
	char     magic[4];           // 'G','U','I','P'
	UINT16   formatVersion;      // 1
	UINT16   flags;              // 0
	UINT16   displayWidth;
	UINT16   displayHeight;
	UINT32   screenCount;        // E2: 0
	UINT32   assetCount;         // E2: 0
	UINT32   directoryOffset;    // байт от начала файла; E3: =kGuipHeaderSize если есть тело
};

#pragma pack(pop)

// Тело файла (E3+): сразу после заголовка при directoryOffset == kGuipHeaderSize.
// UINT32 activeScreenIndex;
// v2: UINT16 gridSize; UINT16 gridSnap (0/1);
// v4: UINT16 gridVisible (0/1) — после gridSnap;
// для каждого экрана (screenCount):
//   UINT16 nameByteLen; UTF-8 name[nameByteLen];
//   UINT32 elementCount;
//   elementCount × (GuipElementRecord [+ v3: GuipElementAttrsV3 + 5×UTF-8])

#pragma pack(push, 1)

struct GuipElementRecord
{
	INT16 left;
	INT16 top;
	INT16 right;
	INT16 bottom;
};

struct GuipElementAttrsV3
{
	UINT16 textcolor_en;
	UINT16 textcolor_press;
	UINT16 textcolor_dis;
	UINT16 textcolor_act;
	UINT16 backcolor_en;
	UINT16 backcolor_press;
	UINT16 backcolor_dis;
	UINT16 backcolor_act;
	INT16 text_left;
	INT16 text_top;
	INT16 text_right;
	INT16 text_bottom;
	UINT8 font;
	UINT8 bgpaint;
	UINT8 align_h;
	UINT8 align_v;
	INT8  group_id;
	UINT8 button_id;
	UINT8 reserved;
};

#pragma pack(pop)

// v3: после GuipElementRecord — GuipElementAttrsV3 и 5× UTF-8 строк
// (text, bg_en, bg_press, bg_dis, bg_act).

static const UINT kGuipFormatVersion = 3;
static const SIZE_T kGuipHeaderSize = sizeof(GuipFileHeader);

inline BOOL GuipHeaderIsValid(const GuipFileHeader& h)
{
	return h.magic[0] == 'G' && h.magic[1] == 'U' && h.magic[2] == 'I' && h.magic[3] == 'P'
		&& (h.formatVersion == 1 || h.formatVersion == 2 || h.formatVersion == 3);
}