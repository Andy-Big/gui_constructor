# Открытые ошибки, технический долг и отложенные улучшения

Актуальный перечень открытых пунктов аудита `gui_construct`, рисков и отложенных
улучшений. Закрытые пункты удаляются из активного списка; их суть, если нужна для
понимания текущих решений, перенесена в профильную документацию
([docs/guip_format.md](docs/guip_format.md), [docs/resources.md](docs/resources.md),
[docs/rendering.md](docs/rendering.md), [docs/editor_ui.md](docs/editor_ui.md),
[docs/architecture.md](docs/architecture.md), [docs/plan_export.md](docs/plan_export.md)).

Закрыты и удалены из активного списка (перенесено в документацию):
**P0.3** (безопасная загрузка во временный `GuProject` —
[docs/guip_format.md](docs/guip_format.md)), **P1.5** (каталог шрифтов удалён в
E4.5 — [docs/resources.md](docs/resources.md)), **P2.9** (клиппинг заливки
закрыт `GuLogicalSurface`; остаток — P2.21), **перф. 2.3** (кэш BMP по индексу +
ревизии, без файловых путей — [docs/resources.md](docs/resources.md)), риски
**4.1, 4.2, 4.4** (решены в v17/E4.5–E5). Риск **4.3** (идентификаторы
generated) закрыт частично — открытая проверка производных имён осталась в
п. 7 раздела «4. Риски на будущее (E6–E7)». **P1.6** не удалён: закрыт частично
(см. одноимённый пункт ниже). `ID_EDIT_CUT/COPY/PASTE` реализованы; открытым
остаётся только Undo (P3.22, E7).

Стек: MFC, VS 2012, v110, x64. Не исправлять пункты без отдельного запроса.

---

## Актуальные ошибки и UX-пункты

### P1.6. Проверка объёма `data[]` шрифта (частично закрыто)

**Где:** `model/GuLcdUiFont.cpp` (`GuLcdUiFontBitmap::Assign`, `GetCharData`),
`model/GuLcdUiFontParser.cpp` (`ExpectedDataBytes`), `model/GuipFile.cpp`
(`ReadFontSection`), `view/GuLcdUiText.cpp` (`DrawGlyph`),
`export/GuExportFonts.cpp`, `export/GuExport.cpp` (`BuildFontTable`).

**Что уже сделано:**

- при импорте `GuLcdUiFontParserLoadFile` считает
  `ExpectedDataBytes = Σ ceil((w_i & 0x7FFF) * height / 8)` (синонимы `0x8000`
  байтов не занимают) и отвергает исходник, если `data.size() < expectedBytes`,
  до вызова `Assign`;
- `GetCharData` проверяет, что глиф целиком помещается в `m_data`
  (`offset + ceil((w & 0x7FFF) * height / 8) > m_data.size()` → `NULL`), а
  `DrawGlyph` при `NULL` пропускает глиф. Чтения за границей `data[]` в
  отрисовке редактора нет — именно это, а не переход на встроенные ресурсы,
  закрывает исходную проблему чтения за концом вектора.

**Что осталось (сверено с кодом):**

- `GuLcdUiFontBitmap::Assign` не проверяет `data.size()` против потребности
  таблицы ширин и возвращает `TRUE` для короткого массива (исходное
  предлагаемое исправление P1.6 требовало проверки именно в `Assign`);
- при загрузке `.guip` (`ReadFontSection`) `ExpectedDataBytes` не вызывается:
  повреждённый или отредактированный вручную файл с коротким `data[]` будет
  принят (редактор безопасно пропустит отсутствующие глифы через `GetCharData`,
  но см. следующий пункт);
- preflight экспорта (`BuildFontTable`) и `GuExportFonts.cpp` проверяют только
  `width.size() == symCount`; короткий `data[]` выгрузится в `<name>_data[]`, и
  на МК чтение глифа может выйти за пределы массива.

**Предлагаемое исправление:** проверять `data.size() >= ExpectedDataBytes` в
`Assign` (с диагностикой через `GuFileTrace`) и/или в `ReadFontSection` и
preflight экспорта.

**Затрагивает:** `model/GuLcdUiFont.cpp`, `model/GuipFile.cpp`,
`export/GuExport.cpp`, `export/GuExportFonts.cpp`.
**Связано:** [docs/resources.md](docs/resources.md),
[docs/guip_format.md](docs/guip_format.md), [docs/plan_export.md](docs/plan_export.md).

### P1.7. Валидация счётчиков `.guip` (частично закрыто)

**Где:** `model/GuipFile.cpp` (`GuipLoadFile`, `ReadResourceBlob`,
`ReadFontSection`, `ReadImageSection`).

**Что уже сделано (v17):**

- длина блоба ресурса проверяется по остатку файла и пределу 512 МБ **до**
  выделения памяти (`ReadResourceBlob`);
- число шрифтов ≤ 255, число изображений/подложек ≤ 65534 (`count < 0xFFFF`;
  импорт допускает до 65535 — см. P2.23); имена нормализуются;
- при нехватке данных чтение возвращает FALSE (безопасная загрузка во временный
  объект не трогает открытый документ).

**Что осталось:** `screenCount` и `elemCount` (а также `primitiveCount`) берутся
из файла и не сверяются с остатком файла/минимальным размером записи до цикла
чтения. Подделанный `.guip` с огромным `screenCount` всё ещё может привести к
неконтролируемому `reserve`/`vector` (исключение `std::bad_alloc`) до возврата
FALSE. Нужны жёсткие лимиты (например, `screenCount <= 10000`,
`elemCount <= 100000`) и проверка «на запись нужно минимум N байт» по длине файла
до аллокации. **Требуется отдельная проверка фактического поведения.**

**Затрагивает:** `model/GuipFile.cpp`. **Связано:** [docs/guip_format.md](docs/guip_format.md).

### P1.8. Числовые поля свойств без диапазонов

**Где:** `view/GuPropertiesPane.cpp` (`ApplyPropertyChange`: `PropButtonId`,
`PropGroupId`, геометрия/граница), `model/GuElement.cpp` (`SetX/SetY/SetWidth/SetHeight`).

**Что не так:** значения приводятся без проверок диапазона и возврата фактически
применённого значения:

| Поле | Эффект |
|------|--------|
| `button_id` → `(UINT8)` | 300 → 44 |
| `group_id` → `(INT8)` | 200 → −56 |
| `corner_radius`, `border_width` → `(UINT16)` | 65536 → 0 (частично ограничивается валидацией?) |
| текст X/Y/W/H (`SetTextX/Y/W/H`) | любые int, в т.ч. отрицательные смещения |
| `SetWidth`/`SetHeight` | `left + width - 1 > 32767` → переполнение `INT16` |
| `SetX`/`SetY` | нет верхней границы |

Для примитивов нормализация и откат невалидной правки уже есть
(`GuPrimitiveValidateAndClamp` + копия «до изменения»); для элементов единого
такого механизма нет.

**Предлагаемое исправление:** проверки диапазонов в модели или валидаторе view и
возврат в property grid фактически применённого значения (как для имени).

**Затрагивает:** `view/GuPropertiesPane.cpp`, `model/GuElement.cpp`.

### P2.11. `dirty`-флаг ставится непоследовательно (частично закрыто)

**Где:** `model/GuProject.cpp`, `MainFrm.cpp`.

**Что осталось:** `SetDisplaySize`, `SetGridSize`, `SetGridSnapEnabled`,
`SetGridVisible`, а также инлайновые сеттеры экрана (`SetBackColor`/`SetFont`/
`SetBgImageIndex` и др.) не вызывают `SetModified` — это компенсируют только
обработчики `MainFrm`/панели свойств. Любой новый вызов (импорт, будущий undo)
может забыть флаг. Пункт про `ReloadFontCatalogFromDisk` и `SetFontsCatalogPath`
снят вместе с внешним каталогом шрифтов (E4.5).

**Предлагаемое исправление:** сделать `SetModified` частью мутаторов модели либо
ввести режим `m_loading` и централизованный `Touch()`.

**Затрагивает:** `model/GuProject.cpp`, `model/GuScreen.cpp`, `MainFrm.cpp`.

### P2.15. «Добавить элемент» из команды меню берёт позицию курсора (частично закрыто)

**Где:** `ChildView.cpp` (`OnProjectAddElement` — `GetCursorPos`),
`ShowCanvasScreenContextMenu` / `AddNewElementAt`.

**Что уже сделано:** контекстное меню холста передаёт точку правого клика в
`AddNewElementAt` (вне дисплея — центр); `AddNewElementAt` — общий путь.

**Что осталось:** `OnProjectAddElement` (пункт меню «Проект → Добавить элемент» и
акселератор `Insert`) по-прежнему вызывает `GetCursorPos`/`ScreenToClient`: при
вызове из меню курсор стоит над пунктом меню (элемент может создаться под меню
или в центре). Нужно использовать последнюю позицию курсора на холсте
(`m_canvasCursorX/Y`) или центр видимой области.

**Затрагивает:** `ChildView.cpp`.

### P2.19. Превью не умеет 3/4-байтные UTF-8

**Где:** `view/GuLcdUiText.cpp` (`Utf8ToAnsiChar`, `DecodeTextToAnsiCodes` —
кэш ANSI-кодов, `GetTextWidth`).

**Что не так:** декодируются только 1- и 2-байтные последовательности, при
любом старшем бите курсор шагает на 2 байта. Символы U+2000… (тире «—», «№»,
«€», эмодзи) дают мусор и сдвиг строки. На МК логика та же (паритет сохраняется),
но редактору желательно предупреждать о неподдерживаемых символах или
фильтровать ввод.

**Предлагаемое исправление:** при 3/4-байтной последовательности — заменять на
placehold-глиф (`?`) и предупреждать в статусбаре/свойствах.

**Затрагивает:** `view/GuLcdUiText.cpp`, возможно `view/GuPropertiesPane.cpp`.
**Связано:** [docs/rendering.md](docs/rendering.md).

### P2.21. Отрицательные координаты текста: сенсор «не задано» и `uint16` без проверки (прошивка)

**Где:** `D:\Projects\laser_z\PRG\laser_z_v1\src\tft\ili9341.cpp` — `DrawText`,
`DrawChar`, `SetWindow`; `tgui_defaultfuncs.cpp` (`_tgui_DrawStringInRect`);
редактор — `view/GuLcdUiText.cpp` (`EmitGlyph`, `DrawGlyph`, `ComputeTextOrigin`).

**Что не так (в прошивке — источник паритета для превью):**

1. Отрицательный `x1` в `DrawText` означает «не задано» (`if (x1 < 0) x1 =
   cursor_x;`), а не «прижать к краю». При `tx < 0` (например, `HTA_CENTER` при
   строке шире области) строка рисуется от глобального `cursor_x`.
2. `DrawChar` не отсекает отрицательный `x`: `if (x >= 0) cursor_x = x;`,
   отрицательный `int16_t` расширяется при сравнении с `uint16_t` и проходит
   проверку.
3. `SetWindow` принимает `uint16_t` без валидации диапазона: `-65` уходит в
   контроллер как `0xFFBF` — невалидный адрес; глиф не виден/мусор, возможны
   «залипание» `cursor_x`, каскад сдвигов и порча окна при
   `LCDUI_TEXT_TRANSBACK`.

В редакторе глиф отсекается краем дисплея — принято сознательно. Остаток по
клиппингу заливки закрыт рендером 2.1 (`GuLogicalSurface`).

**Предлагаемое исправление (прошивка, требует отдельного решения):**

1. разделить «не задано» и «отрицательное» (явный сенсор `LCDUI_TEXT_USE_CURSOR`
   или `INT16_MIN`), отрицательные координаты трактовать как отсечение;
2. в `DrawChar`/`DrawCharUTF` отсекать глиф по краю (рисовать столбцы
   `0..cw-1+x`, полностью отрицательный — `return`);
3. валидировать диапазон в `SetWindow` (или `int16_t` с проверкой границ);
4. в редакторе повторять выбранное поведение 1:1 и предупреждать в статусбаре,
   когда `tx < 0` (сейчас это тихая ситуация).

**Почему отложено:** правка меняет поведение на железе laser_z; сначала нужно
зафиксировать эталон на МК. **Связано:** [docs/rendering.md](docs/rendering.md),
[docs/tgui_contract.md](docs/tgui_contract.md).

### P2.22. Экспорт шрифтов: повторный префикс `font_` в имени структуры

**Где:** `gui_construct/export/GuExportFonts.cpp` (`WriteOneFont`, `WriteFonts`),
`gui_construct/export/GuExport.cpp` (`BuildFontTable`).

**Что не так:** имя ресурса шрифта уже включает префикс `font_` (`font_fnt14`).
Генератор печатает структуру, `extern` и возврат в `_GetFontByID` как `font_%s`
от `m_name`, получая `LCDUI_FONT font_font_fnt14` (файл при этом
`fonts/font_fnt14.cpp`, массивы `font_fnt14_width[]`/`font_fnt14_data[]`, макрос
`GUIFNT_FONT_FNT14`). Подтверждается
`EXAMPLE_PROJECT/src_export/fonts/`. Правило в документации — имя ресурса без
повторного `font_`; расхождение требует исправления генератора (убрать
добавление `font_` в этих трёх местах).

**Затрагивает:** `export/GuExportFonts.cpp`, `export/GuExport.cpp`.
**Связано:** [docs/plan_export.md](docs/plan_export.md),
[docs/resources.md](docs/resources.md), [docs/guip_format.md](docs/guip_format.md).

### P2.23. Лимиты ресурсов: сохранённый проект может превышать ограничения загрузчика

**Где:** `model/GuResourceImport.cpp` (`kMaxImageFileBytes`), `model/GuipFile.cpp`
(`PutImageSection`, `ReadResourceBlob`, `ReadImageSection`), `model/GuProject.cpp`
(`ImportImage`, `ImportUnderlay`), [docs/resources.md](docs/resources.md).

**Что не так (сверено с кодом):**

- импорт изображения/подложки допускает файл до 4 ГиБ−1 (`kMaxImageFileBytes` —
  предел поля `UINT32 byteLength`), сохранение записывает блоб без проверки
  512 МиБ, а загрузчик отвергает блоб > 512 МиБ (`ReadResourceBlob`,
  `kMaxBlobBytes`) — сохранённый `.guip` с таким ресурсом обратно не открывается;
- импорт допускает 65535-ю запись `IMAGE`/`UNDERLAY` (перед добавлением
  проверяется `GetImageCount() >= 0xFFFF`), тогда как `PutImageSection` и
  `ReadImageSection` отвергают `total/count >= 0xFFFF`, т.е. сохранить и
  загрузить можно не более 65534 записей — проект с 65535 записями не сохранится.

**Предлагаемое исправление:** согласовать пределы импорта, сохранения и
загрузки (например, для размера — ограничить импорт 512 МиБ либо ослабить предел
загрузчика; для количества — не допускать добавление сверх 65534 записей либо
разрешить в файле 65535 записей, т.к. индекс `0xFFFF` зарезервирован). Выбор
варианта — за пользователем; до исправления фактические ограничения описаны в
[docs/resources.md](docs/resources.md).

**Затрагивает:** `model/GuResourceImport.cpp`, `model/GuipFile.cpp`,
`model/GuProject.cpp`.
**Связано:** [docs/resources.md](docs/resources.md),
[docs/guip_format.md](docs/guip_format.md).

### P3.22. Мёртвый код и поля

**Где:** `model/GuTypes.h/.cpp`, `ChildView.h`, `model/GuRgb565.cpp`, `Resource.h`.

**Что не так (после E4.5/E5 часть устарела):**

- `GuRect::IsEmpty()` не используется и семантически неверна для inclusive-
  геометрии: для 1-px элемента `right == left` → `TRUE`. Удалить или
  переименовать в `HasNegativeArea()` с формулой `right < left`.
- `GuRectSnapToGrid` не вызывается; при вырождении даёт ширину `gridStep + 1`.
- `CChildView::m_hCursorArrow` (`ChildView.h`) загружается и нигде не используется.
- `resource.h`: `ID_VIEW_PROPERTIES_PANE` не используется.
- `ID_EDIT_UNDO` (стандартный id MFC) есть в меню «Правка» и акселераторе Ctrl+Z,
  но обработчика нет — Ctrl+Z молча ничего не делает; до E7 убрать или
  задизейблить. `ID_EDIT_CUT/COPY/PASTE` (`ChildView`) уже реализованы.
- `GuFontCatalogEntry::m_activeInHeader` и `model/GuFontCatalog.h` удалены в E4.5.

**Затрагивает:** перечисленные файлы.

### Перф. 2.7. Дерево проекта: O(n²) переиндексация

**Где:** `view/GuProjectTreeCtrl.cpp` (`RebuildFromProject`,
`ReindexScreenBranchesFrom`, линейный поиск `HTREEITEM`, рекурсивный
`FindTreeItemByPackedData`, автоскролл drag по строкам).

**Что не так:** `RebuildFromProject` вызывает `OnScreenAdded(si)` для каждого
экрана, а тот — `ReindexScreenBranchesFrom` по всем экранам ниже (O(S² + S·E)
`SetItemData`); поиск узлов дерева линейный/рекурсивный на синхронизациях
выделения; автоскролл при drag — по одной строке на `WM_MOUSEMOVE`. На текущих
масштабах терпимо, при 50+ экранах заметно.

**Предлагаемое исправление:** индекс `HTREEITEM` по `(screen, element)`;
переиндексировать только затронутые узлы; автоскролл таймером.

**Затрагивает:** `view/GuProjectTreeCtrl.*`.

### Перф. 2.8. Обновление статусбара и заголовка (частично закрыто)

**Что уже сделано:** `UpdateWindowTitle` в drag/resize/nudge вызывается только
при первом изменении документа (появлении «*»), а не на каждое движение (см.
комментарии в `ChildView::UpdateDrag`/`UpdatePrimitiveDrag`).

**Что осталось:** `RefreshDesignStatusBar` вызывается на каждое `WM_MOUSEMOVE`
(пересчёт `CString` и `SetPaneText`). Нужен троттлинг — обновлять только при
изменении координат/выделения.

**Затрагивает:** `ChildView.cpp`, `MainFrm.cpp`.

---

# 3. Структура кода и декомпозиция

**Сильные стороны:** чёткое разделение `model/` и `view/`; подробные русские
комментарии (назначение, параметры, возврат, блоки); единый стиль; инкрементальные
обновления дерева; встроенные ресурсы вместо внешних путей; аккуратный парсер
шрифтов с диагностикой. Ниже — сохраняющиеся архитектурные замечания.

1. **Нет документа/сессии.** `GuProject` — глобальный синглтон
   (`model/GuProject.cpp`), `CDocument` не используется (SDI без документа).
   Отсюда сложность Undo/снимков и будущего multi-документа. Для E7 понадобится
   объект-документ со стеком снимков `GuProject` (он копируемый). Безопасная
   загрузка (P0.3) уже реализована без документа.
2. **Логика «грязного» состояния размазана по view** — см. P2.11.
3. **Огромный `switch` в `CGuPropertiesPane::ApplyPropertyChange`** (~50 case'ов)
   смешивает разбор значений, валидацию, запись в модель, `SetModified` и
   пересинхронизацию UI. Трудно расширять (E6 добавит картинки/cimg); ветки
   `PropBgPaint`/`PropAlignH` парсят локализованные подписи (`"Fill"`, `"Center"`),
   поэтому смена подписи ломает применение. Рекомендация: таблица «id → setter»
   или маленькие обработчики; хранить индекс enum, а не текст.
4. **Параллельные векторы `m_elements` / `m_elementDesign`.** Инвариант держится
   только на `ASSERT`; забытый design-вектор даёт тихий OOB в Release. Лучше
   `struct GuScreenItem { GuElement elem; GuElementDesignData design; }` и один
   вектор.
5. **Смешение ответственности model/view.** `model/GuProject.cpp` знает про
   `GuElementBgBmpCache::ClearCache()` (кэш отрисовки); `ChildView` знает про
   `MainFrm`/`DesignHostWnd` (обратные вызовы через `DYNAMIC_DOWNCAST`). Ввести
   интерфейс `IGuEditorHost`/сигналы.
6. **Нет выделенного слоя рендеринга.** Логический растр (`GuLogicalSurface`)
   уже сделан (2.1), но отрисовка встроена в `ChildView` (`DrawElements`/
   `FlushLogicalSurface`) и не имеет интерфейса. Выделение `GuCanvasRenderer` с
   `IGuRenderTarget` даст готовую точку для E6 (превью BMP→cimg, миниатюры).
   Текущая реализация отрисовки описана в [docs/rendering.md](docs/rendering.md).
7. **`GuRect::Width()/Height()` возвращают разницу границ, а
   `GuElement::GetWidth()` — количество пикселей.** Разные величины с похожими
   именами; рядом используются `rc.Width() + 1` и `GetWidth()`. Переименовать
   `GuRect::Width()` → `SpanX()`/`RightMinusLeft()` или жёстко задокументировать.
8. **Смешение UTF-16 и UTF-8 в именах.** `GuElement::SetTextUtf8(const CString&)`
   фактически хранит UTF-16 (комментарий поясняет, но имя вводит в заблуждение).
   Переименовать в `SetText`/`GetTextWide`, конвертировать явно на границах
   файла/export.
9. **Строки UI разбросаны.** Часть — `GuPropertyUiStrings` (правильно), часть —
   литералы в `ChildView`/`GuProjectTreeCtrl` (контекстное меню), `MainFrm`,
   `GuPropertiesPane` (`"X"`, `"Y"`, `"None"`, `"Screen"`, `"Fill"`, `"Image"`,
   `"Left"`, `"Center"`). Контекстное меню не покрыто `GuPropUiStr()`, а
   `"Fill"`/`"Center"` используются как «протокол» применения свойства (п. 3).
10. **`GuProjectTreeCtrl` — 970+ строк с 6+ ответственностями** (иерархия,
    drag-and-drop с линией вставки, контекстное меню, команды модели, клавиатура,
    синхронизация). Вынести `GuTreeDragController`, `GuTreeContextMenu`; операции
    модели оставить в `GuProject`.
11. **Ошибки модели не сообщаются пользователю.** Часть `Set*` возвращает `BOOL`,
    но UI либо игнорирует, либо показывает общий «не удалось». Для сохранения и
    импорта уже есть `GetLastSaveError`/сводный отчёт; для остальных правок нужен
    единый механизм (`GuError`).
12. **Нет автотестов.** Есть ad-hoc `scripts/*.cpp` (`path_test`,
    `font_catalog_test` — проверить актуальность после E4.5) и `.exe` в дереве.
    Для формата `.guip` (v1…v21) нужен тест round-trip на фикстурах: загрузка →
    сохранение → повторная загрузка → сравнение полей. `scripts/ensure_utf8_bom.py`
    есть. **Требуется дополнительная проверка** состояния фикстур после v21.
13. **Кодировка.** Проверка BOM: 4 файла с кириллицей без UTF-8 BOM —
    `model/GuElementBgBmp.cpp`, `model/GuElementBgBmp.h`,
    `view/GuLogicalPixelDraw.cpp`, `view/GuLogicalPixelDraw.h` (кириллица только в
    комментариях; правило AGENTS.md требует BOM). `gui_construct.rc` — CP1251 (как
    требуется), `res/gui_construct.rc2` — без BOM, тоже ок. **Статус требует
    перепроверки** по текущему дереву.
14. **Репозиторий.** В git отслеживаются бинарники/артефакты: `.obj`, `.exe`
    (`GuLcdUiFontParser.exe`, `scripts/font_catalog_test.exe`, `scripts/path_test.exe`),
    `t1…t6.guip` в корне. `.gitignore` не игнорирует `*.exe` вне `bin/`.
    Удалить лишнее из индекса, добавить правила, перенести `t*.guip` в
    `tests/fixtures/` с осмысленными именами.
15. **Сборка/качество.** `/W3`, без `/WX` и статического анализа;
    `LanguageStandard` в проекте не задан (для v110 дефолт; при переносе
    тулчейна поведение изменится). `/W4` для формата/парсеров дал бы часть
    предупреждений.
16. **DPI.** Приложение не DPI-aware (нет манифеста/`SetProcessDpiAwareness`); на
    масштабировании 125–200 % окно растягивается DWM и холст размывается.
    Масштаб канвы намеренно 1:1 (100 % zoom = 1 логический пиксель дисплея на 1
    физический пиксель монитора при любом DPI; DPI масштабирует только хром).
    При включении per-monitor v2 потребуется манифест
    `<dpiAwareness>PerMonitorV2</dpiAwareness>`, обработчик `WM_DPICHANGED`,
    пересоздание буфера кадра и `GuBuildPixelMap`, пересчёт размеров шрифтов UI.
17. **Длинные пути.** Везде `MAX_PATH` (`model/GuProjectPath.cpp`, `PathCombine`,
    `GetFullPathName`, `CFileFind`). Каталог > 260 символов молча даёт
    неразрешённые пути (`GuPathNormalizeGuipFilePath` вернёт FALSE → `m_path =
    path` как есть). Для Windows 10 перейти на `\\?\`-префикс или обёртки вроде
    `std::filesystem`.

---

# 4. Риски на будущее (E6–E7)

1. **E6: встроенный cimg-энкодер.** Каталога `export/cimg/` пока нет. При порте
   сразу договориться о входе — **байты ресурса `IMAGE` из таблицы проекта**
   (v17; декодер GDI+ уже есть) либо уже декодированный `GuElementBgBmp` в
   RGB565 — и о тестовом сравнении с эталонным `bmp2cimg` на наборе файлов.
   **Способ интеграции cimg с tgui не выбран** (см. [docs/plan_export.md](docs/plan_export.md)).
2. **E6: вывод картинок в generated.** `bgimagename_*` — `char*` без размера,
   `_tgui_DrawCimg` требует `image_size`, ветки `BGP_IMAGE`/фон-картинки в эталоне
   закомментированы. До решения — `NULL`/`BGP_FILL` + предупреждение.
3. **E7: Undo.** Меню «Правка» содержит Undo без обработчика; пользователи будут
   нажимать Ctrl+Z впустую. Либо убрать пункт до реализации, либо сделать
   минимальный undo-стек снимков `GuProject` на move/resize/property/insert/delete.
4. **Сохранение/открытие и резервные копии.** Безопасная загрузка (P0.3) и
   запись в MRU только после успешного открытия уже реализованы; остаётся
   «горячее» резервное копирование (`*.guip.bak`) перед перезаписью файла.
5. **Ошибки парсеров и `.guip` — только в лог.** Сводный отчёт импорта и
   `GetLastSaveError` уже показывают причины пользователю; для чтения `.guip`
   причина по-прежнему не детализируется («не удалось открыть»). Показывать первую
   ошибку с путём и стадией (`[parser] FAIL stage=...` уже формируется).
6. **Дедупликация картинок по содержимому** — сознательно не делается в v17;
   вернуться, если проект заметно вырастет.
7. **E5: резервирование имён generated и ресурсов.** Политика `GuIdentifier`
   введена и preflight проверяет C-идентификаторы, коллизии без учёта регистра и
   зарезервированный префикс пользовательских функций; отдельно проверить, что
   имена экранов/элементов не дают коллизий с производными именами generated
   (`tguiScreen*`, `tguiScr*Buttons`, `TG_BTN_*`, `GUIFNT_*`).**Требуется
   дополнительная проверка** кода preflight.

## Напоминание при возврате

- P1.7/P1.8 — защита от битых файлов и переполнений, можно делать в любой момент.
- P2.11, Undo (E7), P3.22 (мёртвый код) логично делать вместе с появлением
  объекта-документа/снимков состояния.
- Перф. 2.8 (троттлинг статусбара) — самостоятельная правка; 2.7 — вместе с
  рефакторингом дерева (п. 10 раздела 3).
- Структурные пункты раздела 3 — по мере приближения к E6/E7; приоритет:
  документ-объект (п. 1), централизованный `SetModified` (п. 2), `GuScreenItem`
  вместо параллельных векторов (п. 4), рендер-слой `GuCanvasRenderer` (п. 6 —
  естественная точка для E6).
