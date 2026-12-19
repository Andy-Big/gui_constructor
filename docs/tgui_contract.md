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
  BMP → **cimg** (портируется в `export/cimg/` на этапе E6).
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
| `bgimagename` | Фон экрана: файл / символ встроенного **cimg** | в модели — индекс ресурса `IMAGE` (`0xFFFF` — нет); в generated E5 — `NULL` (см. «Картинки и cimg») |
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
| `bgimagename_en/press/dis/act` | Фоны кнопки по состояниям; в модели — индексы `IMAGE` (`0xFFFF` — нет), в generated E5 — `NULL` |
| `button_id`, `group_id` | Идентификаторы tgui (поля модели; `button_id` не равен индексу кнопки в массиве) |
| `options` | Служебные флаги: `bgpaint`, `repaintonpress`, `active`, `pressed`, `disabled`, `needrepaint` |
| `textoptions` | `TEXT_ALIGN_H` / `TEXT_ALIGN_V` (в generated — `HTA_*`/`VTA_*`) |
| `parentscreen`, `childscreen` | Связи экранов; `parentscreen` задаёт экран-владелец, `childscreen` — имя дочернего экрана или `NULL` |
| `addparameter` | Динамические параметры (настройки), **не** подпись кнопки |
| `funcs._call_paint`, `_call_process`, `_call_press`, `_call_longpress` | Обработчики |

Особенности:

- `options.bgpaint` имеет тип `BGPAINT_TYPE`: в E5 значения `BGP_IMAGE` в
  generated не выгружаются — печатается `BGP_FILL` с предупреждением (см.
  [plan_export.md](plan_export.md)).
- `options.repaintonpress` (`.guip` v19): в `_tgui_DefaultButtonPaint` press-цвета
  выбираются **только** при `pressed && repaintonpress`. Поэтому при выключенном
  флаге нажатие на МК вид кнопки не меняет; предпросмотр редактора подменяет
  состояние «Pressed» на «Enabled» (`GuElement::GetPreviewVisualState()`).
- `options.active/pressed/disabled/needrepaint` — **состояние выполнения**,
  в модель и `.guip` не пишутся.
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
| Состояние предпросмотра | `GuVisualState` | Enabled, Pressed, Disabled, Active (только «Дизайн», не export) |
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
  `tgui_generated_<screen>funcs.h/.cpp` и не перезаписываются. Тело заглушки
  вызывает типовой обработчик своего вида (элемент: paint/process — кнопки;
  экран: paint/process — экрана), кроме press/longpress.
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

## Картинки и cimg: ограничения API

- `TG_BUTTON::bgimagename_en/press/dis/act` — `char*` **без размера**, а
  `_tgui_DrawCimg(uint8_t*, uint32_t image_size, x, y)` размер требует отдельно
  (в самом cimg общий размер не записан — только ширина/высота/флаг строк).
- В эталоне ветка `BGP_IMAGE` в `_tgui_DefaultButtonPaint` **закомментирована** —
  штатная отрисовка картинки по этим полям не работает. Рабочий путь в прошивке —
  статический массив + `sizeof` (как `_tgui_DrawCimg(img_markirator,
  sizeof(img_markirator), …)`).
- `TG_SCREEN::bgimagename`: `_tgui_DrawCimgBackground(char*)` в эталоне также
  целиком закомментирована.
- **Следствие для редактора:** картинки встраиваются в `.guip` (v17) и
  показываются на холсте, но способ их вывода в generated-коде **не выбран**
  (открытый вопрос для E6). До E6 (этап E5) экспорт картинок не выполняет, обязан
  предупредить «N изображений не выгружаются», а `bgimagename_*` пишется `NULL`,
  `bgpaint == Image` заменяется на `BGP_FILL`. Способ интеграции cimg с tgui
  (обёртка, таблица «указатель → размер», правка прошивки) **не выбран** и не
  должен выбираться агентом самостоятельно.

## Граница ответственности: редактор, generated, прошивка

| Компонент | Владелец |
|-----------|----------|
| `tgui.cpp`, message box, screensaver, `tgui_defaultfuncs.*` | Прошивка; не менять без запроса |
| Legacy-экраны `TGUI_Init()` | Ручной код прошивки; не экспортируются, совместимость не требуется |
| `tgui_generated.h`, `tgui_generated_init.cpp`, `tgui_generated_<screen>.*`, `fonts/*` | **Генерируется** экспортом; перезаписывается |
| `tgui_generated_<screen>funcs.h/.cpp` | Заглушки создаются один раз; логика — разработчик |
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
  paint-функцией экрана; `btns_count` примитивы не расходуют.
- Подробный состав файлов, preflight и приёмка — в [plan_export.md](plan_export.md).
