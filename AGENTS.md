# AGENTS.md — gui_construct

Инструкции для ИИ-агентов и ассистентов, работающих в этом репозитории.

## Документация

| Документ | Назначение |
|----------|------------|
| [docs/plan.md](docs/plan.md) | Техническое задание, контракт с **tgui**, формат `.guip`, дорожная карта **E0–E7**, критерии приёмки |
| [.cursor/rules/gui_construct.mdc](.cursor/rules/gui_construct.mdc) | Краткие правила Cursor (дублируют ключевые ограничения) |
| [.vscode/tasks.json](.vscode/tasks.json) | Сборка MSBuild, `Debug\|x64` |
| [.vscode/launch.json](.vscode/launch.json) | Отладка `cppvsdbg` |
| [.vscode/c_cpp_properties.json](.vscode/c_cpp_properties.json) | IntelliSense MFC / v110 |
| [.vscode/settings.json](.vscode/settings.json) | Кодировка workspace: UTF-8 |

**Эталон GUI на МК (вне этого repo):**

`D:\Projects\laser_z\PRG\laser_z_v1\src\gui` — `tgui.h`, `tgui.cpp`, `tgui_defaultfuncs.*`, `tgui_*screenfuncs.*`.

Контракт структур — **актуальный `tgui.h`**: урезанный `TG_SCREEN` (без шапки/статус-баров), только **`TG_BUTTON`** (без `TG_EXTRABUTTON`), текст элемента — **`char* text`** (UTF-8), не `LNG_STRING_ID`.

**Связанный код на PC (соседний каталог):**

`d:\Projects\bmp2image\bmp2cimg_conversion` — алгоритм BMP → **cimg** (портировать в `export/cimg/` при E6).

---

## О проекте

**gui_construct** — MFC-приложение (SDI) под **Windows**: визуальный конструктор экранов для библиотеки **tgui**; **разрешение дисплея задаётся в проекте** (не фиксировано), цвет **RGB565**. Один язык интерфейса, строки **UTF-8** (на МК тоже UTF-8). Проект пользователя — один файл **`.guip`** (бинарный, BMP внутри). **Export** выдаёт `tgui_generated_*` и **cimg**.

---

## Стек (не менять без явного запроса пользователя)

- **Visual Studio 2012**, toolset **v110**, **MFC** (static), **Unicode**, платформа **x64**
- Установка VS: `D:\Program Files (x86)\Microsoft Visual Studio 11.0`
- Исходники приложения: каталог [`gui_construct/`](gui_construct/)
- Решение: [`gui_construct.sln`](gui_construct.sln)

Не предлагать замену стека (Qt, Electron, LVGL) для хост-редактора.

---

## Правила для агентов

1. **Следовать дорожной карте** в [docs/plan.md §11](docs/plan.md#11-roadmap-e0e7): один запрос — один этап **E*N***, если пользователь не просит иначе.
2. **Минимальный diff**; стиль как в существующих `.cpp/.h` проекта.
3. **Не трогать** ядро **tgui** в прошивке и legacy-блоки `TGUI_Init()` без явного запроса.
4. Generated-код — `tgui_generated_*`, заглушки `tgui_<screen>funcs.*`; статический текст — **`TG_BUTTON::text`** как **`char*`** (UTF-8 литерал/массив); **`addparameter`** — только динамика; **не** `LNG_STRING_ID` в generated.
5. Новые модули размещать по [plan.md §8](docs/plan.md#8-desktop-mfc-architecture): `model/`, `view/`, `export/`.
6. **Сборка:** после изменений C++ по возможности проверять `Debug|x64` (task **build Debug x64**).
7. **Кодировка:** `.md` — UTF-8; **исходники `.cpp`/`.h` с кириллицей в строках** — **UTF-8 с BOM** (см. `[cpp]`/`[c]` в `.vscode/settings.json`; скрипт `scripts/ensure_utf8_bom.py`). **`gui_construct.rc`** — CP1251, не переводить в UTF-8; `res/gui_construct.rc2` — тоже CP1251. Файлы `.vscode/*.json` и `.cursor/rules/*.mdc` — UTF-8 (с BOM). Подписи панели свойств: `view/GuPropertyUiStrings.cpp` + `GuPropUiStr()`.
8. **Git:** коммиты только по запросу пользователя.
9. **Комментировать код — обязательно** (по-русски, в стиле проекта):
   - **переменные, структуры и их члены** — назначение и единицы измерения (px, RGB565, UTF-8);
   - **функции/методы** — назначение, параметры (что означает каждый, допустимые значения) и возвращаемое значение (в т.ч. `TRUE/FALSE`, `NULL`, `-1`);
   - **функциональные блоки и алгоритмы** внутри функций — что делает блок и почему именно так (инварианты, граничные случаи, формулы преобразований).
   Новый код без комментариев к таким сущностям не считается готовым.

---

## Шаблон запроса к агенту

```text
Реализуй этап E<N> из docs/plan.md.
Стек: MFC, VS 2012, x64, v110.
Критерий приёмки — таблица этапа E<N> в §11.
Минимальный diff. Эталон tgui: D:\Projects\laser_z\PRG\laser_z_v1\src\gui.
```

---

## Поддержание актуальности документации

- Всегда актуализировать документацию к проекту gui_construct.mdc в актуальном состоянии, внося в нее все изменения и дополнения, возникающие в процессе разработки.

---

## Текущий статус

- **E0** выполнен: `docs/plan.md`, `.cursor/rules`, этот файл.
- **E1** выполнен: холст в `ChildView`, сетка, zoom, статусбар.
- **E2** выполнен: формат `.guip` v1, Файл → создать/открыть/сохранить, параметры дисплея.
- **E3** выполнен: экраны/элементы (`GuRect` как `TG_RECT`), меню «Проект», move/resize на холсте, hit-test как `TGUI_PointInRect`, сериализация элементов в `.guip`.
- **E4** (в работе): **дерево проекта** (`GuProjectTreeCtrl`: «Настройки GUI» → экраны → элементы); **`GuTguiConfig`** / `.guip` **v14**; панель **CMFCPropertyGridCtrl** для config / экрана / элемента; группы элемента и экрана как ранее (v6–v13); меню **Вид → Сетка**, **Проект**.
- **E5** (export `tgui_generated_*`) — отложен, пока стабилизируется модель E4.
- **Комментарии:** проведён аудит кода — `model/`, `view/`, `ChildView`, `MainFrm`, диалоги, точка входа снабжены комментариями (назначение, параметры, возвращаемые значения, блоки алгоритмов).

При расхождении между AGENTS.md и **docs/plan.md** приоритет у **docs/plan.md** (обновите AGENTS.md или §11 плана).