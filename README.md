# gui_construct

Визуальный конструктор экранов для библиотеки **tgui** (микроконтроллеры).
Настольное MFC-приложение (SDI) под Windows: проект пользователя — один
бинарный файл `.guip` со встроенными ресурсами (шрифты lcd_ui, изображения,
подложки «Дизайн»), разрешение дисплея задаётся в проекте, цвет — RGB565.
Экспорт генерирует C/C++-код для `tgui` и шрифты `lcd_ui_fonts.h`.

## Стек и сборка

- **Visual Studio 2012**, toolset **v110**, **x64**, MFC (static), Unicode.
- Установка VS: `D:\Program Files (x86)\Microsoft Visual Studio 11.0`.
- Решение: [`gui_construct.sln`](gui_construct.sln), исходники: [`gui_construct/`](gui_construct/).
- Сборка `Debug|x64`: задача **build Debug x64** в [`.vscode/tasks.json`](.vscode/tasks.json)
  (`vcvarsall x86_amd64` + MSBuild). Отладка — [`.vscode/launch.json`](.vscode/launch.json).
- Запуск приложения для проверки — вручную; ИИ-агентам запускать `.exe` можно
  только по прямому указанию пользователя.

## Документация

| Документ | Содержание |
|----------|------------|
| [AGENTS.md](AGENTS.md) | Обязательные правила для ИИ-агентов и навигатор по документам |
| [docs/plan.md](docs/plan.md) | ТЗ, дорожная карта E0–E7, статусы этапов и критерии приёмки |
| [docs/tgui_contract.md](docs/tgui_contract.md) | Контракт редактора с прошивкой (`TG_SCREEN`, `TG_BUTTON`, `TG_CONFIG`) |
| [docs/guip_format.md](docs/guip_format.md) | Двоичный формат `.guip` (v20), история версий, загрузка/сохранение |
| [docs/resources.md](docs/resources.md) | Встроенные ресурсы: шрифты, изображения, подложки, импорт |
| [docs/architecture.md](docs/architecture.md) | Архитектура `model/` / `view/` / `export/`, инварианты модели |
| [docs/editor_ui.md](docs/editor_ui.md) | Интерфейс редактора: панели, холст, меню, клавиатура, диалоги |
| [docs/rendering.md](docs/rendering.md) | Отрисовка: логический растр, примитивы, текст, кэши, инвалидация |
| [docs/plan_export.md](docs/plan_export.md) | Экспорт и кодогенерация (E5–E6: tgui, шрифты, изображения/cimg) |
| [todo_fixes.md](todo_fixes.md) | Открытые ошибки, технический долг и риски |

Эталон прошивки (вне репозитория): `D:\Projects\laser_z\PRG\laser_z_v1\src\gui`.
Связанный код на PC: `D:\Projects\bmp2image\bmp2cimg_conversion` (BMP → cimg;
порт выполнен в E6 — `gui_construct/export/cimg/GuCimgEncoder.*`).
