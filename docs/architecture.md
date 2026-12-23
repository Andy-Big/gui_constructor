# Архитектура настольного приложения (фактическая)

Документ описывает **реализованную** архитектуру `gui_construct`: распределение
ответственности, модель в памяти, инварианты и взаимодействие модели с
интерфейсом. Формат файлов — [guip_format.md](guip_format.md), ресурсы —
[resources.md](resources.md), поведение UI — [editor_ui.md](editor_ui.md),
отрисовка — [rendering.md](rendering.md), экспорт — [plan_export.md](plan_export.md).
Предлагаемые, но не реализованные изменения сюда не включаются — они живут в
[todo_fixes.md](../todo_fixes.md).

## Стек и структура решения

- **MFC SDI**, static MFC, Unicode, Visual Studio 2012, toolset **v110**, платформа
  **x64**. Решение — `gui_construct.sln`; исходники — `gui_construct/`.
- Сборка: `.vscode/tasks.json` (`vcvarsall x86_amd64`, MSBuild). Отладка:
  `.vscode/launch.json`.
- Каталоги исходников:

| Каталог | Ответственность |
|---------|-----------------|
| `model/` | Проект, экраны, элементы, примитивы, формат `.guip`, таблицы ресурсов, парсер шрифтов, идентификаторы, пути, журнал диагностики |
| `view/` | Холст, панели (дерево, ресурсы, свойства, цвет), диалоги, логический растр, порт растеризаторов МК, текст lcd_ui, кэши отрисовки |
| `export/` | Кодогенерация tgui E5–E6 (заголовок, init, экраны, функции-заглушки, шрифты), `GuExportImages.cpp`, встроенный кодировщик cimg `export/cimg/GuCimgEncoder.*`, manifest |
| Корень приложения | `MainFrm` (окно, меню, команды, импорт, MRU, экспорт), `ChildView` (холст, ввод, отрисовка), `DesignHostWnd` (раскладка областей), `gui_constructApp`, `gui_construct.rc` |

Планируемые каталоги из ранней архитектуры (`model/`, `view/`, `export/`) уже
созданы; отдельных подсистем «Палитра»/«Список экранов» нет — функции выполняют
дерево проекта и контекстные команды.

## Основные классы и модули

### Модель (`model/`)

| Класс / файлы | Назначение |
|---------------|------------|
| `GuProject` (`GuProject.*`, `GuProject.cpp`) | Корневой документ: размер дисплея, сетка, `TG_CONFIG`, список экранов, активный экран/слой, выделение, буферы элемента/стиля и примитива/стиля примитива, ресурсы, загрузка/сохранение, операции над экранами/элементами/примитивами (включая создание по протяжке `InsertPrimitiveFromDragOnScreen`) |
| `GuScreen` (`GuScreen.*`) | Экран: имя, стиль (цвета, шрифт, индекс фона), функции, подложка «Дизайн», вектор элементов `m_elements`, параллельный массив «Дизайна» `m_elementDesign[]`, вектор примитивов `m_primitives` |
| `GuElement` (`GuElement.*`) | Элемент (`TG_BUTTON`-подобная модель): геометрия, текст/область текста, цвета/шрифт/выравнивания/фон, граница, функции, `childscreen`, `repaintonpress`, группа «Дизайн»; `button_id`/`group_id` в модели не хранятся (id элемента вычисляется сквозной нумерацией при экспорте) |
| `GuPrimitive` (`GuPrimitive.*`) | Примитив фона: 20-байтное ядро + текст/шрифт/выравнивания (v20) + индекс `IMAGE` для вида «Изображение» (v21), `GuPrimitiveValidateAndClamp`, `GetBoundsRect()` |
| `GuElementStyle` (`GuElementStyle.*`) | Снимок визуального стиля элемента для буфера стиля |
| `GuProjectResources` (`GuResources.*`) | Таблицы `FONT`/`IMAGE`/`UNDERLAY`, ревизия, добавление/замена/удаление/поиск по имени |
| `GuResourceImport` (`GuResourceImport.cpp`) | Чтение файлов изображений/подложек (сигнатура, размеры), `GuResourceReadImageFile` |
| `GuLcdUiFont*` (`GuLcdUiFont.*`, `GuLcdUiFontParser.*`) | Разбор исходников `LCDUI_FONT font_*`, растр шрифта с таблицей смещений глифов и ревизией |
| `GuipFormat.h`, `GuipFile.cpp` | Двоичные структуры `.guip`, чтение/запись, строка/образ файла, атомарное сохранение |
| `GuIdentifier.*` | Политика C-идентификаторов: `Sanitize`, `MakeUnique`, `IsValid`, ключевые слова C/C++ |
| `GuTypes.*` | Общие типы: `GuRect`, `GuFont`, состояния, выравнивания, привязка/клэмп/снап прямоугольников (`GuRectClampToDisplay`, `GuRectSnapMove`, `GuRectSnapResizeCorner`, `GuRectSnapMoveDirection`) |
| `GuProjectPath.*` | `GuPathNormalizeGuipFilePath`, `GuPathGetExecutableDirectory`, `GuPathNormalizeFolder`, `GuPathGetContainingDirectory` (стартовые папки диалогов v22) |
| `GuFileTrace.*` | Диагностический журнал (при `GU_FILE_TRACE=1`) |
| `GuElementBgBmp.*` | Декодирование байт `IMAGE` в растр RGB565, чтение пиксельных размеров (`GuImageReadPixelSize`) и кэш по «индекс + ревизия» |

### Интерфейс (`view/`, `ChildView`, `MainFrm`)

| Класс / файлы | Назначение |
|---------------|------------|
| `CChildView` (`ChildView.*`) | Холст: два слоя, hit-test, выделение, drag/resize, стрелки, Delete, контекстные меню, отрисовка (`DrawDesignCanvas`), раскладка координат, зум/панорама, заморозка при перетаскивании разделителя |
| `CDesignHostWnd` (`view/DesignHostWnd.*`) | Раскладка `[дерево][разделитель][холст][разделитель][панель свойств]`, левая колонка делится по горизонтали с панелью ресурсов |
| `CGuProjectTreeCtrl` (`view/GuProjectTreeCtrl.*`) | Дерево: «Настройки GUI» → экраны → ветки слоёв «Элементы»/«Фон» → объекты; drag-and-drop, `Ctrl+↑↓`, `Delete`, контекстные меню, активация слоя кликом |
| `CGuResourcePane` (`view/GuResourcePane.*`) | Панель ресурсов: вкладки «Изображения»/«Шрифты»/«Подложки», поиск, «+»/«−», список с миниатюрами |
| `CGuPropertiesPane` (`view/GuPropertiesPane.*`, `GuPropertyUiStrings.cpp`) | Панель свойств: дерево групп и строк, правка модели, синхронизация, выбор цвета, шрифта, изображения, `Rebuild*` |
| `CGuPropertyGridCtrl` | Наследник `CMFCPropertyGridCtrl`, перехватывает `Tab` для перехода между полями |
| `CGuPropertyGridColorProperty`, `CGuPropGridColorEdit`, `CGuColorPickerDlg` | Строка цвета с квадратиком-образцом и in-place hex-редактором; собственный модальный диалог выбора цвета |
| `GuLogicalSurface` (`view/GuLogicalSurface.*`) | 32-битный top-down DIB логического размера дисплея (`0xAARRGGBB`; alpha 0 — не рисовалось, 0xFF — непрозрачно, промежуточная — полупрозрачный пиксель, смешивается при выводе в кадр) |
| `GuPrimRaster.*` | 1:1 порт растеризаторов `ili9341` для примитивов и элементов |
| `GuLcdUiText.*` | Порт `DrawChar`/`DrawText`/`_tgui_DrawStringInRect`, кэш раскладки, измерение области |
| `GuDesignUnderlayDraw.*` | Подготовка и вывод подложки «Дизайн» (`AlphaBlend`), фонового изображения экрана (`GuDrawScreenBgImage`) |
| `GuLogicalPixelDraw.*` | Только полупрозрачная (alpha ≈ 30 %) шахматка прозрачности (`GuLogicalFill_TransparencyChecker`) |
| `CMainFrame` (`MainFrm.*`) | Главное окно, меню, акселераторы, MRU, сохранение/восстановление layout (окно и панели инструментов), пять фиксированных панелей `CToolBar` и их раскладка (`LayoutToolBars`), команды импорта/экспорта, `PreTranslateMessage` |
| `Cgui_constructApp` (`gui_construct.cpp`) | Точка входа, профиль, восстановление layout до `ShowWindow`, запуск/останов журнала |
| Диалоги (`view/Gu*Dlg.*`) | Выбор цвета, размер сетки, подтверждения удаления (`GuConfirmDeleteScreen/Element`/примитива) |

### Экспорт (`export/`)

`GuExport*` реализуют preflight, генерацию файлов, манифест и запись; состав
файлов и правила — в [plan_export.md](plan_export.md).

## Проект в памяти

```
GuProject
├─ displayWidth / displayHeight (одно разрешение на проект)
├─ gridSize / gridSnap / gridVisible
├─ m_tguiConfig (TG_CONFIG: scr*, btn*, mb_*)
├─ m_screens: vector<GuScreen>
│   ├─ m_name, стиль (backcolor, textcolor, font, bgImageIndex)
│   ├─ funcs (callPaint/callProcess + custom-имена), prevscreen
│   ├─ подложка «Дизайн» (underlayIndex, transparency, disabled)
│   ├─ m_elements[] + m_elementDesign[] (previewState, locked)
│   └─ m_primitives[] (порядок = порядок перекрытия)
├─ m_activeScreenIndex, активный слой (инструмент, не в файле)
├─ выделение GuSelection (вид + индекс: None/Config/Element/Primitive)
├─ m_resources (FONT / IMAGE / UNDERLAY + ревизия)
├─ m_elementClipboard (снимок элемента + состояние отображения), m_styleClipboard
├─ m_path, m_modified, счётчики предупреждений загрузки/сохранения
├─ m_lastFolders[GuProjectFolder_Count] — стартовые папки диалогов (.guip v22)
```

- **Координаты элемента:** в редакторе X/Y левого верхнего угла + ширина/высота;
  область текста — смещения X/Y от угла + ширина/высота. В `.guip` пишется
  абсолютный `textposition`, конверсия — при load/save. Флаг «Весь элемент»
  (`textFullElement`) синхронизирует область с элементом при `SetPosition`.
- **Геометрия примитива:** четыре `INT16` + `radius`, смысл по виду (см.
  [guip_format.md](guip_format.md)); `GetBoundsRect()` — производный. У вида
  «Изображение» (v21) хранится `imageIndex` таблицы `IMAGE`, а ширина/высота
  геометрии синхронизируются с пиксельным размером ресурса
  (`GuProject::GetImagePixelSize`/`SyncImagePrimitiveGeometry`) при загрузке,
  выборе картинки и замене ресурса; менять размер пользователю нельзя.
- **Режим «Дизайн»:** `previewState` (состояние отображения: предпросмотр на
  холсте и начальные `options.active/pressed/disabled` в export) и `locked`
  хранятся параллельно элементам (`GuScreen::GetElementDesignData`);
  «Зафиксирован» запрещает move/resize, правку свойств (кроме «Дизайн») и
  удаление.
- **Связи экранов:** `prevscreen` у экрана и `childscreen` у элемента — имена
  экранов проекта (не индексы). При переименовании `SetScreenName` ссылки
  обновляются; при удалении экрана `DeleteScreen` → `ClearScreenReferences`
  обнуляет ссылки на него, число зависимых объектов — `CountScreenReferences`.
- **Буферы:** `m_elementClipboard` и `m_styleClipboard` — сессионные, в `.guip`
  не пишутся; сбрасываются в `SetDefaults` (новый документ и загрузка проекта).
  Буфер элемента не копирует «Зафиксирован» и колбэки `funcs.*`; буфер стиля —
  только визуальные поля и флаг «Весь элемент». Для слоя «Фон» есть отдельные
  общие на проект `m_primitiveClipboard` (снимок `GuPrimitive` целиком) и
  `m_primitiveStyleClipboard` (`GuPrimitiveStyle` — только визуальный стиль вида,
  переносится только на примитив того же вида; у `Image` стиля нет).

## Инварианты модели (обязательные)

1. **Отрисовка и hit-test только читают модель.** В `WM_PAINT`, расчёте
   координат, измерении текста и hit-test используются **константные** аксессоры
   (`GuProject::GetActiveScreen() const` и т. п.). Неконстантный
   `GetActiveScreen()` вызывает `EnsureDefaultScreen()` и создал бы экран прямо в
   отрисовке. Создание/починка инвариантов — только в командах.
2. **Безопасные индексы:** `GuScreen::GetElementDesignData` при индексе вне
   диапазона возвращает дефолтную «пустышку», не выходя за вектор;
   `EnsureDesignSizeSync` самовосстанавливается (`resize`).
3. **Активный экран всегда валиден:** `EnsureDefaultScreen()` гарантирует хотя
   бы один экран; `AssignScreens` проверяет/клампит активный индекс.
4. **Экран и элемент имеют валидные имена-идентификаторы C** (уникальные:
   экраны — среди экранов, элементы — по всему проекту без учёта регистра; при
   загрузке старых `.guip` дубликаты имён элементов переименовываются суффиксом
   `_1`, `_2`, …); `prevscreen`/`childscreen` указывают на существующие экраны
   или пусты. id экрана/элемента вычисляются по порядку модели
   (`GuProject::GetScreenId`/`GetElementId`) и в `.guip` не хранятся.
5. **Ссылки-ресурсы:** индексы шрифта — `0xFF` или `< GetFontCount()`; индексы
   изображений/подложек — `0xFFFF` или `< count`; после удаления ресурса все
   ссылки ремапятся/обнуляются одной операцией модели (включая `imageIndex`
   примитивов «Изображение»: он входит в `CountImageReferences`, `DeleteImage`
   и синхронизацию размеров при замене картинки).
6. **Примитивы валидны:** каждый примитив удовлетворяет `GuPrimitiveValidateAndClamp`
   (полный перечень — [rendering.md](rendering.md)); при загрузке непригодные
   записи отбрасываются.
7. **Инвариант фона/декора:** если у экрана есть примитивы фона или
   фон-картинка (`GuScreen::RequiresGeneratedPaint()`), его
   `funcs._callpaint = Custom` с именем `_tgui_<Screen>ScreenPaint`; удаление
   последнего примитива и снятие фон-картинки возвращают «По умолчанию».
   Поддерживается `GuScreen::SyncDecorPaintInvariant()` из
   add/insert/remove/clear примитивов, `SetBgImageIndex`, `SetName` и после
   чтения тела экрана в `GuipFile.cpp`; первое добавление примитива в экран с
   пользовательской отрисовкой требует подтверждения в дереве.
8. **Текст/цвета/геометрия элемента:** цвета RGB565; `border_width` —
   внутрь `position`; `radius ≤ min(w,h)/2` (иначе кламп при валидации);
   текстовые области нормализованы и следуют за элементом при «Весь элемент».
9. **Шрифт `0xFF`** — допустимое «не задан» в модели; до generated не доходит
   (resolve с предупреждением при экспорте).
10. **Заморозка и транзакции:** правки модели идут через команды проекта,
    которые выставляют `SetModified`/пересчёт, а не через побочные эффекты
    отрисовки или property grid.

## Управление состоянием проекта

- **`SetModified(TRUE)`** вызывают команды изменения модели (добавление,
  удаление, правка свойств, drag/resize после порога, ремап ресурсов,
  исправление имён при загрузке). Заголовок окна и индикация изменений следуют
  за `m_modified`; сохранение сбрасывает флаг.
- **Активный слой** — инструмент приложения, не данные проекта: профиль
  `Settings\ActiveCanvasLayer` (0 — элементы, 1 — фон), в `.guip` не пишется.
  `GuProject::SetActiveLayer` снимает выделение.
- **Выделение** — `GuSelection` (вид + primary-индекс), обёртки
  `GetSelectedElementIndex()` / `IsProjectConfigSelected()`; после удаления
  выделенного объекта — `GuSelection_None`. Для элементов слоя «Элементы»
  поддерживается множественное выделение: `m_selectedElements` (отсортированные
  индексы активного экрана) + primary-индекс (`m_selectionIndex` всегда входит в
  набор). Инвариант: `kind == Element` → набор непуст и содержит primary;
  иначе набор пуст. Набор пересчитывается при удалении/перестановке элементов и
  очищается при смене экрана/слоя/загрузке; `ToggleElementSelection` — Ctrl+клик
  (добавить/убрать), `DeleteSelectedElements` — групповое удаление (любой
  зафиксированный блокирует), `MoveSelectedElementsToFront/Back` — стабильная
  перестановка группы (через `GuScreen::ReorderElementsStable`), сохраняющая
  взаимный порядок и индексы выделения.
- **Порядок элементов и примитивов** = порядок отрисовки. Операции
  `InsertElementOnScreen`/`DuplicateElement`/`DeleteElement`/`MoveElement`,
  `InsertPrimitive`/`DuplicatePrimitive`/`DeletePrimitive`/`MovePrimitive`.
  `Duplicate*` копирует «Дизайн» и данные, но сбрасывает функции-колбэки
  (`ResetCallbacksToDefaults`) и уникализирует имя.
- **Дефолты новых объектов:** `EnsureDefaultScreen` (первый экран нового
  документа), `InsertScreenAt`, `InsertElementOnScreen` вызывают
  `ApplyTguiConfigToScreen`/`ApplyTguiConfigToElement` после
  `SyncAfterNewPlacement` (который накладывает базовые `ApplyDefault*`). Это
  дефолты **при создании** (аналог `_tgui_*ScreenInit`), а не живые ссылки на
  `TG_CONFIG`. Правка «Настроек GUI» уже созданные объекты не меняет.
- **Отмена/повтор (Undo/Redo)** пока не реализованы (план E7).
- **Сохранение/загрузка:** `SaveToFile` проверяет строки, пишет атомарно через
  `<путь>.tmp` + `MoveFileEx`, обновляет `m_path`, сбрасывает счётчики;
  `LoadFromFile` читает во временный `GuProject`, подменяет текущий только при
  успехе, очищает кэш BMP, снимает выделение, при исправлении имён помечает
  документ изменённым. Оба пути (загрузка и сохранение) выставляют
  `m_lastFolders[GuProjectFolder_OpenProject]` в каталог файла проекта;
  `SetLastFolder` при изменении пути помечает документ изменённым (v22).

## Правила именования объектов

- Политика **`[A-Za-z_][A-Za-z0-9_]*`**, без ключевых слов C/C++
  (`model/GuIdentifier.*`).
- Произвольный ввод пользователя приводится транслитерацией кириллицы и заменой
  недопустимых символов на `_` (`GuIdentifierSanitize`); уникальность — суффикс
  `_1`, `_2`, … (`GuIdentifierMakeUnique`).
- Имена по умолчанию: экраны — `Screen_N`, элементы — `element_N`; перебор идёт
  только до `count + 1` (по принципу Дирихле среди них гарантированно есть
  свободное; перебор элемента не O(n²)).
- Проверка при переименовании — в property grid; при открытии старых `.guip`
  имена исправляются автоматически, ссылки синхронизируются, пользователю
  показывается предупреждение со счётчиком (`ConsumeNameNormalizationWarning`).
- Автоимена «Своих» функций: элемент — `<имя>_<Paint|Process|Press|Longpress>Func`,
  экран — `<имя>_<Paint|Process>Func`; пустое имя заполняется при переключении
  на «Своя» и при загрузке `.guip`, заданное не меняется.
- Имена ресурсов: шрифт — полное имя `LCDUI_FONT font_<name>` из импорта в нижнем
  регистре (префикс `font_` уже входит в имя ресурса и при экспорте повторно не
  добавляется); изображения/подложки — стем файла через `GuIdentifierSanitize`.

## Настройки в профиле приложения (не в `.guip`)

Профиль MFC (`AfxGetApp()->Get/WriteProfile*`), раздел `Settings`:

- `ActiveCanvasLayer` — активный слой холста;
- `Layout\MainFrame` — бинарная структура `MainFrameLayout` (версия 1: флаги
  maximized, нормальные границы из `GetWindowPlacement`); восстановление до
  `ShowWindow`, сохранение в `OnClose`;
- `Layout\ToolBarVersion`, `Layout\ToolBarVisibleMask`,
  `Layout\ToolBarOrder0..4` — видимость и порядок фиксированных панелей
  инструментов (см. [editor_ui.md](editor_ui.md));
- `Layout\ResourcePaneHeight`, ширина дерева (в `DesignHostWnd`),
  `Resources\ActiveTab`;
- MRU последних проектов (`LoadStdProfileSettings(10)`, меню «Файл → Открыть
  последний проект»).

Стартовые папки диалогов (открытие проекта, импорт шрифтов/изображений/подложек,
экспорт) в профиль приложения больше не пишутся: с `.guip` v22 они хранятся в
модели (`GuProject::GetLastFolder`/`SetLastFolder`, абсолютные пути) и
сериализуются в файл проекта.

Окно по умолчанию открывается по ресурсу `IDR_MAINFRAME`, если запись профиля
непригодна (версия, границы меньше 640×480, вывернуты, не пересекаются ни с
одним монитором).

## Взаимодействие модели и интерфейса

- Изменения модели инициируются UI-командами, после чего панели/холст
  обновляются точечно: `RefreshAfterSelectionChange` (полный кадр, панель
  свойств, статусбар, заголовок), `NotifyElementGeometryChanged`,
  `InvalidateElementVisualChange`, `OnElementOrderChanged` (перестройка ветки
  дерева), `NotifyElementAdded`.
- Дерево — инкрементальное: без `DeleteAllItems` при выборе и правках;
  `RebuildFromProject` — только новый документ/загрузка `.guip`.
- Панель свойств перестраивается по выделению (`Rebuild*` для элемента,
  примитива по виду, экрана, корня «Настройки GUI»); при фиксации элемента
  правки свойств запрещены.
- Холст после частичных инвалидаций опирается на `CollectElementVisualRects` /
  `CollectPrimitiveVisualRects` (см. [rendering.md](rendering.md)).
- Отрисовка не читает диск: все растры шрифтов, изображений и подложек берутся
  из таблиц проекта.
- Дочерние окна/панели при необходимости определяются через
  `DYNAMIC_DOWNCAST`, а не `static_cast`.

## Диагностика

- `GuFileTrace` (`model/GuFileTrace.cpp`, включается `GU_FILE_TRACE=1` в
  `GuFileTrace.h`; в Release по умолчанию выключен): файл
  `<каталог exe>\gui_construct_trace.log`, **UTF-8 с BOM**, бинарный режим,
  строки пишутся через `WideCharToMultiByte(CP_UTF8)`.
  - **Почему не `CStdioFile::WriteString`:** в Unicode-сборке MFC использует
    `fputws` в ANSI-поток, и первая кириллица обрывала строку (остаток молча
    терялся).
  - **Почему нет `CFile::Flush()` на строку:** это `FlushFileBuffers`,
    синхронный сброс на носитель (десятки мс, на загруженном диске — секунды);
    вызов на каждую строку вешал открытие проекта на 2+ секунды. `CFile` не
    буферизован — `Write` сразу отдаёт байты кэшу ОС, строка видна в файле
    немедленно. `Close()` в конце сам сбрасывает кэш.
  - Метки: `[project]`, `[import]`, `[parser]`, `[draw]` — выбранные файлы
    импорта и итог, разбор исходников шрифтов, причина GDI-fallback, отказы
    валидации.
  - Smoke-тест парсера (`GuFileTraceFontParserSmokeTest`) выполняется только
    при `GU_FONT_PARSER_SMOKE_TEST=1` и использует жёстко заданный путь к
    `fnt14.cpp`; в обычном запуске он не выполняется (отладочная утилита, не
    часть рабочего цикла).
- `GuProject::GetLastSaveError()` / `ReportSaveFailure` показывают конкретное
  поле и путь объекта при невыполнимом сохранении.
