# Формат файла проекта `.guip` (v21)

Единственный источник сведений о двоичном формате. Структуры определены в
`gui_construct/model/GuipFormat.h`, сериализация — в `model/GuipFile.cpp`.
Актуальная версия записи — **`kGuipFormatVersion = 21`**; загрузчик читает
v1…v21, редактор всегда пишет v21.

## Общие правила

- Один файл на диске, расширение **`.guip`**. **Все ресурсы внутри** (секции
  `FONT`, `IMAGE`, `UNDERLAY`); внешних путей в формате v17+ нет.
- **Упаковка:** `#pragma pack(1)`, поэтому размер записей одинаков на x64 и ARM.
- **Endianness:** little-endian (x64 host и ARM).
- **Строки:** UTF-8 **без BOM**, запись — `UINT16 byteLength` + байты (предел
  65535 байт; проверяется до записи `GuipValidateProjectStrings`). При чтении
  `ReadUtf8String` отвергает битый UTF-8 и встроенный `\0`.
- **Тело — линейный поток** (directory-таблица из ранних черновиков не
  используется): активный экран, настройки сетки, `TG_CONFIG`, экраны с
  элементами и примитивами, секции ресурсов. Каждая версия **дописывает** блок
  в конец владельца и не сдвигает прежние поля.
- **Версия формата:** верхняя граница берётся из `kGuipFormatVersion` (проверка
  `GuipHeaderIsValid`, литерала версии в ней нет).

## Заголовок `GuipFileHeader` (24 байта)

| Смещение | Поле | Тип | Значение |
|----------|------|-----|----------|
| 0 | `magic` | `char[4]` | `'G','U','I','P'` |
| 4 | `formatVersion` | `UINT16` | 1…`kGuipFormatVersion` (сейчас **21**) |
| 6 | `flags` | `UINT16` | зарезервировано, 0 |
| 8 | `displayWidth` | `UINT16` | ширина дисплея проекта, px |
| 10 | `displayHeight` | `UINT16` | высота дисплея проекта, px |
| 12 | `screenCount` | `UINT32` | число экранов |
| 16 | `assetCount` | `UINT32` | суммарное число записей `FONT` + `IMAGE` + `UNDERLAY` (v17+); в v1…v16 — 0 |
| 20 | `directoryOffset` | `UINT32` | байт начала тела; `kGuipHeaderSize` (24) для тела, 0 — тела нет |

Если `screenCount == 0` или `directoryOffset == 0` (файл без тела, v1): создаётся
один пустой экран, сетка — дефолтная (`kDefaultGridSize`, привязка включена,
видимость включена).

Тело читается только при `directoryOffset == kGuipHeaderSize` (24); иное значение —
ошибка загрузки.

## Порядок тела файла (v21)

1. **`UINT32 activeScreenIndex`** — активный экран.
2. **Настройки сетки:** `UINT16 gridSize`, `UINT16 gridSnap` (0/1) — с v2;
   `UINT16 gridVisible` (0/1) — с v4.
3. **`GuipProjectConfigV14`** — `TG_CONFIG` редактора (с v14; для v13 и ниже —
   `ApplyFirmwareDefaults()`).
4. Для v16 и только для v16: **UTF-8 каталог шрифтов** (читается и
   отбрасывается; смещение не ломает следующие поля).
5. **`screenCount` экранов:**
   - UTF-8 имя экрана → `GuIdentifierSanitize` + `MakeUnique` (см. «Загрузка и
     валидация»);
   - тело экрана (`ReadScreenBody`/`PutScreenBlock`);
   - `UINT32 elementCount`;
   - `elementCount` записей элементов.
6. Для v17+: секции ресурсов строго в порядке **`FONT`**, **`IMAGE`**,
   **`UNDERLAY`**.

### Тело экрана

Порядок записи (v21; `ReadScreenBody` понимает все версии):

1. `GuipScreenAttrsV8` (v8+): `backcolor`, `textcolor`, `font`, `reserved[3]`;
   для v1…v7 — дефолты конструктора `GuScreen`.
2. Фон экрана:
   - v8…v16: UTF-8 путь BMP (при чтении обнуляется, ссылка считается потерянной);
   - v17+: `UINT16` индекс `IMAGE` (`0xFFFF` — нет).
3. `GuipScreenFuncsV13` (v13+): `call_paint`, `call_process` (`GuScreenFuncKind`)
   + UTF-8 строки `customPaint`, `customProcess`, `prevscreen`.
   До v13: legacy UTF-8 имя `funcs._process` (непустое → режим «Своя»).
4. Подложка «Дизайн»:
   - v15…v16: UTF-8 путь;
   - v17+: `UINT16` индекс `UNDERLAY` (`0xFFFF` — нет);
   - `GuipScreenDesignV15` (v15+): `underlay_transparency` (0..100),
     `underlay_disabled` (1 — не рисовать), `reserved[2]`.
5. Примитивы фона (v18+): `UINT16 primitiveCount` + записи. В v18 — по 20 байт
   (`GuipPrimitiveRecordV18`); в v19 — также 20-байтовые записи v18; во **v20** —
   `GuipPrimitiveRecordV20` (24 байта); в **v21** — `GuipPrimitiveRecordV21`
   (26 байт: v20 + `UINT16 imageIndex`). Сразу за каждой записью v20/v21 идёт
   UTF-8 строка текста для **всех** видов (у фигур и изображения пустая: 2
   нулевых байта).

### Запись элемента

Порядок записи (v21; `PutElementV3`/`ReadElementBody`):

1. `GuipElementRecord` — `INT16 left, top, right, bottom` (4 поля, `TG_RECT`,
   границы включительные).
2. `GuipElementAttrsV3` (v3+): `textcolor_en/press/dis/act`,
   `backcolor_en/press/dis/act` (RGB565), `text_left/top/right/bottom`
   (абсолютный прямоугольник текста, `INT16`), `font` (`UINT8`), `bgpaint`
   (`UINT8`), `align_h`, `align_v` (`UINT8`), `group_id` (`INT8`), `button_id`
   (`UINT8`), `reserved` (`UINT8`, с v5 — флаг «Весь элемент» 0/1). В v3/v4 флаг
   выводится по совпадению прямоугольника текста с прямоугольником элемента.
3. `GuipElementDesignV6` (v6+): `previewState` (`GuVisualState`), `flags`
   (бит 0 `kGuipDesignFlagLocked` — «Зафиксирован»); для v5 и ниже — Enabled,
   не зафиксирован.
4. UTF-8 имя элемента (v7+); если пусто/версия ниже v7 — выдаётся `element_N`.
5. `GuipElementBorderV10` (v10+): `bordercolor_en/press/dis/act` (RGB565),
   `corner_radius` (`UINT16`, px), `border_width` (`UINT16`, px внутрь
   `position`). Для v9 — `GuipElementBorderV9` без радиуса/толщины.
6. `GuipElementFuncsV11` (v11+): 4 байта `GuElementFuncKind` (`call_paint`,
   `call_process`, `call_press`, `call_longpress`) + 4 UTF-8 имени «Своих»
   функций (`customPaint`, `customProcess`, `customPress`, `customLongpress`).
7. UTF-8 `childscreen` (v12+; пусто → `NULL`).
8. UTF-8 `text` элемента (состояние/подпись, UTF-8).
9. 4 индекса фонов элемента:
   - v3…v16: 4 UTF-8 пути (bg_en/press/dis/act; при чтении обнуляются);
   - v17+: 4 × `UINT16` индекс `IMAGE` (`0xFFFF` — нет).
10. `GuipElementBehaviorV19` (v19+): `UINT8 repaintOnPress` + `UINT8 reserved[3]`
    (`options.repaintonpress`). Файлы v18 и ниже читаются как `1`.

### Запись примитива фона

**v18 — `GuipPrimitiveRecordV18` (20 байт):**

| Смещение | Поле | Тип | Назначение |
|----------|------|-----|------------|
| 0 | `kind` | `UINT8` | `Rect=0`, `Circle=1`, `Line=2`, `Text=3`, `Image=4` (v21) |
| 1 | `style` | `UINT8` | биты `Fill=0x01`, `Border=0x02` |
| 2 | `flags` | `UINT8` | бит 0 — «Зафиксирован» |
| 3 | `reserved` | `UINT8` | 0 |
| 4 | `borderWidth` | `UINT16` | толщина контура/линии, px |
| 6 | `radius` | `UINT16` | радиус `Rect`/`Circle`, px |
| 8 | `colorFill` | `UINT16` | RGB565 заливки (у `Text` — цвет фона региона) |
| 10 | `colorBorder` | `UINT16` | RGB565 контура/линии (у `Text` — цвет текста) |
| 12 | `x1`, `y1`, `x2`, `y2` | 4 × `INT16` | геометрия по виду |

**v20 — `GuipPrimitiveRecordV20` (24 байта):** те же 20 байт + `UINT8 font`
(индекс таблицы шрифтов, `0xFF` — не задан), `UINT8 alignH`, `UINT8 alignV`,
`UINT8 reserved2` = 0; сразу за структурой — `UTF-8 text` (UINT16-длина + байты)
для каждого примитива независимо от вида.

**v21 — `GuipPrimitiveRecordV21` (26 байт):** те же 24 байта v20 +
`UINT16 imageIndex` (индекс таблицы `IMAGE`, `0xFFFF` — нет; используется видом
`Image`, у остальных видов пишется `0xFFFF`); сразу за структурой — прежняя
`UTF-8 text` для каждого примитива.

Смысл геометрии:

- `Rect`: нормализованные углы `(x1,y1)-(x2,y2)`; `radius > 0` — скругление;
- `Circle`: центр `(x1,y1)` + `radius`, `x2 = y2 = 0`;
- `Line`: два конца произвольного наклона, `radius = 0`, `style = Border`;
- `Text`: регион надписи `(x1,y1)-(x2,y2)`, `style = Fill`,
  `radius = borderWidth = 0`, выравнивания `0..2` (Left/Top, Center,
  Right/Bottom);
- `Image`: левый верхний угол `(x1,y1)` и включительные границы `(x2,y2)`,
  ширина/высота равны пиксельному размеру картинки `imageIndex`; `style = Fill`,
  `radius = borderWidth = 0`. При загрузке размеры синхронизируются с ресурсом
  `IMAGE` (после чтения секций ресурсов), а позиция прижимается к дисплею с
  сохранением размера.

Порядок записей = порядок перекрытия (поздняя поверх ранней); элементы всегда
рисуются поверх примитивов. Для v18/v19 записи читаются как «без текста»:
`font = 0xFF`, выравнивания Left/Top, пустая строка; для v20 и ниже
`imageIndex = 0xFFFF` (вид `Image` в старых версиях отбрасывается как
неизвестный). Статические проверки `static_assert` в `GuipFile.cpp` удерживают
размеры 20, 24 и 26 байт.

### Блоки v8–v15 (справочно)

- `GuipScreenAttrsV8`: `backcolor`, `textcolor`, `font`, `reserved[3]`.
- `GuipScreenFuncsV13`: `call_paint`, `call_process`.
- `GuipProjectConfigV14` (зеркало `TG_CONFIG`): `scrtextcolor`,
  `scrbackcolor`, `scrfont`, `reservedScr`, четыре `btntextcolor_*`, четыре
  `btnbackcolor_*`, четыре `btnbordercolor_*` (RGB565), `btnfont`,
  `reservedBtn`, `btncorner_radius`, `btnborder_width`, `mb_text_font`,
  `mb_capt_font`, `mb_text_color`, `mb_box_backcolor`, `mb_capt_textcolor`,
  `mb_capt_backcolor`.
- `GuipElementDesignV6`: `previewState`, `flags`.
- `GuipScreenDesignV15`: `underlay_transparency`, `underlay_disabled`,
  `reserved[2]`.
- `GuipElementBorderV10`: `bordercolor_en/press/dis/act`, `corner_radius`,
  `border_width`.
- `GuipElementFuncsV11`: 4 байта `GuElementFuncKind`.
- `GuipElementBehaviorV19`: `repaintOnPress` + `reserved[3]`.

### Секции ресурсов v17+

Идут подряд после всех экранов, каждая начинается с `UINT32 count`.

| Секция | Индекс в модели | Запись |
|--------|-----------------|--------|
| `FONT` | `UINT8` (`0xFF` — не задан), максимум 255 записей | UTF-8 `name`; `GuipFontRecordV17` (`UINT16 symCount`, `UINT8 height`, `UINT8 reserved`); `symCount × UINT16 width[]`; `UINT32 dataByteLen`; `dataByteLen × UINT8 data[]` |
| `IMAGE` | `UINT16` (`0xFFFF` — нет), в файле ≤ 65534 записей | UTF-8 `name`; `GuipImageRecordV17` (`UINT8 format`, `reserved[3]`, `UINT32 byteLength`); `byteLength × UINT8` — исходные байты файла (PNG/BMP/JPG как есть) |
| `UNDERLAY` | свой домен `UINT16` (`0xFFFF` — нет), в файле ≤ 65534 записей | как `IMAGE`; подложки «Дизайн» не экспортируются |

- `format` — подсказка (0 — неизвестен; декодирование по содержимому).
- Число записей `FONT` в файле ≤ 255; `IMAGE`/`UNDERLAY` — `count < 65535`
  (≤ 65534). Импорт при этом допускает 65535-ю запись `IMAGE`/`UNDERLAY`;
  ограничения импорта/сохранения/загрузки сведены в
  [resources.md](resources.md).
- `dataBytes` шрифта — упакованный поток прошивки (см. [resources.md](resources.md)).
- Имя шрифта в файле одно — полный C-идентификатор в нижнем регистре, уже
  включающий префикс `font_` (например, `font_fnt14`); оно же — имя структуры
  `LCDUI_FONT <name>`. Производные имена (файл `<name>.cpp`, массивы
  `<name>_width[]`/`<name>_data[]`, макрос `GUIFNT_<UPPER(name)>`) вычисляются из
  имени ресурса без повторного добавления префикса `font_` и не хранятся.
- `header.assetCount` = суммарное число записей трёх таблиц.

## История версий формата (загрузчик обязан понимать все версии)

| Версия | Добавлено / изменено |
|--------|----------------------|
| v1 | заголовок, экраны и элементы |
| v2 | сетка (`gridSize`, привязка), активный экран |
| v3 | атрибуты элемента (цвета, шрифт, `textposition`, `bgpaint`, выравнивания, `button_id`/`group_id`) + UTF-8 текст и 4 фона; 4 строки имён фонов |
| v4 | видимость сетки |
| v5 | флаг «Весь элемент» (`reserved` в атрибутах) |
| v6 | группа «Дизайн» элемента (предпросмотр, «Зафиксирован») |
| v7 | UTF-8 имя элемента |
| v8 | атрибуты экрана (цвета, шрифт, фон) |
| v9 | цвета рамки (`GuipElementBorderV9`) |
| v10 | `corner_radius` и `border_width` (`GuipElementBorderV10`) |
| v11 | привязка `funcs.*` элемента + 4 UTF-8 имени |
| v12 | UTF-8 `childscreen` |
| v13 | `funcs` экрана (`paint`/`process`) + UTF-8 `prevscreen` |
| v14 | `TG_CONFIG` (`GuipProjectConfigV14`) |
| v15 | подложка экрана: прозрачность и отключение (`GuipScreenDesignV15`) |
| v16 | путь каталога шрифтов lcd_ui (устарел, при чтении отбрасывается) |
| v17 | **встроенные ресурсы:** секции `FONT`/`IMAGE`/`UNDERLAY`, вместо путей — индексы; каталог шрифтов удалён; `assetCount` |
| v18 | **примитивы фона:** после блока «Дизайн» экрана `UINT16 primitiveCount` + `GuipPrimitiveRecordV18` (20 байт) |
| v19 | **`options.repaintonpress`:** в конце записи элемента `GuipElementBehaviorV19` (4 байта) |
| v20 | **примитив «Текст»:** `GuipPrimitiveRecordV20` (24 байта) + UTF-8 строка надписи сразу за каждой записью (у фигур пустая); `kind = 3` |
| v21 | **примитив «Изображение»:** `GuipPrimitiveRecordV21` (26 байт: v20 + `UINT16 imageIndex`); `kind = 4`, ссылка на таблицу `IMAGE` |

### Обратная совместимость и загрузка старых форматов

- **v16 и ниже:** строки путей к ресурсам обнуляются (`0xFF`/`0xFFFF`),
  `AddLegacyAssetsDropped` считает потерянные ссылки, пользователю показывается
  одно предупреждение (`ConsumeLegacyAssetsDroppedWarning`); миграции нет,
  ресурсы импортируются заново.
- **v1…v13:** отсутствующие блоки получают дефолты (`ApplyFirmwareDefaults`,
  дефолты `GuScreen`/`GuElement`); legacy-имя `process` v8 трактуется как режим
  «Своя».
- **v3/v4:** флаг «Весь элемент» выводится по совпадению прямоугольников текста
  и элемента.
- **v5 и ниже:** «Дизайн» — Enabled, не зафиксирован; имена элементов —
  `element_N`.
- **v17 и ниже:** при чтении нет блока примитивов → «0 примитивов».
- **v18/v19:** примитивы читаются без текстовых полей; v18 — без
  `repaintOnPress` (дефолт 1).
- **v20 и ниже:** у примитивов нет поля `imageIndex` (`0xFFFF`); `kind = 4`
  отбрасывается как неизвестный.
- **v17:** `assetCount` должен соответствовать числу записей; чтение секций
  идёт фиксированно в порядке `FONT`, `IMAGE`, `UNDERLAY`.

## Валидация при чтении

1. **Заголовок:** длина файла ≥ 24; сигнатура `GUIP`; `formatVersion` в
   1…`kGuipFormatVersion`; `SetDisplaySize` принимает размеры; при наличии тела
   `directoryOffset == 24`; файл содержит `activeIndex`.
2. **Имена:** имена экранов и элементов нормализуются `GuIdentifierSanitize` и
   уникализируются; `prevscreen`/`childscreen` разрешаются по **исходным** именам
   после чтения всех экранов (чтобы новая нормализация не дала ложных совпадений
   со старым именем). Счётчик исправлений возвращается наружу; если он > 0,
   документ помечается изменённым (`GuProject::LoadFromFile`), чтобы исправления
   не потерялись при закрытии.
3. **Строки:** битый UTF-8 и `\0` внутри строки — ошибка чтения (не заменяется
   на `?`).
4. **Ресурсы (v17+):**
   - длина блоба ресурса (непустого) проверяется по остатку файла и пределу
     `kMaxBlobBytes` = 512 МиБ **до** выделения памяти (`ReadResourceBlob`);
     предел действует на каждый блоб отдельно;
   - число шрифтов ≤ 255; число изображений/подложек ≤ 65534
     (`count < 0xFFFF`; импорт допускает 65535 записей — см.
     [resources.md](resources.md) и P2.23 в [todo_fixes.md](../todo_fixes.md));
   - имя шрифта нормализуется к политике идентификаторов;
   - шрифт: `height > 0`, `symCount > 0`, `width`/`data` непустые; проверка
     объёма `data.size() >= Σ ceil((w_i & 0x7FFF) * height / 8)` выполняется при
     импорте, а при загрузке `.guip` и в `GuLcdUiFontBitmap::Assign`
     отсутствует; чтение за границей `data[]` предотвращает `GetCharData`
     (подробно — [resources.md](resources.md), остаток — P1.6 в
     [todo_fixes.md](../todo_fixes.md)).
5. **Примитивы:** каждая запись проходит `GuPrimitiveValidateAndClamp`
   (полный перечень — [rendering.md](rendering.md)); запись с `kind` вне
   0..4 или `style == 0` отбрасывается, не портя остальные; кламп в дисплей,
   `radius ≤ min(w,h)/2`, `Line` — `style = Border`, `Text` — `style = Fill`,
   `radius = borderWidth = 0`, выравнивания 0..2; `Image` — `style = Fill`,
   `radius = borderWidth = 0`, размеры синхронизируются с ресурсом `IMAGE`
   после чтения секций ресурсов, битый `imageIndex` обнуляется в `0xFFFF`.
6. **Безопасная загрузка:** `GuProject::LoadFromFile` разбирает файл во
   **временный** `GuProject loaded`; текущий документ подменяется одним
   присваиванием только при успехе. Битый или неподдерживаемый файл не обнуляет
   открытый проект (дерево, холст, панель свойств остаются согласованными).
   После загрузки очищается кэш `GuElementBgBmpCache`, снимается выделение,
   вызывается `EnsureDefaultScreen`.
7. **Совместимость записываемого образа:** `BuildGuipImage` возвращает FALSE при
   внутренне противоречивой модели (нет экрана/элемента, ссылка на `NULL`,
   шрифт не загружен/`symCount` больше таблицы ширин, строка длиннее 65535 байт).

## Сохранение и атомарность

- **Проверка строк** (`GuipValidateProjectStrings`) выполняется в
  `GuProject::SaveToFile` **до** записи и обходит все поля в порядке записи:
  имя экрана, имена `customPaint`/`customProcess`/`prevscreen`, имя элемента,
  4 имени его функций, `childscreen`, `text`, текст примитивов, имена ресурсов.
  При ошибке `m_lastSaveError` содержит конкретное поле и путь («экран "X",
  элемент "Y"`).
- **Образ в памяти:** `BuildGuipImage` собирает файл целиком в
  `std::vector<BYTE>` (буферизованный `GuipImageBuilder`), на диск образ уходит
  одной операцией `Write` (без тысяч `WriteFile` на проект).
- **Ограничения ресурсов при записи:** длина блоба пишется в поле `UINT32`;
  проверка предела 512 МиБ, действующая при загрузке (`ReadResourceBlob`), при
  сохранении **не выполняется** — изображение/подложка больше 512 МиБ сохранится,
  но не откроется; число записей `IMAGE`/`UNDERLAY` ≥ 65535 отвергается
  (`PutImageSection`). Подробности и расхождения — [resources.md](resources.md),
  P2.23 в [todo_fixes.md](../todo_fixes.md).
- **Атомарность одного файла (`GuipSaveFile`):** образ пишется в `<путь>.tmp` в
  той же папке/томе, затем `MoveFileEx(tmp, путь, MOVEFILE_REPLACE_EXISTING)`.
  При ошибке записи/подмены временный файл удаляется, целевой не тронут.
  `GuProject::SaveToFile` при успехе обновляет `m_path`, ставит `m_modified =
  FALSE`, сбрасывает счётчики предупреждений; при сбое `m_path`/модель остаются
  прежними. (`GuipSaveFile` не исключает `CFileException` наружу.)
- Ошибки подготовки данных (длинная строка, неполный ресурс) обнаруживаются до
  записи на диск и не повреждают прежний файл.
- Атомарен **каждый отдельный файл**; экспорт набора файлов (E5) атомарен
  пофайлово и использует манифест — см. [plan_export.md](plan_export.md).

## Round-trip и критерии сохранности данных

- Сохранение v21 → открытие v21 должно давать модель без потерь: все экраны,
  элементы, примитивы, `TG_CONFIG`, сетка, активный экран, флаг «Зафиксирован»,
  «Состояние отображения», `repaintonpress`, атрибуты «Дизайна» экрана (подложка,
  прозрачность, отключение), все секции ресурсов (имена, метрики, байты).
- Поля геометрии — включительные `TG_RECT`; при загрузке/сохранении модели
  координаты элемента и области текста конвертируются между относительными
  (редактор) и абсолютными (файл) без потерь.
- Сохранение выполняется только текущей версией `kGuipFormatVersion`; чтение —
  для всех версий 1…21. Изменение структуры формата требует увеличения
  `kGuipFormatVersion` и записи правил чтения прежних версий в этом документе.
