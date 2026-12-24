# Экспорт `tgui_generated` (E5 и E6 реализованы)

Единственный источник сведений об экспорте. Реализация: `gui_construct/export/`
(`GuExport.*`, `GuExportInternal.h`, `GuExportWriter.h`, `GuExportFonts.cpp`,
`GuExportImages.cpp`, `GuExportScreens.cpp`, `export/cimg/GuCimgEncoder.*`), меню
**«Файл → Экспорт...»** (`ID_FILE_EXPORT`, `CMainFrame::OnFileExport`). Контракт с
прошивкой — [tgui_contract.md](tgui_contract.md), формат ресурсов —
[resources.md](resources.md), инвариант фона/декора — ниже и в
[architecture.md](architecture.md).

Экспорт не пишет `.guip`: всё генерируется из модели в памяти. Диалог открывается
в последней папке экспорта из `.guip` v22 (`GuProjectFolder_Export`); после
успешного экспорта путь обновляется в модели и проект помечается изменённым
(сохранится при следующем сохранении). Сначала выполняется **preflight**, запись
начинается только при отсутствии ошибок — частично записанного набора не бывает
(атомарность пофайловая, см. «Запись и манифест»).

## Состояние: E5 и E6 реализованы

**Реализовано в E5:**

- полный набор текстовых файлов `tgui/` и `fonts/`;
- только используемые шрифты + генерируемый `fonts/lcd_ui_fonts.h`;
- декор экрана отдельным `const`-массивом и собственной paint-функцией экрана;
- create-once заглушки пользовательских обработчиков;
- манифест и безопасное удаление устаревших generated-файлов;
- отчёт и предупреждения.

**Реализовано в E6 (способ вывода картинок согласован пользователем):**

- встроенный кодировщик cimg (`export/cimg/GuCimgEncoder.*`, порт
  `bmp2cimg_conversion/bmp_comp.cpp`) — без внешнего процесса;
- выгрузка используемых ресурсов `IMAGE` в `images/<name>.h/.cpp` (C-массив
  байтов cimg), `images/<name>.cimg` (бинарный cimg) и собирательный
  `images/gui_images.h` (include всех `<name>.h`);
- указатели `bgimagename_*` кнопок и `TG_SCREEN::bgimagename` в generated;
  `options.bgpaint = BGP_IMAGE` печатается как есть;
- фон-картинка экрана рисуется собственной generated-функцией
  `_tgui_<Screen>ScreenPaint` через `_tgui_DrawCimg` (прошивка **не менялась**:
  штатный `_tgui_DefaultScreenPaint` по-прежнему вызывает закомментированную
  `_tgui_DrawCimgBackground`, поэтому экран с фон-картинкой получает свою
  отрисовку);
- примитивы фона «Изображение» (`kind = 4`) печатаются через `_tgui_DrawCimg`;
- preflight проверяет/кодирует изображения до записи; отчёт содержит счётчик
  выгруженных изображений.

## Структура выходного каталога

Пользователь выбирает **одну** папку; внутри автоматически создаются (если их
нет):

```text
<export root>/
  tgui/
    tgui_generated.h
    tgui_generated_init.cpp
    tgui_elements.cpp                   // глобальные списки указателей по id
    tgui_generated_<screen>.h
    tgui_generated_<screen>.cpp
    tgui_generated_<screen>funcs.h      // create-once; дополняется заглушками
    tgui_generated_<screen>funcs.cpp
    tgui_generated_manifest.txt         // относительные пути прошлого экспорта
  fonts/
    lcd_ui_fonts.h
    <name>.cpp                           // имя ресурса, например font_fnt14.cpp
  images/
    <name>.h                             // extern-объявление массива байтов cimg
    <name>.cpp                           // extern "C" const unsigned char <name>[N] = { ... } (cimg, FLASH)
    <name>.cimg                          // тот же cimg бинарным файлом
    gui_images.h                         // include всех сгенерированных <name>.h
```

Каталог изображений называется **`images/`** (латинское). В него попадают только
**используемые** ресурсы `IMAGE` (фон экрана, 4 фона элементов, примитивы фона
«Изображение»); `UNDERLAY` (подложки «Дизайн») не экспортируются никогда. Имя
ресурса `IMAGE` — одновременно C-символ массива и имя файлов (`images/<name>.*`).
`images/gui_images.h` пишется всегда (при отсутствии используемых изображений —
пустой, только include guard) и повторяет роль одноимённого заголовка прошивки
(`src/gui/images/gui_images.h`): `#include "<name>.h"` для каждого ресурса.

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
  `tgui_generated_<screen>.*`, `tgui_elements.cpp`, `_tgui_Generated_<Screen>Init()`,
  `tguiScreen<Screen>`, `tguiScr<Screen>Buttons[]`, `TG_BTN_CNT_SCREEN_<SCREEN>`,
  `TG_BTN_<SCREEN>_<ELEMENT>`, `_tgui_<Screen>ScreenPaint`,
  `tguiScr<Screen>Decor[]`, `TGUI_ApplyGeneratedConfig()`,
  `TGUI_InitGenerated()`, `TGUI_GeneratedDrawDecor()`, `TGSE_SCREENS` (`TGS_<SCREEN>_ID`),
  `TGSE_ELEMENTS` (`TGE_<ELEMENT>_ID`), `tgui_screenlist[]`, `tgui_elementlist[]`.

### `tgui/tgui_generated.h`

- тип декора `TguiGeneratedPrimitive` (kind/style/borderWidth/radius/colorFill/
  colorBorder + четыре `INT16` геометрии; для вида «Текст» — `const char *text`
  (UTF-8, у прочих `NULL`), `font` (`GUIFNT_*`), `alignH`/`alignV` (`HTA_*`/`VTA_*`);
  для вида «Изображение» (`kind = 4`) — `const uint8_t *image` (указатель на
  массив cimg, у остальных видов `NULL`), см. правила печати примитивов ниже);
- `extern TG_SCREEN tguiScreen<Screen>`, `extern TG_BUTTON
  tguiScr<Screen>Buttons[]`, `extern const TguiGeneratedPrimitive
  tguiScr<Screen>Decor[]` для всех экранов (при необходимости);
- `enum TGSE_SCREENS { TGS_<SCREEN>_ID = <id>, ... }` (id экрана = позиция в
  списке экранов проекта), `enum TGSE_ELEMENTS { TGE_<ELEMENT>_ID = <id>, ... }`
  (сквозной id элементов: экраны в порядке проекта, элементы внутри — в порядке
  отрисовки); пустые enum не печатаются; счётчики `TG_SE_SCREENS_COUNT` /
  `TG_SE_ELEMENTS_COUNT`; `extern TG_SCREEN * const tgui_screenlist[...]` и
  `extern TG_BUTTON * const tgui_elementlist[...]` (определения — в
  `tgui/tgui_elements.cpp`; `const`-указатели — сам массив в FLASH, адресаты в RAM);
- `extern "C" { extern const unsigned char <image>[N]; }` для каждого
  выгруженного ресурса `IMAGE` (массивы определены в `images/<name>.cpp`);
  `const` обязателен, чтобы массивы cimg размещались во FLASH, а не в RAM;
- прототипы `_tgui_Generated_<Screen>Init()`, `TGUI_ApplyGeneratedConfig()`,
  `TGUI_InitGenerated()`, `TGUI_GeneratedDrawDecor()`;
- прототипы **всех** пользовательских функций (одна функция может использоваться
  несколькими элементами/экранами — прототип печатается один раз).

### `tgui/tgui_elements.cpp`

Перезаписывается при каждом экспорте (как `tgui_generated_init.cpp`). Включает
`tgui_generated.h` и per-screen заголовки, определяет два массива указателей:
`TG_SCREEN * const tgui_screenlist[]` (порядок = порядок экранов проекта) и
`TG_BUTTON * const tgui_elementlist[]` (сквозной порядок элементов). Указатели
`const`, поэтому сами массивы размещаются во FLASH (`.rodata`), а объекты
экранов/кнопок по адресам остаются в RAM. Элементы массива —
`&tguiScreen<Screen>` и `&tguiScr<Screen>Buttons[TG_BTN_<SCR>_<ELEM>]`; индекс
равен соответствующему `TGS_*_ID` / `TGE_*_ID`. При отсутствии элементов массив
имеет размер 1 с нулевым указателем (C++ не допускает нулевой размер).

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
  правому краю дисплея); изображение (`kind = 4`) — `_tgui_DrawCimg((uint8_t*)p->image, p->x1, p->y1)`
  (при `image == NULL` функция сразу возвращает управление).

### `tgui/tgui_generated_<screen>.h/.cpp`

- `#define TG_BTN_CNT_SCREEN_<SCREEN> N` — число кнопок (`btns_count` и размер
  массива); при 0 кнопок массив/декремент печатаются корректно.
- безымянный `enum { TG_BTN_<SCREEN>_<ELEMENT> = <индекс>, ... }` — **индексы
  кнопок в массиве** `tguiScr<Screen>Buttons[]` в порядке отрисовки (это не
  `TG_BUTTON::button_id`: он равен сквозному id элемента `TGE_*_ID`). При
  0 кнопок enum не печатается (пустой enum в C++ недопустим).
- `TG_BUTTON tguiScr<Screen>Buttons[...]`, `TG_SCREEN tguiScreen<Screen>`.
- `_tgui_Generated_<Screen>Init()`: `memset` экрана и каждой кнопки, затем
  присваивания 1:1 с полями `TG_SCREEN`/`TG_BUTTON` (каждая кнопка — отдельный
  блок `{ TG_BUTTON *tgb = &tguiScr<Screen>Buttons[TG_BTN_<SCR>_<ELEM>]; ... }`):
  - экран: `header.screen_id` (`TGS_*_ID`), `header.prevscreen` — указатель по
    имени или `NULL`, `btns_count`, `buttons`, `font`, `textcolor`, `backcolor`,
    `header.bgimagename` (указатель на массив cimg или `NULL`),
    `funcs._callpaint`/`_process`;
  - кнопка: `bgimagename_en/press/dis/act` (указатели на массивы cimg или
    `NULL`), `button_id` (`TGE_*_ID` — сквозной id элемента), `position.left/top/right/bottom`,
    `parentscreen = tgs`, `parentscreen_id` (`TGS_*_ID`), `childscreen`
    (указатель или `NULL`), `text` (UTF-8
    цвета текста/фона/рамки по en/press/dis/act, `corner_radius`,
    `border_width`, `options.repaintonpress`, `options.bgpaint` (`BGP_IMAGE`
    печатается как есть), `textoptions.textalign_h/v`, `funcs._call_paint/_call_press/
    _call_longpress/_call_process`;
  - `options.active/pressed/disabled` присваиваются по «Состоянию отображения»
    элемента (Enabled — 0/0/0, Pressed — `pressed = 1`, Disabled —
    `disabled = 1`, Active — `active = 1`); `options.needrepaint` — служебный
    флаг выполнения, **не** присваивается (остаётся 0 после `memset`);
  - `funcs` — типовые (`_tgui_DefaultButtonPaint`/`Process`, `_tgui_DefaultScreen*`)
    или пользовательские по режиму `GuElementFuncKind`/`GuScreenFuncKind`
    («Нет» → `NULL`, «След. экран»/«Пред. экран» → типовой переход, «Своя» →
    объявленное имя).
- **Декор и собственная отрисовка** (при наличии примитивов или фон-картинки
  экрана): `static const TguiGeneratedPrimitive tguiScr<Screen>Decor[]` (имя без
  `Buttons` — это декор экрана, не кнопок; только если примитивы есть) и своя
  `_tgui_<Screen>ScreenPaint`: если `thisscr->header.bgimagename != NULL` —
  `_tgui_DrawCimg((uint8_t*)thisscr->header.bgimagename, 0, 0)`, иначе заливка
  `backcolor`; затем декор (если есть) → кнопки → восстановление цветов/шрифта.
  Слот `funcs._callpaint` экрана указывает на неё. Правила печати одного
  примитива:

| `kind` | `style` | Вызов в generated |
|--------|---------|-------------------|
| `Rect`, `radius = 0` | Fill / Border / Fill \| Border | `FillRect` / `DrawRect(w)` / `DrawFillRect(w)` |
| `Rect`, `radius > 0` | Fill / Border / Fill \| Border | `FillRoundRect(r)` / `DrawRoundRect(r, w)` / `DrawFillRoundRect(r, w)` |
| `Circle` | Fill / Border / Fill \| Border | `FillCircle(r)` / `DrawCircle(r, w)` / `DrawFillCircle(r, w)` |
| `Line` | Border | `DrawLine(w)` |
| `Text` | Fill | `FillRect` (цвет фона региона) → `SetFont`/`SetColor` → `_tgui_DrawStringInRect(text, rect, opt, LCDUI_TEXT_REGULAR)` |
| `Image` (v21) | Fill | `_tgui_DrawCimg((uint8_t*)p->image, p->x1, p->y1)`; в таблице декора `kind = 4`, `text = NULL`, `font = 0xFF`, `image` — указатель на массив cimg (или `NULL`, если картинка не выбрана; preflight предупреждает) |

`borderWidth` печатается только при `style & Border` (при одной заливке поле
хранится, чтобы переключение не теряло толщину); у `Line` заливки нет; `radius` —
свойство формы. В шапке generated — примечание: примитивы требуют версии
`ili9341` с `DrawFill*` и параметром `width` (прошивка на старой библиотеке не
соберётся).

### `tgui/tgui_generated_<screen>funcs.h/.cpp`

- Создаются **один раз** и не перезаписываются: пользовательский код сохраняется.
  Если функция впервые встречена на нескольких экранах, заглушка создаётся один
  раз (владелец — первый экран), прототип — в общем заголовке. Существующие
  funcs-файлы экспорт **аддитивно дополняет**: недостающие прототипы
  дописываются в `.h` перед последним `#endif`, недостающие заглушки — в конец
  `.cpp`; существующие строки, кодировка (UTF-8 с BOM или без) и переводы строк
  (CRLF/LF) файла не меняются. Имя, уже встречающееся в файле как C-идентификатор
  вне комментариев/строк, повторно не добавляется. Если оба файла полны —
  они перечисляются в отчёте как сохранённые без изменений. Нечитаемый как UTF-8
  файл или `.h` без строки `#endif` не изменяется: выводится предупреждение с
  перечнем функций, которые нужно добавить вручную (парой файлов целиком).
- Оба файла включают `tgui_defaultfuncs.h` (объявления типовых обработчиков).
  Создаваемый `tgui_generated_<screen>funcs.cpp` дополнительно включает
  `tgui_generated_<screen>.h` (объявления `TG_BUTTON`/`TG_SCREEN`, константы
  кнопок и `extern`-массивы экрана) перед своим `funcs.h`.
  Тело заглушки после строки `// TODO: обработчик сгенерирован как заглушка.`
  вызывает **типовой обработчик своего вида**, а для press/longpress кнопки
  дополнительно выставляет событие:
  - элемент, `_call_paint` → `_tgui_DefaultButtonPaint`, `_call_process` →
    `return _tgui_DefaultButtonProcess(tguiobj, param, processed);`;
  - экран, `_callpaint` → `_tgui_DefaultScreenPaint`, `_process` →
    `return _tgui_DefaultScreenProcess(tguiobj, param, processed);`;
  - `_call_press` → `TGUI_SetAction(TG_EACTION_RELEASE, thisbtn->button_id)` +
    `_tgui_DefaultButtonPress(tguiobj, param)`;
  - `_call_longpress` → `TGUI_SetAction(TG_EACTION_LONGPRESS, thisbtn->button_id)` +
    `_tgui_DefaultButtonLongpress(tguiobj, param)`.
  Прототипы в заголовках: process-обработчики — `bool name(void *tguiobj, void *param, bool processed)`,
  остальные — `void name(void *tguiobj, void *param)`.
- Вид функции определяется по имени на экране-владельце (`StubKindForName`);
  при совпадении имени в нескольких слотах берётся первое совпадение в порядке
  «экран → элементы».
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

## Инвариант фона/декора

`GuScreen::RequiresGeneratedPaint()` = есть примитивы фона **или** фон-картинка
экрана (`GetBgImageIndex() != kGuImageNone`). `GuScreen::SyncDecorPaintInvariant()`
вызывается из `AddPrimitive`, `InsertPrimitiveAt`, `RemovePrimitive`,
`ClearPrimitives`, `SetBgImageIndex`, `SetName`, а также после чтения тела экрана
в `GuipFile.cpp`:

- нужно generated-отрисовывание → `_callpaint = Custom`, имя =
  `_tgui_<Screen>ScreenPaint`;
- ни примитивов, ни фон-картинки, а имя совпадает с декорным → `Default` и
  пустое имя;
- `SetCallPaintKind(Default)` при наличии примитивов/фон-картинки игнорируется.

В property grid при наличии примитивов или фон-картинки строка «Отрисовка»
показывает «Своя (декор)» и заблокирована вместе с полем имени; смена
фон-картинки обновляет эту строку без перестройки сетки. При добавлении первого
примитива в экран с пользовательской функцией отрисовки дерево спрашивает
подтверждение (функция будет заменена). При загрузке `.guip` старая
пользовательская функция отрисовки у экрана с фон-картинкой заменяется generated
(иначе фон-картинка не рисовалась бы на МК).

## Решения по открытым пунктам (принятые ранее)

- **`TG_BTN_<SCREEN>_<ELEMENT>`** — индекс кнопки в массиве
  `tguiScr<Screen>Buttons[]` (порядок отрисовки), а не `button_id`. Печатается
  безымянным `enum` (константы видны отладчику и не подменяют чужой текст, в
  отличие от `#define`); в init — `&tguiScr<Screen>Buttons[TG_BTN_<SCR>_<ELEM>]`.
- **Имена файлов** — `tgui_generated_<screen>.*` (префикс не конфликтует с
  `tgui_*screenfuncs.*` прошивки).
- **`TGUI_InitGenerated()`** активный экран не выставляет.
- **`BGP_IMAGE` (E6)** — печатается как есть; `bgimagename_en/press/dis/act` —
  `(char*)<массив cimg>` или `NULL`. Если у элемента с `BGP_IMAGE` часть
  состояний без картинки, на МК в этих состояниях фон не рисуется
  (`_tgui_DefaultButtonPaint` при `img == NULL` не заходит и в `BGP_FILL`) —
  preflight предупреждает со счётчиком.
- **Фон экрана (E6)** — прошивку не меняем: экран с `bgimagename` получает
  собственную `_tgui_<Screen>ScreenPaint`, рисующую cimg через `_tgui_DrawCimg`
  (штатный `_tgui_DefaultScreenPaint` вызывает закомментированную
  `_tgui_DrawCimgBackground`).
- **Файлы картинок (E6)** — `images/<name>.h/.cpp` с `const`-массивом байтов
  cimg (`extern "C"` — символ с C-линковкой, как в `tgui_generated.h`; `const`
  размещает массив во FLASH; поля tgui `char*`/`uint8_t*` получают его явным
  приведением `(char*)`/`(uint8_t*)`),
  `images/<name>.cimg` (бинарный cimg) и `images/gui_images.h` (include всех
  `<name>.h`).
- **Форма хука декора** — собственная paint-функция экрана; изменения
  `TG_SCREEN` в прошивке не требуются.
- **Пустые строки/имена:** экспорт не переписывает существующий текст create-once
  funcs-файлов, а только дописывает в них недостающие прототипы и заглушки.

## Preflight, ошибки и предупреждения

**Ошибки — экспорт не выполняется:**

- нет экранов или шрифтов;
- пустой растр шрифта;
- несовпадение `width[]` и `symCount` (длина `data[]` по таблице ширин preflight
  и генерация шрифта не проверяются — см. P1.6 в [todo_fixes.md](../todo_fixes.md));
- имя шрифта/экрана/элемента/изображения не C-идентификатор;
- коллизии имён без учёта регистра (включая имена изображений → символы/файлы и
  имена элементов по всему проекту — из них строятся `TGE_<ELEMENT>_ID`);
- > 255 элементов на экране;
- пользовательская функция с зарезервированным generated-префиксом или пустым
  именем;
- ссылка на `IMAGE` вне таблицы проекта;
- изображение не декодируется (BMP/PNG/JPEG), сторона больше 2560 px, закодированный
  cimg больше 65535 байт (в `_tgui_DrawRawImg` позиция потока — `uint16_t`).

**Предупреждения — экспорт выполняется:**

- висячие `prevscreen`/`childscreen` → `NULL`;
- подстановка первого шрифта вместо `0xFF` (resolve каскада);
- неиспользуемые импортированные шрифты;
- `BGP_IMAGE` с неполным набором картинок состояний (bgimagename_* = NULL для
  пропущенных состояний; на МК фон в них не рисуется);
- примитив фона «Изображение» без выбранной картинки (указатель `image = NULL`,
  примитив не рисуется);
- прочие мягкие расхождения (например, отсутствие шрифта у текстового
  примитива — разрешается тем же каскадом).

**Отчёт** показывает: папку, счётчики экранов/элементов/примитивов/изображений,
записанные файлы, ошибки, предупреждения, сохранённые funcs-файлы и удалённые по
манифесту старые generated-файлы. Выводится в диалоге фиксированного размера
(`view/GuExportResultDlg.*`, шаблон `IDD_GU_EXPORT_RESULT`) с прокручиваемым
многострочным полем только для чтения — длинный список файлов прокручивается, а
не растягивает окно за пределы экрана.

## Запись, атомарность и манифест

- Каждый файл пишется **атомарно**: `<path>.tmp` + `MoveFileEx(REPLACE_EXISTING)`
  (как `.guip`). Набор файлов пишется пофайлово после успешного preflight;
  частично записанного набора при ошибке preflight нет, а сбой записи
  отдельного файла не повреждает уже записанные файлы (они будут заменены
  следующим экспортом).
- `tgui/tgui_generated_manifest.txt` хранит относительные пути прошлого экспорта
  и используется для удаления устаревших generated-файлов. Файлы, которых нет в
  новом наборе, удаляются **только** из `tgui/tgui_generated_*`,
  `tgui/tgui_elements.cpp`, `fonts/` и `images/` (защита от правки манифеста
  вручную). **create-once funcs-файлы в
  манифест не попадают и не удаляются.**
- Уже существующие funcs-файлы не перезаписываются; новые создаются, а в
  существующие аддитивно дописываются недостающие прототипы и заглушки (см.
  «`tgui/tgui_generated_<screen>funcs.h/.cpp`»).

## Интеграция с прошивкой и границы владения

| Компонент | Кто владеет |
|-----------|-------------|
| `tgui.cpp`, message box, screensaver, `tgui_defaultfuncs.*` | Прошивка; без запроса не менять |
| Legacy-экраны в `TGUI_Init()` | Ручной код прошивки; не экспортируются |
| `tgui_generated*`, `fonts/*`, `images/*` | Генерируется экспортом |
| `tgui_generated_<screen>funcs.h/.cpp` | Заглушки создаются один раз, новые дописываются экспортом; правки — за разработчиком |
| Обработчики `press`/`longpress` | Имя в generated; реализация в прошивке |

Порядок ручной интеграции в прошивку:

1. Скопировать `fonts/*` в каталог шрифтов прошивки (например
   `src/tft/fonts`), `tgui/*` — в `src/gui`, `images/*` — в каталог images
   прошивки (или добавить в проект сборки путь `images/`); заменить старый
   `lcd_ui_fonts.h` сгенерированным.
2. В `TGUI_Init()` вызвать `TGUI_ApplyGeneratedConfig()` после `memset` и до
   настройки message box; вызвать `TGUI_InitGenerated()`.
3. При необходимости установить активный экран (`tguiActiveScreen = …`) —
   generated его не назначает.
4. Собрать прошивку; декор требует библиотеки `ili9341` с `DrawFill*` и
   параметром `width`; картинки — актуального эталона tgui с
   `_tgui_DrawCimg(uint8_t*, int16_t, int16_t)` (без `image_size`) и включённой
   веткой `BGP_IMAGE` в `_tgui_DefaultButtonPaint`.

## Изображения и BMP→cimg (E6)

- **Кодировщик:** встроенный (`export/cimg/GuCimgEncoder.cpp`), порт
  `bmp_comp.cpp`; внешний `bmp2cimg.exe` не запускается.
- **Вход:** байты ресурса `IMAGE` из таблицы проекта (BMP/PNG/JPEG как есть),
  декодируются GDI+ в RGB565 (`GuElementBgBmp`, как на холсте), поэтому
  поддержаны все три формата, а не только BMP. Растр всегда кодируется сверху
  вниз (в заголовке cimg выставлен бит 0x8000 «стандартный порядок строк»).
- **Формат cimg:** заголовок `width` (uint16 LE), `height|0x8000` (uint16 LE),
  затем поток: байт `0x00..0x7F` — `n+1` несжатых 16-битных пикселей RGB565;
  байт `0x80..0xFF` — `(n&0x7F)+1` повторов одного 16-битного пикселя.
  Серии от 3 пикселей (до 128), несжатые пакеты до 128 пикселей — RLE-алгоритм
  эквивалентен `bmp2cimg`; отличие только в порядке строк: экспорт всегда
  кодирует растр сверху вниз с флагом 0x8000 (декодирование на МК даёт ту же
  картинку).
- **Пределы:** сторона ≤ 2560 px (как `bmp2cimg`), закодированный поток ≤ 65535
  байт (в `_tgui_DrawRawImg` позиция `uint16_t`) — превышение останавливает
  экспорт на preflight.
- **Выгрузка:** для каждого используемого `IMAGE` пишутся `images/<name>.h/.cpp`
  (копия байтов cimg в `extern "C" const unsigned char <name>[N]`; `const`
  кладёт массив во FLASH, а не в `.data`/RAM) и
  `images/<name>.cimg` (бинарный файл), а также собирательный
  `images/gui_images.h` (`#include "<name>.h"` для всех ресурсов). В generated —
  `bgimagename_*`/`bgimagename` как `(char*)<name>`; при `kGuImageNone` — `NULL`.
  Явное приведение снимает `const` только для полей `TG_BUTTON`/`TG_SCREEN`
  (контракт прошивки, `char*`), сами данные не изменяются.
- **Фон экрана:** штатный `_tgui_DefaultScreenPaint` прошивки фон-картинку не
  рисует (`_tgui_DrawCimgBackground` закомментирована), поэтому экран с
  `bgimagename` получает собственную `_tgui_<Screen>ScreenPaint`, печатающую
  `_tgui_DrawCimg` от (0,0) до декора и кнопок. Прошивка при этом не меняется.
- **Дедупликация картинок по содержимому** в v17 не делается (одно имя — одна
  запись); разные ресурсы с одинаковыми байтами дают разные файлы.
- Подкаталог `fonts/` принят условно: при интеграции сверить с include-путями
  прошивки (иначе пользователь правит их в проекте сборки).

## Оценка памяти МК («Проект → Сводка по проекту»)

Меню **«Проект → Сводка по проекту...»** (`ID_PROJECT_SUMMARY`, обработчик
`CMainFrame::OnProjectSummary`, диалог `view/GuProjectSummaryDlg.*`) показывает
оценку памяти, которую generated-набор займёт в 32-битном МК (Cortex-M,
указатель 4 байта), без экспорта и компиляции. Расчёт — `GuComputeProjectMemory`
(`export/GuProjectMemory.*`) только по модели; отбор используемых шрифтов и
изображений повторяет правила экспорта (каскад шрифтов как в
`CollectUsedFonts`, ссылки на `IMAGE` как в preflight). Единицы — байты.

| Раздел | ОЗУ (RAM) | ПЗУ (Flash) |
|---|---|---|
| Шрифты | `LCDUI_FONT` (12 Б) × используемые | `width[]` (`UINT16` × `symCount`) + `data[]` + 12 Б начальных значений структуры |
| Изображения | 0 (`cimg` в `images/<name>.cpp` — `const`) | закодированный `cimg` каждого используемого `IMAGE` (кодируется тем же `GuCimgEncoder`, что и при экспорте) |
| Декор и строки | 0 (`static const`) | `TguiGeneratedPrimitive` (32 Б) × примитивы + строковые литералы (UTF-8 байты + NUL) подписей кнопок и текста декора |
| Списки `tgui_elements` | указатели 4 Б × (экраны + элементы), размер списка при 0 — 1 | те же 4 Б × (экраны + элементы): начальные значения массивов в ПЗУ |
| Сгенерированный код (примерно) | `TG_SCREEN` (36 Б) × экраны + `TG_BUTTON` (104 Б) × `max(1, элементов)` на экран | оценка по счётчикам (см. ниже) |

**Оценка кода (Flash):** константы откалиброваны по `.map` эталонной сборки
`laser_z_v1` (IAR Debug, Cortex-M4): `TGUI_ApplyGeneratedConfig` 122 Б,
`TGUI_GeneratedDrawDecor` 818 Б, `_tgui_Generated_<Screen>Init()` — 30 Б на
экран + 330 Б на кнопку, `_tgui_<Screen>ScreenPaint` — 236 Б на экран с
примитивами/фон-картинкой, `TGUI_InitGenerated` — 14 Б на экран, заглушка
`*funcs.cpp` — 20 Б на уникальное имя пользовательской функции (декоративная
paint-функция экрана заглушки не получает). Ядро `tgui`, пользовательская
реализация `*funcs.cpp`, выравнивание, сжатие/таблицы инициализации линкера и
драйверы прошивки не учитываются; фактический размер кода зависит от
компилятора и оптимизации (порядка ±20–30 %).

Если изображение не декодируется/не кодируется, сводка показывает это в
примечании и учитывает размер исходного файла вместо `cimg` (экспорт на таком
проекте остановился бы на preflight).

## Критерии приёмки экспорта

- Сборка `gui_construct` — `Debug|x64` (после изменений C++).
- Экспорт тестового проекта (2 экрана, кириллица, несколько шрифтов, декор,
  кастомные функции, `childscreen`/`prevscreen`) — корректный набор файлов и
  отчёт.
- Ручная проверка в IAR: скопировать `fonts/*`, `tgui/*` и `images/*` в прошивку,
  заменить `lcd_ui_fonts.h`, добавить вызовы `TGUI_ApplyGeneratedConfig()` и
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
        // kind == 4: _tgui_DrawCimg((uint8_t*)p->image, p->x1, p->y1).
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

    tgs->header.screen_id = TGS_SETTINGSDEMO_ID;
    tgs->header.prevscreen = NULL;
    tgs->btns_count = (uint8_t)TG_BTN_CNT_SCREEN_SETTINGSDEMO;
    tgs->buttons = tguiScrSettingsDemoButtons;
    tgs->font = GUIFNT_FONT_FNT14;
    tgs->textcolor = LCD_RGB(0x00272E);
	tgs->backcolor = LCD_RGB(0x000000);
	// При фон-картинке здесь стоит (char*)img_bgmain, а _callpaint указывает
	// на _tgui_SettingsDemoScreenPaint (инвариант фона/декора).
	tgs->header.bgimagename = NULL;
	tgs->funcs._callpaint = _tgui_DefaultScreenPaint;
	tgs->funcs._process = _tgui_SettingsDemoScreenProcess;

	// OK
	{
		TG_BUTTON *tgb = &tguiScrSettingsDemoButtons[TG_BTN_SETTINGSDEMO_OK];
		memset(tgb, 0, sizeof(TG_BUTTON));
		tgb->bgimagename_en = (char*)img_btn_ok_en;
		tgb->bgimagename_press = (char*)img_btn_ok_press;
		tgb->bgimagename_dis = NULL;
		tgb->bgimagename_act = NULL;
		tgb->button_id = TGE_OK_ID;
        tgb->position.left = 10;
        tgb->position.top = 200;
        tgb->position.right = 90;
        tgb->position.bottom = 232;
        tgb->parentscreen = tgs;
        tgb->parentscreen_id = TGS_SETTINGSDEMO_ID;
        tgb->childscreen = NULL;
        tgb->text = (char*)"Отменить";
        // textposition.left/top/right/bottom, font, цвета en/press/dis/act,
        // corner_radius, border_width — присваиваются по модели:
        // options.active/pressed/disabled — начальное состояние из «Состояния
        // отображения» элемента; needrepaint не присваивается (0 после memset).
        tgb->options.repaintonpress = 1;
        tgb->options.bgpaint = BGP_IMAGE;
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
