// GuProject.cpp : реализация состояния проекта и работы с файлом .guip.

#include "stdafx.h"
#include "GuProject.h"
#include "GuipFile.h"
#include "GuProjectPath.h"
#include "GuFileTrace.h"
#include "GuTypes.h"
#include "GuElement.h"
#include "GuElementBgBmp.h"
#include "GuIdentifier.h"

// Единственный проект приложения (синглтон на уровне модуля).
static GuProject g_guProject;

// Доступ к глобальному проекту.
GuProject& GuGetProject()
{
	return g_guProject;
}

// Конструктор: значения по умолчанию, документ считается несохранённым и чистым.
GuProject::GuProject()
	: m_fontCatalogLoaded(FALSE)
	, m_fontCatalogMissingWarn(FALSE)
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
	m_fontsCatalogPath.Empty();
	m_fontCatalog.Clear();
	m_fontCatalogLoaded = FALSE;
	m_fontCatalogMissingWarn = FALSE;
	m_fontsCatalogResolvedAbs.Empty();
	m_nameNormalizeCount = 0;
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

// Найти минимальное свободное имя "Screen_N".
//
// Граница перебора — count + 1 (принцип Дирихле): имён Screen_N по одному на
// номер, а экранов count, поэтому среди номеров 1..count+1 хотя бы один свободен,
// даже если часть экранов переименована в произвольные имена (fixes.md P3.25).
// Раньше перебор шёл до 10000 и после лимита возвращал «Screen_1» — возможный
// дубликат; теперь результат всегда уникален.
CString GuProject::MakeDefaultScreenName() const
{
	const size_t count = m_screens.size();
	for (size_t n = 1; n <= count + 1; ++n)
	{
		CString candidate;
		candidate.Format(_T("Screen_%u"), (unsigned)n);
		if (!IsScreenNameTaken(candidate, (size_t)-1))
			return candidate;
	}
	return _T("Screen_1");	// недостижимо: граница перебора гарантирует свободное имя
}

// TRUE — имя занято другим экраном (exceptIndex не учитывается).
BOOL GuProject::IsScreenNameTaken(const CString& name, size_t exceptIndex) const
{
	if (name.IsEmpty())
		return FALSE;
	for (size_t i = 0; i < m_screens.size(); ++i)
	{
		if (i == exceptIndex)
			continue;
		if (m_screens[i].GetName() == name)
			return TRUE;
	}
	return FALSE;
}

// Подсчитать ссылки других объектов на экран index (fixes.md P2.16).
// prevScreenRefs — количество экранов, у которых prevscreen совпадает с именем
// экрана index; childScreenRefs — количество элементов (на любых экранах), у которых
// childscreen совпадает с этим именем. Элементы самого удаляемого экрана не считаются:
// они удаляются вместе с ним. Индекс вне диапазона — оба счётчика 0.
void GuProject::CountScreenReferences(size_t index, int& prevScreenRefs, int& childScreenRefs) const
{
	prevScreenRefs = 0;
	childScreenRefs = 0;
	if (index >= m_screens.size())
		return;

	// Экран без имени не может быть целью ссылки (prevscreen/childscreen пустые).
	const CString name = m_screens[index].GetName();
	if (name.IsEmpty())
		return;

	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		// Собственные ссылки удаляемого экрана на себя исчезнут вместе с ним.
		if (si == index)
			continue;

		const GuScreen& scr = m_screens[si];
		if (scr.GetPrevScreenName() == name)
			++prevScreenRefs;

		for (size_t ei = 0; ei < scr.GetElementCount(); ++ei)
		{
			const GuElement* elem = scr.GetElement(ei);
			if (elem != NULL && elem->GetChildScreenName() == name)
				++childScreenRefs;
		}
	}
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

// Обнулить ссылки на удалённый экран по имени (fixes.md P2.16).
// Вызывается из DeleteScreen после erase: экрана больше нет, поэтому prevscreen
// других экранов и childscreen элементов, указывавшие на его имя, сбрасываются в
// пустую строку (в export tgui это NULL / отсутствующий экран). Иначе в generated-коде
// E5 осталась бы ссылка на несуществующий tguiScreen*.
// screenName — имя удалённого экрана (UTF-8-строка в модели); пустое — ничего не делаем.
void GuProject::ClearScreenReferences(const CString& screenName)
{
	if (screenName.IsEmpty())
		return;

	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		GuScreen* scr = GetScreen(si);
		if (scr == NULL)
			continue;
		if (scr->GetPrevScreenName() == screenName)
			scr->SetPrevScreenName(CString());

		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			if (elem->GetChildScreenName() == screenName)
				elem->SetChildScreenName(CString());
		}
	}
}

// Переименовать экран. Имя приводится к политике идентификатора C и уникализируется
// (fixes.md P2.10): старое «Мой экран» → Moj_ehkran, дубликат получает _1, _2, …
// Пустое имя и несуществующий индекс отклоняются (возвращается пустая строка).
CString GuProject::SetScreenName(size_t index, const CString& name)
{
	GuScreen* scr = GetScreen(index);
	if (scr == NULL)
		return CString();

	CString trimmed = name;
	trimmed.Trim();
	if (trimmed.IsEmpty())
		return CString();

	// Транслитерация/допустимые символы + уникальность среди остальных экранов
	// (сам переименовываемый экран из проверки исключаем).
	std::vector<CString> taken;
	taken.reserve(m_screens.size());
	for (size_t i = 0; i < m_screens.size(); ++i)
	{
		if (i == index)
			continue;
		taken.push_back(m_screens[i].GetName());
	}
	const CString applied = GuIdentifierMakeUnique(
		GuIdentifierSanitize(trimmed, _T("Screen")), taken);

	const CString oldName = scr->GetName();
	if (oldName != applied)
	{
		scr->SetName(applied);
		SyncChildScreenReferencesAfterRename(oldName, applied);
		SyncPrevScreenReferencesAfterRename(oldName, applied);
	}
	SetModified(TRUE);
	return applied;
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
	GuElementBgBmpCache::ClearCache();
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
	return InsertScreenAt(m_screens.size());
}

// Вставить новый экран в позицию insertIndex (0..count; больше — в конец).
// Имя подбирается до вставки, чтобы не конфликтовать с существующими экранами.
size_t GuProject::InsertScreenAt(size_t insertIndex)
{
	if (insertIndex > m_screens.size())
		insertIndex = m_screens.size();
	GuScreen scr;
	scr.SetName(MakeDefaultScreenName());
	m_screens.insert(m_screens.begin() + (ptrdiff_t)insertIndex, scr);
	m_activeScreenIndex = insertIndex;
	m_selectedElementIndex = -1;
	m_projectConfigSelected = FALSE;
	SetModified(TRUE);
	return insertIndex;
}

// Дублировать экран: копия вставляется сразу за исходным.
// prevscreen/childscreen и параметры экрана копируются как есть (это копия,
// а не новый независимый экран); уникализируется только имя экрана.
size_t GuProject::DuplicateScreen(size_t screenIndex)
{
	const GuScreen* src = GetScreen(screenIndex);
	if (src == NULL)
		return (size_t)-1;
	GuScreen copy = *src;
	// Имя подбираем до вставки: иначе копия попадёт в перебор MakeDefaultScreenName.
	copy.SetName(MakeDefaultScreenName());
	const size_t insertIndex = screenIndex + 1;
	m_screens.insert(m_screens.begin() + (ptrdiff_t)insertIndex, copy);
	m_activeScreenIndex = insertIndex;
	m_selectedElementIndex = -1;
	m_projectConfigSelected = FALSE;
	SetModified(TRUE);
	return insertIndex;
}

// Удалить активный экран; при необходимости сдвигает активный индекс на соседний.
// FALSE — нельзя удалить последний экран (инвариант «хотя бы один экран»).
BOOL GuProject::DeleteActiveScreen()
{
	return DeleteScreen(m_activeScreenIndex);
}

// Удалить экран по индексу.
// Активный индекс: при удалении экрана выше активного — уменьшается на 1,
// при удалении самого активного — указывает на следующий (или на последний).
BOOL GuProject::DeleteScreen(size_t index)
{
	if (m_screens.size() <= 1 || index >= m_screens.size())
		return FALSE;

	// Имя нужно до erase: после удаления по нему ищутся «висячие» ссылки
	// prevscreen/childscreen в остальных экранах (fixes.md P2.16).
	const CString deletedName = m_screens[index].GetName();

	m_screens.erase(m_screens.begin() + (ptrdiff_t)index);
	if (m_activeScreenIndex > index)
		--m_activeScreenIndex;
	else if (m_activeScreenIndex >= m_screens.size())
		m_activeScreenIndex = m_screens.size() - 1;
	// Ссылки на удалённый экран в других объектах обнуляем: удалять их вместе с
	// экраном нельзя (они принадлежат другим экранам/элементам), а оставлять —
	// значит получить в export ссылку на несуществующий tguiScreen*.
	ClearScreenReferences(deletedName);
	// Выделение элемента принадлежало экрану (возможно, удалённому) — сбрасываем.
	m_selectedElementIndex = -1;
	m_projectConfigSelected = FALSE;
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
	// GetActiveScreen гарантирует наличие экрана и корректный активный индекс.
	if (GetActiveScreen() == NULL)
		return (size_t)-1;
	return InsertElementOnScreen(m_activeScreenIndex, centerLogicalX, centerLogicalY, (size_t)-1);
}

// Вставить элемент 20×20 с центром (centerLogicalX, centerLogicalY) на экране screenIndex
// в позицию insertIndex (0..GetElementCount(); больше — в конец списка).
// Экран становится активным, новый элемент — выделенным (важно для команд дерева:
// пользователь должен сразу увидеть и свойства результата).
// Возвращает индекс нового элемента или (size_t)-1, если экрана нет.
size_t GuProject::InsertElementOnScreen(
	size_t screenIndex, int centerLogicalX, int centerLogicalY, size_t insertIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return (size_t)-1;

	const size_t index = scr->InsertElement(insertIndex);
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
	m_activeScreenIndex = screenIndex;
	m_selectedElementIndex = (int)index;
	m_projectConfigSelected = FALSE;
	SetModified(TRUE);
	return index;
}

// Дублировать элемент: копия вставляется сразу за исходным (ниже строкой в дереве,
// выше в порядке отрисовки). Настройки группы «Дизайн» тоже копируются.
// Имя элемента на экране должно быть уникальным — при совпадении добавляется суффикс.
size_t GuProject::DuplicateElement(size_t screenIndex, size_t elementIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return (size_t)-1;
	const GuElement* srcElem = scr->GetElement(elementIndex);
	if (srcElem == NULL)
		return (size_t)-1;

	// Копии значений делаем ДО вставки: insert сдвигает элементы после исходного
	// и инвалидирует указатели/ссылки на них.
	const GuElement copy = *srcElem;
	const CString srcName = srcElem->GetElementName();
	const GuElementDesignData designCopy = scr->GetElementDesignData(elementIndex);

	const size_t newIndex = scr->InsertElement(elementIndex + 1);
	GuElement* dstElem = scr->GetElement(newIndex);
	if (dstElem == NULL)
		return (size_t)-1;
	*dstElem = copy;
	scr->GetElementDesignData(newIndex) = designCopy;
	// Имя уникализируем на экране: element_1 → element_1_1 и т.д.
	if (srcName.IsEmpty())
		dstElem->SetElementName(scr->AllocateDefaultElementName());
	else
		scr->SetElementNameUnique(newIndex, srcName);

	m_activeScreenIndex = screenIndex;
	m_selectedElementIndex = (int)newIndex;
	m_projectConfigSelected = FALSE;
	SetModified(TRUE);
	return newIndex;
}

// Удалить элемент по индексу; индексы элементов после удалённого сдвигаются на -1.
// Выделение активного экрана корректируется: удалённый элемент заменяется следующим
// (или последним), иначе индекс выделения просто уменьшается на 1.
BOOL GuProject::DeleteElement(size_t screenIndex, size_t elementIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;
	if (!scr->RemoveElement(elementIndex))
		return FALSE;

	if (screenIndex == m_activeScreenIndex && m_selectedElementIndex >= 0)
	{
		size_t sel = (size_t)m_selectedElementIndex;
		if (sel > elementIndex)
			--sel;
		else if (sel == elementIndex)
		{
			// Элемент под выделением удалён: выделяем следующий на его месте,
			// а если он был последним — предыдущий. Пустой экран — без выделения.
			if (scr->GetElementCount() == 0)
				sel = (size_t)-1;
			else if (sel >= scr->GetElementCount())
				sel = scr->GetElementCount() - 1;
		}
		m_selectedElementIndex = (sel == (size_t)-1) ? -1 : (int)sel;
	}
	SetModified(TRUE);
	return TRUE;
}

// Удалить выделенный элемент активного экрана.
// После удаления выделение остаётся на той же позиции (или на последнем элементе).
BOOL GuProject::DeleteSelectedElement()
{
	if (m_selectedElementIndex < 0)
		return FALSE;
	return DeleteElement(m_activeScreenIndex, (size_t)m_selectedElementIndex);
}

// Переместить элемент экрана (порядок = порядок отрисовки: последний — сверху).
// screenIndex — индекс экрана, fromIndex — текущий индекс элемента,
// slotIndex — позиция вставки в текущем списке (0..GetElementCount()).
// Индекс выделения пересчитывается, чтобы выделение осталось на том же элементе
// (при перетаскивании выделен сам перемещаемый элемент).
// Возвращает TRUE, если порядок изменился; FALSE при ошибке или вставке на своё место.
BOOL GuProject::MoveElement(size_t screenIndex, size_t fromIndex, size_t slotIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;

	const size_t newIndex = scr->MoveElementToSlot(fromIndex, slotIndex);
	if (newIndex == (size_t)-1)
		return FALSE;

	// Выделение хранится как индекс в активном экране — сдвигаем его вслед за элементами:
	// удаление перемещаемого элемента сдвигает индексы выше него на -1, вставка на новое
	// место — индексы от позиции вставки на +1.
	if (screenIndex == m_activeScreenIndex && m_selectedElementIndex >= 0)
	{
		size_t sel = (size_t)m_selectedElementIndex;
		if (sel == fromIndex)
			sel = newIndex;		// перемещённый элемент остаётся выделенным
		else
		{
			if (sel > fromIndex)
				--sel;
			if (sel >= newIndex)
				++sel;
		}
		m_selectedElementIndex = (int)sel;
	}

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
	// Для относительных строк база resolve — каталог .guip или exe (§7.1), не CWD процесса.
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

// Собрать снимок всех строк модели, которые пересчитываются при сохранении:
// фон и подложка каждого экрана, 4 BMP-фона каждого элемента, каталог шрифтов.
// Порядок обхода строго совпадает с RestoreAssetPathsFromSnapshot и
// RebaseAllAssetPathsInProject. Нужен для отката модели, если запись .guip не удалась
// (fixes.md P0.2: проект не должен «смотреть» в каталог, куда сохранить не смогли).
static void CollectAssetPathsSnapshot(const GuProject& project, std::vector<CString>& outPaths)
{
	outPaths.clear();
	for (size_t si = 0; si < project.GetScreenCount(); ++si)
	{
		const GuScreen* scr = project.GetScreen(si);
		if (scr == NULL)
			continue;
		outPaths.push_back(scr->GetBgImage());
		outPaths.push_back(scr->GetDesignUnderlayPath());
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			const GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			outPaths.push_back(elem->GetBgImageEn());
			outPaths.push_back(elem->GetBgImagePress());
			outPaths.push_back(elem->GetBgImageDis());
			outPaths.push_back(elem->GetBgImageAct());
		}
	}
	outPaths.push_back(project.GetFontsCatalogPath());
}

// Вернуть в модель строки путей из снимка CollectAssetPathsSnapshot.
// Если модель успела измениться по структуре (экранов/элементов больше, чем в снимке),
// лишние строки молча не восстанавливаются: снимок и модель снимаются в одной операции.
static void RestoreAssetPathsFromSnapshot(GuProject& project, const std::vector<CString>& inPaths)
{
	size_t k = 0;
	for (size_t si = 0; si < project.GetScreenCount(); ++si)
	{
		GuScreen* scr = project.GetScreen(si);
		if (scr == NULL)
			continue;
		if (k < inPaths.size())
			scr->SetBgImage(inPaths[k++]);
		if (k < inPaths.size())
			scr->SetDesignUnderlayPath(inPaths[k++]);
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			if (k < inPaths.size())
				elem->SetBgImageEn(inPaths[k++]);
			if (k < inPaths.size())
				elem->SetBgImagePress(inPaths[k++]);
			if (k < inPaths.size())
				elem->SetBgImageDis(inPaths[k++]);
			if (k < inPaths.size())
				elem->SetBgImageAct(inPaths[k++]);
		}
	}
	if (k < inPaths.size())
		project.SetFontsCatalogStoragePath(inPaths[k++]);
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
	CString catalogPath = m_fontsCatalogPath;
	RebaseAssetField(m_path, m_path, catalogPath);
	GuPathSanitizeRelativeForStorage(catalogPath);
	m_fontsCatalogPath = catalogPath;
}

// Сохранить проект в файл; при успехе запоминаем путь и снимаем флаг «изменён».
//
// Порядок важен (fixes.md P0.2): пути к ресурсам пересчитываются на каталог нового
// .guip ДО записи (в файл они попадают уже относительными), но если запись сорвалась —
// модель откатывается к снимку, а m_path остаётся прежним. Иначе проект «смотрел» бы
// в каталог, куда сохранить не удалось.
BOOL GuProject::SaveToFile(LPCTSTR path)
{
	// Каждая попытка начинается с пустой причины: иначе пользователь увидит
	// сообщение от предыдущего неудачного сохранения.
	m_lastSaveError.Empty();

	if (path == NULL || path[0] == 0)
	{
		m_lastSaveError = _T("Не задан путь файла проекта.");
		return FALSE;
	}

	// Куда писать: нормализованный путь .guip (добавляет расширение при необходимости).
	CString fullGuip;
	if (!GuPathNormalizeGuipFilePath(path, fullGuip))
		fullGuip = path;
	if (fullGuip.IsEmpty())
	{
		m_lastSaveError = _T("Не удалось определить путь файла проекта.");
		return FALSE;
	}

	// P2.18: проверить строки до пересчёта путей и записи. Иначе строка длиннее
	// предела UINT16 валит PutUtf8, и пользователь видит только «Не удалось
	// сохранить файл», не зная, какой экран/элемент править.
	CString validateError;
	if (!GuipValidateProjectStrings(*this, &validateError))
	{
		m_lastSaveError = validateError;
		return FALSE;
	}

	// Снимок путей до пересчёта — из него откатываемся при ошибке записи.
	std::vector<CString> savedAssetPaths;
	CollectAssetPathsSnapshot(*this, savedAssetPaths);

	// Первое сохранение / «Сохранить как»: resolve по старому .guip (или exe), store — каталог нового .guip.
	RebaseAllAssetPathsInProject(*this, m_path, fullGuip);
	CString catalogPath = m_fontsCatalogPath;
	RebaseAssetField(m_path, fullGuip, catalogPath);
	GuPathSanitizeRelativeForStorage(catalogPath);
	m_fontsCatalogPath = catalogPath;

	// Запись атомарная: старый файл не пострадает, при сбое вернём и пути, и m_path.
	if (!GuipSaveFile(*this, fullGuip))
	{
		RestoreAssetPathsFromSnapshot(*this, savedAssetPaths);
		// Здесь попадают только дисковые причины (нет прав/места, файл занят):
		// строки уже проверены выше, структура модели — в BuildGuipImage.
		if (m_lastSaveError.IsEmpty())
			m_lastSaveError = _T("Не удалось записать файл: нет прав, диск заполнен или файл занят.");
		return FALSE;
	}

	m_path = fullGuip;
	m_modified = FALSE;
	// Исправленные при загрузке имена уже сохранены — предупреждение сбрасываем.
	m_nameNormalizeCount = 0;
	return TRUE;
}

// «Сохранить» без выбора файла: FALSE, если документ ещё не имеет пути.
BOOL GuProject::Save()
{
	if (m_path.IsEmpty())
		return FALSE;
	return SaveToFile(m_path);
}

// Загрузить проект из файла.
//
// Чтение идёт во ВРЕМЕННЫЙ экземпляр GuProject (loaded), а текущий документ меняется
// только после успешного разбора: битый/неподдерживаемый .guip не обнуляет открытую
// работу. Раньше состояние сбрасывалось до чтения, и при сбое модель становилась пустой,
// а дерево/холст/панель свойств оставались от старого проекта (упакованные данные узлов
// дерева ссылались на несуществующие экраны — «висячий» UI, из которого выбирался
// только первый экран).
//
// path — путь к .guip (NULL/пустая строка — ошибка чтения);
// возвращает TRUE при успехе, FALSE — файл не прочитан, документ остался прежним.
BOOL GuProject::LoadFromFile(LPCTSTR path)
{
	// Временный проект начинает со значений по умолчанию: если файл не задаёт какое-то
	// поле (старая версия формата), оно останется дефолтным. Присваивание в *this в конце
	// безопасно: все члены — CString/std::vector/POD.
	GuProject loaded;

	// Ошибка чтения — текущий документ не трогаем вообще (путь, экраны, выделение).
	int normalizedNameCount = 0;
	if (!GuipLoadFile(loaded, path, &normalizedNameCount))
		return FALSE;

	// Нормализованный путь .guip (добавляет расширение при необходимости) нужен до
	// RelativizeAllAssetPaths: пути ресурсов считаются относительно каталога файла.
	CString fullGuip;
	if (!GuPathNormalizeGuipFilePath(path, fullGuip))
		fullGuip = path;
	loaded.m_path = fullGuip;
	loaded.m_modified = FALSE;
	// После загрузки не выделено ничего: ни элемент, ни корень «Настройки GUI»
	// (иначе property grid мог остаться в режиме TG_CONFIG от прошлого документа).
	loaded.ClearSelection();
	loaded.EnsureDefaultScreen();
	// Старые файлы могли содержать абсолютные пути — приводим к относительным в памяти.
	loaded.RelativizeAllAssetPaths();

	// Переносим прочитанное состояние в текущий документ одним присваиванием: каталог
	// шрифтов в loaded ещё не загружен (GuipLoadFile задаёт только путь), растры старого
	// проекта освобождает само присваивание.
	*this = loaded;
	// Растры элементов прежнего документа больше не нужны (кэш по абсолютным путям).
	GuElementBgBmpCache::ClearCache();

	m_fontCatalogMissingWarn = FALSE;
	if (m_fontsCatalogPath.IsEmpty())
	{
		m_fontCatalog.Clear();
		m_fontCatalogLoaded = FALSE;
	}
	else if (!ReloadFontCatalogFromDisk(TRUE))
		m_fontCatalogMissingWarn = TRUE;

	// P2.10: старый файл мог содержать имена не по политике C-идентификаторов —
	// они уже исправлены при чтении, но документ нужно пометить изменённым,
	// иначе исправления потеряются при закрытии без сохранения.
	m_nameNormalizeCount = normalizedNameCount;
	if (m_nameNormalizeCount > 0)
		m_modified = TRUE;
	return TRUE;
}

// Счётчик имён, исправленных при Open (см. GuProject.h).
int GuProject::ConsumeNameNormalizationWarning()
{
	const int count = m_nameNormalizeCount;
	m_nameNormalizeCount = 0;
	return count;
}

void GuProject::RemapOneFontId(GuFont& fontId, const GuFontCatalog& catalog)
{
	if (!catalog.IsLoaded())
		return;
	const BOOL wasUnset = GuFontIsUnset(fontId);
	fontId = catalog.RemapFontId(fontId, wasUnset);
}

void GuProject::SetFontsCatalogStoragePath(const CString& relativePath)
{
	m_fontsCatalogPath = relativePath;
	GuPathSanitizeRelativeForStorage(m_fontsCatalogPath);
}

void GuProject::RemapAllFontIdsAfterCatalogChange()
{
	if (!m_fontCatalog.IsLoaded())
		return;
	RemapOneFontId(m_tguiConfig.m_scrFont, m_fontCatalog);
	RemapOneFontId(m_tguiConfig.m_btnFont, m_fontCatalog);
	RemapOneFontId(m_tguiConfig.m_mbTextFont, m_fontCatalog);
	RemapOneFontId(m_tguiConfig.m_mbCaptFont, m_fontCatalog);
	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		GuScreen* scr = GetScreen(si);
		if (scr == NULL)
			continue;
		GuFont scrFont = scr->GetFont();
		RemapOneFontId(scrFont, m_fontCatalog);
		scr->SetFont(scrFont);
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			GuFont elemFont = elem->GetFont();
			RemapOneFontId(elemFont, m_fontCatalog);
			elem->SetFont(elemFont);
		}
	}
}

BOOL GuProject::ReloadFontCatalogFromDisk(BOOL remapFontIds)
{
	m_fontCatalog.Clear();
	m_fontCatalogLoaded = FALSE;
	GuFileTraceWriteF(
		_T("[project] ReloadFontCatalog remap=%s storedPath='%s' guip='%s'"),
		remapFontIds ? _T("да") : _T("нет"),
		(LPCTSTR)m_fontsCatalogPath,
		(LPCTSTR)m_path);
	if (m_fontsCatalogPath.IsEmpty())
	{
		GuFileTraceWriteF(_T("[project] каталог шрифтов в проекте не задан"));
		return TRUE;
	}

	CString absDir;
	if (!GuPathAbsoluteFromProjectDir(m_path, m_fontsCatalogPath, absDir))
	{
		GuFileTraceWriteF(_T("[project] GuPathAbsoluteFromProjectDir failed"));
		return FALSE;
	}
	DWORD attr = GetFileAttributes(absDir);
	BOOL dirOk = !absDir.IsEmpty() && attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
	if (!dirOk)
		GuFileTraceWriteF(_T("[project] каталог не найден: %s"), (LPCTSTR)absDir);
	BOOL loaded = dirOk && m_fontCatalog.LoadFromDirectory(absDir);

	// Испорченный путь из старых сборок (resolve через CWD): пробуем «fonts» рядом с .guip.
	if (!loaded)
	{
		m_fontCatalog.Clear();
		CString fallbackAbs;
		if (GuPathAbsoluteFromProjectDir(m_path, _T("fonts"), fallbackAbs))
		{
			attr = GetFileAttributes(fallbackAbs);
			if (!fallbackAbs.IsEmpty() && attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0
				&& m_fontCatalog.LoadFromDirectory(fallbackAbs))
			{
				absDir = fallbackAbs;
				loaded = TRUE;
				CString relFonts;
				if (GuPathMakeRelativeToProjectDir(m_path, fallbackAbs, relFonts))
					m_fontsCatalogPath = relFonts;
				else
					m_fontsCatalogPath = _T("fonts");
				SetModified(TRUE);
			}
		}
	}
	if (!loaded)
	{
		m_fontsCatalogResolvedAbs = absDir;
		if (m_fontsCatalogResolvedAbs.IsEmpty())
			GuPathAbsoluteFromProjectDir(m_path, m_fontsCatalogPath, m_fontsCatalogResolvedAbs);
		GuFileTraceWriteF(_T("[project] ReloadFontCatalog FAILED (см. [catalog]/[parser] выше)"));
		return FALSE;
	}

	m_fontCatalogLoaded = TRUE;
	m_fontsCatalogResolvedAbs.Empty();
	GuFileTraceWriteF(_T("[project] ReloadFontCatalog OK, m_fontCatalogLoaded=TRUE"));
	GuPathSanitizeRelativeForStorage(m_fontsCatalogPath);
	if (remapFontIds)
		RemapAllFontIdsAfterCatalogChange();
	return TRUE;
}

BOOL GuProject::SetFontsCatalogPath(const CString& pathFromUi)
{
	CString trimmed = pathFromUi;
	trimmed.Trim();
	if (trimmed.IsEmpty())
	{
		if (!m_fontsCatalogPath.IsEmpty())
			return TRUE;
		m_fontsCatalogPath.Empty();
		m_fontCatalog.Clear();
		m_fontCatalogLoaded = FALSE;
		m_fontCatalogMissingWarn = FALSE;
		SetModified(TRUE);
		return TRUE;
	}

	CString absDir;
	if (!GuPathAbsoluteFromProjectDir(m_path, trimmed, absDir))
		return FALSE;

	CString stored;
	if (!GuPathMakeRelativeToProjectDir(m_path, absDir, stored))
		stored = absDir;

	if (stored == m_fontsCatalogPath && m_fontCatalogLoaded)
		return TRUE;

	m_fontsCatalogPath = stored;
	m_fontCatalogMissingWarn = FALSE;
	m_fontCatalog.Clear();
	m_fontCatalogLoaded = FALSE;
	if (!m_fontCatalog.LoadFromDirectory(absDir))
	{
		SetModified(TRUE);
		return FALSE;
	}
	m_fontCatalogLoaded = TRUE;
	RemapAllFontIdsAfterCatalogChange();
	SetModified(TRUE);
	return TRUE;
}

BOOL GuProject::ConsumeFontCatalogMissingWarning()
{
	if (!m_fontCatalogMissingWarn)
		return FALSE;
	m_fontCatalogMissingWarn = FALSE;
	return TRUE;
}

CString GuProject::GetFontsCatalogResolvedAbsolutePath() const
{
	if (!m_fontsCatalogResolvedAbs.IsEmpty())
		return m_fontsCatalogResolvedAbs;
	return ResolveAssetPath(m_fontsCatalogPath);
}

// Текст для комбобокса/ячейки шрифта: подпись из каталога проекта.
// Id, которого нет в каталоге (мусор из старого .guip или проект с другим
// каталогом), явно помечается — иначе подпись «id N» не отличить от настоящего
// шрифта, и «неизвестный шрифт» нигде не виден (fixes.md P3.25).
CString GuProject::GetFontDisplayName(GuFont fontId) const
{
	if (GuFontIsUnset(fontId))
		return CString(_T("(не задан)"));
	if (m_fontCatalogLoaded)
	{
		if (!m_fontCatalog.ContainsId(fontId))
		{
			CString s;
			s.Format(_T("id %u (нет в каталоге)"), (unsigned)fontId);
			return s;
		}
		return m_fontCatalog.GetDisplayName(fontId);
	}
	return GuFontDisplayNameLegacy(fontId);
}

BOOL GuProject::ParseFontDisplayName(LPCTSTR name, GuFont& outFontId) const
{
	outFontId = kGuFontUnset;
	if (name == NULL || name[0] == 0)
		return FALSE;
	CString trimmed = name;
	trimmed.Trim();
	if (trimmed.IsEmpty())
		return FALSE;
	if (_tcscmp(trimmed, _T("(не задан)")) == 0)
	{
		outFontId = kGuFontUnset;
		return TRUE;
	}
	if (!m_fontCatalogLoaded)
		return GuParseFontNameLegacy(trimmed, outFontId);
	// Сначала подпись combobox (H11 → «11»); иначе «11» ошибочно станет LCDUI_FONT id 11 (H36).
	for (size_t i = 0; i < m_fontCatalog.GetEntryCount(); ++i)
	{
		const GuFontCatalogEntry* e = m_fontCatalog.GetEntry(i);
		if (e != NULL && e->m_displayName == trimmed)
		{
			outFontId = e->m_id;
			return TRUE;
		}
	}
	// Числовой LCDUI_FONT_TYPE, если строка не совпала с подписью (например id 4 без имени «4» в каталоге).
	const int asId = _ttoi(trimmed);
	if (trimmed.SpanIncluding(_T("0123456789")) == trimmed && asId >= 0 && asId <= 255
		&& m_fontCatalog.ContainsId((UINT8)asId))
	{
		outFontId = (GuFont)(UINT8)asId;
		return TRUE;
	}
	return FALSE;
}

GuFont GuProject::ResolveElementDrawFont(const GuElement* elem, const GuScreen* scr) const
{
	if (elem == NULL || !m_fontCatalogLoaded)
		return kGuFontUnset;

	GuFont font = elem->GetFont();
	if (GuFontIsUnset(font) && scr != NULL)
		font = scr->GetFont();
	if (GuFontIsUnset(font))
		font = m_tguiConfig.m_btnFont;
	if (GuFontIsUnset(font))
		font = (GuFont)m_fontCatalog.GetMinId();
	else if (!m_fontCatalog.ContainsId((UINT8)font))
		font = (GuFont)m_fontCatalog.RemapFontId((UINT8)font, FALSE);
	return font;
}

const GuLcdUiFontBitmap* GuProject::GetFontBitmapForDraw(GuFont fontId)
{
	if (!m_fontCatalogLoaded || GuFontIsUnset(fontId))
		return NULL;
	return m_fontCatalog.EnsureAndGetBitmap((UINT8)fontId);
}
