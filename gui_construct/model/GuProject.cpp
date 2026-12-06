// GuProject.cpp : реализация состояния проекта и работы с файлом .guip.

#include "stdafx.h"
#include "GuProject.h"
#include "GuipFile.h"
#include "GuProjectPath.h"
#include "GuTypes.h"
#include "GuElement.h"

// Единственный проект приложения (синглтон на уровне модуля).
static GuProject g_guProject;

// Доступ к глобальному проекту.
GuProject& GuGetProject()
{
	return g_guProject;
}

// Конструктор: значения по умолчанию, документ считается несохранённым и чистым.
GuProject::GuProject()
{
	SetDefaults();
	m_modified = FALSE;
	m_activeScreenIndex = 0;
	m_selectedElementIndex = -1;
	m_projectConfigSelected = FALSE;
}

// Сброс в исходное состояние: 320×240, сетка 10 с привязкой, один экран, ничего не выделено.
void GuProject::SetDefaults()
{
	m_displayWidth = kDefaultDisplayWidth;
	m_displayHeight = kDefaultDisplayHeight;
	m_gridSize = kDefaultGridSize;
	m_gridSnapEnabled = TRUE;
	m_gridVisible = TRUE;
	m_screens.clear();
	m_activeScreenIndex = 0;
	m_selectedElementIndex = -1;
	m_projectConfigSelected = FALSE;
	m_tguiConfig.ApplyFirmwareDefaults();
	EnsureDefaultScreen();
}

// Применить настройки редактора из файла: шаг сетки проверяется,
// флаги привязки/показа выставляются как есть.
void GuProject::SetEditorSettings(UINT gridSize, BOOL gridSnap, BOOL gridVisible)
{
	if (gridSize >= kGridSizeMin && gridSize <= kGridSizeMax)
		m_gridSize = gridSize;
	m_gridSnapEnabled = gridSnap;
	m_gridVisible = gridVisible;
}

// Задать шаг сетки; FALSE — значение вне допустимого диапазона.
BOOL GuProject::SetGridSize(UINT size)
{
	if (size < kGridSizeMin || size > kGridSizeMax)
		return FALSE;
	m_gridSize = size;
	return TRUE;
}

// Включить/выключить привязку к сетке (вызывается из меню «Вид → Сетка»).
void GuProject::SetGridSnapEnabled(BOOL enabled)
{
	m_gridSnapEnabled = enabled;
}

// Включить/выключить показ линий сетки на холсте.
void GuProject::SetGridVisible(BOOL visible)
{
	m_gridVisible = visible;
}

// Найти минимальное свободное имя "Screen_N" (перебор до 10000 — практический предел).
CString GuProject::MakeDefaultScreenName() const
{
	for (UINT n = 1; n < 10000; ++n)
	{
		CString candidate;
		candidate.Format(_T("Screen_%u"), n);
		BOOL used = FALSE;
		for (size_t i = 0; i < m_screens.size(); ++i)
		{
			if (m_screens[i].GetName() == candidate)
			{
				used = TRUE;
				break;
			}
		}
		if (!used)
			return candidate;
	}
	return _T("Screen_1");
}

// Заменить TG_SCREEN::prevscreen у всех экранов (точное совпадение имени).
void GuProject::SyncPrevScreenReferencesAfterRename(const CString& oldName, const CString& newName)
{
	if (oldName.IsEmpty() || newName.IsEmpty() || oldName == newName)
		return;

	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		GuScreen* scr = GetScreen(si);
		if (scr == NULL)
			continue;
		if (scr->GetPrevScreenName() == oldName)
			scr->SetPrevScreenName(newName);
	}
}

// Заменить имя в TG_BUTTON::childscreen у всех элементов проекта (точное совпадение строки).
void GuProject::SyncChildScreenReferencesAfterRename(const CString& oldName, const CString& newName)
{
	if (oldName.IsEmpty() || newName.IsEmpty() || oldName == newName)
		return;

	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		GuScreen* scr = GetScreen(si);
		if (scr == NULL)
			continue;
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			if (elem->GetChildScreenName() == oldName)
				elem->SetChildScreenName(newName);
		}
	}
}

// Переименовать экран: пустое имя и несуществующий индекс отклоняются.
BOOL GuProject::SetScreenName(size_t index, const CString& name)
{
	GuScreen* scr = GetScreen(index);
	if (scr == NULL || name.IsEmpty())
		return FALSE;

	const CString oldName = scr->GetName();
	if (oldName != name)
	{
		scr->SetName(name);
		SyncChildScreenReferencesAfterRename(oldName, name);
		SyncPrevScreenReferencesAfterRename(oldName, name);
	}
	SetModified(TRUE);
	return TRUE;
}

// Инвариант проекта: хотя бы один экран и валидный активный индекс.
void GuProject::EnsureDefaultScreen()
{
	if (m_screens.empty())
	{
		m_screens.push_back(GuScreen());
		m_activeScreenIndex = 0;
	}
	else if (m_activeScreenIndex >= m_screens.size())
		m_activeScreenIndex = m_screens.size() - 1;
}

// Новый документ: значения по умолчанию, путь очищен, изменений нет.
void GuProject::NewDocument()
{
	SetDefaults();
	m_path.Empty();
	m_modified = FALSE;
}

// Пометить документ изменённым/чистым (влияет на заголовок окна и запрос сохранения).
void GuProject::SetModified(BOOL modified)
{
	m_modified = modified;
}

// Запомнить путь к файлу проекта.
void GuProject::SetPath(const CString& path)
{
	m_path = path;
}

// Экран по индексу для изменения; NULL — индекс вне диапазона.
GuScreen* GuProject::GetScreen(size_t index)
{
	if (index >= m_screens.size())
		return NULL;
	return &m_screens[index];
}

// Экран по индексу только для чтения; NULL — индекс вне диапазона.
const GuScreen* GuProject::GetScreen(size_t index) const
{
	if (index >= m_screens.size())
		return NULL;
	return &m_screens[index];
}

// Сделать экран активным; недопустимый индекс игнорируется.
// При смене экрана выделение элементов сбрасывается (индексы принадлежат другому экрану).
void GuProject::SetActiveScreenIndex(size_t index)
{
	if (index >= m_screens.size())
		return;
	m_activeScreenIndex = index;
	m_selectedElementIndex = -1;
	m_projectConfigSelected = FALSE;
}

// Активный экран для изменения; при необходимости создаёт экран по умолчанию.
GuScreen* GuProject::GetActiveScreen()
{
	EnsureDefaultScreen();
	return &m_screens[m_activeScreenIndex];
}

// Активный экран только для чтения; NULL, если экранов нет или индекс испорчен.
const GuScreen* GuProject::GetActiveScreen() const
{
	if (m_screens.empty())
		return NULL;
	if (m_activeScreenIndex >= m_screens.size())
		return NULL;
	return &m_screens[m_activeScreenIndex];
}

// Добавить экран с уникальным именем и переключиться на него.
size_t GuProject::AddScreen()
{
	GuScreen scr;
	scr.SetName(MakeDefaultScreenName());
	m_screens.push_back(scr);
	m_activeScreenIndex = m_screens.size() - 1;
	m_selectedElementIndex = -1;
	SetModified(TRUE);
	return m_activeScreenIndex;
}

// Удалить активный экран; при необходимости сдвигает активный индекс на соседний.
// FALSE — нельзя удалить последний экран (инвариант «хотя бы один экран»).
BOOL GuProject::DeleteActiveScreen()
{
	if (m_screens.size() <= 1)
		return FALSE;
	const size_t idx = m_activeScreenIndex;
	m_screens.erase(m_screens.begin() + (ptrdiff_t)idx);
	if (m_activeScreenIndex >= m_screens.size())
		m_activeScreenIndex = m_screens.size() - 1;
	m_selectedElementIndex = -1;
	SetModified(TRUE);
	return TRUE;
}

// Перейти к предыдущему экрану; FALSE — уже первый.
BOOL GuProject::SelectPrevScreen()
{
	if (m_activeScreenIndex == 0)
		return FALSE;
	--m_activeScreenIndex;
	m_selectedElementIndex = -1;
	return TRUE;
}

// Перейти к следующему экрану; FALSE — уже последний.
BOOL GuProject::SelectNextScreen()
{
	if (m_activeScreenIndex + 1 >= m_screens.size())
		return FALSE;
	++m_activeScreenIndex;
	m_selectedElementIndex = -1;
	return TRUE;
}

// Создать элемент 20×20 с центром в указанной логической точке активного экрана.
// Центр может выйти за границы дисплея — прямоугольник затем клэмпится.
// Возвращает индекс нового элемента или (size_t)-1, если активного экрана нет.
size_t GuProject::AddElementOnActiveScreen(int centerLogicalX, int centerLogicalY)
{
	GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
		return (size_t)-1;
	const size_t index = scr->AddElement();
	GuElement* elem = scr->GetElement(index);
	if (elem != NULL)
	{
		// Строим квадрат kNewElementSize вокруг точки вставки.
		const int sz = kNewElementSize;
		const int half = sz / 2;
		GuRect rc;
		rc.left = (INT16)(centerLogicalX - half);
		rc.top = (INT16)(centerLogicalY - half);
		rc.right = (INT16)(rc.left + sz - 1);
		rc.bottom = (INT16)(rc.top + sz - 1);
		// Как при drag: левый верхний угол — к ближайшему узлу сетки (если привязка включена).
		if (m_gridSnapEnabled && m_gridSize > 1)
			GuRectSnapMove(rc, (int)m_gridSize);
		GuRectClampToDisplay(rc, m_displayWidth, m_displayHeight);
		elem->SetPosition(rc);
		// У нового элемента текст занимает весь элемент, стиль — по умолчанию.
		elem->SyncAfterNewPlacement();
		elem->SetElementName(scr->AllocateDefaultElementName());
		// «Дизайн» хранится на экране отдельно; у нового элемента — явные дефолты.
		scr->ResetElementDesignDefaults(index);
	}
	m_selectedElementIndex = (int)index;
	SetModified(TRUE);
	return index;
}

// Удалить выделенный элемент активного экрана.
// После удаления выделение остаётся на той же позиции (или на последнем элементе).
BOOL GuProject::DeleteSelectedElement()
{
	if (m_selectedElementIndex < 0)
		return FALSE;
	GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
		return FALSE;
	const size_t idx = (size_t)m_selectedElementIndex;
	if (!scr->RemoveElement(idx))
		return FALSE;
	// Индекс выделения не должен выйти за новый размер списка.
	if (scr->GetElementCount() == 0)
		m_selectedElementIndex = -1;
	else if ((size_t)m_selectedElementIndex >= scr->GetElementCount())
		m_selectedElementIndex = (int)scr->GetElementCount() - 1;
	SetModified(TRUE);
	return TRUE;
}

// Выделить элемент активного экрана; недопустимый индекс трактуется как «нет выделения».
void GuProject::SetSelectedElementIndex(int index)
{
	const GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
	{
		m_selectedElementIndex = -1;
		return;
	}
	if (index < 0 || (size_t)index >= scr->GetElementCount())
		m_selectedElementIndex = -1;
	else
	{
		m_selectedElementIndex = index;
		m_projectConfigSelected = FALSE;
	}
}

// Снять выделение с элемента.
void GuProject::ClearSelection()
{
	m_selectedElementIndex = -1;
	m_projectConfigSelected = FALSE;
}

// Выбрать узел «Настройки GUI» в дереве; холст показывает активный экран без выделения элемента.
void GuProject::SelectProjectConfig()
{
	m_projectConfigSelected = TRUE;
	m_selectedElementIndex = -1;
}

// Заменить весь набор экранов (после загрузки .guip) и проверить активный индекс.
// Предыдущее выделение сбрасывается, элементы прижимаются к границам дисплея.
void GuProject::AssignScreens(const std::vector<GuScreen>& screens, size_t activeScreenIndex)
{
	m_screens = screens;
	if (m_screens.empty())
		EnsureDefaultScreen();
	m_activeScreenIndex = activeScreenIndex;
	if (m_activeScreenIndex >= m_screens.size())
		m_activeScreenIndex = m_screens.size() - 1;
	m_selectedElementIndex = -1;
	m_projectConfigSelected = FALSE;
	ClampElementsToDisplay();
}

// Пройти по всем экранам и прижать прямоугольники элементов к дисплею
// (актуально после уменьшения разрешения или загрузки «чужих» файлов).
void GuProject::ClampElementsToDisplay()
{
	for (size_t s = 0; s < m_screens.size(); ++s)
	{
		GuScreen* scr = GetScreen(s);
		if (scr == NULL)
			continue;
		for (size_t e = 0; e < scr->GetElementCount(); ++e)
		{
			GuElement* elem = scr->GetElement(e);
			if (elem == NULL)
				continue;
			GuRect rc = elem->GetPosition();
			GuRectClampToDisplay(rc, m_displayWidth, m_displayHeight);
			elem->SetPosition(rc);
		}
	}
}

// Задать размер дисплея проекта: проверяем диапазон, затем подгоняем элементы.
// Возвращает FALSE, если размер недопустим (состояние не меняется).
BOOL GuProject::SetDisplaySize(UINT width, UINT height)
{
	if (width < kDisplaySizeMin || width > kDisplaySizeMax)
		return FALSE;
	if (height < kDisplaySizeMin || height > kDisplaySizeMax)
		return FALSE;
	m_displayWidth = width;
	m_displayHeight = height;
	ClampElementsToDisplay();
	return TRUE;
}

// Пересчитать одно поле пути: resolve по resolveBase, затем относительный путь к storeBase.
// Для уже относительных строк важно сначала resolve (иначе GetFullPathName возьмёт CWD процесса).
static void RebaseAssetField(LPCTSTR resolveBaseGuipPath, LPCTSTR storeBaseGuipPath, CString& field)
{
	if (field.IsEmpty())
		return;
	CString absolute;
	GuPathResolveFromProjectDir(resolveBaseGuipPath, field, absolute);
	CString rel;
	GuPathMakeRelativeToProjectDir(storeBaseGuipPath, absolute, rel);
	field = rel;
}

static void RebaseAllAssetPathsInProject(
	GuProject& project, LPCTSTR resolveBaseGuipPath, LPCTSTR storeBaseGuipPath)
{
	for (size_t si = 0; si < project.GetScreenCount(); ++si)
	{
		GuScreen* scr = project.GetScreen(si);
		if (scr == NULL)
			continue;
		CString pathBuf = scr->GetBgImage();
		RebaseAssetField(resolveBaseGuipPath, storeBaseGuipPath, pathBuf);
		scr->SetBgImage(pathBuf);
		pathBuf = scr->GetDesignUnderlayPath();
		RebaseAssetField(resolveBaseGuipPath, storeBaseGuipPath, pathBuf);
		scr->SetDesignUnderlayPath(pathBuf);
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			pathBuf = elem->GetBgImageEn();
			RebaseAssetField(resolveBaseGuipPath, storeBaseGuipPath, pathBuf);
			elem->SetBgImageEn(pathBuf);
			pathBuf = elem->GetBgImagePress();
			RebaseAssetField(resolveBaseGuipPath, storeBaseGuipPath, pathBuf);
			elem->SetBgImagePress(pathBuf);
			pathBuf = elem->GetBgImageDis();
			RebaseAssetField(resolveBaseGuipPath, storeBaseGuipPath, pathBuf);
			elem->SetBgImageDis(pathBuf);
			pathBuf = elem->GetBgImageAct();
			RebaseAssetField(resolveBaseGuipPath, storeBaseGuipPath, pathBuf);
			elem->SetBgImageAct(pathBuf);
		}
	}
}

CString GuProject::NormalizeAssetPathForStorage(const CString& pathFromUi) const
{
	CString rel;
	GuPathMakeRelativeToProjectDir(m_path, pathFromUi, rel);
	return rel;
}

CString GuProject::ResolveAssetPath(const CString& storedPath) const
{
	CString abs;
	GuPathResolveFromProjectDir(m_path, storedPath, abs);
	return abs;
}

// Нормализация путей относительно текущего m_path (после Open, в т.ч. абсолютные → относительные).
void GuProject::RelativizeAllAssetPaths()
{
	RebaseAllAssetPathsInProject(*this, m_path, m_path);
}

// Сохранить проект в файл; при успехе запоминаем путь и снимаем флаг «изменён».
BOOL GuProject::SaveToFile(LPCTSTR path)
{
	const CString previousGuipPath = m_path;
	// Первое сохранение / «Сохранить как»: база resolve — старый .guip (или CWD), store — новый каталог.
	RebaseAllAssetPathsInProject(*this, previousGuipPath, path);
	m_path = path;
	if (!GuipSaveFile(*this, path))
		return FALSE;
	m_modified = FALSE;
	return TRUE;
}

// «Сохранить» без выбора файла: FALSE, если документ ещё не имеет пути.
BOOL GuProject::Save()
{
	if (m_path.IsEmpty())
		return FALSE;
	return SaveToFile(m_path);
}

// Загрузить проект из файла: сначала обнуляем состояние,
// чтобы при ошибке не осталось смеси старого и нового.
BOOL GuProject::LoadFromFile(LPCTSTR path)
{
	m_path.Empty();
	m_modified = FALSE;
	m_displayWidth = kDefaultDisplayWidth;
	m_displayHeight = kDefaultDisplayHeight;
	m_gridSize = kDefaultGridSize;
	m_gridSnapEnabled = TRUE;
	m_gridVisible = TRUE;
	m_screens.clear();
	m_activeScreenIndex = 0;
	m_selectedElementIndex = -1;

	// Ошибка чтения — состояние откатывается в значения по умолчанию.
	if (!GuipLoadFile(*this, path))
	{
		SetDefaults();
		return FALSE;
	}
	m_path = path;
	m_modified = FALSE;
	m_selectedElementIndex = -1;
	EnsureDefaultScreen();
	// Старые файлы могли содержать абсолютные пути — приводим к относительным в памяти.
	RelativizeAllAssetPaths();
	return TRUE;
}
