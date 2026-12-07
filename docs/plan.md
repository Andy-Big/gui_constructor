# gui_construct — техническое задание и дорожная карта

Документ фиксирует видение продукта, контракт с прошивкой (**tgui**), формат проекта и этапы разработки. Актуальные решения согласованы в чате; при изменениях править этот файл.

---

## 1. Vision

**gui_construct** — настольный визуальный конструктор GUI для небольших TFT-дисплеев под микроконтроллер. Пользователь размещает элементы на холсте с размером целевого экрана, сохраняет проект в **одном файле**, экспортирует **`.c`/`.cpp` + `.h`** с инициализацией экранов для библиотеки **tgui**.

Хост: **Windows**, **MFC** (SDI), **Visual Studio 2012**, платформа **x64**, toolset **v110**.

Эталон runtime на МК: `D:\Projects\laser_z\PRG\laser_z_v1\src\gui` (библиотека **tgui**, актуальный `tgui.h`).

Связанные PC-утилиты в монорепозитории `bmp2image`: **bmp2cimg_conversion** (алгоритм BMP → **cimg**).

---

## 2. Goals / Non-goals (v1)

### Goals

- Редактор: холст с **разрешением из настроек проекта** (задаёт пользователь), элементы как **TG_BUTTON**, один язык, текст **UTF-8**.
- Проект: один бинарный файл **`.guip`** (BMP внутри).
- Export: **tgui_generated_***, заготовки `tgui_<screen>funcs.*`, **встроенное** сжатие BMP → **cimg**.
- Только **новые** экраны; legacy `TGUI_Init()` в прошивке не переписывается автоматически.

### Non-goals (v1)

- Мультиязычность, `languages.h`, `LNG_STRING_ID` в generated-экранах.
- Миграция legacy-экранов из ручного `tgui.cpp` прошивки.
- LVGL, Qt, веб-редактор.
- Хранение **cimg** внутри `.guip` (cimg только на Export).
- Отдельные типы виджетов «Label без touch» — всё через модель **`TG_BUTTON`** (тип **`TG_EXTRABUTTON`** в библиотеке **не используется**).
- Верхняя/нижняя **полосы статуса** в `TG_SCREEN` и служебные зоны холста под них — холст редактора = **весь** дисплей `displayWidth`×`displayHeight`.
- Заголовок экрана в структуре `TG_SCREEN` (`name`, `nameposition`, …) — **нет** в актуальном эталоне; имя экрана в `.guip` — идентификатор проекта и C-символы export (`tguiScreen*`), не поле `TG_SCREEN`.

---

## 3. Glossary

| Термин | Значение |
|--------|----------|
| **Движок (tgui)** | `TGUI_Init`, `TGUI_Process`, сервисные функции; не генерируется конструктором |
| **Экран** | `TG_SCREEN` + массив `TG_BUTTON` |
| **Элемент** | Одна запись `TG_BUTTON` (может быть без обработки нажатия) |
| **`.guip`** | Единый бинарный файл проекта на диске |
| **Export** | Выходная папка: generated C/C++, файлы `.cimg`, опционально `.c/.h` массивы |
| **Generated** | Код/данные, создаваемые конструктором (`tgui_generated_*`) |
| **Legacy** | Экраны, инициализируемые вручную в `tgui.cpp` |

---

## 4. MCU reference: tgui

### 4.1 Цикл прошивки

1. `TGUI_Init()` — инициализация (в т.ч. вызов **`TGUI_InitGenerated()`** после merge в прошивке).
2. Периодически `TGUI_Process()` → `tguiActiveScreen->funcs._process(screen, NULL)`.

См. `tgui.cpp`: `TGUI_Process`, `TGUI_PointInRect` для тача.

### 4.2 Структуры (актуальный `tgui.h`, laser_z)

Источник истины: `D:\Projects\laser_z\PRG\laser_z_v1\src\gui\tgui.h`.

**`TG_SCREEN`** (минимальный набор):

| Поле | Назначение |
|------|------------|
| `addparameter` | Произвольные данные экрана (динамика; не статический UI-текст) |
| `bgimagename` | Фон экрана (файл / символ встроенного **cimg**) |
| `prevscreen` | Навигация «назад» |
| `btns_count`, `buttons` | Массив элементов |
| `font`, `textcolor`, `backcolor` | Дефолты уровня экрана |
| `funcs._callpaint`, `funcs._process` | Отрисовка и периодическая обработка |

**`TG_BUTTON`** (единственный тип элемента в v1 редактора):

| Поле | Назначение |
|------|------------|
| `position`, `textposition` | `TG_RECT`, inclusive |
| `text` | **`char*`** — UTF-8 строка (литерал или указатель на статический буфер) |
| `font`, `textcolor_*`, `backcolor_*` | Шрифт и цвета по состояниям |
| `btnbordercolor_*` | Цвет рамки по состояниям (есть в эталоне; в редакторе **E4** — позже) |
| `bgimagename_en/press/dis/act` | Фоны кнопки |
| `button_id`, `group_id` | Идентификаторы tgui |
| `options` | `bgpaint`, `pressed`, `disabled`, … (`BGPAINT_TYPE`) |
| `textoptions` | `TEXT_ALIGN_H` / `TEXT_ALIGN_V` |
| `parentscreen`, `childscreen` | Связь экранов |
| `addparameter` | Динамические параметры (настройки, не подпись кнопки) |
| `funcs._call_paint`, `_call_press`, `_call_longpress`, `_call_process` | Обработчики |

**`TG_CONFIG`**: дефолтные цвета/шрифты экрана и кнопок (в т.ч. `btnbordercolor_*`), message box — задаются в `TGUI_Init()`, копируются в экраны/кнопки при `_*ScreenInit`.

Типы и enum: `BGPAINT_TYPE`, `TEXT_ALIGN_H/V`, `TG_BTNACTIONS`, … — см. `tgui.h`.

**Вне контракта** (не генерировать, не моделировать в v1): `TG_EXTRABUTTON`, флаги верхней/нижней полосы статуса на `TG_SCREEN`, поля заголовка экрана в `TG_SCREEN`.

### 4.3 Дефолтное поведение

`tgui_defaultfuncs.cpp`: `_tgui_DefaultScreenPaint`, `_tgui_DefaultScreenProcess`, `_tgui_DefaultButtonPaint`, `_tgui_DefaultButtonProcess`.

### 4.4 Четыре части экрана (модель продукта)

| Часть | Роль |
|-------|------|
| Статические элементы | Массивы и константы полей |
| Главная функция экрана | `_process`: тач, перерисовка при изменениях |
| Функции элементов | paint / press / process |
| Фон экрана | `_callpaint`, `bgimagename`, `backcolor` |

### 4.5 Текст UTF-8 (generated)

- Статические подписи элементов: **`TG_BUTTON::text = (char*)"…"`** — литерал или `static const char[]` в generated; кодировка **UTF-8 без BOM** в исходнике `.c`/`.cpp`.
- В `tgui_defaultfuncs` текст рисуется напрямую: если `text != NULL`, строка передаётся в отрисовку (**без** `languages.h` / `LNG_STRING_ID` в generated-экранах).
- Макросы вроде `LSTR_OK` в эталоне — это **`(char*)"OK"`**, не каталог переводов.
- **`addparameter`** — для **динамики** (значения параметров, контекст press/process), не замена поля `text` для обычных кнопок.
- Конвертация при export **не нужна** (прошивка принимает UTF-8).
- В export **не** использовать `\uXXXX` для кириллицы — только кавычки и UTF-8 байты в файле.

### 4.6 Кастомный process экрана

Если в проекте задано имя (например `_tgui_MyScreenProcess`):

- Export: объявление в `.h`, **заглушка** `{ }` в `tgui_myscreenfuncs.cpp`.
- Иначе: `funcs._process = _tgui_DefaultScreenProcess`.

---

## 5. User stories (приёмка)

1. **Создать проект** → указать ширину/высоту экрана → холст этого размера, сетка, рамка дисплея.
2. **Добавить экран** и 3 элемента, переместить/изменить размер → координаты соответствуют `TG_RECT`.
3. **Задать текст** кириллицей → в `.guip` и в export строка UTF-8.
4. **Save** → один `.guip`; **Open** → состояние восстановлено, BMP на месте.
5. **Export** → `tgui_generated_init.cpp`, `tgui_generated.h`, `.cimg` для фонов/кнопок; firmware **собирается**.
6. **Новый экран** отображается после `TGUI_InitGenerated()` и переключения `tguiActiveScreen`.
7. **Кастомный process** → в export есть `.cpp` с пустой функцией для заполнения вручную.

---

## 6. Display profile (настройки проекта)

Конструктор **не привязан** к одному разрешению. **Ширина и высота** целевого дисплея хранятся в **`.guip`** и задаются при создании проекта / в настройках проекта (минимумы и разумные максимумы — при реализации UI, например 1…2048 px).

| Параметр | Значение v1 |
|----------|-------------|
| **Разрешение** | **Пользовательское** `displayWidth` × `displayHeight` (для нового проекта допустим **дефолт** 320×240, как типичный экран в tgui; его можно изменить) |
| Цвет | RGB565 |
| Origin | Левый верх, единицы — пиксели |
| Превью на ПК | Холст = размер проекта; масштаб (zoom), сетка; цвета как RGB565 |

Все экраны в одном проекте используют **одно** разрешение из заголовка `.guip`.

---

## 7. Модель данных и формат `.guip`

### 7.1 Продуктовые правила

- Один файл на диске: расширение **`.guip`**.
- Внутри: **встроенные BMP** (по id); метаданные экранов/элементов.
- Строки: **UTF-8**, запись `uint16_t byteLength` + байты **без BOM**.
- **Endianness:** little-endian (x64 host).
- **Запись атомарная** (`GuipSaveFile`): образ файла собирается в памяти целиком (одна операция `Write`), пишется в `<путь>.tmp`, затем `MoveFileEx(tmp, путь, MOVEFILE_REPLACE_EXISTING)` подменяет целевой файл. Поэтому сбой посреди сохранения не уничтожает прежнюю версию проекта, а ошибки подготовки данных (например, строка длиннее 65535 байт) не трогают файл на диске. Если запись не удалась, `GuProject::SaveToFile` возвращает пути модели и `m_path` к прежним значениям (снимок путей до пересчёта).
- **Пути к внешним файлам** (фон экрана `bgimagename`, BMP элементов, подложка «Дизайн», каталог шрифтов lcd_ui): после **первого сохранения** в модели и в `.guip` хранятся **относительно каталога файла проекта** (каталог, в котором лежит `.guip`), с обычными разделителями Windows. Пока проект **ещё не сохранён** (`m_path` пуст), относительные пути в модели считаются от **каталога исполняемого файла конструктора** (`gui_construct.exe`, `GuPathGetExecutableDirectory`). При выборе файла в диалоге путь нормализуется сразу (`NormalizeAssetPathForStorage` / `GuPathMakeRelativeToProjectDir` с учётом текущей базы). При **Save** / **Сохранить как** перед записью все ссылки пересчитываются: сначала `Resolve` по **прежней** базе (старый каталог `.guip` или exe), затем относительный путь к **новому** каталогу `.guip` (`GuProject::SaveToFile`, `RebaseAssetField`). При **Open** — нормализация относительно загруженного файла. Для открытия с диска (холст, GDI+, каталог шрифтов) — `GuProject::ResolveAssetPath` / `GuPathAbsoluteFromProjectDir`. **CWD процесса не используется** как база путей. В хранимых строках не используется префикс `.\` (`PathRelativePathTo` нормализуется в `fonts`, не `.\fonts`). Пути вида `.\subdir` и `subdir` эквивалентны при resolve (текущий каталог — база .guip). Если файл лежит на **другом томе**, чем каталог `.guip`, в `.guip` может остаться **полный** путь (ограничение `PathRelativePathTo`).

### 7.2 Заголовок файла (черновик v1)

| Смещение | Поле | Тип | Значение |
|----------|------|-----|----------|
| 0 | magic | `char[4]` | `'G','U','I','P'` |
| 4 | formatVersion | `uint16_t` | `1` |
| 6 | flags | `uint16_t` | reserved |
| 8 | displayWidth | `uint16_t` | из настроек проекта |
| 10 | displayHeight | `uint16_t` | из настроек проекта |
| 12 | screenCount | `uint32_t` | |
| 16 | assetCount | `uint32_t` | BMP blobs |
| 20 | directoryOffset | `uint32_t` | таблица содержимого |

Далее: **directory** записей `(type, offset, size)` и секции:

- `SCREEN_META` — id, C-имена, process/paint handler names, фон, цвета.
- `BUTTON_ARRAY` — плоский список элементов с `screenIndex` (порядок элементов с одним `screenIndex` = порядок отрисовки; редактор меняет его перетаскиванием строк в дереве проекта).
- `STRING_TABLE` — пул UTF-8 (индексы в элементах).
- `ASSET_BMP` — `assetId`, width, height, BGR data (как в файле BMP или unpacked).

*Уточнение полей под TG_* — при реализации E2 в коде сериализации.*

### 7.3 In-memory модель (редактор)

Согласована с экспортом: список экранов → каждый содержит `vector` элементов с полями, зеркалящими `TG_BUTTON` / `TG_SCREEN` (см. §4).

**Координаты (с E4, после ревизии полей):**

- Элемент: **X, Y** левого верхнего угла + **ширина/высота**.
- Область текста: **X, Y** смещения от левого верхнего угла элемента + **ширина/высота**; абсолютный `textposition` вычисляется (`position.left + X`, …) для холста и экспорта.
- Флаг **«Весь элемент»** (`textFullElement`): область текста = элемент; по умолчанию включён у новых элементов. Хранится в `.guip` **v5** (байт `reserved` в `GuipElementAttrsV3`); в v3/v4 выводится по совпадению прямоугольников.
- В файле `.guip` поле пока хранится в **абсолютных** координатах (`TG_RECT`), конверсия выполняется при load/save.
- При перемещении/изменении размера элемента текст следует за ним автоматически: при включённом флаге — всегда, иначе сохраняется смещение.
- **Изменение размера за угол** (`ChildView::UpdateDrag`): якорный (противоположный) угол **неподвижен**; подвижные границы привязываются к сетке, ограничиваются краями дисплея и не могут перейти якорь (минимум `max(1, gridSize)` px, inclusive `size = right - left + 1`). Нормализация (обмен границ местами) в этой ветке **не применяется** — иначе элемент зеркально «перепрыгивает» через якорь. Перемещение — сдвиг прямоугольника с привязкой угла к сетке и клэмпом **сдвигом** внутрь дисплея (`GuRectClampToDisplay`).
- **Привязка к сетке при resize** (`GuRectSnapResizeCorner`) учитывает inclusive-геометрию: `left`/`top` — координата первого пикселя, привязывается к узлу (`k*grid`); `right`/`bottom` — координата последнего включительного пикселя, поэтому к узлу привязывается **внешняя** граница `right+1` (`right = k*grid - 1`). При выровненном якоре размер получается кратным шагу сетки (10, 20, 30 px), без «лишнего» пикселя (11, 21, 31).

**Группа «Дизайн» (часть в `.guip`, см. ниже):**

- `elementName` («Имя»): **идентификатор C** — политика `[A-Za-z_][A-Za-z0-9_]*`, без ключевых слов C/C++; ввод пользователя проходит транслитерацию кириллицы и замену недопустимых символов на `_` (`model/GuIdentifier.*`); уникально на экране; новым — `element_N`; при коллизии суффикс `_1`, `_2`, …; **v7** UTF-8 после `GuipElementDesignV6`; для **export** в C/C++.
- `designPreviewState` (`GuVisualState`): предпросмотр цветов на холсте (не в export tgui).
- `designLocked` («Зафиксирован»): запрет move/resize, правки свойств (кроме «Дизайн») и удаления.
- `previewState` / `locked` хранятся в `GuScreen::m_elementDesign[]` параллельно `m_elements[]`; имя — в `GuElement::m_elementName`.
- **v6:** `GuipElementDesignV6` после атрибутов; **v7:** + UTF-8 имя элемента. Файлы v5 и ниже: Enabled, не зафиксирован, имена `element_N` при открытии.
- Del в поле свойств не удаляет элемент (акселератор блокируется при фокусе в property grid).

**Экран в редакторе (`.guip` v8+, зеркало урезанного `TG_SCREEN`):**

- Имя в списке экранов — **`GuScreen::m_name`** (export: `tguiScreen*` / префиксы файлов), **не** поле `TG_SCREEN`. Имя — **идентификатор C** (`model/GuIdentifier.*`): уникально среди экранов, при переименовании транслитерация/замена недопустимых символов и суффикс `_1`, `_2`; при открытии старых файлов имена исправляются автоматически, `prevscreen`/`childscreen` синхронизируются, выводится предупреждение.
- **v8:** `backcolor`, `textcolor`, `font`, `bgimagename` (путь BMP, **относительно каталога .guip**, см. §7.1); legacy UTF-8 строка кастомного `funcs._process` (непусто → режим **Своя**).
- **v13:** `GuipScreenFuncsV13` (`funcs._callpaint`, `funcs._process` — `GuScreenFuncKind`: По умолчанию / Своя), UTF-8 имена для «Своя», UTF-8 **`prevscreen`** (пусто → `NULL`).
- Без выделенного элемента панель свойств: группы **«Экран»**, **«Текст»** (шрифт, цвет текста), **«Фон»**, **«Функции»** (Отрисовка / Работа), **«Другое»** (**«Род. экран»**); при выделении — **элемента**.
- При переименовании экрана обновляются ссылки **`childscreen`** (элементы) и **`prevscreen`** (экраны). При **удалении** экрана ссылки на него обнуляются (`GuProject::DeleteScreen` → `ClearScreenReferences`), а в диалоге подтверждения показывается число зависимых объектов (`GuProject::CountScreenReferences`); в generated-коде E5 «висячих» ссылок быть не должно. Подтверждение — единое для контекстного меню дерева и пункта **«Проект → Удалить экран»** (`GuConfirmDeleteScreen`).

**Подложка экрана (`.guip` v15, только редактор):** группа свойств экрана **«Дизайн»** — файл подложки PNG/JPG/BMP (путь **относительно .guip**, §7.1), прозрачность 0–100 (0 — непрозрачна, 100 — скрыта; по умолчанию 70), флаг **«Отключить подложку»** (по умолчанию включён — подложка не рисуется, пока не снять галочку). На холсте порядок: фон экрана → подложка (растягивание на дисплей без сохранения пропорций) → сетка → элементы. Не экспортируется в tgui.

**Настройки GUI (`.guip` v14, `GuTguiConfig` / `TG_CONFIG`):**

- В дереве проекта корневой узел **«Настройки GUI»**; без привязки к `prevscreen`/`childscreen` (навигация tgui — отдельные поля).
- Поля 1:1 с `TG_CONFIG` в `tgui.h`: дефолты экрана (`scrtextcolor`, `scrbackcolor`, `scrfont`), кнопок (цвета текста/фона/рамки, `btnfont`, `btncorner_radius`, `btnborder_width`), message box (`mb_*`).
- Дефолты нового проекта — как `TGUI_Init()` эталона laser_z. Файлы v13 и ниже при открытии получают эти дефолты, если блок v14 отсутствует.
- Property grid при выборе корня: группы **«Экран (по умолчанию)»**, **«Элементы (по умолчанию)»**, **«Всплывающие окна»** (поля `mb_*` с осмысленными подписями, без Enabled/Pressed).

**Граница элемента (`.guip` v9–v10):** `btnbordercolor_*`, **`corner_radius`**, **`border_width`** (v10) — группа **«Граница»**; цвета рамки по умолчанию = фон; радиус **3 px**, толщина **1 px**; граница внутрь `position`; холст при `BGP_FILL` / `BGP_IMAGE`.

**Функции элемента (`.guip` v11):** режим `funcs._call_paint`, `_call_process`, `_call_press`, `_call_longpress` (`GuElementFuncKind`: Нет / По умолчанию / След. экран / Пред. экран / Своя) и UTF-8 имена для «Своя» — группа **«Функции»** в property grid; дефолт нового элемента: paint и process — **По умолчанию**, press и longpress — **Нет**.

**Прочее элемента (`.guip` v12):** **`childscreen`** — UTF-8 имя экрана проекта (пусто → `NULL`); `parentscreen` задаётся при export из экрана-владельца. Группа свойств **«Другое»**: `button_id`, `group_id`, **«Дочерний экран»**. При переименовании экрана (`GuProject::SetScreenName`) все ссылки `childscreen` с этим именем обновляются на всех экранах.

**Каталог шрифтов прошивки (планируется, E4+ / E5):**

- В настройках проекта задаётся **каталог шрифтов lcd_ui** (путь **относительно `.guip`**, §7.1), например `..\..\laser_z_v1\src\tft\fonts` или копия рядом с проектом. Эталон: `D:\Projects\laser_z\PRG\laser_z_v1\src\tft\fonts`.
- В каталоге лежат **`lcd_ui_fonts.h`** (схема id и включения) и исходники **`fnt*.cpp` / `fnt*.c`** с растровыми данными (`LCDUI_FONT font_fnt14`, …).
- **По умолчанию** каталог в проекте **пуст** — combobox шрифтов **отключён**. После указания или смены каталога списки во всех свойствах **перестраиваются** (`GuFontCatalog::LoadFromDirectory`).
- **Список в UI (property grid):** попадают **все** шрифты, для которых в каталоге **есть файл** (`fnt14.cpp` → `LCDUI_FONT_H14` / `font_fnt14`), **включая** те, чей `#define` в **исходном** `lcd_ui_fonts.h` закомментирован. **Подпись в combobox** — имя файла **без расширения** (`fnt14`, `fnt18bold`, …); в `.guip` по-прежнему **UINT8 id** из заголовка. Числовой **id** (`LCDUI_FONT_TYPE`, `uint8_t`) берётся из **любой** (в т.ч. закомментированной) строки `#define LCDUI_FONT_* (uint8_t)N` в этом заголовке; при отсутствии строки — правило сопоставления имени файла ↔ макроса (см. реализацию). В эталоне laser_z между именем макроса и `(uint8_t)` часто **табуляция**; разбор строки в `GuFontCatalog` учитывает пробел и таб.
- **При смене каталога** (или первой успешной загрузке): если в свойстве шрифт **не задан** (`0xFF`) → **минимальный id** в новом каталоге; если id **нет** в каталоге → **максимальный id &lt; старого** (иначе минимальный).
- **Open:** если каталог в `.guip` задан, но на диске **не найден** — номера шрифтов **не меняются**, combobox **отключён**, **одно** предупреждение пользователю.
- В комбобоксе допустима пометка «не включён в исходный заголовок» (только файл), без запрета выбора — проект может использовать шрифт, который в reference-прошивке выключен.
- В `.guip` по-прежнему хранится **`UINT8` id** (значение как на МК), не индекс combobox. Текущий enum `GuFont` в редакторе — **временный**; заменяется каталогом.
- **Export (E5):** в выходной папке создаётся подкаталог **`fonts/`** (имя уточнить при реализации): копируются **только** файлы шрифтов, **реально используемые** в проекте (обход `TG_CONFIG`, экранов, элементов), и **генерируется новый `lcd_ui_fonts.h`** только с этими шрифтами (`#define` + `extern` / `#ifdef` по принятому шаблону). **Числовые id в сгенерированном заголовке сохраняют значения из каталога проекта** (как в эталонном `lcd_ui_fonts.h`), чтобы совпадали с полями в `.guip` и литералами `LCDUI_FONT_*` в `tgui_generated_*`. Перенумерация «с нуля» не делается.
- **Превью на холсте (lcd_ui):** при загрузке каталога (`GuFontCatalog::LoadFromDirectory`) парсер **`GuLcdUiFontParser`** читает все `fnt*.cpp/c` в память (`GuLcdUiFontBitmap`: `width[]`, `data[]`, `height`). Отрисовка на холсте — **`GuLcdUiText`** в логический растр дисплея **`GuLogicalSurface`** (порт `UTF8toANSI`, `_getCharWidth` / `_getCharData`, `DrawChar`/`DrawText`; горизонтальное выравнивание как `_tgui_DrawStringInRect`, **вертикальное** — по inclusive **`TG_RECT`** без сдвига `height/8` из прошивки, чтобы крупные шрифты не уезжали вниз и не обрезались снизу). Если растр для выбранного id не загрузился — fallback на GDI `DrawText`. **Раскладка строки кэшируется** (`GuTextCache` в `view/GuLcdUiText.cpp`): ANSI-коды, ширина и позиции глифов с границами считаются один раз и переиспользуются отрисовкой и `MeasureDrawnRect`; ключ раскладки — ревизия растра шрифта + текст + `tx`/`ty` + размер дисплея (fixes.md 2.5). Горизонтальное выравнивание в раскладку **не передаётся**: `tx` уже посчитан по области текста (`ComputeTextOrigin`), а `_tgui_DrawStringInRect` передаёт в `DrawText` `draw_options` без `LCDUI_TEXT_ALIGN*` — строки начинаются от `x1 = tx`. Export шрифтов (E5) от превью не зависит.
- **Превью тела кнопки:** **`GuBgPaint_Fill`** — заливка и рамка (`corner_radius`, `border_width` внутрь `position`) через **`GuLogicalPixelDraw`** / `GuFillLogicalPixel` в логический растр `GuLogicalSurface` (пиксели пишутся в память; в кадр растр раскрывается таблицей границ, fixes.md 2.1). **`GuBgPaint_Image`** — как `_tgui_DrawBmpImg` по привязке: левый верх картинки в левом верхнем угле `position`, **без рамки и без скругления**; обрезка только по краям дисплея. Файл — любая глубина цвета (GDI+), при загрузке **`GuElementBgBmp`** конвертирует в **RGB565** и кэширует растр; на холсте — логические px. Нет пути / ошибка загрузки — **шахматка** 4×4 px в `position` (рамка 0). Кэш `GuElementBgBmpCache` по абсолютному пути и `ftLastWriteTime`.
- **Диагностика (Debug):** модуль **`GuFileTrace`** пишет журнал в `<каталог gui_construct.exe>\gui_construct_trace.log` (пересоздаётся при запуске): `[project]` / `[catalog]` / `[parser]` / `[draw]` — путь каталога шрифтов, разбор каждого `fnt*`, причина GDI-fallback. В Release по умолчанию выключено; включение — препроцессор **`GU_FILE_TRACE=1`**.

---

## 8. Desktop MFC architecture

Текущий каркас: SDI, клиент [`ChildView`](../gui_construct/ChildView.cpp).

| Зона | MFC | Назначение |
|------|-----|------------|
| Холст | `CChildView` → Design canvas | размер = `displayWidth`×`displayHeight` проекта, zoom, grid, selection |
| Дерево | `GuProjectTreeCtrl` (слева от холста) | **Настройки GUI** → экраны → элементы; инкрементальные `OnScreen*` / `OnElement*` (без `DeleteAllItems` при выборе и правках); полная `RebuildFromProject` — только новый документ / загрузка `.guip`; **перетаскивание элементов drag-and-drop** внутри экрана и **`Ctrl+↑` / `Ctrl+↓`** при фокусе в дереве — порядок строк = порядок отрисовки (линия вставки, Esc/потеря захвата — отмена; если сдвиг невозможен — клавиша уходит контролу, список прокручивается); **`Delete`** — удаление выделенного экрана/элемента с тем же подтверждением, что и контекстное меню (корень «Настройки GUI», единственный экран и зафиксированный элемент не удаляются); **контекстное меню** (правая кнопка): экран — «Вставить новый экран», «Дублировать экран», «Вставить новый элемент» (в конец списка), «Удалить экран» (подтверждение перечисляет число зависимых `prevscreen`/`childscreen`); элемент — «Вставить новый элемент» (под ним), «Дублировать элемент», «Удалить элемент» (удаление — с подтверждением; модель: `InsertScreenAt` / `DuplicateScreen` / `DeleteScreen`, `InsertElementOnScreen` / `DuplicateElement` / `DeleteElement`) |
| Палитра | Pane | Добавить элемент |
| Свойства | `CMFCPropertyGridCtrl` | Поля RGB565, шрифт, UTF-8 текст, BMP |
| Меню | `gui_construct.rc` | New, Open, Save, Export |

Планируемые каталоги в проекте VS:

- `model/` — проект, Load/Save `.guip`
- `view/` — холст, панели
- `export/` — codegen tgui, модуль **cimg** (порт bmp2cimg)

Сборка/отладка: [`.vscode/tasks.json`](../.vscode/tasks.json), [`.vscode/launch.json`](../.vscode/launch.json).

**Стиль кода (обязательно):**

- Комментарии на русском, в стиле существующих MFC-файлов.
- Описывать назначение переменных, структур и их членов (единицы: px, RGB565, UTF-8).
- Для функций — назначение, параметры и возвращаемое значение.
- Внутри функций — назначение отдельных блоков/алгоритмов (инварианты, формулы, граничные случаи).

---

## 9. Граница generated vs ручной код

| Компонент | Кто владеет |
|-----------|-------------|
| `tgui.cpp` ядро, message box, screensaver | Прошивка, **не трогать** без запроса |
| `tgui_defaultfuncs` | Прошивка (в эталоне laser_z UTF-8 через `char* text` уже используется) |
| `TGUI_Init()` legacy-блоки | Ручные; не экспортируются |
| `TGUI_InitGenerated()` | **Генерируется** |
| `tgui_<screen>funcs.*` кастом | **Заглушки** export, логика — разработчик |
| Обработчики `press` | Имена в export; реализация в прошивке |

```mermaid
flowchart TB
  subgraph pc [PC_gui_construct]
    Editor[MFC_Editor]
    GuipFile[project.guip]
  end
  subgraph export [Export]
    GenInit[generated_init_cpp]
    GenHdr[generated_headers]
    Cimg[cimg_encoder_in_host]
  end
  subgraph firmware [MCU_firmware]
    Engine[tgui_engine]
    Defaults[defaultfuncs]
    Custom[screenfuncs_user]
  end
  Editor --> GuipFile
  GuipFile --> GenInit
  GuipFile --> GenHdr
  GuipFile --> Cimg
  GenInit --> Engine
  GenHdr --> Engine
  Defaults --> Engine
  Custom --> Engine
```

---

## 10. Export pipeline

### 10.1 Выходные артефакты

| Файл | Назначение |
|------|------------|
| `tgui_generated.h` | Счётчики кнопок, extern экранов/массивов, `TGUI_InitGenerated()` |
| `tgui_generated_init.cpp` | Инициализация полей по образцу блоков в `TGUI_Init` |
| `tgui_<screen>funcs.cpp/.h` | Заглушки кастомного `_process` / press |
| `export/assets/*.cimg` | Сжатые картинки |
| `export/fonts/` | Копии используемых `fnt*.cpp`/`*.c` + **сгенерированный** `lcd_ui_fonts.h` (только шрифты проекта, id как в каталоге, §7.3) |
| Опционально `*.c/*.h` | Hex-массивы (как `bmp2cimg -c`) |

### 10.2 BMP → cimg

- **Предпочтительно:** encoder **внутри gui_construct** (порт `bmp_comp.cpp` из `bmp2cimg_conversion` в `export/cimg/`).
- **Fallback:** запуск внешнего `bmp2cimg.exe` только если порт отложен.

### 10.3 Эталон кодогена

Перед E5: образец — функции **`_tgui_*ScreenInit(TG_CONFIG *)`** в `tgui_*screenfuncs.cpp` эталона laser_z (и фрагмент `TGUI_Init()` для `TG_CONFIG`), не monolithic legacy DLP. Поля присваивать **1:1** с актуальными `TG_SCREEN` / `TG_BUTTON` из `tgui.h`. Размер дисплея — из проекта `.guip`, без копирования `if (devLcd.GetScreenWidth() == …)` из прошивки.

---

## 11. Roadmap E0–E7

| Этап | Результат | Приёмка |
|------|-----------|---------|
| **E0** | `docs/plan.md`, `.cursor/rules` | Этот документ |
| **E1** | Холст по размеру проекта, сетка, zoom | ChildView |
| **E2** | Модель + Load/Save `.guip` | Round-trip без потерь |
| **E3** | Добавление, move/resize | Hit-test по rect |
| **E4** | Property grid + дерево проекта | UTF-8, RGB565, шрифт, BMP; `GuTguiConfig` (TG_CONFIG), дерево «Настройки GUI» → экраны → элементы, перестановка элементов drag-and-drop и `Ctrl+↑` / `Ctrl+↓` (порядок отрисовки), `Delete` для выделенного узла, контекстное меню узлов (вставить/дублировать/удалить экран и элемент); при удалении экрана ссылки `prevscreen`/`childscreen` на него обнуляются |
| **E5** | Export `tgui_generated_*` | Сборка firmware |
| **E6** | Встроенный BMP→cimg | `.cimg` в export |
| **E7** | Undo, align, press preview | UX |

---

## 12. Работа с ИИ (Cursor)

- **Plan:** архитектура, формат `.guip`, контракт tgui.
- **Agent:** один этап = один запрос; не менять toolset v110.
- **Не Multitask** для одного exe, кроме параллельного doc + прототип encoder.

Шаблон промпта:

```text
Реализуй этап E<N> из docs/plan.md.
Стек: MFC, VS 2012, x64, v110.
Критерий приёмки — таблица этапа E<N> в §11.
Минимальный diff. Эталон tgui: D:\Projects\laser_z\PRG\laser_z_v1\src\gui.
```

Правила для агентов: [`AGENTS.md`](../AGENTS.md), [`.cursor/rules/gui_construct.mdc`](../.cursor/rules/gui_construct.mdc).

---

## 13. Open questions

1. Детализация directory `.guip` (типы записей) — уточнять при E2 по мере полей редактора.
2. Fallback на `bmp2cimg.exe` — только если встроенный encoder не готов к E6.
3. Каталог шрифтов: дефолтный путь в новом проекте (пусто vs относительный путь к laser_z); точное имя подкаталога export `fonts/`; нужно ли в export дублировать структуру `#ifdef` как в эталоне или достаточно «все `#define` активны».

---

## 14. Appendix: фрагмент сгенерированного init (псевдокод)

```cpp
// tgui_generated_init.cpp (фрагмент, эталон laser_z)
void TGUI_InitGenerated()
{
    TG_BUTTON *tgb;
    TG_SCREEN *tgs;

    // --- Screen: SettingsDemo (имя из .guip → tguiScreenSettingsDemo) ---
    tgs = &tguiScreenSettingsDemo;
    memset(tgs, 0, sizeof(TG_SCREEN));
    tgs->bgimagename = NULL; // или указатель/имя cimg после E6
    tgs->prevscreen = NULL;
    tgs->btns_count = TG_BTN_CNT_SCREEN_SETTINGS_DEMO;
    tgs->buttons = tguiScrSettingsDemoButtons;
    tgs->font = LCDUI_FONT_H14;
    tgs->textcolor = LCD_RGB(0x00272E);
    tgs->backcolor = LCD_RGB(0x000000);
    tgs->funcs._callpaint = _tgui_DefaultScreenPaint;
    tgs->funcs._process = _tgui_SettingsDemoScreenProcess; // или _tgui_DefaultScreenProcess

    tgb = &tguiScrSettingsDemoButtons[0];
    memset(tgb, 0, sizeof(TG_BUTTON));
    tgb->position = { 10, 200, 90, 232 };
    tgb->textposition = { 10, 200, 90, 232 };
    tgb->text = (char*)"Отменить";   // UTF-8 в исходнике
    tgb->font = LCDUI_FONT_H18;
    tgb->options.bgpaint = BGP_FILL;
    tgb->funcs._call_paint = _tgui_DefaultButtonPaint;
    tgb->funcs._call_process = _tgui_DefaultButtonProcess;
    tgb->funcs._call_press = _tgui_OnSettingsDemoBtnOk;
    // btnbordercolor_*, bgimagename_* — по модели и TG_CONFIG
}
```

---

*Версия документа: 1.1 — эталон laser_z, контракт `TG_SCREEN`/`TG_BUTTON` по актуальному `tgui.h`.*