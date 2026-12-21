# Экспорт `tgui_generated` (E5 реализован; изображения и cimg — E6)

Единственный источник сведений об экспорте. Реализация: `gui_construct/export/`
(`GuExport.*`, `GuExportInternal.h`, `GuExportWriter.h`, `GuExportFonts.cpp`,
`GuExportScreens.cpp`), меню **«Файл → Экспорт...»** (`ID_FILE_EXPORT`,
`CMainFrame::OnFileExport`). Контракт с прошивкой — [tgui_contract.md](tgui_contract.md),
формат ресурсов — [resources.md](resources.md), инвариант декора — ниже и в
[architecture.md](architecture.md).

Экспорт не меняет `.guip`: всё генерируется из модели в памяти. Сначала
выполняется **preflight**, запись начинается только при отсутствии ошибок —
частично записанного набора не бывает (атомарность пофайловая, см. «Запись и
манифест»).

## Состояние: E5 реализовано, E6 — нет

**Реализовано в E5:**

- полный набор текстовых файлов `tgui/` и `fonts/`;
- только используемые шрифты + генерируемый `fonts/lcd_ui_fonts.h`;
- декор экрана отдельным `const`-массивом и собственной paint-функцией экрана;
- create-once заглушки пользовательских обработчиков;
- манифест и безопасное удаление устаревших generated-файлов;
- отчёт и обязательные предупреждения (в т.ч. о невыгружаемых картинках).

**Не реализовано (E6):**

- встроенный BMP→cimg encoder (порт `bmp2cimg_conversion` в `export/cimg/`);
- выгрузка изображений элементов и фона экрана (`images/*.cimg` и
  `bgimagename*` в generated);
- выгрузка декоративных/фоновых картинок экрана;
- выбор способа интеграции cimg с tgui — **открытый вопрос**, агент не должен
  выбирать его самостоятельно (варианты — в [todo_fixes.md](../todo_fixes.md)).

## Структура выходного каталога

Пользователь выбирает **одну** папку; внутри автоматически создаются (если их
нет):

```text
<export root>/
  tgui/
    tgui_generated.h
    tgui_generated_init.cpp
    tgui_generated_<screen>.h
    tgui_generated_<screen>.cpp
    tgui_generated_<screen>funcs.h      // create-once, не перезаписывается
    tgui_generated_<screen>funcs.cpp
    tgui_generated_manifest.txt         // относительные пути прошлого экспорта
  fonts/
    lcd_ui_fonts.h
    <name>.cpp                           // имя ресурса, например font_fnt14.cpp
  images/                               // E5: создаётся пустой; cimg — E6
```

Каталог изображений называется **`images/`** (латинское). В E5 картинки и cimg
не выгружаются; подложки «Дизайн» не экспортируются никогда.

## Правила кодогенерации (общие)

- Все файлы — **UTF-8 без BOM**, переводы строк **CRLF**.
- Поля инициализации пишутся 1:1 с актуальными `TG_SCREEN`/`TG_BUTTON`/
  `TG_CONFIG` из `tgui.h`. Размер дисплея — из проекта `.guip` (без
  `if (devLcd.GetScreenWidth() == …)` из прошивки).
- Статический текст — `(char*)"..."` с UTF-8 байтами исходника; `\uXXXX` для
  кириллицы не используется; `languages.h`/`LNG_STRING_ID` в generated-экранах
  не применяются.
- Шрифт всегда пишется макросом `GUIFNT_*` из генерируемого `lcd_ui_fonts.h`, не
  числом. `0xFF`-шрифт до generated не доходит: resolve **элемент → экран →
  `TG_CONFIG::btnfont` → первый шрифт проекта** с предупреждением.
- Цвета RGB565 печатаются как `LCD_RGB(0xRRGGBB)`.
- Висячие `prevscreen`/`childscreen` превращаются в `NULL` с предупреждением;
  ссылка разрешается по имени экрана.
- `TGUI_InitGenerated()` активный экран **не выставляет** — его выбирает прошивка
  после инициализации.
- Имена файлов/массивов/функций:
  `tgui_generated_<screen>.*`, `_tgui_Generated_<Screen>Init()`,
  `tguiScreen<Screen>`, `tguiScr<Screen>Buttons[]`, `TG_BTN_CNT_SCREEN_<SCREEN>`,
  `TG_BTN_<SCREEN>_<ELEMENT>`, `_tgui_<Screen>ScreenPaint`,
  `tguiScr<Screen>Decor[]`, `TGUI_ApplyGeneratedConfig()`,
  `TGUI_InitGenerated()`, `TGUI_GeneratedDrawDecor()`.

### `tgui/tgui_generated.h`

- тип декора `TguiGeneratedPrimitive` (kind/style/borderWidth/radius/colorFill/
  colorBorder + четыре `INT16` геометрии; для вида «Текст» — `const char *text`
  (UTF-8, у фигур `NULL`), `font` (`GUIFNT_*`), `alignH`/`alignV` (`HTA_*`/`VTA_*`);
  вид `kind = 4` зарезервирован под «Изображение» — до E6 не печатается, см.
  правила печати примитивов ниже);
- `extern TG_SCREEN tguiScreen<Screen>`, `extern TG_BUTTON
  tguiScr<Screen>Buttons[]`, `extern const TguiGeneratedPrimitive
  tguiScr<Screen>Decor[]` для всех экранов (при необходимости);
- прототипы `_tgui_Generated_<Screen>Init()`, `TGUI_ApplyGeneratedConfig()`,
  `TGUI_InitGenerated()`, `TGUI_GeneratedDrawDecor()`;
- прототипы **всех** пользовательских функций (одна функция может использоваться
  несколькими элементами/экранами — прототип печатается один раз).

### `tgui/tgui_generated_init.cpp`

- `TGUI_ApplyGeneratedConfig()` — заполняет `tguiDefaultConfig` всеми полями
  `TG_CONFIG` (цвета через `LCD_RGB`, шрифты через `GUIFNT_*`). Вызывать в
  `TGUI_Init()` после `memset(tgc, 0, ...)` и **до** настройки message box.
- `TGUI_InitGenerated()` — вызывает `_tgui_Generated_<Screen>Init()` для каждого
  экрана в порядке проекта. Активный экран не выставляет.
- `TGUI_GeneratedDrawDecor(const TguiGeneratedPrimitive *items, uint16_t count)` —
  печать массива примитивов (его вызывает декорная paint-функция экрана):
  `SetColor`/`SetBackColor` и вызовы `ili9341` (`Fill*`/`Draw*`/`DrawFill*`/
  `DrawLine`); текст (`kind = 3`) — `FillRect` цветом фона региона →
  `SetFont((LCDUI_FONT_TYPE)p->font)` → `_tgui_DrawStringInRect` с
  `HTA_*`/`VTA_*` в `TG_TEXTOPTIONS` (переносами управляет библиотека по
  правому краю дисплея).

### `tgui/tgui_generated_<screen>.h/.cpp`

- `#define TG_BTN_CNT_SCREEN_<SCREEN> N` — число кнопок (`btns_count` и размер
  массива); при 0 кнопок массив/декремент печатаются корректно.
- безымянный `enum { TG_BTN_<SCREEN>_<ELEMENT> = <индекс>, ... }` — **индексы
  кнопок в массиве** `tguiScr<Screen>Buttons[]` в порядке отрисовки (поле
  `TG_BUTTON::button_id` — отдельное свойство модели и печатается как есть). При
  0 кнопок enum не печатается (пустой enum в C++ недопустим).
- `TG_BUTTON tguiScr<Screen>Buttons[...]`, `TG_SCREEN tguiScreen<Screen>`.
- `_tgui_Generated_<Screen>Init()`: `memset` экрана и каждой кнопки, затем
  присваивания 1:1 с полями `TG_SCREEN`/`TG_BUTTON` (каждая кнопка — отдельный
  блок `{ TG_BUTTON *tgb = &tguiScr<Screen>Buttons[TG_BTN_<SCR>_<ELEM>]; ... }`):
  - экран: `prevscreen` — указатель по имени или `NULL`, `btns_count`, `buttons`,
    `font`, `textcolor`, `backcolor`, `funcs._callpaint`/`_process`;
    `bgimagename` остаётся `NULL` после `memset` (до E6, с комментарием);
  - кнопка: `button_id`, `group_id`, `position.left/top/right/bottom`,
    `parentscreen = tgs`, `childscreen` (указатель или `NULL`), `text` (UTF-8
    строковый литерал), `textposition.*` (включительные `TG_RECT`), `font`,
    цвета текста/фона/рамки по en/press/dis/act, `corner_radius`,
    `border_width`, `options.repaintonpress`, `options.bgpaint` (`BGP_FILL` в
    E5), `textoptions.textalign_h/v`, `funcs._call_paint/_call_press/
    _call_longpress/_call_process`; `bgimagename_*` остаются `NULL` после
    `memset` (E5);
  - `options.active/pressed/disabled/needrepaint` — состояние выполнения, **не**
    присваиваются;
  - `funcs` — типовые (`_tgui_DefaultButtonPaint`/`Process`, `_tgui_DefaultScreen*`)
    или пользовательские по режиму `GuElementFuncKind`/`GuScreenFuncKind`
    («Нет» → `NULL`, «След. экран»/«Пред. экран» → типовой переход, «Своя» →
    объявленное имя).
- **Декор** (при наличии примитивов): `static const TguiGeneratedPrimitive
  tguiScr<Screen>Decor[]` (имя без `Buttons` — это декор экрана, не кнопок) и
  своя `_tgui_<Screen>ScreenPaint`: `backcolor` → фон-картинка → декор → кнопки →
  восстановление цветов/шрифта. Слот `funcs._callpaint` экрана указывает на неё.
  Правила печати одного примитива:

| `kind` | `style` | Вызов в generated |
|--------|---------|-------------------|
| `Rect`, `radius = 0` | Fill / Border / Fill \| Border | `FillRect` / `DrawRect(w)` / `DrawFillRect(w)` |
| `Rect`, `radius > 0` | Fill / Border / Fill \| Border | `FillRoundRect(r)` / `DrawRoundRect(r, w)` / `DrawFillRoundRect(r, w)` |
| `Circle` | Fill / Border / Fill \| Border | `FillCircle(r)` / `DrawCircle(r, w)` / `DrawFillCircle(r, w)` |
| `Line` | Border | `DrawLine(w)` |
| `Text` | Fill | `FillRect` (цвет фона региона) → `SetFont`/`SetColor` → `_tgui_DrawStringInRect(text, rect, opt, LCDUI_TEXT_REGULAR)` |
| `Image` (v21) | Fill | до E6 не печатается: элемент таблицы декора (`kind = 4`) есть, `TGUI_GeneratedDrawDecor` пропускает его через `default`; preflight предупреждает, что примитивы-изображения не выгружаются |

`borderWidth` печатается только при `style & Border` (при одной заливке поле
хранится, чтобы переключение не теряло толщину); у `Line` заливки нет; `radius` —
свойство формы. В шапке generated — примечание: примитивы требуют версии
`ili9341` с `DrawFill*` и параметром `width` (прошивка на старой библиотеке не
соберётся).

### `tgui/tgui_generated_<screen>funcs.h/.cpp`

- Создаются **один раз** и никогда не перезаписываются: заглушки пользовательских
  обработчиков. Если функция впервые встречена на нескольких экранах, заглушка
  создаётся один раз (владелец — первый экран), прототип — в общем заголовке.
  Уже существующие файлы экспорт только перечисляет в отчёте.
- Оба файла включают `tgui_defaultfuncs.h` (объявления типовых обработчиков).
  Тело заглушки после строки `// TODO: обработчик сгенерирован как заглушка.`
  вызывает **типовой обработчик своего вида**:
  - элемент, `_call_paint` → `_tgui_DefaultButtonPaint`, `_call_process` →
    `_tgui_DefaultButtonProcess`;
  - экран, `_callpaint` → `_tgui_DefaultScreenPaint`, `_process` →
    `_tgui_DefaultScreenProcess`;
  - `_call_press`/`_call_longpress` типового обработчика **не имеют** (переход
    `BTNA_*` или `NULL`) — заглушка остаётся пустой с поясняющим комментарием.
- Вид функции определяется по имени на экране-владельце (`StubKindForName`):
  сигнатура у всех одна, при совпадении имени в нескольких слотах берётся первое
  совпадение в порядке «экран → элементы».
- **Автоимя пользовательской функции:** при переключении на «Своя» пустое имя
  заполняется `<имя элемента>_<Paint|Process|Press|Longpress>Func`, у экрана —
  `<имя экрана>_<Paint|Process>Func` (`MakeDefaultCustomFuncName`); заданное имя
  не меняется. Та же починка выполняется при загрузке `.guip` (файлы до
  автоподстановки), иначе preflight не дал бы экспортировать проект.

### `fonts/lcd_ui_fonts.h` и `fonts/<name>.cpp`

- Экспортируются только **используемые** шрифты; обход `CollectUsedFonts`:
  `TG_CONFIG` → экраны → элементы → **текстовые примитивы декора** (v20), иначе
  `fonts/<name>.cpp` для текстового декора не сгенерировался бы. Неиспользуемые
  импортированные шрифты попадают в **отчёт**, а не в выходную папку.
- `fonts/lcd_ui_fonts.h` самодостаточен:
  - `typedef uint8_t LCDUI_FONT_TYPE`, `LCDUI_FONT` (указатели `width`/`data`,
    `height`, `symcount`), свой include guard
    `GUI_GENERATED_LCDUI_FONTS_H` (не `__LCDUI_FONTS_H`);
  - `#include <stdint.h>` и `#include <stddef.h>` (для `NULL`), **не**
    `includes.h` прошивки;
  - `#define GUIFNT_<UPPER(name)> (uint8_t)N` — значения назначает экспорт
    **детерминированно**: позиция в списке, отсортированном по имени (не порядок
    импорта);
  - `extern LCDUI_FONT <name>;` для каждого (`<name>` — имя ресурса, уже
    содержащее префикс `font_`: `extern LCDUI_FONT font_fnt14;`; префикс
    повторно не добавляется);
  - в конце — `inline LCDUI_FONT *_GetFontByID(LCDUI_FONT_TYPE id)`: `switch` по
    `GUIFNT_*` возвращает `&<name>` для каждого экспортированного шрифта
    (`&font_fnt14`), `NULL` — для идентификатора вне набора (прошивка не знает
    значений макросов).
- `fonts/<name>.cpp`: `static const uint16_t <name>_width[]`, `static const
  uint8_t <name>_data[]` (массивы печатаются из `width[]`/`data[]` проекта как
  есть), `LCDUI_FONT <name> = { <name>_width, <name>_data, height, symCount }`
  (например, `LCDUI_FONT font_fnt14 = { font_fnt14_width, font_fnt14_data, … }`;
  повторного `font_` нет).
- **Известное расхождение кода:** `GuExportFonts.cpp` (`font_%s`) и
  `GuExport.cpp` (`extern LCDUI_FONT\tfont_%s;`, `return &font_%s;`) добавляют
  `font_` к `m_name`, который уже начинается с `font_`; для ресурса `font_fnt14`
  фактически печатается `font_font_fnt14` (подтверждается
  `EXAMPLE_PROJECT/src_export/`). Ожидаемое правило — имя ресурса без повторного
  префикса; расхождение зафиксировано в [todo_fixes.md](../todo_fixes.md)
  (P2.22).

## Инвариант декора

`GuScreen::SyncDecorPaintInvariant()` (вызывается из `AddPrimitive`,
`InsertPrimitiveAt`, `RemovePrimitive`, `ClearPrimitives`, `SetName`):

- есть примитивы → `_callpaint = Custom`, имя = `_tgui_<Screen>ScreenPaint`;
- примитивов нет, а имя совпадает с декорным → `Default` и пустое имя;
- `SetCallPaintKind(Default)` при примитивах игнорируется.

В property grid при наличии примитивов строка «Отрисовка» показывает
«Своя (декор)» и заблокирована вместе с полем имени. При добавлении первого
примитива в экран с пользовательской функцией отрисовки дерево спрашивает
подтверждение (функция будет заменена).

## Решения по открытым пунктам (принятые ранее)

- **`TG_BTN_<SCREEN>_<ELEMENT>`** — индекс кнопки в массиве
  `tguiScr<Screen>Buttons[]` (порядок отрисовки), а не `button_id`. Печатается
  безымянным `enum` (константы видны отладчику и не подменяют чужой текст, в
  отличие от `#define`); в init — `&tguiScr<Screen>Buttons[TG_BTN_<SCR>_<ELEM>]`.
- **Имена файлов** — `tgui_generated_<screen>.*` (префикс не конфликтует с
  `tgui_*screenfuncs.*` прошивки).
- **`TGUI_InitGenerated()`** активный экран не выставляет.
- **`BGP_IMAGE` до E6** — в generated печатается `BGP_FILL`, в отчёт добавляется
  предупреждение со счётчиком; ссылки на изображения перечисляются в
  предупреждении «не выгружаются».
- **Форма хука декора** — собственная paint-функция экрана; изменения
  `TG_SCREEN` в прошивке не требуются.
- **Пустые строки/имена:** экспорт не переписывает существующие create-once
  funcs-файлы, только сообщает о них в отчёте.

## Preflight, ошибки и предупреждения

**Ошибки — экспорт не выполняется:**

- нет экранов или шрифтов;
- пустой растр шрифта;
- несовпадение `width[]` и `symCount` (длина `data[]` по таблице ширин preflight
  и генерация шрифта не проверяются — см. P1.6 в [todo_fixes.md](../todo_fixes.md));
- имя шрифта/экрана/элемента не C-идентификатор;
- коллизии имён без учёта регистра;
- > 255 элементов на экране;
- пользовательская функция с зарезервированным generated-префиксом или пустым
  именем.

**Предупреждения — экспорт выполняется:**

- висячие `prevscreen`/`childscreen` → `NULL`;
- подстановка первого шрифта вместо `0xFF` (resolve каскада);
- неиспользуемые импортированные шрифты;
- `BGP_IMAGE` → `BGP_FILL`;
- ссылки на изображения не выгружаются (E5; в проекте N изображений);
- примитивы фона «Изображение» (v21) до E6 не печатаются в generated (счётчик
  в предупреждении, в т.ч. если картинка ещё не выбрана);
- прочие мягкие расхождения (например, отсутствие шрифта у текстового
  примитива — разрешается тем же каскадом).

**Отчёт** показывает: папку, счётчики экранов/элементов/примитивов, записанные
файлы, ошибки, предупреждения, сохранённые funcs-файлы и удалённые по манифесту
старые generated-файлы.

## Запись, атомарность и манифест

- Каждый файл пишется **атомарно**: `<path>.tmp` + `MoveFileEx(REPLACE_EXISTING)`
  (как `.guip`). Набор файлов пишется пофайлово после успешного preflight;
  частично записанного набора при ошибке preflight нет, а сбой записи
  отдельного файла не повреждает уже записанные файлы (они будут заменены
  следующим экспортом).
- `tgui/tgui_generated_manifest.txt` хранит относительные пути прошлого экспорта
  и используется для удаления устаревших generated-файлов. Файлы, которых нет в
  новом наборе, удаляются **только** из `tgui/tgui_generated_*` и `fonts/`
  (защита от правки манифеста вручную). **create-once funcs-файлы в манифест не
  попадают и не удаляются.**
- Уже существующие funcs-файлы не перезаписываются; новые — создаются.

## Интеграция с прошивкой и границы владения

| Компонент | Кто владеет |
|-----------|-------------|
| `tgui.cpp`, message box, screensaver, `tgui_defaultfuncs.*` | Прошивка; без запроса не менять |
| Legacy-экраны в `TGUI_Init()` | Ручной код прошивки; не экспортируются |
| `tgui_generated*`, `fonts/*` | Генерируется экспортом |
| `tgui_generated_<screen>funcs.h/.cpp` | Заглушки создаются один раз; далее — разработчик |
| Обработчики `press`/`longpress` | Имя в generated; реализация в прошивке |

Порядок ручной интеграции в прошивку:

1. Скопировать `fonts/*` в каталог шрифтов прошивки (например
   `src/tft/fonts`), `tgui/*` — в `src/gui`; заменить старый `lcd_ui_fonts.h`
   сгенерированным.
2. В `TGUI_Init()` вызвать `TGUI_ApplyGeneratedConfig()` после `memset` и до
   настройки message box; вызвать `TGUI_InitGenerated()`.
3. При необходимости установить активный экран (`tguiActiveScreen = …`) —
   generated его не назначает.
4. Собрать прошивку; декор требует библиотеки `ili9341` с `DrawFill*` и
   параметром `width`.

## Будущий E6: изображения, BMP→cimg

- **Предпочтительно:** encoder **внутри gui_construct** (порт `bmp_comp.cpp` из
  `bmp2cimg_conversion` в `export/cimg/`), без внешнего процесса.
- **Fallback:** запуск внешнего `bmp2cimg.exe` — только если порт отложен.
- **Не реализовано:** в E5 `images/` пуста, `bgimagename* = NULL`,
  `BGP_IMAGE` → `BGP_FILL`, выводится предупреждение «N изображений не
  выгружаются».
- **Открытый вопрос:** способ вывода картинки в generated-коде. `char*` без
  размера, `_tgui_DrawCimg` требует `image_size`, ветки `BGP_IMAGE`/
  `_tgui_DrawCimgBackground` в эталоне закомментированы. Варианты (не выбраны):
  обёртка «нарисовать cimg → `_tgui_DefaultButtonPaint`»; сгенерированная
  таблица «указатель → размер» с универсальной paint-функцией; правка прошивки
  (тип поля/отдельное поле размера). **Агент не должен выбирать способ
  самостоятельно.**
- Дедупликация картинок по содержимому в v17 сознательно не делается (одно имя —
  одна запись).
- Подкаталог `fonts/` принят условно: при интеграции сверить с include-путями
  прошивки (иначе пользователь правит их в проекте сборки).

## Критерии приёмки экспорта

- Сборка `gui_construct` — `Debug|x64` (после изменений C++).
- Экспорт тестового проекта (2 экрана, кириллица, несколько шрифтов, декор,
  кастомные функции, `childscreen`/`prevscreen`) — корректный набор файлов и
  отчёт.
- Ручная проверка в IAR: скопировать `fonts/*` и `tgui/*` в прошивку, заменить
  `lcd_ui_fonts.h`, добавить вызовы `TGUI_ApplyGeneratedConfig()` и
  `TGUI_InitGenerated()`, собрать прошивку.
- Приложение без явного указания пользователя не запускается; проверка — только
  сборка.

## Пример сгенерированного кода (соответствует `GuExportScreens.cpp` / `GuExportFonts.cpp`)

```cpp
// tgui_generated_init.cpp (фрагмент)
void TGUI_InitGenerated(void)
{
    _tgui_Generated_SettingsDemoInit();
    _tgui_Generated_MainInit();
}

void TGUI_GeneratedDrawDecor(const TguiGeneratedPrimitive *items, uint16_t count)
{
    uint16_t i;
    for (i = 0; i < count; i++)
    {
        const TguiGeneratedPrimitive *p = &items[i];
        const uint8_t fill = (uint8_t)(p->style & 0x01);
        const uint8_t border = (uint8_t)(p->style & 0x02);
        // switch (p->kind): вызовы devLcd.Fill*/Draw*/DrawLine;
        // kind == 3: FillRect фона → SetColor/SetFont → _tgui_DrawStringInRect.
        // ... (фрагмент опущен)
    }
}
```

```cpp
// tgui_generated_SettingsDemo.cpp (фрагмент)
TG_BUTTON tguiScrSettingsDemoButtons[TG_BTN_CNT_SCREEN_SETTINGSDEMO > 0 ? TG_BTN_CNT_SCREEN_SETTINGSDEMO : 1];
TG_SCREEN tguiScreenSettingsDemo;

void _tgui_Generated_SettingsDemoInit(void)
{
    TG_SCREEN *tgs = &tguiScreenSettingsDemo;
    memset(tgs, 0, sizeof(TG_SCREEN));

    tgs->prevscreen = NULL;
    tgs->btns_count = (uint8_t)TG_BTN_CNT_SCREEN_SETTINGSDEMO;
    tgs->buttons = tguiScrSettingsDemoButtons;
    tgs->font = GUIFNT_FONT_FNT14;
    tgs->textcolor = LCD_RGB(0x00272E);
    tgs->backcolor = LCD_RGB(0x000000);
    // tgs->bgimagename = NULL: изображения не выгружаются до E6 (memset).
    tgs->funcs._callpaint = _tgui_DefaultScreenPaint;
    tgs->funcs._process = _tgui_SettingsDemoScreenProcess;

    // OK
    {
        TG_BUTTON *tgb = &tguiScrSettingsDemoButtons[TG_BTN_SETTINGSDEMO_OK];
        memset(tgb, 0, sizeof(TG_BUTTON));
        // bgimagename_* = NULL: изображения не выгружаются до E6 (memset).
        tgb->button_id = 1;
        tgb->group_id = 0;
        tgb->position.left = 10;
        tgb->position.top = 200;
        tgb->position.right = 90;
        tgb->position.bottom = 232;
        tgb->parentscreen = tgs;
        tgb->childscreen = NULL;
        tgb->text = (char*)"Отменить";
        // textposition.left/top/right/bottom, font, цвета en/press/dis/act,
        // corner_radius, border_width — присваиваются по модели:
        tgb->options.repaintonpress = 1;
        tgb->options.bgpaint = BGP_FILL;
        tgb->textoptions.textalign_h = HTA_CENTER;
        tgb->textoptions.textalign_v = VTA_CENTER;
        tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
        tgb->funcs._call_press = _tgui_OnSettingsDemoBtnOk;
        tgb->funcs._call_longpress = NULL;
        tgb->funcs._call_process = _tgui_DefaultButtonProcess;
    }
}
```

```cpp
// fonts/lcd_ui_fonts.h (генерируется целиком, править вручную нельзя; фрагмент)
#ifndef GUI_GENERATED_LCDUI_FONTS_H
#define GUI_GENERATED_LCDUI_FONTS_H

#include <stdint.h>
#include <stddef.h>	// NULL для _GetFontByID

typedef uint8_t LCDUI_FONT_TYPE;

typedef struct
{
    const uint16_t	*width;
    const uint8_t	*data;
    const uint8_t	height;
    const uint16_t	symcount;
} LCDUI_FONT;

// Значения назначает экспорт детерминированно (сортировка имён).
#define GUIFNT_FONT_FNT14		(LCDUI_FONT_TYPE)0
#define GUIFNT_FONT_FNT18		(LCDUI_FONT_TYPE)1

extern LCDUI_FONT	font_fnt14;
extern LCDUI_FONT	font_fnt18;

inline LCDUI_FONT *_GetFontByID(LCDUI_FONT_TYPE id)
{
    switch (id)
    {
        case GUIFNT_FONT_FNT14:
            return &font_fnt14;
        case GUIFNT_FONT_FNT18:
            return &font_fnt18;
        default:
            return NULL;
    }
}

#endif // GUI_GENERATED_LCDUI_FONTS_H
```

```cpp
// fonts/font_fnt14.cpp (генерируется из таблицы проекта; фрагмент)
#include "lcd_ui_fonts.h"

static const uint16_t font_fnt14_width[] = { /* значения из width[] */ };
static const uint8_t font_fnt14_data[] = { /* байты из data[] */ };

LCDUI_FONT font_fnt14 =
{
    font_fnt14_width,
    font_fnt14_data,
    14,
    (uint16_t)(sizeof(font_fnt14_width) / sizeof(uint16_t))
};
```
