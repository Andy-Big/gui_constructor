// GuProject.h : состояние редактируемого проекта (экраны, дисплей, сетка, файл .guip).

#pragma once

#include <vector>
#include "GuScreen.h"
#include "GuTguiConfig.h"
#include "GuFontCatalog.h"

// Параметры текущего проекта; сериализация .guip (E2+).
//
// Один экземпляр-синглтон на приложение (см. GuGetProject()); панели и холст
// берут проект оттуда, а не хранят копию.
class GuProject
{
public:
	// Создать проект со значениями по умолчанию (320×240, сетка 10, один экран).
	GuProject();

	// Допустимые размеры дисплея, px (кламп при вводе и загрузке).
	static const UINT kDisplaySizeMin = 1;
	static const UINT kDisplaySizeMax = 2048;
	static const UINT kDefaultDisplayWidth = 320;	// как у эталонного МК
	static const UINT kDefaultDisplayHeight = 240;

	// Допустимый шаг сетки, px.
	static const UINT kGridSizeMin = 1;
	static const UINT kGridSizeMax = 256;
	static const UINT kDefaultGridSize = 10;
	// Размер вновь создаваемого элемента по каждой стороне, px.
	static const int kNewElementSize = 20;

	UINT GetDisplayWidth() const { return m_displayWidth; }		// ширина дисплея, px
	UINT GetDisplayHeight() const { return m_displayHeight; }	// высота дисплея, px

	// Задать размер дисплея с проверкой диапазона; элементы прижимаются к новым границам.
	// Возвращает FALSE, если размер недопустим.
	BOOL SetDisplaySize(UINT width, UINT height);

	UINT GetGridSize() const { return m_gridSize; }				// шаг сетки, px
	// Задать шаг сетки; FALSE, если вне kGridSizeMin..kGridSizeMax.
	BOOL SetGridSize(UINT size);
	BOOL IsGridSnapEnabled() const { return m_gridSnapEnabled; }	// привязка к сетке при drag
	void SetGridSnapEnabled(BOOL enabled);
	BOOL IsGridVisible() const { return m_gridVisible; }			// рисовать линии сетки
	void SetGridVisible(BOOL visible);

	// Сбросить параметры к значениям по умолчанию и создать один экран.
	void SetDefaults();
	// Новый документ: значения по умолчанию, пустой путь, флаг «изменён» снят.
	void NewDocument();

	BOOL IsModified() const { return m_modified; }	// есть несохранённые изменения
	void SetModified(BOOL modified = TRUE);

	const CString& GetPath() const { return m_path; }	// полный путь к .guip (пусто — новый)
	void SetPath(const CString& path);

	size_t GetScreenCount() const { return m_screens.size(); }
	// Экран по индексу; NULL, если индекс вне диапазона.
	GuScreen* GetScreen(size_t index);
	const GuScreen* GetScreen(size_t index) const;

	size_t GetActiveScreenIndex() const { return m_activeScreenIndex; }
	// Сделать экран активным; сбрасывает выделение элементов.
	void SetActiveScreenIndex(size_t index);

	// Активный экран (для изменения); при пустом списке создаёт экран по умолчанию
	// (EnsureDefaultScreen). МУТИРУЕТ проект — в путях отрисовки/hit-test использовать
	// только константную версию ниже (fixes.md P3.25).
	GuScreen* GetActiveScreen();
	const GuScreen* GetActiveScreen() const;

	// Подобрать свободное имя вида "Screen_N" (N — минимальное неиспользуемое).
	CString MakeDefaultScreenName() const;
	// TRUE — имя занято другим экраном; exceptIndex не учитывается ((size_t)-1 — ни один).
	BOOL IsScreenNameTaken(const CString& name, size_t exceptIndex) const;
	// Переименовать экран по индексу. Имя приводится к политике идентификатора C
	// (GuIdentifierSanitize: транслитерация, допустимые символы, ключевые слова)
	// и делается уникальным среди экранов (суффикс _1, _2, …).
	// Обновляет GuElement::childscreen и TG_SCREEN::prevscreen, ссылавшиеся на старое имя.
	// Возвращает записанное имя; пустая строка — нет экрана или имя пустое.
	CString SetScreenName(size_t index, const CString& name);

	// Добавить экран и сделать его активным; возвращает индекс нового экрана.
	size_t AddScreen();
	// Вставить новый экран в позицию insertIndex (0..GetScreenCount();
	// GetScreenCount() — в конец списка). Имя — свободное Screen_N.
	// Новый экран становится активным. Возвращает индекс вставленного экрана.
	size_t InsertScreenAt(size_t insertIndex);
	// Дублировать экран screenIndex: копия полей и всех элементов вставляется
	// сразу за исходным (ниже в дереве) и становится активной.
	// Имя копии — свободное Screen_N; имена элементов внутри экрана не меняются.
	// Возвращает индекс копии или (size_t)-1, если исходного экрана нет.
	size_t DuplicateScreen(size_t screenIndex);
	// Удалить активный экран; FALSE — в проекте остался единственный экран.
	BOOL DeleteActiveScreen();
	// Удалить экран по индексу (выделение элементов сбрасывается, активный
	// индекс корректируется). Ссылки других объектов на удалённый экран
	// (TG_SCREEN::prevscreen, TG_BUTTON::childscreen) обнуляются — в generated-коде
	// E5 не должно остаться ссылок на несуществующий экран.
	// FALSE — индекса нет или экран единственный.
	BOOL DeleteScreen(size_t index);
	// Подсчитать ссылки других объектов на экран index (для предупреждения перед
	// удалением): prevScreenRefs — сколько экранов имеют prevscreen == имя экрана,
	// childScreenRefs — сколько элементов имеют childscreen == имя экрана.
	// Сам экран index не учитывается (он удаляется вместе со своими элементами).
	// Индекс вне диапазона или пустое имя экрана — оба счётчика 0.
	void CountScreenReferences(size_t index, int& prevScreenRefs, int& childScreenRefs) const;
	// Перейти к предыдущему/следующему экрану; FALSE — уже крайний.
	BOOL SelectPrevScreen();
	BOOL SelectNextScreen();
	// Добавить элемент 20×20 с центром (centerLogicalX, centerLogicalY) на активном экране
	// и выделить его. При включённой привязке к сетке позиция выравнивается по узлам сетки.
	// Возвращает индекс элемента или (size_t)-1 при ошибке.
	size_t AddElementOnActiveScreen(int centerLogicalX, int centerLogicalY);
	// Вставить элемент 20×20 с центром (centerLogicalX, centerLogicalY) на экране screenIndex
	// в позицию insertIndex (0..GetElementCount(); больше — в конец списка).
	// Экран становится активным, новый элемент — выделенным.
	// Возвращает индекс элемента или (size_t)-1, если экрана нет.
	size_t InsertElementOnScreen(size_t screenIndex, int centerLogicalX, int centerLogicalY, size_t insertIndex);
	// Дублировать элемент elementIndex экрана screenIndex: копия полей и настроек
	// группы «Дизайн» вставляется сразу за исходным (ниже в дереве, выше в порядке
	// отрисовки). Имя копии делается уникальным на экране (суффикс _1, _2, …).
	// Экран становится активным, копия — выделенной.
	// Возвращает индекс копии или (size_t)-1, если исходного элемента нет.
	size_t DuplicateElement(size_t screenIndex, size_t elementIndex);
	// Удалить элемент elementIndex экрана screenIndex; выделение активного экрана
	// корректируется (остаётся на следующем элементе или на последнем).
	// FALSE — такого экрана/элемента нет.
	BOOL DeleteElement(size_t screenIndex, size_t elementIndex);
	// Удалить выделенный элемент; FALSE — выделения нет.
	BOOL DeleteSelectedElement();
	// Переместить элемент экрана screenIndex в позицию вставки slotIndex
	// (см. GuScreen::MoveElementToSlot: порядок = порядок отрисовки).
	// Индекс выделения активного экрана пересчитывается, чтобы выделенным
	// остался тот же элемент. При успехе документ помечается изменённым.
	// Возвращает TRUE, если порядок элементов действительно изменился.
	BOOL MoveElement(size_t screenIndex, size_t fromIndex, size_t slotIndex);

	int GetSelectedElementIndex() const { return m_selectedElementIndex; }	// -1 — нет выделения
	// Выделить элемент по индексу; недопустимый индекс снимает выделение.
	void SetSelectedElementIndex(int index);
	void ClearSelection();

	// Выбор в дереве проекта: узел «Настройки GUI» (TG_CONFIG).
	BOOL IsProjectConfigSelected() const { return m_projectConfigSelected; }
	void SelectProjectConfig();

	GuTguiConfig& GetTguiConfig() { return m_tguiConfig; }
	const GuTguiConfig& GetTguiConfig() const { return m_tguiConfig; }

	// Сохранить проект по указанному пути; при успехе обновляет путь и снимает «изменён».
	BOOL SaveToFile(LPCTSTR path);
	// Сохранить по текущему пути; FALSE, если путь пуст или запись не удалась.
	BOOL Save();
	// Причина последней неудачи SaveToFile по-русски (пусто — ошибки нет).
	// Для слишком длинной строки .guip содержит путь экрана/элемента и имя поля (P2.18);
	// используется диалогом «Файл → Сохранить», чтобы показать не только «не удалось».
	const CString& GetLastSaveError() const { return m_lastSaveError; }
	// Загрузить проект из файла. Чтение идёт во временный экземпляр: при ошибке
	// (битый/неподдерживаемый файл) текущий документ не меняется и возвращается FALSE.
	BOOL LoadFromFile(LPCTSTR path);
	// После Open: сколько имён экранов/элементов было приведено к политике
	// идентификаторов C (старый файл с кириллицей/пробелами/дубликатами).
	// Возвращает счётчик и обнуляет его (0 — предупреждать не о чем).
	int ConsumeNameNormalizationWarning();

	// Прижать все элементы всех экранов к текущим размерам дисплея.
	void ClampElementsToDisplay();

	// Нормализовать путь из диалога файла: относительно каталога .guip (или CWD, если путь проекта пуст).
	// Относительный путь для модели: к каталогу .guip или к exe, если m_path пуст (§7.1).
	CString NormalizeAssetPathForStorage(const CString& pathFromUi) const;
	// Абсолютный путь для GDI+/BMP: resolve по m_path или exe (§7.1).
	CString ResolveAssetPath(const CString& storedPath) const;
	// Пройти экраны/элементы: resolve по m_path и записать относительные пути (после Open).
	void RelativizeAllAssetPaths();

	// --- Каталог шрифтов lcd_ui (§7.3 plan.md) ---
	const CString& GetFontsCatalogPath() const { return m_fontsCatalogPath; }
	// Только запись пути при Load .guip (без перезагрузки каталога).
	void SetFontsCatalogStoragePath(const CString& relativePath);
	// Задать каталог (путь из UI нормализуется); перезагрузка каталога и remap id.
	BOOL SetFontsCatalogPath(const CString& pathFromUi);
	const GuFontCatalog& GetFontCatalog() const { return m_fontCatalog; }
	// TRUE — каталог задан и успешно загружен с диска.
	BOOL IsFontSelectionEnabled() const { return m_fontCatalogLoaded; }
	// После Open: каталог задан, но не найден — один раз показать предупреждение.
	BOOL ConsumeFontCatalogMissingWarning();
	// Полный путь к каталогу шрифтов, вычисленный при последней неудачной загрузке (для диагностики).
	CString GetFontsCatalogResolvedAbsolutePath() const;
	CString GetFontDisplayName(GuFont fontId) const;
	BOOL ParseFontDisplayName(LPCTSTR name, GuFont& outFontId) const;
	// Id шрифта для отрисовки кнопки: элемент → экран → TG_CONFIG::btnfont → каталог.
	GuFont ResolveElementDrawFont(const GuElement* elem, const GuScreen* scr) const;
	// Растр lcd_ui для id (с догрузкой fnt* при необходимости); NULL — нет каталога или файла.
	const GuLcdUiFontBitmap* GetFontBitmapForDraw(GuFont fontId);

	// Заменить все экраны (после загрузки файла); активный индекс проверяется и правится.
	void AssignScreens(const std::vector<GuScreen>& screens, size_t activeScreenIndex);
	// Задать настройки редактора (сетка) при загрузке; gridSize вне диапазона игнорируется.
	void SetEditorSettings(UINT gridSize, BOOL gridSnap, BOOL gridVisible = TRUE);

private:
	// Гарантировать наличие хотя бы одного экрана и корректный активный индекс.
	void EnsureDefaultScreen();
	// После переименования экрана: childscreen по старому имени → новое (все экраны).
	void SyncChildScreenReferencesAfterRename(const CString& oldName, const CString& newName);
	// Обновить TG_SCREEN::prevscreen по всем экранам при переименовании экрана.
	void SyncPrevScreenReferencesAfterRename(const CString& oldName, const CString& newName);
	// Обнулить ссылки на удалённый экран по имени: prevscreen других экранов и
	// childscreen элементов (вызывается из DeleteScreen сразу после erase).
	void ClearScreenReferences(const CString& screenName);

	UINT    m_displayWidth;			// ширина дисплея проекта, px
	UINT    m_displayHeight;		// высота дисплея проекта, px
	UINT    m_gridSize;				// шаг сетки, px
	BOOL    m_gridSnapEnabled;		// привязка элементов к узлам сетки
	BOOL    m_gridVisible;			// показ линий сетки на холсте
	BOOL    m_modified;				// документ изменён с момента сохранения
	CString m_path;					// путь к файлу .guip (пусто — документ не сохранён)
	std::vector<GuScreen> m_screens;	// экраны проекта (индекс = номер в списке слева)
	size_t  m_activeScreenIndex;	// индекс активного экрана
	int     m_selectedElementIndex;	// индекс выделенного элемента активного экрана (-1 — нет)
	BOOL    m_projectConfigSelected;// TRUE — в property grid свойства GuTguiConfig
	GuTguiConfig m_tguiConfig;		// глобальные настройки GUI (TG_CONFIG)
	CString m_fontsCatalogPath;		// путь к каталогу lcd_ui fonts, относительно .guip (v16+)
	GuFontCatalog m_fontCatalog;	// разобранный каталог с диска
	BOOL m_fontCatalogLoaded;		// каталог загружен, combobox шрифтов активен
	BOOL m_fontCatalogMissingWarn;	// показать сообщение об отсутствии каталога
	CString m_fontsCatalogResolvedAbs;	// abs-путь при сбое ReloadFontCatalogFromDisk (сообщение пользователю)
	int     m_nameNormalizeCount;		// имён исправлено при последнем Open (P2.10, для предупреждения)
	CString m_lastSaveError;			// причина последней неудачи сохранения (P2.18, пусто — нет)

	BOOL ReloadFontCatalogFromDisk(BOOL remapFontIds);
	void RemapAllFontIdsAfterCatalogChange();
	static void RemapOneFontId(GuFont& fontId, const GuFontCatalog& catalog);
};

// Глобальный (на приложение) экземпляр проекта.
GuProject& GuGetProject();
