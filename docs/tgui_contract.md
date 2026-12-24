# Контракт редактора с библиотекой tgui (прошивка МК)

Документ описывает, с какими структурами и соглашениями библиотеки **tgui** обязан
стыковаться генерируемый код `gui_construct`. Это единственный источник сведений о
контракте МК; детали кодогенерации — в [plan_export.md](plan_export.md), различия
отрисовки ПК/МК — в [rendering.md](rendering.md).

## Эталон и связанные каталоги

- **Эталон прошивки (вне репозитория):**
  `D:\Projects\laser_z\PRG\laser_z_v1\src\gui` — `tgui.h`, `tgui.cpp`,
  `tgui_defaultfuncs.*`, `tgui_*screenfuncs.*`.
- **Библиотека дисплея:** `D:\Projects\laser_z\PRG\laser_z_v1\src\tft\ili9341.cpp`
  (эталон растеризаторов для превью, см. [rendering.md](rendering.md)).
- **Связанный PC-код:** `d:\Projects\bmp2image\bmp2cimg_conversion` — алгоритм
  BMP → **cimg** (портирован в `export/cimg/GuCimgEncoder.*` в E6).
- Единственный источник истины по полям структур — **актуальный `tgui.h`** эталона
  laser_z, а не ранние редакции этого документа. При расхождении ориентироваться на
  `tgui.h` и фиксировать расхождение в [todo_fixes.md](../todo_fixes.md).

## Цикл работы прошивки

1. `TGUI_Init()` — инициализация. Сгенерированный код подключается вручную:
   - `TGUI_ApplyGeneratedConfig()` вызывается после обнуления/инициализации
     `TG_CONFIG` и **до** настройки message box;
   - `TGUI_InitGenerated()` — инициализация сгенерированных экранов и кнопок
     (активный экран не выставляет — его выбирает прошивка).
2. Периодически `TGUI_Process()` вызывает
   `tguiActiveScreen->funcs._process(screen, NULL)`.
3. `TGUI_PointInRect` и подобные сервисные функции тача — часть движка, редактором
   не генерируются.

Ядро `tgui` (`tgui.cpp`, message box, screensaver) и `tgui_defaultfuncs.*` —
собственность прошивки; **без явного запроса пользователя их не менять**.

## Структуры данных

### `TG_SCREEN`

Урезанный экран без верхней/нижней полос статуса и без полей заголовка.

| Поле | Назначение | В редакторе / generated |
|------|------------|-------------------------|
| `addparameter` | Произвольные данные экрана (динамика, не UI-текст) | не моделируется |
| `bgimagename` | Фон экрана: символ встроенного **cimg** | в модели — индекс ресурса `IMAGE` (`0xFFFF` — нет); в generated E6 — `(char*)<массив cimg>` или `NULL`; экран с картинкой получает собственную `_tgui_<Screen>ScreenPaint` (см. «Картинки и cimg») |
| `prevscreen` | Навигация «назад» | имя экрана проекта → указатель или `NULL` |
| `btns_count`, `buttons` | Массив элементов | число и массив `tguiScr<Screen>Buttons[]` |
| `font`, `textcolor`, `backcolor` | Дефолты уровня экрана | шрифт — `GUIFNT_*`, цвета — `LCD_RGB(0xRRGGBB)` |
| `funcs._callpaint` | Отрисовка экрана | `_tgui_DefaultScreenPaint`, своя или декорная `_tgui_<Screen>ScreenPaint` |
| `funcs._process` | Периодическая обработка | `_tgui_DefaultScreenProcess` или пользовательская функция |

### `TG_BUTTON`

Единственный тип элемента в v1 редактора (тип `TG_EXTRABUTTON` не используется).

| Поле | Назначение |
|------|------------|
| `position`, `textposition` | `TG_RECT`, границы **включительные** (`left..right`, `top..bottom`) |
| `text` | **`char*`** — UTF-8 строка (литерал или указатель на статический буфер) |
| `font`, `textcolor_en/press/dis/act`, `backcolor_en/press/dis/act` | Шрифт и цвета по состояниям (RGB565) |
| `btnbordercolor_en/press/dis/act` | Цвета рамки по состояниям (RGB565) |
| `bgimagename_en/press/dis/act` | Фоны кнопки по состояниям; в модели — индексы `IMAGE` (`0xFFFF` — нет), в generated E6 — `(char*)<массив cimg>` или `NULL` |
| `button_id`, `parentscreen_id` | Сквозные id из конструктора: `button_id` — id элемента (`tgui_elementlist[id]`), `parentscreen_id` — id экрана-владельца (`tgui_screenlist[id]`); `group_id` в библиотеке упразднён |
| `options` | Служебные флаги: `bgpaint`, `repaintonpress`, `active`, `pressed`, `disabled`, `needrepaint` |
| `textoptions` | `TEXT_ALIGN_H` / `TEXT_ALIGN_V` (в generated — `HTA_*`/`VTA_*`) |
| `parentscreen`, `childscreen` | Связи экранов; `parentscreen` задаёт экран-владелец, `childscreen` — имя дочернего экрана или `NULL` |
| `addparameter` | Динамические параметры (настройки), **не** подпись кнопки |
| `funcs._call_paint`, `_call_process`, `_call_press`, `_call_longpress` | Обработчики |

Особенности:

- `options.bgpaint` имеет тип `BGPAINT_TYPE`: в E6 `BGP_IMAGE` выгружается как
  есть; картинки состояний — указатели на массивы cimg. При `BGP_IMAGE` и
  `img == NULL` `_tgui_DefaultButtonPaint` не рисует ни картинку, ни заливку
  (`BGP_FILL`), поэтому неполный набор состояний отмечается предупреждением
  (см. [plan_export.md](plan_export.md)).
- `options.repaintonpress` (`.guip` v19): в `_tgui_DefaultButtonPaint` press-цвета
  выбираются **только** при `pressed && repaintonpress`. Поэтому при выключенном
  флаге нажатие на МК вид кнопки не меняет; предпросмотр редактора подменяет
  состояние «Pressed» на «Enabled» (`GuElement::GetPreviewVisualState()`).
- `options.active/pressed/disabled` получают в generated **начальное состояние**
  из «Состояния отображения» элемента (`GuVisualState`, `.guip` v6): Enabled —
  все три 0; Pressed — `options.pressed = 1`; Disabled — `options.disabled = 1`;
  Active — `options.active = 1`. `options.needrepaint` — служебный флаг
  выполнения, в generated не присваивается (остаётся 0 после `memset`).
- Размер кнопки и рамка: `corner_radius` и `border_width` (поля модели/структуры
  кнопки) задают скругление и толщину рамки **внутрь** `position`. Отрисовка
  кнопки на МК и на холсте идёт одними и теми же растеризаторами `DrawFill*` /
  `Fill*` / `Draw*` (см. [rendering.md](rendering.md)).

### `TG_CONFIG`

Глобальные настройки GUI, зеркало `GuipProjectConfigV14` в `.guip` v14:
дефолтные цвета/шрифты экрана (`scrtextcolor`, `scrbackcolor`, `scrfont`),
кнопок (цвета текста/фона/рамки по en/press/dis/act, `btnfont`),
`btncorner_radius`, `btnborder_width`, поля message box (`mb_*`).

- Дефолты нового проекта совпадают с `TGUI_Init()` эталона laser_z.
- В прошивке `TG_CONFIG` копируется в `TG_SCREEN`/`TG_BUTTON` функциями
  `_tgui_*ScreenInit`. В редакторе это повторяют
  `GuProject::ApplyTguiConfigToScreen` / `ApplyTguiConfigToElement` **как дефолты
  при создании** нового экрана/элемента; правка «Настроек GUI» на уже созданные
  объекты не влияет.
- В generated `TG_CONFIG` заполняет `TGUI_ApplyGeneratedConfig()`; значения из
  `.guip` (размер дисплея — из проекта, а не из `devLcd`).

### Типы и перечисления

| Понятие | Тип в tgui / модели | Значения |
|---------|---------------------|----------|
| Цвет | `uint16_t` RGB565 | на PC разворачивается в `COLORREF` (`GuRgb565ToColorRef`), в generated — `LCD_RGB(0xRRGGBB)` |
| Шрифт | `LCDUI_FONT_TYPE` (`uint8_t`) / `GuFont` (`UINT8`) | в модели — индекс таблицы шрифтов проекта, `0xFF` — не задан; в generated — макрос `GUIFNT_*` |
| Фон (`BGPAINT_TYPE`) | `GuBgPaint` | `None`, `Screen`, `Fill`, `Image` (`BGP_*`) |
| Выравнивание текста | `TEXT_ALIGN_H` / `TEXT_ALIGN_V` / `GuTextAlignH/V` | Left/Center/Right, Top/Center/Bottom (`HTA_*`/`VTA_*`) |
| Состояние отображения | `GuVisualState` | Enabled, Pressed, Disabled, Active: предпросмотр на холсте и начальные `options.active/pressed/disabled` в export |
| Обработчики элемента | `GuElementFuncKind` | Нет, По умолчанию, След. экран, Пред. экран, Своя |
| Обработчики экрана | `GuScreenFuncKind` | По умолчанию, Своя |
| Примитив фона | `GuPrimKind` | `Rect = 0`, `Circle = 1`, `Line = 2`, `Text = 3` |
| Стиль примитива | `GuPrimStyle` | биты `Fill = 0x01`, `Border = 0x02` |

## Текст и строки

- Статические подписи элементов и надписи текстовых примитивов — **UTF-8 без BOM**.
  В generated: `TG_BUTTON::text = (char*)"…"` (литерал или символический массив);
  для текстового декора передаётся `const char *text`.
- В generated **не** используются `\uXXXX` для кириллицы — только UTF-8 байты
  исходника; `languages.h` / `LNG_STRING_ID` в generated-экранах не применяются.
- `tgui_defaultfuncs` рисует `text` напрямую, если указатель не `NULL`. Макросы
  вроде `LSTR_OK` в эталоне — это `(char*)"OK"`, не каталог переводов.
- `addparameter` — для динамики (значения параметров, контекст press/process), не
  замена `text`.

## Обработчики и их назначение

Четыре части экрана в модели продукта: статические элементы, главная функция
экрана (`funcs._process`), функции элементов (`_call_paint`, `_call_process`,
`_call_press`, `_call_longpress`), фон экрана (`_callpaint`, `bgimagename`,
`backcolor` + примитивы декора).

Типовые обработчики (`tgui_defaultfuncs.cpp`):

- `_tgui_DefaultScreenPaint`, `_tgui_DefaultScreenProcess`;
- `_tgui_DefaultButtonPaint`, `_tgui_DefaultButtonProcess`;
- у press/longpress обработчика по умолчанию нет (переход `BTNA_*` или `NULL`).

Правила generated-кода (подробности — [plan_export.md](plan_export.md)):

- Пользовательские функции элементов/экранов с режимом «Своя» объявляются в
  `tgui_generated.h`; заглушки создаются один раз в
  `tgui_generated_<screen>funcs.h/.cpp`. Существующий текст funcs-файлов не
  перезаписывается, но экспорт аддитивно дописывает прототипы и заглушки новых
  обработчиков. Сигнатуры: paint/press/longpress — `void (void*, void*)`,
  process — `bool (void*, void*, bool)` (`processfunc`). Тело заглушки вызывает
  типовой обработчик своего вида (`_tgui_Default*`), а для `press`/`longpress`
  кнопки дополнительно выставляет событие: `press` —
  `TGUI_SetAction(TG_EACTION_RELEASE, thisbtn->button_id)`, `longpress` —
  `TGUI_SetAction(TG_EACTION_LONGPRESS, thisbtn->button_id)`; у экранных заглушек
  события нет. Пользователь может удалить вызов события, если обрабатывает
  действие через колбэк.

### Идентификаторы экранов/элементов и события

- **id экрана** — сквозной номер в списке экранов проекта (без пропусков); при
  удалении/добавлении/перестановке номера пересчитываются по порядку модели.
  **id элемента** — сквозной номер при обходе проекта (экраны в порядке списка,
  элементы внутри экрана — в порядке списка/отрисовки). В `.guip` id не
  хранятся: они вычисляются конструктором и показываются в панели свойств
  только для чтения. Примитивы фона id не имеют.
- Имена элементов уникальны **по всему проекту** без учёта регистра (дубликаты
  в старых `.guip` переименовываются при загрузке суффиксом `_1`, `_2`, …).
- В `tgui/tgui_generated.h` печатаются именованные enum
  `enum TGSE_SCREENS { TGS_<SCREEN>_ID = id, ... };` и
  `enum TGSE_ELEMENTS { TGE_<ELEMENT>_ID = id, ... };`, счётчики
  `TG_SE_SCREENS_COUNT` / `TG_SE_ELEMENTS_COUNT` и
  `extern TG_SCREEN * const tgui_screenlist[...]` / `extern TG_BUTTON * const tgui_elementlist[...]`
  (`const`-указатели — сам массив во FLASH, адресаты в RAM).
  Массивы определены в `tgui/tgui_elements.cpp` (перезаписывается экспортом) и
  содержат указатели на канонические `tguiScreen<Screen>` и
  `tguiScr<Screen>Buttons[...]`; индекс массива равен id, доступ к экрану/кнопке —
  `tgui_screenlist[TGS_..._ID]`, `tgui_elementlist[TGE_..._ID]`.
- **События элементов (опрос прошивкой).** Помимо необязательных колбэков
  библиотека хранит последнее действие `TG_ELEMENT_ACTION { action, element_id }`
  (`action`: `TG_EACTION_NONE/PRESS/LONGPRESS/RELEASE/LONGRELEASE`,
  `element_id` = `TG_BUTTON::button_id`). Прошивка забирает событие
  `TGUI_GetAction(&action, clear=true)` и при необходимости сбрасывает
  `TGUI_ClearAction()`. Слот один: непрочитанное событие перезаписывается
  следующим (намеренно); библиотека однопоточная, вызывать `TGUI_Process()` и
  `TGUI_GetAction()` — из одного потока. Карта событий: `TS_SPRESSED` → `PRESS`;
  `TS_LPRESSED` → `LONGPRESS`, если нет `_call_longpress`; `TS_SRELEASED` →
  `RELEASE`, если нет `_call_press`; `TS_LRELEASED` → `LONGRELEASE` безусловно.
  Message box дополнительно имеет выделенные id: экран `TG_SCREEN_ID_MSGBOX`,
  кнопки `TG_BTN_ID_MSGBOX_YESOK/NOCANCEL`; экран калибровки автономен и события
  не выставляет. У элементов с кастомным `_call_process` события ставятся в
  stubs-заглушках.
- Автоимя пустой «Своей» функции: у элемента
  `<имя элемента>_<Paint|Process|Press|Longpress>Func`, у экрана
  `<имя экрана>_<Paint|Process>Func`. Заданное имя не меняется; то же правило
  применяется при загрузке `.guip`.
- При наличии примитивов фона экран обязан иметь собственную отрисовку
  `_tgui_<Screen>ScreenPaint` (инвариант декора, см. [plan_export.md](plan_export.md)).
  Изменения `TG_SCREEN` в прошивке для этого не требуются.
- `TGUI_InitGenerated()` вызывается вручную в прошивке после merge
  сгенерированных файлов. Legacy-блоки `TGUI_Init()` не генерируются и не
  поддерживаются как источник экранов.

## Картинки и cimg

- Актуальный эталон (сверено 22.12.2026):
  - `_tgui_DrawCimg(uint8_t *c_image, int16_t x, int16_t y)` — **без**
    `image_size`; размер берётся из заголовка cimg (ширина, высота с флагом
    порядка строк);
  - ветка `BGP_IMAGE` в `_tgui_DefaultButtonPaint` включена и рисует
    `_tgui_DrawCimg((uint8_t*)img, position.left, position.top)`, если
    `img != NULL`;
  - `_tgui_DrawCimgBackground(char*)` по-прежнему закомментирована, а
    `_tgui_DefaultScreenPaint` при `bgimagename != NULL` вызывает именно её.
- **Следствие для generated (E6):** `bgimagename_*` и `bgimagename` — `char*`
  без размера, указывают на `const`-массивы `const unsigned char <name>[N]`
  (cimg, размещаются во FLASH) из `images/<name>.cpp` (плюс
  `images/gui_images.h` со всеми include); в generated массивы передаются
  через `(char*)<name>`/`(uint8_t*)<name>` без изменения данных. Для кнопок
  прошивка рисует их сама по `BGP_IMAGE`. Экран с
  фон-картинкой получает собственную `_tgui_<Screen>ScreenPaint`, которая рисует
  `_tgui_DrawCimg((uint8_t*)thisscr->bgimagename, 0, 0)` до декора и кнопок
  (прошивка не меняется). Примитив фона «Изображение» печатается в
  `TGUI_GeneratedDrawDecor` вызовом `_tgui_DrawCimg` с указателем на массив.
- **Ограничения формата:** cimg не содержит общего размера (только
  `width`, `height|0x8000` + RLE-поток); `_tgui_DrawRawImg` хранит позицию в
  потоке в `uint16_t`, поэтому закодированный cimg ≤ 65535 байт; сторона ≤ 2560
  px (как `bmp2cimg`). Превышение — ошибка preflight экспорта.
- В `.guip` cimg не хранится: кодирование выполняется только на Export E6.

## Граница ответственности: редактор, generated, прошивка

| Компонент | Владелец |
|-----------|----------|
| `tgui.cpp`, message box, screensaver, `tgui_defaultfuncs.*` | Прошивка; не менять без запроса |
| Legacy-экраны `TGUI_Init()` | Ручной код прошивки; не экспортируются, совместимость не требуется |
| `tgui_generated.h`, `tgui_generated_init.cpp`, `tgui_generated_<screen>.*`, `tgui_elements.cpp`, `fonts/*`, `images/*` | **Генерируется** экспортом; перезаписывается |
| `tgui_generated_<screen>funcs.h/.cpp` | Заглушки создаются один раз, новые дописываются экспортом; правки — за разработчиком |
| Обработчики `press`/`longpress` | Имена в generated; реализация — в прошивке |

## Осознанные различия между редактором и прошивкой

Единый перечень — в [rendering.md](rendering.md), раздел «Отличия от МК»;
здесь только суть:

1. **Отрицательные координаты текста.** В прошивке `x1 < 0` в `DrawText` означает
   «взять `cursor_x`», а `SetWindow` не проверяет диапазон `uint16_t`; в редакторе
   глифы отсекаются краем дисплея. Долг на стороне прошивки — P2.21 в
   [todo_fixes.md](../todo_fixes.md).
2. **Вертикальное выравнивание текста.** Редактор считает по включительному
   `TG_RECT` без сдвига `height/8` из прошивки, чтобы крупные шрифты не уезжали
   вниз и не обрезались снизу.
3. **Полупрозрачность элементов в слое «Фон»** — только редакторский приём
   (чтобы видеть декор под элементами); на МК элементы непрозрачны.
4. **Подложка «Дизайн», сетка, шахматка прозрачности** — только редактор.
5. **Растеризаторы фигур и кнопок** портированы 1:1 из `ili9341.cpp`; отличия
   допускаются только для негабаритных/битых данных и описаны в
   [rendering.md](rendering.md).

## Генерация и приёмка контракта

- Поля инициализации пишутся 1:1 с `TG_SCREEN`/`TG_BUTTON`/`TG_CONFIG` из `tgui.h`;
  для каждого шрифта используется макрос `GUIFNT_*` из генерируемого
  `fonts/lcd_ui_fonts.h` (не число). Шрифт `0xFF` до generated не доходит: resolve
  «элемент → экран → `TG_CONFIG` → первый шрифт» с предупреждением.
- `fonts/lcd_ui_fonts.h` самодостаточен: объявляет `LCDUI_FONT`,
  `LCDUI_FONT_TYPE`, `GUIFNT_*`, `extern` и `inline LCDUI_FONT
  *_GetFontByID(LCDUI_FONT_TYPE)`; не зависит от `includes.h` прошивки.
- Висячие `prevscreen`/`childscreen` превращаются в `NULL` с предупреждением;
  в generated не должно быть ссылок на несуществующие экраны.
- Декор фона выгружается отдельным `const`-массивом и печатается собственной
  paint-функцией экрана; `btns_count` примитивы не расходуют. Собственная
  paint-функция генерируется также для экрана с фон-картинкой (без примитивов);
  инвариант `RequiresGeneratedPaint()`.
- Используемые `IMAGE` выгружаются в `images/<name>.h/.cpp` (`const`-cimg-массив
  во FLASH, `extern "C"`), `<name>.cimg` и собирательный `images/gui_images.h`; имена
  массивов объявлены в `tgui_generated.h` с `extern "C"`.
- Подробный состав файлов, preflight и приёмка — в [plan_export.md](plan_export.md).
