# plan_export.md — экспорт `tgui_generated` (E5)

Реализация: `gui_construct/export/` (`GuExport.*`, `GuExportInternal.h`,
`GuExportWriter.h`, `GuExportFonts.cpp`, `GuExportScreens.cpp`), меню
**«Файл → Экспорт...»** (`ID_FILE_EXPORT`, `CMainFrame::OnFileExport`).

Экспорт не меняет `.guip`: всё генерируется из модели в памяти. Сначала выполняется
preflight, запись начинается только при отсутствии ошибок — частично записанного
набора не бывает.

## Каталоги

Пользователь выбирает **одну** папку; внутри автоматически создаются (если их нет):

```text
<export root>/
  tgui/
    tgui_generated.h
    tgui_generated_init.cpp
    tgui_generated_<screen>.h
    tgui_generated_<screen>.cpp
    tgui_generated_<screen>funcs.h      // create-once, не перезаписывается
    tgui_generated_<screen>funcs.cpp
    tgui_generated_manifest.txt         // список файлов прошлого экспорта
  fonts/
    lcd_ui_fonts.h
    <font_name>.cpp
  images/                                // пока пусто: cimg — E6
```

Латинская `images/` создаётся пустой; картинки и cimg не выгружаются до E6.

## Файлы и содержимое

### `tgui/tgui_generated.h`

- `TguiGeneratedPrimitive` — тип декора (kind/style/borderWidth/radius/
  colorFill/colorBorder + четыре INT16 геометрии); для вида «Текст» — `const char *text`
  (UTF-8, у фигур `NULL`), `font` (`GUIFNT_*`), `alignH`/`alignV` (`HTA_*`/`VTA_*`);
- `extern TG_SCREEN tguiScreen<Screen>`, `extern TG_BUTTON tguiScr<Screen>Buttons[]`
  для всех экранов;
- прототипы `_tgui_Generated_<Screen>Init()`, `TGUI_ApplyGeneratedConfig()`,
  `TGUI_InitGenerated()`, `TGUI_GeneratedDrawDecor()`;
- прототипы **всех** пользовательских функций (одна функция может использоваться
  несколькими элементами/экранами).

### `tgui/tgui_generated_init.cpp`

- `TGUI_ApplyGeneratedConfig()` — заполняет `tguiDefaultConfig` всеми полями
  `TG_CONFIG` (цвета через `LCD_RGB(0xRRGGBB)`, шрифты через `GUIFNT_*`).
  Вызывать в `TGUI_Init()` после `memset(tgc, 0, ...)` и до настройки message box.
- `TGUI_InitGenerated()` — вызывает per-screen init в порядке проекта. Активный
  экран назначает прошивка (функция его не выставляет).
- `TGUI_GeneratedDrawDecor()` — печать примитивов: `SetColor`/`SetBackColor` и
  вызовы `ili9341` (`Fill*`/`Draw*`/`DrawFill*`/`DrawLine`), как в `plan.md` §10.1;
  текст (`kind = 3`) — `FillRect` цветом фона региона → `SetFont(GUIFNT_*)` →
  `_tgui_DrawStringInRect(text, &rect, &opt, LCDUI_TEXT_REGULAR)`.

### `tgui/tgui_generated_<screen>.h/.cpp`

- `#define TG_BTN_CNT_SCREEN_<SCREEN> N` — число кнопок (размер массива, `btns_count`);
- безымянный `enum { TG_BTN_<SCREEN>_<ELEMENT> = <индекс>, ... };` — **индексы
  кнопок в массиве** `tguiScr<Screen>Buttons[]` в порядке отрисовки; в коде
  инициализации позиция пишется этой константой, а не числом. При 0 кнопок enum
  не печатается (пустой enum в C++ недопустим);
- `TG_BUTTON tguiScr<Screen>Buttons[...]`, `TG_SCREEN tguiScreen<Screen>`;
- `_tgui_Generated_<Screen>Init()`: `memset` экрана/кнопок, затем присваивания
  1:1 с полями `TG_SCREEN`/`TG_BUTTON`. `prevscreen`/`childscreen` — указатели по
  имени или `NULL`; `bgimagename`/`bgimagename_*` — `NULL` (memset);
- `options.active/pressed/disabled/needrepaint` не присваиваются (runtime);
- при примитивах — `static const TguiGeneratedPrimitive tguiScr<Screen>Decor[]`
  (имя без `Buttons`: это декор **экрана**, а не кнопок) и своя
  `_tgui_<Screen>ScreenPaint`: фон (`backcolor`) → декор → кнопки → восстановление
  цветов/шрифта.

### `tgui/tgui_generated_<screen>funcs.h/.cpp`

Создаются **один раз** и никогда не перезаписываются: заглушки пользовательских
обработчиков. Если функция впервые встречена на нескольких экранах,
заглушка создаётся один раз (владелец — первый экран), а прототип есть в общем
заголовке. Уже существующие файлы экспорт только перечисляет в отчёте.

Оба funcs-файла включают `tgui_defaultfuncs.h` (объявления типовых
обработчиков). Тело заглушки после строки `// TODO: обработчик сгенерирован как
заглушка.` вызывает **типовой обработчик своего вида** — заглушка сразу
повторяет поведение прошивки, а свой код можно дописать до или после вызова:

- элемент, `_call_paint` → `_tgui_DefaultButtonPaint`, `_call_process` →
  `_tgui_DefaultButtonProcess`;
- экран, `_callpaint` → `_tgui_DefaultScreenPaint`, `_process` →
  `_tgui_DefaultScreenProcess`;
- `_call_press`/`_call_longpress` обработчика по умолчанию **не имеют** (переход
  `BTNA_*` или `NULL`) — их заглушка остаётся пустой, с поясняющим комментарием.

Вид функции определяется по её имени на экране-владельце заглушки
(`StubKindForName`): сигнатура у всех функций одна, поэтому при совпадении имени
в нескольких слотах берётся первое совпадение в порядке «экран → элементы».

### `fonts/lcd_ui_fonts.h` и `fonts/<name>.cpp`

- только **используемые** шрифты (обход `TG_CONFIG` → экраны → элементы);
- `typedef uint8_t LCDUI_FONT_TYPE`, `LCDUI_FONT`, guard
  `GUI_GENERATED_LCDUI_FONTS_H`, `#include <stdint.h>` (+ `<stddef.h>` для `NULL`);
- `GUIFNT_<UPPER(name)>` — детерминированное значение: позиция в списке,
  отсортированном по имени (не порядок импорта);
- `<name>.cpp`: `static const uint16_t <name>_width[]`, `static const uint8_t
  <name>_data[]`, `LCDUI_FONT font_<name>`;
- в конце заголовка — `inline LCDUI_FONT *_GetFontByID(LCDUI_FONT_TYPE id)`:
  `switch` по `GUIFNT_*` возвращает `&font_<name>` для **каждого экспортированного**
  шрифта, `NULL` — идентификатор вне набора. Нужна прошивке для перехода
  «число → растр»: `LcdILI9341::SetFont` знает только `LCDUI_FONT_*` из старого
  `lcd_ui_fonts.h` и про `GUIFNT_*` ничего не знает.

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

## Решения по открытым пунктам

- **`TG_BTN_<SCREEN>_<ELEMENT>`** — это **индекс кнопки в массиве**
  `tguiScr<Screen>Buttons[]` (порядок отрисовки), а не `button_id`. Печатается
  безымянным `enum` (константы видны отладчику и не подменяют чужой текст, как
  это делал бы `#define`); в `_tgui_Generated_<Screen>Init()` обращение идёт как
  `&tguiScr<Screen>Buttons[TG_BTN_<SCR>_<ELEM>]`. Поле `TG_BUTTON::button_id` —
  отдельное свойство модели (панель «Другое → button_id») и печатается в
  инициализации как есть; к индексу оно отношения не имеет.
- **Имена файлов** — `tgui_generated_<screen>.*` (префикс не конфликтует с
  `tgui_*screenfuncs.*` прошивки).
- **Автоимя пользовательской функции.** При переключении обработчика на «Своя»
  пустое имя заполняется автоматически: у элемента `<имя элемента>_<Paint|Process|Press|Longpress>Func`,
  у экрана `<имя экрана>_<Paint|Process>Func` (`GuElement::MakeDefaultCustomFuncName` /
  `GuScreen::MakeDefaultCustomFuncName`, слот — `GuElementFuncSlot` / `GuScreenFuncSlot`).
  Уже заданное имя не меняется. Та же починка выполняется при загрузке `.guip`:
  «Своя» с пустым именем (файлы до автоподстановки) получает имя по умолчанию,
  иначе preflight не дал бы экспортировать проект.
- **`TGUI_InitGenerated()`** активный экран не выставляет.
- **`BGP_IMAGE` до E6** — в generated печатается `BGP_FILL`, в отчёт добавляется
  предупреждение со счётчиком. Ссылки на изображения считаются и перечисляются в
  предупреждении «не выгружаются».
- **Форма хука декора** — собственная paint-функция экрана; изменения `TG_SCREEN`
  в прошивке не требуются.

## Preflight и отчёт

Ошибки (экспорт не выполняется): нет экранов/шрифтов, пустой растр шрифта,
несовпадение `width[]` и `symCount`, имя шрифта/экрана/элемента не C-идентификатор,
коллизии имён без учёта регистра, >255 элементов на экране, пользовательская
функция с зарезервированным generated-префиксом или пустым именем.

Предупреждения (экспорт выполняется): висячие `prevscreen`/`childscreen` → `NULL`;
подстановка первого шрифта вместо `0xFF`; неиспользуемые шрифты; `BGP_IMAGE`;
ссылки на изображения (E5).

Отчёт показывает: папку, счётчики экранов/элементов/примитивов, записанные файлы,
ошибки, предупреждения, сохранённые funcs-файлы и удалённые по манифесту старые
generated-файлы.

## Запись и манифест

- UTF-8 **без BOM**, переводы строк **CRLF**.
- Каждый файл пишется атомарно: `<path>.tmp` + `MoveFileEx(REPLACE_EXISTING)`.
- `tgui_generated_manifest.txt` хранит относительные пути прошлого экспорта.
  Файлы, которых нет в новом наборе, удаляются **только** из `tgui/tgui_generated_*`
  и `fonts/` (защита от правки манифеста вручную). `funcs`-файлы в манифест не
  попадают и не удаляются.

## Приёмка

- Сборка `gui_construct` — `Debug|x64`.
- Экспорт тестового проекта (2 экрана, кириллица, несколько шрифтов, декор,
  кастомные функции, `childscreen`/`prevscreen`) — набор файлов и отчёт.
- Ручная проверка в IAR: скопировать `fonts/*` в `src/tft/fonts`, `tgui/*` в
  `src/gui`, заменить старый `lcd_ui_fonts.h`, добавить вызов
  `TGUI_ApplyGeneratedConfig()` после `memset` и до message box, вызвать
  `TGUI_InitGenerated()`, собрать прошивку.
- Приложение без явного указания не запускается; проверка — только сборка.
