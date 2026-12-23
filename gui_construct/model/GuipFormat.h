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
	UINT16   formatVersion;      // версия формата: 1..kGuipFormatVersion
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
	INT8  group_id;				// резерв (бывший group_id; пишется 0, при чтении игнорируется)
	UINT8 button_id;			// резерв (бывший button_id; пишется 0, при чтении игнорируется)
	UINT8 reserved;              // v5: «Весь элемент» (0/1)
};

#pragma pack(pop)

// v3: после GuipElementRecord — GuipElementAttrsV3 и 5× UTF-8 строк
// (text, bg_en, bg_press, bg_dis, bg_act).
// v5: GuipElementAttrsV3.reserved = флаг «Весь элемент» (0/1).
// v6: после GuipElementAttrsV3 — GuipElementDesignV6 (поля группы «Дизайн»).
// v7: после design — UTF-8 имя элемента (уникально по проекту, для export).
// v8: после UTF-8 имени экрана — GuipScreenAttrsV8 и две UTF-8 строки (фон BMP, legacy имя _process).
// v13: вместо второй строки v8 — GuipScreenFuncsV13 + UTF-8 (custom paint, custom process, prevscreen).
// v14: после настроек сетки — GuipProjectConfigV14 (TG_CONFIG редактора).
// v15: после prevscreen экрана — UTF-8 путь подложки + GuipScreenDesignV15 (прозрачность, отключение).
// v16: после GuipProjectConfigV14 — UTF-8 путь каталога шрифтов lcd_ui (§7.3).
// v9: после UTF-8 имени элемента (v7) — GuipElementBorderV9 (btnbordercolor_*).
// v10: GuipElementBorderV10 — v9 + corner_radius + border_width.
// v11: GuipElementFuncsV11 + 4×UTF-8 имён кастомных funcs (после border, до text).
// v12: UTF-8 имя childscreen (пусто → NULL); после блока v11, до text.
// v18: после блока v15 «Дизайн» экрана — UINT16 primitiveCount и записи
//      GuipPrimitiveRecordV18 (примитивы фона, порядок = порядок перекрытия).
//      Файлы v17 и ниже читаются как «0 примитивов», миграции нет.
// v19: в конце записи элемента (после 4 индексов фоновых изображений) —
//      GuipElementBehaviorV19 (options.repaintonpress). Файлы v18 и ниже
//      читаются как repaintonpress = 1 (дефолт редактора), поэтому вид старых
//      проектов в предпросмотре не меняется.
// v20: вид примитива GuPrim_Text (3). Запись примитива стала
//      GuipPrimitiveRecordV20 (базовые 20 байт + font/alignH/alignV), за ней —
//      UTF-8 строка текста (UINT16 длина + байты; пустая — 2 нулевых байта).
//      Строка пишется для КАЖДОГО примитива (у фигур пустая), поэтому раскладка
//      записи не зависит от вида. Файлы v18/v19 читаются по-старому: у их
//      примитивов текст пуст, шрифт 0xFF, выравнивание Left/Top.
// v21: вид примитива GuPrim_Image (4). Запись примитива — GuipPrimitiveRecordV21
//      (v20 + UINT16 imageIndex — индекс таблицы IMAGE, 0xFFFF — нет), за ней та
//      же UTF-8 строка текста (у изображения пустая). Файлы v20 и ниже читаются
//      с imageIndex = 0xFFFF.
// v22: в конце тела (после секций ресурсов) — 5 UTF-8 строк стартовых папок
//      диалогов (абсолютные пути, пустая строка — не задана) в порядке
//      GuProjectFolderKind: открытие проекта, импорт шрифтов, импорт изображений,
//      импорт подложек, экспорт. Файлы v21 и ниже читаются с пустыми папками.
//
// --- v17: встроенные ресурсы, внешних путей нет (§7.1–7.4) ---
// Изменения в блоках экрана и элемента:
//   * экран: вместо UTF-8 пути фона — UINT16 index (таблица IMAGE, 0xFFFF — нет);
//     вместо UTF-8 пути подложки — UINT16 index (таблица UNDERLAY, 0xFFFF — нет);
//   * элемент: вместо 4× UTF-8 путей фонов — 4× UINT16 index (таблица IMAGE);
//   * после экранов — секции ресурсов в порядке FONT, IMAGE, UNDERLAY:
//       UINT32 fontCount;
//       fontCount × ( UTF-8 name, GuipFontRecordV17,
//                     symCount × UINT16 width[], UINT32 dataBytes, dataBytes × UINT8 );
//       UINT32 imageCount;
//       imageCount × ( UTF-8 name, GuipImageRecordV17, byteLength × UINT8 );
//       UINT32 underlayCount; underlayCount × (то же, что IMAGE);
//   * каталог шрифтов lcd_ui (v16) в файл больше не пишется;
//   * header.assetCount = суммарное число записей трёх таблиц.
// Файлы v1..v16 по-прежнему читаются: пути ресурсов обнуляются (индекс 0xFFFF),
// число потерянных ссылок сообщается пользователю после открытия.

#pragma pack(push, 1)

// Цвета рамки элемента (v9), RGB565 — зеркало TG_BUTTON::btnbordercolor_*.
struct GuipElementBorderV9
{
	UINT16 bordercolor_en;
	UINT16 bordercolor_press;
	UINT16 bordercolor_dis;
	UINT16 bordercolor_act;
};

// Граница и форма элемента (v10): цвета + TG_BUTTON::corner_radius / border_width.
struct GuipElementBorderV10
{
	UINT16 bordercolor_en;
	UINT16 bordercolor_press;
	UINT16 bordercolor_dis;
	UINT16 bordercolor_act;
	UINT16 corner_radius;	// px, радиус скругления углов
	UINT16 border_width;	// px, граница внутрь position
};

#pragma pack(pop)

#pragma pack(push, 1)

// Привязка funcs.* элемента (v11); байты — GuElementFuncKind.
struct GuipElementFuncsV11
{
	UINT8 call_paint;		// _call_paint
	UINT8 call_process;		// _call_process
	UINT8 call_press;		// _call_press
	UINT8 call_longpress;	// _call_longpress
};

#pragma pack(pop)

#pragma pack(push, 1)

// Поведение кнопки (v19) — зеркало TG_BUTTON::options.repaintonpress.
// 0 — нажатие НЕ перерисовывает кнопку: на МК остаются цвета предыдущего
//     состояния (press-цвета не видны), так выглядит обнулённый TG_BUTTON;
// 1 — нажатие перерисовывает кнопку press-цветами (индикация нажатия).
// Поле записано в конце записи элемента, после 4 индексов фоновых изображений.
struct GuipElementBehaviorV19
{
	UINT8 repaintOnPress;	// 0/1 — options.repaintonpress
	UINT8 reserved[3];		// резерв, 0 (выравнивание следующих версий)
};

#pragma pack(pop)

#pragma pack(push, 1)

// Атрибуты экрана (v8): зеркало основных полей TG_SCREEN в редакторе.
struct GuipScreenAttrsV8
{
	UINT16 backcolor;	// RGB565 фона экрана
	UINT16 textcolor;	// RGB565 текста по умолчанию
	UINT8  font;		// индекс GuFont
	UINT8  reserved[3];	// зарезервировано, 0
};

// Привязка funcs._callpaint / _process экрана (v13); байты — GuScreenFuncKind.
struct GuipScreenFuncsV13
{
	UINT8 call_paint;
	UINT8 call_process;
};

// Глобальные настройки GUI (v14), зеркало TG_CONFIG.
struct GuipProjectConfigV14
{
	UINT16 scrtextcolor;
	UINT16 scrbackcolor;
	UINT8  scrfont;
	UINT8  reservedScr;
	UINT16 btntextcolor_en;
	UINT16 btntextcolor_press;
	UINT16 btntextcolor_dis;
	UINT16 btntextcolor_act;
	UINT16 btnbackcolor_en;
	UINT16 btnbackcolor_press;
	UINT16 btnbackcolor_dis;
	UINT16 btnbackcolor_act;
	UINT16 btnbordercolor_en;
	UINT16 btnbordercolor_press;
	UINT16 btnbordercolor_dis;
	UINT16 btnbordercolor_act;
	UINT8  btnfont;
	UINT8  reservedBtn;
	UINT16 btncorner_radius;
	UINT16 btnborder_width;
	UINT8  mb_text_font;
	UINT8  mb_capt_font;
	UINT16 mb_text_color;
	UINT16 mb_box_backcolor;
	UINT16 mb_capt_textcolor;
	UINT16 mb_capt_backcolor;
};

#pragma pack(pop)

#pragma pack(push, 1)

// Поля группы «Дизайн» на элемент (v6+): состояние отображения экспортируется
// в options.* TG_BUTTON, флаг фиксации — только редактор.
struct GuipElementDesignV6
{
	UINT8 previewState;	// GuVisualState: предпросмотр на холсте и начальное состояние в export
	UINT8 flags;		// бит0: зафиксирован (1 — нельзя двигать и править свойства)
};

#pragma pack(pop)

static const UINT8 kGuipDesignFlagLocked = 0x01;

// Актуальная версия, которую пишет редактор.
#pragma pack(push, 1)

// Подложка «Дизайн» экрана (v15), только редактор.
struct GuipScreenDesignV15
{
	UINT8 underlay_transparency;	// 0 непрозрачно .. 100 невидимо
	UINT8 underlay_disabled;		// 1 — не рисовать подложку
	UINT8 reserved[2];
};

// Запись примитива фона экрана (v18). Раскладка 1:1 повторяет базовые поля
// GuPrimitive (model/GuPrimitive.h) — 20 байт; смысл полей зависит от kind
// (см. plan.md §7.3): Rect/RoundRect — углы, Circle — центр + radius,
// Line — два конца, Text — регион. Геометрия хранится INT16, поэтому круг и
// произвольный наклонный отрезок не требуют «ограничивающего прямоугольника».
struct GuipPrimitiveRecordV18
{
	UINT8  kind;			// GuPrimitiveKind
	UINT8  style;			// GuPrimStyle: биты Fill | Border
	UINT8  flags;			// бит 0 — зафиксирован
	UINT8  reserved;		// 0
	UINT16 borderWidth;		// толщина контура/линии, px
	UINT16 radius;			// радиус RoundRect и Circle, px (Rect/Line/Text — 0)
	UINT16 colorFill;		// RGB565 заливки (Text — цвет фона)
	UINT16 colorBorder;		// RGB565 контура/линии (Text — цвет текста)
	INT16  x1;				// геометрия, смысл по kind
	INT16  y1;
	INT16  x2;
	INT16  y2;
};

// Запись примитива v20: те же 20 базовых байт + поля текста. Сразу за структурой
// идёт UTF-8 строка текста (UINT16 длина + байты) — для ВСЕХ видов, у фигур
// пустая. Так читатель v20 всегда знает, где начинается следующая запись,
// и не зависит от kind. Поля text/align для фигур не используются.
struct GuipPrimitiveRecordV20
{
	UINT8  kind;			// GuPrimitiveKind (3 — Text)
	UINT8  style;			// GuPrimStyle (у Text всегда Fill)
	UINT8  flags;			// бит 0 — зафиксирован
	UINT8  reserved;		// 0
	UINT16 borderWidth;		// толщина контура/линии, px (у Text/Image 0)
	UINT16 radius;			// радиус RoundRect и Circle, px (у Text/Image 0)
	UINT16 colorFill;		// RGB565 заливки (Text — цвет фона)
	UINT16 colorBorder;		// RGB565 контура/линии (Text — цвет текста)
	INT16  x1;				// геометрия/регион, смысл по kind
	INT16  y1;
	INT16  x2;
	INT16  y2;
	UINT8  font;			// GuFont: индекс таблицы шрифтов (Text)
	UINT8  alignH;			// GuTextAlignH (Text)
	UINT8  alignV;			// GuTextAlignV (Text)
	UINT8  reserved2;		// резерв, 0
};

// Запись примитива v21: копия v20 (24 байта) + UINT16 imageIndex (индекс IMAGE
// для вида GuPrim_Image; для остальных видов пишется 0xFFFF). Сразу за структурой
// — прежняя UTF-8 строка текста.
struct GuipPrimitiveRecordV21
{
	UINT8  kind;			// GuPrimitiveKind (3 — Text, 4 — Image)
	UINT8  style;			// GuPrimStyle (у Text/Image всегда Fill)
	UINT8  flags;			// бит 0 — зафиксирован
	UINT8  reserved;		// 0
	UINT16 borderWidth;		// толщина контура/линии, px (у Text/Image 0)
	UINT16 radius;			// радиус RoundRect и Circle, px (у Text/Image 0)
	UINT16 colorFill;		// RGB565 заливки (Text — цвет фона)
	UINT16 colorBorder;		// RGB565 контура/линии (Text — цвет текста)
	INT16  x1;				// геометрия/регион, смысл по kind
	INT16  y1;
	INT16  x2;
	INT16  y2;
	UINT8  font;			// GuFont: индекс таблицы шрифтов (Text)
	UINT8  alignH;			// GuTextAlignH (Text)
	UINT8  alignV;			// GuTextAlignV (Text)
	UINT8  reserved2;		// резерв, 0
	UINT16 imageIndex;		// индекс таблицы IMAGE (0xFFFF — нет), Image
};

#pragma pack(pop)

// Заголовок записи шрифта в секции FONT (v17): имя идёт как UTF-8 строка, затем
// эта структура, затем таблица ширин и байты глифов.
// Имя — единственный идентификатор шрифта (`font_<name>` в нижнем регистре);
// производные имена (файл, массивы, GUIFNT_*) в файле не хранятся (§7.4).
#pragma pack(push, 1)
struct GuipFontRecordV17
{
	UINT16 symCount;	// число элементов в таблице ширин
	UINT8  height;		// высота глифа, px
	UINT8  reserved;	// выравнивание/резерв, 0
};
#pragma pack(pop)

// Заголовок записи изображения/подложки в секциях IMAGE/UNDERLAY (v17).
// После него идут byteLength байт исходного файла «как есть» (PNG/BMP/JPG).
#pragma pack(push, 1)
struct GuipImageRecordV17
{
	UINT8  format;		// GuImageFormat (подсказка для декодера/диагностики)
	UINT8  reserved[3];	// резерв, 0
	UINT32 byteLength;	// длина блоба в байтах (не больше остатка файла)
};
#pragma pack(pop)

static const UINT kGuipFormatVersion = 22;
// Размер заголовка в байтах (directoryOffset для файлов с телом).
static const SIZE_T kGuipHeaderSize = sizeof(GuipFileHeader);
// Размер базовой записи примитива фона (v18) — проверяется при чтении, чтобы
// раскладка GuipPrimitiveRecordV18 не разъехалась с моделью молча.
static const UINT kGuipPrimitiveRecordSize = 20;
// Размер записи примитива v20 (20 базовых + 4 поля текста); UTF-8 строка
// пишется отдельно сразу за структурой.
static const UINT kGuipPrimitiveRecordSizeV20 = 24;
// Размер записи примитива v21 (v20 + UINT16 imageIndex); строка текста — следом.
static const UINT kGuipPrimitiveRecordSizeV21 = 26;

// Проверить сигнатуру и поддерживаемую версию формата.
// Возвращает TRUE, если файл можно пытаться читать.
// Верхняя граница версии берётся из kGuipFormatVersion (P2.17): при выпуске
// следующей версии достаточно поменять одну константу, литерал в проверке
// не разъедется с записью.
inline BOOL GuipHeaderIsValid(const GuipFileHeader& h)
{
	return h.magic[0] == 'G' && h.magic[1] == 'U' && h.magic[2] == 'I' && h.magic[3] == 'P'
		&& (h.formatVersion >= 1 && h.formatVersion <= (UINT16)kGuipFormatVersion);
}
