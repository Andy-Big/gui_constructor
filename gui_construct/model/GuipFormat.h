// GuipFormat.h : бинарный формат файла проекта .guip (см. docs/plan.md §7.2).
//
// Структуры упакованы по 1 байту (#pragma pack(1)), поэтому размер записи
// одинаков на любой платформе и файл можно читать на МК.
// Все многословные значения — little-endian (как на x86/x64 и ARM).

#pragma once

// Бинарный формат .guip v1 (см. docs/plan.md §7.2).

#pragma pack(push, 1)

// Заголовок файла — всегда первые байты .guip.
struct GuipFileHeader
{
	char     magic[4];           // 'G','U','I','P' — сигнатура формата
	UINT16   formatVersion;      // версия формата: 1..8 (см. kGuipFormatVersion)
	UINT16   flags;              // зарезервировано, 0
	UINT16   displayWidth;       // ширина дисплея проекта, px
	UINT16   displayHeight;      // высота дисплея проекта, px
	UINT32   screenCount;        // количество экранов (v1: 0)
	UINT32   assetCount;         // количество ресурсов (v1: 0, BMP пока не встраиваются)
	UINT32   directoryOffset;    // байт от начала файла; =kGuipHeaderSize, если тело есть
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

// Прямоугольник элемента (TG_RECT, границы включительные).
struct GuipElementRecord
{
	INT16 left;		// X левой границы
	INT16 top;		// Y верхней границы
	INT16 right;	// X правой границы (включительно)
	INT16 bottom;	// Y нижней границы (включительно)
};

// Атрибуты элемента (v3+). Цвета — RGB565, как в TG_BUTTON.
struct GuipElementAttrsV3
{
	UINT16 textcolor_en;		// цвет текста, Enabled
	UINT16 textcolor_press;		// цвет текста, Pressed
	UINT16 textcolor_dis;		// цвет текста, Disabled
	UINT16 textcolor_act;		// цвет текста, Active
	UINT16 backcolor_en;		// цвет фона, Enabled
	UINT16 backcolor_press;		// цвет фона, Pressed
	UINT16 backcolor_dis;		// цвет фона, Disabled
	UINT16 backcolor_act;		// цвет фона, Active
	INT16 text_left;			// абсолютный прямоугольник текста (TG_RECT)
	INT16 text_top;
	INT16 text_right;
	INT16 text_bottom;
	UINT8 font;					// индекс GuFont
	UINT8 bgpaint;				// индекс GuBgPaint
	UINT8 align_h;				// индекс GuTextAlignH
	UINT8 align_v;				// индекс GuTextAlignV
	INT8  group_id;				// group_id радиогруппы
	UINT8 button_id;			// button_id кнопки tgui
	UINT8 reserved;              // v5: «Весь элемент» (0/1)
};

#pragma pack(pop)

// v3: после GuipElementRecord — GuipElementAttrsV3 и 5× UTF-8 строк
// (text, bg_en, bg_press, bg_dis, bg_act).
// v5: GuipElementAttrsV3.reserved = флаг «Весь элемент» (0/1).
// v6: после GuipElementAttrsV3 — GuipElementDesignV6 (поля группы «Дизайн»).
// v7: после design — UTF-8 имя элемента (уникально на экране, для export).
// v8: после UTF-8 имени экрана — GuipScreenAttrsV8 и две UTF-8 строки (фон BMP, имя _process).

#pragma pack(push, 1)

// Атрибуты экрана (v8): зеркало основных полей TG_SCREEN в редакторе.
struct GuipScreenAttrsV8
{
	UINT16 backcolor;	// RGB565 фона экрана
	UINT16 textcolor;	// RGB565 текста по умолчанию
	UINT8  font;		// индекс GuFont
	UINT8  reserved[3];	// зарезервировано, 0
};

#pragma pack(pop)

#pragma pack(push, 1)

// Поля группы «Дизайн» на элемент (v6+); не экспортируются в tgui.
struct GuipElementDesignV6
{
	UINT8 previewState;	// GuVisualState: предпросмотр на холсте
	UINT8 flags;		// бит0: зафиксирован (1 — нельзя двигать и править свойства)
};

#pragma pack(pop)

static const UINT8 kGuipDesignFlagLocked = 0x01;

// Актуальная версия, которую пишет редактор.
static const UINT kGuipFormatVersion = 8;
// Размер заголовка в байтах (directoryOffset для файлов с телом).
static const SIZE_T kGuipHeaderSize = sizeof(GuipFileHeader);

// Проверить сигнатуру и поддерживаемую версию формата.
// Возвращает TRUE, если файл можно пытаться читать.
inline BOOL GuipHeaderIsValid(const GuipFileHeader& h)
{
	return h.magic[0] == 'G' && h.magic[1] == 'U' && h.magic[2] == 'I' && h.magic[3] == 'P'
		&& (h.formatVersion >= 1 && h.formatVersion <= 8);
}
