// GuProject.cpp : реализация состояния проекта и работы с файлом .guip.

#include "stdafx.h"
#include "GuProject.h"
#include "GuipFile.h"
#include "GuProjectPath.h"
#include "GuFileTrace.h"
#include "GuTypes.h"
#include "GuElement.h"
#include "GuElementBgBmp.h"
#include "GuResourceImport.h"
#include "GuIdentifier.h"
#include <algorithm>

// Единственный проект приложения (синглтон на уровне модуля).
static GuProject g_guProject;

// Пустая строка для GetLastFolder при недопустимом виде папки.
static const CString g_emptyFolder;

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
	m_selectionKind = GuSelection_None;
	m_selectionIndex = -1;
	m_selectedElements.clear();
	// Активный слой — состояние инструмента: NewDocument его не сбрасывает,
	// при запуске значение приходит из профиля приложения (Settings\ActiveCanvasLayer).
	m_activeLayer = GuCanvasLayer_Elements;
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
	m_selectionKind = GuSelection_None;
	m_selectionIndex = -1;
	m_selectedElements.clear();
	// Стартовые папки диалогов — часть .guip (v22): новый документ начинает без них.
	for (int folder = 0; folder < GuProjectFolder_Count; ++folder)
		m_lastFolders[folder].Empty();
	// Ресурсы проекта — только встроенные в .guip (v17): новый документ начинает пустым,
	// внешних каталогов/путей ресурсов нет.
	m_resources.Clear();
	m_legacyAssetsDropped = 0;
	m_nameNormalizeCount = 0;
	// Буферы стиля и элемента — сессионные: новый документ и загрузка другого
	// проекта их сбрасывают, чтобы ссылки на ресурсы из прежнего проекта
	// не применялись к новому.
	ClearStyleClipboard();
	ClearElementClipboard();
	ClearPrimitiveClipboard();
	ClearPrimitiveStyleClipboard();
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

// --- Вычисляемые идентификаторы и глобальные имена элементов ---

// id экрана = позиция в списке экранов проекта; -1 — экран не принадлежит проекту.
int GuProject::GetScreenId(const GuScreen* scr) const
{
	if (scr == NULL)
		return -1;
	for (size_t s = 0; s < m_screens.size(); ++s)
	{
		if (&m_screens[s] == scr)
			return (int)s;
	}
	return -1;
}

// id элемента = сквозной номер при обходе экранов и элементов в порядке модели.
int GuProject::GetElementId(const GuScreen* scr, size_t elementIndex) const
{
	if (scr == NULL)
		return -1;
	int id = 0;
	for (size_t s = 0; s < m_screens.size(); ++s)
	{
		const GuScreen& cur = m_screens[s];
		if (&cur == scr)
			return (elementIndex < cur.GetElementCount()) ? (id + (int)elementIndex) : -1;
		id += (int)cur.GetElementCount();
	}
	return -1;
}

size_t GuProject::GetElementCountTotal() const
{
	size_t total = 0;
	for (size_t s = 0; s < m_screens.size(); ++s)
		total += m_screens[s].GetElementCount();
	return total;
}

BOOL GuProject::IsElementNameTaken(const CString& name, const GuScreen* exceptScreen,
	size_t exceptIndex) const
{
	if (name.IsEmpty())
		return FALSE;
	for (size_t s = 0; s < m_screens.size(); ++s)
	{
		const GuScreen& scr = m_screens[s];
		for (size_t e = 0; e < scr.GetElementCount(); ++e)
		{
			if (&scr == exceptScreen && e == exceptIndex)
				continue;
			const GuElement* elem = scr.GetElement(e);
			if (elem != NULL && elem->GetElementName().CompareNoCase(name) == 0)
				return TRUE;
		}
	}
	return FALSE;
}

CString GuProject::AllocateDefaultElementName() const
{
	// Перебор ограничен общим числом элементов + 1: имён element_N столько же,
	// сколько N, поэтому среди 1..total+1 свободное найдётся гарантированно.
	const size_t total = GetElementCountTotal();
	for (size_t n = 1; n <= total + 1; ++n)
	{
		CString cand;
		cand.Format(_T("element_%u"), (unsigned)n);
		if (!IsElementNameTaken(cand, NULL, (size_t)-1))
			return cand;
	}
	return _T("element_1");	// недостижимо: граница перебора гарантирует свободное имя
}

CString GuProject::MakeUniqueElementName(const CString& desired, const GuScreen* exceptScreen,
	size_t exceptIndex) const
{
	const CString base = GuIdentifierSanitize(desired, _T("element"));
	CString baseName = base.IsEmpty() ? CString(_T("id")) : base;
	if (baseName.GetLength() > kGuIdentifierMaxLength)
		baseName = baseName.Left(kGuIdentifierMaxLength);

	// Сравнение без учёта регистра: имена элементов идут в enum TGE_<NAME>_ID,
	// где разный регистр дал бы одинаковые константы.
	CString candidate = baseName;
	for (int attempt = 0; attempt < 1000000; ++attempt)
	{
		if (!IsElementNameTaken(candidate, exceptScreen, exceptIndex))
			return candidate;
		CString suffix;
		suffix.Format(_T("_%d"), attempt + 1);
		int keep = kGuIdentifierMaxLength - suffix.GetLength();
		if (keep < 1)
			keep = 1;
		candidate = baseName.Left(keep) + suffix;
	}
	return candidate;
}

CString GuProject::SetElementNameUnique(GuScreen* scr, size_t index, const CString& desired)
{
	if (scr == NULL)
		return CString();
	GuElement* elem = scr->GetElement(index);
	if (elem == NULL)
		return CString();
	const CString unique = MakeUniqueElementName(desired, scr, index);
	elem->SetElementName(unique);
	return unique;
}

// Инвариант проекта: хотя бы один экран и валидный активный индекс.
void GuProject::EnsureDefaultScreen()
{
	if (m_screens.empty())
	{
		m_screens.push_back(GuScreen());
		// Экран создаётся по настройкам GUI, а не с палитрой Main Screen:
		// в прошивке поля TG_CONFIG копируются в TG_SCREEN при _tgui_*ScreenInit.
		ApplyTguiConfigToScreen(m_screens.back());
		m_activeScreenIndex = 0;
	}
	else if (m_activeScreenIndex >= m_screens.size())
		m_activeScreenIndex = m_screens.size() - 1;
}

// Стиль нового экрана из «Настроек GUI» (TG_CONFIG).
//
// screen — созданный экран; его поля TG_SCREEN перезаписываются дефолтами проекта:
// scrbackcolor → фон, scrtextcolor → текст по умолчанию, scrfont → шрифт экрана.
// Остальные поля (prevscreen, подложка «Дизайн», обработчики funcs) не трогаем —
// их дефолты задаёт GuScreen::ApplyDefaultScreenStyle() в конструкторе.
void GuProject::ApplyTguiConfigToScreen(GuScreen& screen) const
{
	screen.SetBackColor(m_tguiConfig.m_scrBackColor);
	screen.SetTextColor(m_tguiConfig.m_scrTextColor);
	screen.SetFont(m_tguiConfig.m_scrFont);
}

// Стиль нового элемента из «Настроек GUI» (TG_CONFIG, поля btn*).
//
// element — только что вставленный элемент (уже с геометрией и текстом-«пустышкой»);
// перезаписываются ровно те поля TG_BUTTON, которые в прошивке приходят из TG_CONFIG:
// цвета текста, фона и рамки по состояниям en/press/dis/act, шрифт, corner_radius,
// border_width. Функции, childscreen и индексы изображений остаются дефолтными.
void GuProject::ApplyTguiConfigToElement(GuElement& element) const
{
	// Цвета текста по состояниям (btntextcolor_*).
	element.SetTextColorEn(m_tguiConfig.m_btnTextColorEn);
	element.SetTextColorPress(m_tguiConfig.m_btnTextColorPress);
	element.SetTextColorDis(m_tguiConfig.m_btnTextColorDis);
	element.SetTextColorAct(m_tguiConfig.m_btnTextColorAct);

	// Цвета фона по состояниям (btnbackcolor_*).
	element.SetBackColorEn(m_tguiConfig.m_btnBackColorEn);
	element.SetBackColorPress(m_tguiConfig.m_btnBackColorPress);
	element.SetBackColorDis(m_tguiConfig.m_btnBackColorDis);
	element.SetBackColorAct(m_tguiConfig.m_btnBackColorAct);

	// Рамка задаётся явно из TG_CONFIG (btnbordercolor_*), а не «как фон»:
	// в настройках проекта у рамки своя палитра.
	element.SetBorderColorEn(m_tguiConfig.m_btnBorderColorEn);
	element.SetBorderColorPress(m_tguiConfig.m_btnBorderColorPress);
	element.SetBorderColorDis(m_tguiConfig.m_btnBorderColorDis);
	element.SetBorderColorAct(m_tguiConfig.m_btnBorderColorAct);

	element.SetFont(m_tguiConfig.m_btnFont);
	element.SetCornerRadius(m_tguiConfig.m_btnCornerRadius);
	element.SetBorderWidth(m_tguiConfig.m_btnBorderWidth);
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

// Стартовая папка диалога, сохранённая в модели; недопустимый вид — пустая строка.
const CString& GuProject::GetLastFolder(GuProjectFolderKind kind) const
{
	if ((int)kind < 0 || kind >= GuProjectFolder_Count)
		return g_emptyFolder;
	return m_lastFolders[kind];
}

// Запомнить абсолютный путь стартовой папки диалога. Относительный путь
// приводится к полному (от текущего каталога процесса); хвостовые '\\'
// убираются. Изменение папки — изменение документа: помечаем «изменён»,
// чтобы новый путь попал в .guip при следующем сохранении.
void GuProject::SetLastFolder(GuProjectFolderKind kind, const CString& folder)
{
	if ((int)kind < 0 || kind >= GuProjectFolder_Count)
		return;

	CString normalized;	// абсолютный путь папки без завершающего '\\'
	if (!folder.IsEmpty() && !GuPathNormalizeFolder(folder, normalized))
		normalized = folder;	// слишком длинный путь — оставляем как есть
	if (m_lastFolders[kind] == normalized)
		return;
	m_lastFolders[kind] = normalized;
	SetModified(TRUE);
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
	m_selectionKind = GuSelection_None;
	m_selectionIndex = -1;
	m_selectedElements.clear();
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
// Стиль (цвета фона/текста, шрифт) берётся из «Настроек GUI» (TG_CONFIG).
size_t GuProject::InsertScreenAt(size_t insertIndex)
{
	if (insertIndex > m_screens.size())
		insertIndex = m_screens.size();
	GuScreen scr;
	ApplyTguiConfigToScreen(scr);
	scr.SetName(MakeDefaultScreenName());
	m_screens.insert(m_screens.begin() + (ptrdiff_t)insertIndex, scr);
	m_activeScreenIndex = insertIndex;
	m_selectionKind = GuSelection_None;
	m_selectionIndex = -1;
	m_selectedElements.clear();
	SetModified(TRUE);
	return insertIndex;
}

// Дублировать экран: копия вставляется сразу за исходным.
// prevscreen/childscreen и параметры экрана копируются как есть (это копия,
// а не новый независимый экран); уникализируются имя экрана и имена всех
// элементов копии — они должны быть уникальны по всему проекту.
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
	// Имена элементов копии совпадают с исходным экраном (и, возможно, друг с
	// другом), поэтому после вставки каждому подбираем свободное имя по проекту
	// (как при DuplicateElement: element_1 → element_1_1, …). Обрабатываем по
	// порядку: уже переименованные элементы копии учитываются при выборе
	// следующих, поэтому дубликаты получают разные суффиксы.
	GuScreen* dst = GetScreen(insertIndex);
	if (dst != NULL)
	{
		for (size_t e = 0; e < dst->GetElementCount(); ++e)
		{
			GuElement* elem = dst->GetElement(e);
			if (elem == NULL)
				continue;
			const CString oldName = elem->GetElementName();
			if (oldName.IsEmpty())
				elem->SetElementName(AllocateDefaultElementName());
			else
				SetElementNameUnique(dst, e, oldName);
		}
	}
	m_activeScreenIndex = insertIndex;
	m_selectionKind = GuSelection_None;
	m_selectionIndex = -1;
	m_selectedElements.clear();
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
	m_selectionKind = GuSelection_None;
	m_selectionIndex = -1;
	m_selectedElements.clear();
	SetModified(TRUE);
	return TRUE;
}

// Перейти к предыдущему экрану; FALSE — уже первый.
BOOL GuProject::SelectPrevScreen()
{
	if (m_activeScreenIndex == 0)
		return FALSE;
	--m_activeScreenIndex;
	// Выделение объекта принадлежало прежнему экрану; выбор «Настройки GUI»
	// (GuSelection_Config) сохраняется — как и раньше.
	if (m_selectionKind == GuSelection_Element || m_selectionKind == GuSelection_Primitive)
	{
		m_selectionKind = GuSelection_None;
		m_selectionIndex = -1;
		m_selectedElements.clear();
	}
	return TRUE;
}

// Перейти к следующему экрану; FALSE — уже последний.
BOOL GuProject::SelectNextScreen()
{
	if (m_activeScreenIndex + 1 >= m_screens.size())
		return FALSE;
	++m_activeScreenIndex;
	// См. SelectPrevScreen: сбрасываем только объектное выделение.
	if (m_selectionKind == GuSelection_Element || m_selectionKind == GuSelection_Primitive)
	{
		m_selectionKind = GuSelection_None;
		m_selectionIndex = -1;
		m_selectedElements.clear();
	}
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
		// У нового элемента текст занимает весь элемент, стиль — по умолчанию
		// (SyncAfterNewPlacement), затем цвета/шрифт/граница из «Настроек GUI».
		elem->SyncAfterNewPlacement();
		ApplyTguiConfigToElement(*elem);
		elem->SetElementName(AllocateDefaultElementName());
		// «Дизайн» хранится на экране отдельно; у нового элемента — явные дефолты.
		scr->ResetElementDesignDefaults(index);
	}
	m_activeScreenIndex = screenIndex;
	m_selectionKind = GuSelection_Element;
	m_selectionIndex = (int)index;
	m_selectedElements.assign(1, (int)index);
	SetModified(TRUE);
	return index;
}

// Дублировать элемент: копия вставляется сразу за исходным (ниже строкой в дереве,
// выше в порядке отрисовки). Настройки группы «Дизайн» тоже копируются;
// функции-колбэки (funcs.*) не копируются — у копии дефолты нового элемента
// (paint/process — Default, press/longpress — None, имена custom пустые).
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
	GuElement copy = *srcElem;
	// Колбэки не переносятся в новый элемент (та же политика, что у буфера элемента).
	copy.ResetCallbacksToDefaults();
	const CString srcName = srcElem->GetElementName();
	const GuElementDesignData designCopy = scr->GetElementDesignData(elementIndex);

	const size_t newIndex = scr->InsertElement(elementIndex + 1);
	GuElement* dstElem = scr->GetElement(newIndex);
	if (dstElem == NULL)
		return (size_t)-1;
	*dstElem = copy;
	scr->GetElementDesignData(newIndex) = designCopy;
	// Имя уникализируем по всему проекту: element_1 → element_1_1 и т.д.
	if (srcName.IsEmpty())
		dstElem->SetElementName(AllocateDefaultElementName());
	else
		SetElementNameUnique(scr, newIndex, srcName);

	m_activeScreenIndex = screenIndex;
	m_selectionKind = GuSelection_Element;
	m_selectionIndex = (int)newIndex;
	m_selectedElements.assign(1, (int)newIndex);
	SetModified(TRUE);
	return newIndex;
}

// Снять стиль элемента elementIndex экрана screenIndex в буфер «Копировать стиль».
// Копировать можно и зафиксированный элемент: чтение модель не меняет, а сам снимок
// от элемента не зависит (переживает его удаление и последующие правки).
// FALSE — такого экрана/элемента нет (буфер не меняется).
BOOL GuProject::CopyElementStyle(size_t screenIndex, size_t elementIndex)
{
	const GuScreen* scr = GetScreen(screenIndex);
	const GuElement* elem = (scr != NULL) ? scr->GetElement(elementIndex) : NULL;
	if (elem == NULL)
		return FALSE;
	m_styleClipboard.CaptureFrom(*elem);
	m_styleClipboardValid = TRUE;
	return TRUE;
}

// Применить стиль из буфера к элементу elementIndex экрана screenIndex.
// Работает как со снимком (копируемый набор полей GuElementStyle гарантирует, что
// имя, геометрия, текст, функции, childscreen и «Дизайн» цели
// не изменятся). Зафиксированный элемент отключён: у него правится только «Дизайн».
// Ссылки на шрифт/изображения проверяются по таблицам проекта — ресурс мог быть
// удалён после копирования (в модели он ремапится, а в снимке остаётся старый индекс).
BOOL GuProject::PasteElementStyle(size_t screenIndex, size_t elementIndex)
{
	if (!m_styleClipboardValid)
		return FALSE;
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;
	GuElement* elem = scr->GetElement(elementIndex);
	if (elem == NULL)
		return FALSE;
	if (scr->GetElementDesignLocked(elementIndex))
		return FALSE;

	// Копия снимка: разблокируем/исправляем ссылки, не портя буфер — им ещё будут
	// вставлять в следующие элементы.
	GuElementStyle style = m_styleClipboard;
	style.SanitizeResourceRefs(m_resources.GetFontCount(), m_resources.GetImageCount());

	// Повторная вставка того же стиля не меняет модель — не помечаем документ изменённым.
	GuElementStyle before;
	before.CaptureFrom(*elem);
	if (before.SameAs(style))
		return TRUE;

	style.ApplyTo(*elem);
	SetModified(TRUE);
	return TRUE;
}

// Применить стиль из буфера ко всем выделенным элементам активного экрана.
// Сначала проверяются все индексы и фиксация: при отказе модель не меняется
// частично (инвариант групповых команд). Само применение идёт через
// PasteElementStyle — с проверкой ссылок на ресурсы и SameAs для SetModified.
BOOL GuProject::PasteElementStyleToSelectedElements()
{
	if (!m_styleClipboardValid)
		return FALSE;
	if (m_selectionKind != GuSelection_Element || m_selectedElements.empty())
		return FALSE;
	GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
		return FALSE;

	// Проверка до любых правок: невалидный индекс или зафиксированный в группе —
	// отказ целиком (у зафиксированного правится только группа «Дизайн»).
	for (size_t i = 0; i < m_selectedElements.size(); ++i)
	{
		const size_t idx = (size_t)m_selectedElements[i];
		if (idx >= scr->GetElementCount())
			return FALSE;
		if (scr->GetElementDesignLocked(idx))
			return FALSE;
	}

	const size_t screenIndex = m_activeScreenIndex;
	for (size_t i = 0; i < m_selectedElements.size(); ++i)
	{
		if (!PasteElementStyle(screenIndex, (size_t)m_selectedElements[i]))
			return FALSE;
	}
	return TRUE;
}

// Очистить буфер стиля элемента.
void GuProject::ClearStyleClipboard()
{
	m_styleClipboard = GuElementStyle();
	m_styleClipboardValid = FALSE;
}

// Снять копию элемента elementIndex экрана screenIndex в буфер «Копировать».
// Копируются свойства GuElement (кроме функций-колбэков) и «Состояние отображения»
// группы «Дизайн»; флаг «Зафиксирован» не копируется (при вставке новый элемент
// всегда свободен). Копировать можно и зафиксированный элемент — чтение модель не меняет.
// FALSE — такого экрана/элемента нет (буфер не меняется).
BOOL GuProject::CopyElement(size_t screenIndex, size_t elementIndex)
{
	const GuScreen* scr = GetScreen(screenIndex);
	const GuElement* elem = (scr != NULL) ? scr->GetElement(elementIndex) : NULL;
	if (elem == NULL)
		return FALSE;
	m_elementClipboard = *elem;

	// Функции-колбэки элемента не копируются: у вставленного элемента будут
	// дефолты нового (как в GuElement::ApplyDefaultStyle). Сбрасываем прямо
	// в снимке, чтобы при вставке применялись именно эти значения.
	m_elementClipboard.ResetCallbacksToDefaults();

	m_elementClipboardPreviewState = scr->GetElementDesignPreviewState(elementIndex);
	m_elementClipboardValid = TRUE;
	return TRUE;
}

// Вставить новый элемент из буфера на экран screenIndex в конец списка (поверх
// остальных) с центром в точке (centerLogicalX, centerLogicalY). Геометрия
// строится от размера скопированного элемента, затем привязка к сетке и клэмп
// к дисплею — тем же путём, что у нового элемента (InsertElementOnScreen).
// Имя копируется и делается уникальным на экране (как при дублировании).
// Возвращает индекс нового элемента или (size_t)-1 при пустом буфере/нет экрана.
size_t GuProject::PasteElement(size_t screenIndex, int centerLogicalX, int centerLogicalY)
{
	if (!m_elementClipboardValid)
		return (size_t)-1;
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return (size_t)-1;

	// Готовим копию в локальной переменной: буфер не должен меняться от
	// санитизации и позиционирования — им ещё будут вставлять в другие экраны.
	GuElement elem = m_elementClipboard;

	// Ссылки на встроенные ресурсы проверяем по актуальным таблицам проекта:
	// после копирования ресурс могли удалить (в модели он ремапится, в буфере — нет).
	if (!GuFontIsUnset(elem.GetFont())
		&& (size_t)elem.GetFont() >= m_resources.GetFontCount())
		elem.SetFont(kGuFontUnset);
	if (!GuImageIsNone(elem.GetBgImageEnIndex())
		&& (size_t)elem.GetBgImageEnIndex() >= m_resources.GetImageCount())
		elem.SetBgImageEnIndex(kGuImageNone);
	if (!GuImageIsNone(elem.GetBgImagePressIndex())
		&& (size_t)elem.GetBgImagePressIndex() >= m_resources.GetImageCount())
		elem.SetBgImagePressIndex(kGuImageNone);
	if (!GuImageIsNone(elem.GetBgImageDisIndex())
		&& (size_t)elem.GetBgImageDisIndex() >= m_resources.GetImageCount())
		elem.SetBgImageDisIndex(kGuImageNone);
	if (!GuImageIsNone(elem.GetBgImageActIndex())
		&& (size_t)elem.GetBgImageActIndex() >= m_resources.GetImageCount())
		elem.SetBgImageActIndex(kGuImageNone);

	// childscreen ссылается на имя экрана проекта: если экран удалили после
	// копирования, ссылку обнуляем (модель делает то же при DeleteScreen).
	if (!elem.GetChildScreenName().IsEmpty())
	{
		BOOL screenFound = FALSE;
		for (size_t si = 0; si < m_screens.size(); ++si)
		{
			const GuScreen& s = m_screens[si];
			if (s.GetName() == elem.GetChildScreenName())
			{
				screenFound = TRUE;
				break;
			}
		}
		if (!screenFound)
			elem.SetChildScreenName(CString());
	}

	// Квадрат/прямоугольник вокруг точки вставки: центр нового элемента — в точке.
	const int w = elem.GetWidth();
	const int h = elem.GetHeight();
	const int halfW = w / 2;
	const int halfH = h / 2;
	GuRect rc;
	rc.left = (INT16)(centerLogicalX - halfW);
	rc.top = (INT16)(centerLogicalY - halfH);
	rc.right = (INT16)(rc.left + w - 1);
	rc.bottom = (INT16)(rc.top + h - 1);
	// Как при создании/перетаскивании: левый верхний угол — к узлу сетки (если включена).
	if (m_gridSnapEnabled && m_gridSize > 1)
		GuRectSnapMove(rc, (int)m_gridSize);
	GuRectClampToDisplay(rc, m_displayWidth, m_displayHeight);
	elem.SetPosition(rc);

	// Вставка в конец списка: новый элемент рисуется поверх остальных и стоит
	// последней строкой в ветке «Элементы». «Дизайн» вставляется с дефолтами.
	const size_t newIndex = scr->InsertElement(scr->GetElementCount());
	GuElement* dst = scr->GetElement(newIndex);
	if (dst == NULL)
		return (size_t)-1;
	*dst = elem;
	// Имя: как при дублировании — сохраняем исходное, при совпадении добавляем суффикс.
	if (dst->GetElementName().IsEmpty())
		dst->SetElementName(AllocateDefaultElementName());
	else
		SetElementNameUnique(scr, newIndex, dst->GetElementName());
	// «Состояние отображения» копируется, «Зафиксирован» — всегда FALSE.
	scr->SetElementDesignPreviewState(newIndex, m_elementClipboardPreviewState);
	scr->SetElementDesignLocked(newIndex, FALSE);

	m_activeScreenIndex = screenIndex;
	m_selectionKind = GuSelection_Element;
	m_selectionIndex = (int)newIndex;
	m_selectedElements.assign(1, (int)newIndex);
	SetModified(TRUE);
	return newIndex;
}

// Очистить буфер элемента.
void GuProject::ClearElementClipboard()
{
	m_elementClipboard = GuElement();
	m_elementClipboardPreviewState = GuVisualState_En;
	m_elementClipboardValid = FALSE;
}

// Удалить элемент по индексу; индексы элементов после удалённого сдвигаются на -1.
// Выделение активного экрана корректируется: если удалён невыделенный элемент,
// индекс выделения просто уменьшается на 1 (если удалённый был выше), а удаление
// выделенного элемента снимает выделение — никакой другой элемент не выделяется
// (дерево в этом случае подсвечивает текущий экран).
BOOL GuProject::DeleteElement(size_t screenIndex, size_t elementIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;
	if (!scr->RemoveElement(elementIndex))
		return FALSE;

	if (screenIndex == m_activeScreenIndex && m_selectionKind == GuSelection_Element)
	{
		// Пересчитать набор множественного выделения: удалённый убрать, индексы
		// выше него сдвинуть на -1.
		std::vector<int> updated;
		updated.reserve(m_selectedElements.size());
		for (size_t k = 0; k < m_selectedElements.size(); ++k)
		{
			int idx = m_selectedElements[k];
			if (idx == (int)elementIndex)
				continue;
			if (idx > (int)elementIndex)
				--idx;
			if (idx >= 0)
				updated.push_back(idx);
		}
		m_selectedElements.swap(updated);

		int sel = m_selectionIndex;
		if (sel > (int)elementIndex)
			--sel;
		else if (sel == (int)elementIndex)
		{
			// Выделенный элемент удалён: снимаем выделение целиком, чтобы
			// выделенным не становился следующий/предыдущий элемент.
			sel = -1;
			m_selectionKind = GuSelection_None;
			m_selectedElements.clear();
		}
		m_selectionIndex = sel;
	}
	SetModified(TRUE);
	return TRUE;
}

// TRUE — элемент с индексом index входит в текущее одиночное/групповое выделение.
BOOL GuProject::IsElementSelected(int index) const
{
	if (m_selectionKind != GuSelection_Element || index < 0)
		return FALSE;
	for (size_t i = 0; i < m_selectedElements.size(); ++i)
	{
		if (m_selectedElements[i] == index)
			return TRUE;
	}
	return FALSE;
}

// TRUE — хотя бы один из выбранных элементов зафиксирован. Нужно для блокировки
// групповых операций (перемещение, удаление, правка свойств, кроме «Зафиксирован»).
BOOL GuProject::HasLockedSelectedElement() const
{
	if (m_selectionKind != GuSelection_Element)
		return FALSE;
	const GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
		return FALSE;
	for (size_t i = 0; i < m_selectedElements.size(); ++i)
	{
		if (scr->GetElementDesignLocked((size_t)m_selectedElements[i]))
			return TRUE;
	}
	return FALSE;
}

// Ctrl+клик по элементу: переключить его участие в выделении.
// Первый выбор создаёт одиночное выделение; снятие последнего снимает выделение;
// primary — вновь добавленный элемент либо первый оставшийся в наборе.
void GuProject::ToggleElementSelection(int index)
{
	const GuScreen* scr = GetActiveScreen();
	if (scr == NULL || index < 0 || (size_t)index >= scr->GetElementCount())
	{
		if (m_selectionKind == GuSelection_Element)
			ClearSelection();
		return;
	}

	if (m_selectionKind != GuSelection_Element)
	{
		m_selectionKind = GuSelection_Element;
		m_selectionIndex = index;
		m_selectedElements.assign(1, index);
		return;
	}

	std::vector<int>::iterator it = std::find(m_selectedElements.begin(), m_selectedElements.end(), index);
	if (it != m_selectedElements.end())
	{
		m_selectedElements.erase(it);
		if (m_selectedElements.empty())
		{
			m_selectionKind = GuSelection_None;
			m_selectionIndex = -1;
			return;
		}
		if (m_selectionIndex == index)
			m_selectionIndex = m_selectedElements.front();
		return;
	}

	m_selectedElements.push_back(index);
	std::sort(m_selectedElements.begin(), m_selectedElements.end());
	m_selectionIndex = index;
}

// Удалить все выбранные элементы активного экрана (групповое удаление).
// Удаление идёт с конца списка, чтобы индексы ещё не удалённых не сдвигались.
// Зафиксированный в группе блокирует операцию целиком; после успеха выделение снято.
BOOL GuProject::DeleteSelectedElements()
{
	if (m_selectionKind != GuSelection_Element || m_selectedElements.empty())
		return FALSE;
	GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
		return FALSE;

	// Проверка до любых изменений: невалидный индекс или фиксация — отказ без правок.
	for (size_t i = 0; i < m_selectedElements.size(); ++i)
	{
		const size_t idx = (size_t)m_selectedElements[i];
		if (idx >= scr->GetElementCount())
			return FALSE;
		if (scr->GetElementDesignLocked(idx))
			return FALSE;
	}
	for (size_t i = m_selectedElements.size(); i > 0; --i)
	{
		if (!scr->RemoveElement((size_t)m_selectedElements[i - 1]))
			return FALSE;
	}
	m_selectionKind = GuSelection_None;
	m_selectionIndex = -1;
	m_selectedElements.clear();
	SetModified(TRUE);
	return TRUE;
}

// Переместить выбранные элементы на передний план (toFront = TRUE) или на задний.
// Модель экрана стабильно переставляет группы; здесь обновляются индексы
// и primary, чтобы выделение осталось на тех же элементах.
BOOL GuProject::MoveSelectedElementsToFront()
{
	if (m_selectionKind != GuSelection_Element || m_selectedElements.empty())
		return FALSE;
	GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
		return FALSE;

	// Снимок выделения ДО перестановки: по нему сопоставляем primary с новым индексом.
	const int oldPrimary = m_selectionIndex;
	std::vector<size_t> selected;
	selected.reserve(m_selectedElements.size());
	for (size_t i = 0; i < m_selectedElements.size(); ++i)
		selected.push_back((size_t)m_selectedElements[i]);

	std::vector<size_t> newIndices;
	if (!scr->ReorderElementsStable(selected, TRUE, &newIndices))
		return FALSE;

	// newIndices соответствуют selected в том же порядке (выбранные сохраняют
	// взаимный порядок), поэтому новый primary ищем по той же позиции.
	size_t primaryPos = 0;
	for (; primaryPos < selected.size(); ++primaryPos)
	{
		if ((int)selected[primaryPos] == oldPrimary)
			break;
	}
	m_selectedElements.clear();
	for (size_t i = 0; i < newIndices.size(); ++i)
		m_selectedElements.push_back((int)newIndices[i]);
	if (primaryPos < newIndices.size())
		m_selectionIndex = (int)newIndices[primaryPos];
	SetModified(TRUE);
	return TRUE;
}

BOOL GuProject::MoveSelectedElementsToBack()
{
	if (m_selectionKind != GuSelection_Element || m_selectedElements.empty())
		return FALSE;
	GuScreen* scr = GetActiveScreen();
	if (scr == NULL)
		return FALSE;

	const int oldPrimary = m_selectionIndex;
	std::vector<size_t> selected;
	selected.reserve(m_selectedElements.size());
	for (size_t i = 0; i < m_selectedElements.size(); ++i)
		selected.push_back((size_t)m_selectedElements[i]);

	std::vector<size_t> newIndices;
	if (!scr->ReorderElementsStable(selected, FALSE, &newIndices))
		return FALSE;

	size_t primaryPos = 0;
	for (; primaryPos < selected.size(); ++primaryPos)
	{
		if ((int)selected[primaryPos] == oldPrimary)
			break;
	}
	m_selectedElements.clear();
	for (size_t i = 0; i < newIndices.size(); ++i)
		m_selectedElements.push_back((int)newIndices[i]);
	if (primaryPos < newIndices.size())
		m_selectionIndex = (int)newIndices[primaryPos];
	SetModified(TRUE);
	return TRUE;
}

// Удалить выделенный элемент активного экрана.
// После удаления выделение снимается (см. DeleteElement) — никакой другой не выделяется.
BOOL GuProject::DeleteSelectedElement()
{
	if (m_selectionKind != GuSelection_Element || m_selectionIndex < 0)
		return FALSE;
	return DeleteElement(m_activeScreenIndex, (size_t)m_selectionIndex);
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

	// Выделение хранится как набор индексов активного экрана — сдвигаем каждый:
	// удаление перемещаемого элемента сдвигает индексы выше него на -1, вставка на новое
	// место — индексы от позиции вставки на +1.
	if (screenIndex == m_activeScreenIndex && m_selectionKind == GuSelection_Element)
	{
		// Пересчёт одного индекса по той же формуле, что и у primary.
		for (size_t k = 0; k < m_selectedElements.size(); ++k)
		{
			size_t idx = (size_t)m_selectedElements[k];
			if (idx == fromIndex)
				idx = newIndex;
			else
			{
				if (idx > fromIndex)
					--idx;
				if (idx >= newIndex)
					++idx;
			}
			m_selectedElements[k] = (int)idx;
		}
		std::sort(m_selectedElements.begin(), m_selectedElements.end());

		size_t sel = (size_t)m_selectionIndex;
		if (sel == fromIndex)
			sel = newIndex;		// перемещённый элемент остаётся выделенным
		else
		{
			if (sel > fromIndex)
				--sel;
			if (sel >= newIndex)
				++sel;
		}
		m_selectionIndex = (int)sel;
	}

	SetModified(TRUE);
	return TRUE;
}

// ============================================================================
// Примитивы фона (.guip v18, plan.md §7.3)
// ============================================================================

// Цвета и шрифт нового примитива из «Настроек GUI» (TG_CONFIG). Для фигур берутся
// цвета состояния Enabled — так же, как элемент по умолчанию получает btn*_en.
// Текст — часть фона, поэтому берёт экранные scrtextcolor/scrbackcolor/scrfont
// (в TG_CONFIG текст экрана и его фон — отдельная пара полей).
void GuProject::ApplyTguiConfigToPrimitive(GuPrimitive& primitive) const
{
	if (primitive.kind == GuPrim_Text)
	{
		primitive.colorBorder = m_tguiConfig.m_scrTextColor;	// scrtextcolor — цвет текста
		primitive.colorFill = m_tguiConfig.m_scrBackColor;		// scrbackcolor — цвет фона
		primitive.font = m_tguiConfig.m_scrFont;				// scrfont
		return;
	}
	// У изображения цвета TG_CONFIG не используются (оно рисуется картинкой),
	// но заполнение безопасно: валидация всё равно не использует эти поля.
	primitive.colorFill = m_tguiConfig.m_btnBackColorEn;	// btnbackcolor_en
	primitive.colorBorder = m_tguiConfig.m_btnBorderColorEn;	// btnbordercolor_en
}

// Пиксельные размеры изображения ресурса IMAGE (ширина/высота, px).
BOOL GuProject::GetImagePixelSize(UINT16 imageIndex, UINT& outWidth, UINT& outHeight) const
{
	outWidth = 0;
	outHeight = 0;
	if (GuImageIsNone(imageIndex))
		return FALSE;
	const GuImageResource* image = m_resources.GetImage((size_t)imageIndex);
	if (image == NULL)
		return FALSE;
	UINT32 w = 0;
	UINT32 h = 0;
	if (!GuImageReadPixelSize(image->m_bytes, w, h))
		return FALSE;
	outWidth = (UINT)w;
	outHeight = (UINT)h;
	return TRUE;
}

// Синхронизировать геометрию примитива-изображения с размером его картинки.
// x1/y1 — позиция (левый верх), x2/y2 — включительные правый/нижний края:
// ширина = x2-x1+1, высота = y2-y1+1. Размер не редактируется пользователем.
void GuProject::SyncImagePrimitiveGeometry(GuPrimitive& prim) const
{
	if (prim.kind != GuPrim_Image)
		return;

	// Ссылка на несуществующую запись таблицы IMAGE после загрузки/удаления:
	// обнуляем её (инвариант ссылок-ресурсов), геометрию оставляем как есть.
	if (!GuImageIsNone(prim.imageIndex)
		&& (size_t)prim.imageIndex >= m_resources.GetImageCount())
	{
		prim.imageIndex = kGuImageNone;
		return;
	}

	UINT imgW = 0;
	UINT imgH = 0;
	if (!GetImagePixelSize(prim.imageIndex, imgW, imgH))
		return;

	// Реальные размеры ограничены kMaxBmpDimensionPx (4096), поэтому в INT16
	// помещаются; страховка на случай будущего увеличения предела.
	const int w = (int)min(imgW, (UINT)0x7FFF);
	const int h = (int)min(imgH, (UINT)0x7FFF);
	const int left = (int)prim.x1;
	const int top = (int)prim.y1;
	prim.x2 = (INT16)min(left + w - 1, 0x7FFF);
	prim.y2 = (INT16)min(top + h - 1, 0x7FFF);
}

// Собрать примитив вида kind с центром (centerX, centerY).
//
// Габарит — квадрат kNewPrimitiveSize × kNewPrimitiveSize, как у нового элемента.
// Порядок: квадрат → привязка к сетке (тем же GuRectSnapMove, что при вставке
// элемента) → клэмп к дисплею → видовая геометрия → нормализация
// GuPrimitiveValidateAndClamp. Привязка двигает левый верхний угол, поэтому все
// виды «съезжают» на сетку одинаково, а не по-разному.
GuPrimitive GuProject::MakeDefaultPrimitive(GuPrimitiveKind kind, int centerX, int centerY) const
{
	const int sz = kNewPrimitiveSize;

	// Квадрат вокруг точки вставки (границы включительные: правая = left + sz - 1).
	// Исключения:
	//   * текст: в квадрат 20×20 не влезает даже короткая надпись, поэтому
	//     регион по умолчанию шире (80×20, но не больше дисплея);
	//   * изображение: размер равен размеру выбранной картинки (первая запись
	//     таблицы IMAGE; если картинок нет — квадрат 20×20 как заглушка).
	int szW = sz;
	int szH = sz;
	UINT16 imageIndex = kGuImageNone;
	if (kind == GuPrim_Text)
	{
		szW = min(kNewTextPrimitiveWidth, max(1, (int)m_displayWidth));
		szH = min(sz, max(1, (int)m_displayHeight));
	}
	else if (kind == GuPrim_Image)
	{
		if (m_resources.GetImageCount() > 0)
		{
			imageIndex = 0;
			UINT imgW = 0;
			UINT imgH = 0;
			if (GetImagePixelSize(imageIndex, imgW, imgH))
			{
				szW = (int)min(imgW, (UINT)0x7FFF);
				szH = (int)min(imgH, (UINT)0x7FFF);
			}
		}
	}
	GuRect rc;
	rc.left = (INT16)(centerX - szW / 2);
	rc.top = (INT16)(centerY - szH / 2);
	rc.right = (INT16)(rc.left + szW - 1);
	rc.bottom = (INT16)(rc.top + szH - 1);

	// Привязка к сетке — свойство редактора (как у перетаскивания мышью), а не
	// свойство примитива. Шаг 0/1 не даёт meaningful-линий, поэтому не применяется.
	if (m_gridSnapEnabled && m_gridSize > 1)
		GuRectSnapMove(rc, (int)m_gridSize);

	if (kind == GuPrim_Image)
	{
		// Размер изображения не уменьшается под дисплей: двигаем только позицию
		// (если картинка больше дисплея — прижимаем к левому/верхнему краю).
		const int dispW = max(1, (int)m_displayWidth);
		const int dispH = max(1, (int)m_displayHeight);
		const int maxLeft = (szW < dispW) ? (dispW - szW) : 0;
		const int maxTop = (szH < dispH) ? (dispH - szH) : 0;
		int left = (int)rc.left;
		int top = (int)rc.top;
		if (left < 0)
			left = 0;
		if (left > maxLeft)
			left = maxLeft;
		if (top < 0)
			top = 0;
		if (top > maxTop)
			top = maxTop;
		rc.left = (INT16)left;
		rc.top = (INT16)top;
		rc.right = (INT16)(left + szW - 1);
		rc.bottom = (INT16)(top + szH - 1);
	}
	else
		GuRectClampToDisplay(rc, m_displayWidth, m_displayHeight);

	GuPrimitive prim;
	prim.kind = (UINT8)kind;
	// У линии заливки нет (FillLine в библиотеке не существует), у остальных
	// фигур новый примитив сразу виден: заливка + контур 1 px. У текста
	// «фигуры» нет — только залитый регион, поэтому style = Fill. У изображения
	// тоже нет контура/скругления: style = Fill (валидация обнуляет остальное).
	if (kind == GuPrim_Line)
		prim.style = (UINT8)GuPrimStyle_Border;
	else if (kind == GuPrim_Text || kind == GuPrim_Image)
		prim.style = (UINT8)GuPrimStyle_Fill;
	else
		prim.style = (UINT8)(GuPrimStyle_Fill | GuPrimStyle_Border);
	prim.flags = 0;
	prim.reserved = 0;
	prim.borderWidth = 1;	// толщина контура по умолчанию, px
	prim.radius = 0;
	prim.imageIndex = imageIndex;
	ApplyTguiConfigToPrimitive(prim);

	// Видовая геометрия из общего квадрата.
	switch (kind)
	{
	case GuPrim_Text:
		// Регион текста — прямоугольник; подпись и выравнивание по умолчанию.
		// Шрифт/цвета уже заданы ApplyTguiConfigToPrimitive.
		prim.x1 = rc.left;
		prim.y1 = rc.top;
		prim.x2 = rc.right;
		prim.y2 = rc.bottom;
		prim.text = _T("Текст");
		prim.alignH = GuAlignH_Left;
		prim.alignV = GuAlignV_Top;
		prim.borderWidth = 0;
		break;
	case GuPrim_Image:
		// Изображение: левый верх и размер картинки; ширину/высоту пользователь
		// не меняет (read only), поэтому x2/y2 всегда производны от пикселей.
		prim.x1 = rc.left;
		prim.y1 = rc.top;
		prim.x2 = rc.right;
		prim.y2 = rc.bottom;
		prim.borderWidth = 0;
		prim.imageIndex = imageIndex;
		SyncImagePrimitiveGeometry(prim);
		break;
	case GuPrim_Circle:
	{
		// Центр квадрата и радиус 10: описанный квадрат круга — 21×21 px.
		// Значение 1 px разницы с «квадратом 20» некритично, а чётный радиус
		// (2r+1) не даёт «двух центров» — так же считает библиотека.
		prim.radius = (UINT16)(sz / 2);
		prim.x1 = (INT16)(((int)rc.left + (int)rc.right) / 2);
		prim.y1 = (INT16)(((int)rc.top + (int)rc.bottom) / 2);
		prim.x2 = 0;
		prim.y2 = 0;
		break;
	}
	case GuPrim_Line:
		// Горизонтальный отрезок по средней строке квадрата: длина == ширина квадрата.
		prim.x1 = rc.left;
		prim.y1 = (INT16)(((int)rc.top + (int)rc.bottom) / 2);
		prim.x2 = rc.right;
		prim.y2 = prim.y1;
		break;
	default:
		// Прямоугольник: углы квадрата как есть (radius = 0 — прямые углы).
		prim.x1 = rc.left;
		prim.y1 = rc.top;
		prim.x2 = rc.right;
		prim.y2 = rc.bottom;
		break;
	}

	// Дисплей мог оказаться меньше квадрата или курсор — у края: нормализация
	// гарантирует, что в модель попадёт валидная запись (§5.6).
	GuPrimitiveValidateAndClamp(prim, m_displayWidth, m_displayHeight);
	return prim;
}

// Вставить примитив на активный экран. Экран уже активен, но путь идёт через
// InsertPrimitiveOnScreen — единая точка создания (и для будущего тулбара).
size_t GuProject::AddPrimitiveOnActiveScreen(GuPrimitiveKind kind, int centerX,
	int centerY, size_t insertIndex)
{
	return InsertPrimitiveOnScreen(m_activeScreenIndex, kind, centerX, centerY, insertIndex);
}

// Вставить примитив на экран screenIndex. Новый примитив становится выделенным,
// экран — активным, документ — изменённым (как у InsertElementOnScreen).
size_t GuProject::InsertPrimitiveOnScreen(size_t screenIndex, GuPrimitiveKind kind,
	int centerX, int centerY, size_t insertIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return (size_t)-1;
	if (kind >= GuPrim_KindCount)
		return (size_t)-1;

	GuPrimitive prim = MakeDefaultPrimitive(kind, centerX, centerY);
	// Запись, которую нельзя исправить (например дисплей меньше круга), не создаём.
	if (!GuPrimitiveValidateAndClamp(prim, m_displayWidth, m_displayHeight))
		return (size_t)-1;

	const size_t index = scr->InsertPrimitiveAt(insertIndex, prim);
	m_activeScreenIndex = screenIndex;
	m_selectionKind = GuSelection_Primitive;
	m_selectionIndex = (int)index;
	m_selectedElements.clear();
	SetModified(TRUE);
	return index;
}

// Дублировать примитив: копия вставляется сразу за исходной, то есть выше неё
// в порядке перекрытия. Выделение переходит на копию (как у DuplicateElement).
size_t GuProject::DuplicatePrimitive(size_t screenIndex, size_t primitiveIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return (size_t)-1;
	const GuPrimitive* src = scr->GetPrimitive(primitiveIndex);
	if (src == NULL)
		return (size_t)-1;

	GuPrimitive copy = *src;
	// Копия — новый объект: снимаем фиксацию, иначе её нельзя будет сразу двигать.
	copy.flags &= (UINT8)~kGuPrimitiveFlagLocked;
	GuPrimitiveValidateAndClamp(copy, m_displayWidth, m_displayHeight);

	const size_t index = scr->InsertPrimitiveAt(primitiveIndex + 1, copy);
	m_activeScreenIndex = screenIndex;
	m_selectionKind = GuSelection_Primitive;
	m_selectionIndex = (int)index;
	m_selectedElements.clear();
	SetModified(TRUE);
	return index;
}

// Удалить примитив: индексы выше удалённого уменьшаются на 1, а удалённый под
// выделением заменяется следующим на его месте (или последним). В отличие от
// DeleteElement, снятие выделения здесь не делается — правило для элементов.
BOOL GuProject::DeletePrimitive(size_t screenIndex, size_t primitiveIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;
	if (!scr->RemovePrimitive(primitiveIndex))
		return FALSE;

	if (screenIndex == m_activeScreenIndex && m_selectionKind == GuSelection_Primitive)
	{
		int sel = m_selectionIndex;
		if (sel > (int)primitiveIndex)
			--sel;
		else if (sel == (int)primitiveIndex)
		{
			if (scr->GetPrimitiveCount() == 0)
				sel = -1;
			else if ((size_t)sel >= scr->GetPrimitiveCount())
				sel = (int)scr->GetPrimitiveCount() - 1;
		}
		m_selectionIndex = sel;
		if (sel < 0)
			m_selectionKind = GuSelection_None;
	}
	SetModified(TRUE);
	return TRUE;
}

// Удалить выделенный примитив активного экрана; FALSE — выделен не примитив.
BOOL GuProject::DeleteSelectedPrimitive()
{
	if (m_selectionKind != GuSelection_Primitive || m_selectionIndex < 0)
		return FALSE;
	return DeletePrimitive(m_activeScreenIndex, (size_t)m_selectionIndex);
}

// Переместить примитив в позицию вставки slotIndex (порядок = порядок
// перекрытия). Выделение пересчитывается по тем же правилам, что в MoveElement:
// при удалении из середины индексы выше сдвигаются на -1, при вставке — на +1.
BOOL GuProject::MovePrimitive(size_t screenIndex, size_t fromIndex, size_t slotIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;

	const size_t newIndex = scr->MovePrimitiveToSlot(fromIndex, slotIndex);
	if (newIndex == (size_t)-1)
		return FALSE;

	if (screenIndex == m_activeScreenIndex && m_selectionKind == GuSelection_Primitive)
	{
		size_t sel = (size_t)m_selectionIndex;
		if (sel == fromIndex)
			sel = newIndex;		// перемещённый примитив остаётся выделенным
		else
		{
			if (sel > fromIndex)
				--sel;
			if (sel >= newIndex)
				++sel;
		}
		m_selectionIndex = (int)sel;
	}

	SetModified(TRUE);
	return TRUE;
}

// Создать примитив по протяжке/прямоугольнику (x1, y1)-(x2, y2) в логических px.
// Подробности контракта — в объявлении GuProject.h. Кратко: видовая геометрия,
// дефолтные цвета/параметры из TG_CONFIG (как у нового примитива), для Image
// картинка НЕ назначается (заглушка-шахматка произвольного размера), затем
// общая нормализация GuPrimitiveValidateAndClamp.
size_t GuProject::InsertPrimitiveFromDragOnScreen(size_t screenIndex, GuPrimitiveKind kind,
	int x1, int y1, int x2, int y2, size_t insertIndex)
{
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return (size_t)-1;
	if (kind >= GuPrim_KindCount)
		return (size_t)-1;

	GuPrimitive prim;
	prim.kind = (UINT8)kind;
	// Вид по умолчанию — как у MakeDefaultPrimitive: линия только контур, текст
	// и изображение — только заливка (у изображения стиль Fill сохраняет общее
	// правило style != 0, поля контура обнулит валидация), фигуры — заливка+контур.
	if (kind == GuPrim_Line)
		prim.style = (UINT8)GuPrimStyle_Border;
	else if (kind == GuPrim_Text || kind == GuPrim_Image)
		prim.style = (UINT8)GuPrimStyle_Fill;
	else
		prim.style = (UINT8)(GuPrimStyle_Fill | GuPrimStyle_Border);
	prim.flags = 0;
	prim.reserved = 0;
	prim.borderWidth = 1;
	prim.radius = 0;
	prim.imageIndex = kGuImageNone;
	ApplyTguiConfigToPrimitive(prim);

	// Нормализованный габарит протяжки (включительные границы).
	const int left = min(x1, x2);
	const int right = max(x1, x2);
	const int top = min(y1, y2);
	const int bottom = max(y1, y2);

	switch (kind)
	{
	case GuPrim_Line:
		// Концы сохраняют направление протяжки (старт → финиш).
		prim.x1 = (INT16)x1;
		prim.y1 = (INT16)y1;
		prim.x2 = (INT16)x2;
		prim.y2 = (INT16)y2;
		break;
	case GuPrim_Circle:
	{
		// Круг по меньшей стороне габарита: диаметр 2r+1 не больше меньшей
		// стороны (r = (d-1)/2), центр — центр натянутого прямоугольника.
		const int w = right - left + 1;
		const int h = bottom - top + 1;
		const int d = min(w, h);
		int r = (d - 1) / 2;
		if (r < 1)
			r = 1;
		prim.radius = (UINT16)r;
		prim.x1 = (INT16)((left + right) / 2);
		prim.y1 = (INT16)((top + bottom) / 2);
		prim.x2 = 0;
		prim.y2 = 0;
		break;
	}
	case GuPrim_Text:
		// Текст: регион протяжки, дефолтная надпись и выравнивание (как у нового).
		prim.x1 = (INT16)left;
		prim.y1 = (INT16)top;
		prim.x2 = (INT16)right;
		prim.y2 = (INT16)bottom;
		prim.text = _T("Текст");
		prim.alignH = GuAlignH_Left;
		prim.alignV = GuAlignV_Top;
		prim.borderWidth = 0;
		break;
	case GuPrim_Image:
		// Изображение без картинки: произвольный размер протяжки, imageIndex не
		// задан (заглушка-шахматка до назначения картинки).
		prim.x1 = (INT16)left;
		prim.y1 = (INT16)top;
		prim.x2 = (INT16)right;
		prim.y2 = (INT16)bottom;
		prim.borderWidth = 0;
		prim.imageIndex = kGuImageNone;
		break;
	default:
		// Прямоугольник: углы протяжки как есть (radius = 0 — прямые углы).
		prim.x1 = (INT16)left;
		prim.y1 = (INT16)top;
		prim.x2 = (INT16)right;
		prim.y2 = (INT16)bottom;
		break;
	}

	// Непригодную запись (например, круг не помещается на дисплее) не создаём.
	if (!GuPrimitiveValidateAndClamp(prim, m_displayWidth, m_displayHeight))
		return (size_t)-1;

	const size_t index = scr->InsertPrimitiveAt(insertIndex, prim);
	m_activeScreenIndex = screenIndex;
	m_selectionKind = GuSelection_Primitive;
	m_selectionIndex = (int)index;
	m_selectedElements.clear();
	SetModified(TRUE);
	return index;
}

// Снять копию примитива primitiveIndex экрана screenIndex в буфер «Копировать».
// Копируется снимок целиком (геометрия, стиль, текст, imageIndex); фиксация при
// вставке снимается. Копировать можно и зафиксированный примитив — чтение модель
// не меняет. FALSE — такого экрана/примитива нет.
BOOL GuProject::CopyPrimitive(size_t screenIndex, size_t primitiveIndex)
{
	const GuScreen* scr = GetScreen(screenIndex);
	const GuPrimitive* prim = (scr != NULL) ? scr->GetPrimitive(primitiveIndex) : NULL;
	if (prim == NULL)
		return FALSE;
	m_primitiveClipboard = *prim;
	m_primitiveClipboardValid = TRUE;
	return TRUE;
}

// Вставить примитив из буфера на экран screenIndex с центром габарита в
// (centerLogicalX, centerLogicalY). Снимок не портится (работаем с локальной
// копией), фиксация снимается, битые ссылки на IMAGE/шрифт обнуляются, позиция
// привязывается к сетке (если включена) и клэмпится в дисплей.
size_t GuProject::PastePrimitive(size_t screenIndex, int centerLogicalX, int centerLogicalY)
{
	if (!m_primitiveClipboardValid)
		return (size_t)-1;
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return (size_t)-1;

	GuPrimitive prim = m_primitiveClipboard;
	// Новый объект не должен наследовать фиксацию исходника.
	prim.flags &= (UINT8)~kGuPrimitiveFlagLocked;
	// Ссылка на IMAGE могла стать битой после удаления ресурса/загрузки другого
	// проекта: обнуляем (инвариант ссылок-ресурсов). Для не-Image поле не нужно.
	if (prim.kind == GuPrim_Image)
	{
		if (!GuImageIsNone(prim.imageIndex)
			&& (size_t)prim.imageIndex >= m_resources.GetImageCount())
			prim.imageIndex = kGuImageNone;
	}
	else
		prim.imageIndex = kGuImageNone;
	// Шрифт текста проверяем по таблице проекта (как у вставляемого элемента).
	if (prim.kind == GuPrim_Text && !GuFontIsUnset(prim.font)
		&& (size_t)prim.font >= m_resources.GetFontCount())
		prim.font = kGuFontUnset;

	// Новый левый верхний угол: центр габарита в переданной точке.
	const GuRect bounds = prim.GetBoundsRect();
	const int w = (int)bounds.Width() + 1;
	const int h = (int)bounds.Height() + 1;
	GuRect target;
	target.left = (INT16)(centerLogicalX - w / 2);
	target.top = (INT16)(centerLogicalY - h / 2);
	target.right = (INT16)((int)target.left + w - 1);
	target.bottom = (INT16)((int)target.top + h - 1);
	if (m_gridSnapEnabled && m_gridSize > 1)
		GuRectSnapMove(target, (int)m_gridSize);
	GuRectClampToDisplay(target, m_displayWidth, m_displayHeight);

	const int shiftX = (int)target.left - (int)bounds.left;
	const int shiftY = (int)target.top - (int)bounds.top;
	if (prim.kind == GuPrim_Circle)
	{
		// У круга двигается центр; x2/y2 в модели не используются.
		prim.x1 = (INT16)((int)prim.x1 + shiftX);
		prim.y1 = (INT16)((int)prim.y1 + shiftY);
		prim.x2 = 0;
		prim.y2 = 0;
	}
	else
	{
		// Rect/Text/Image — углы габарита; Line — оба конца.
		prim.x1 = (INT16)((int)prim.x1 + shiftX);
		prim.y1 = (INT16)((int)prim.y1 + shiftY);
		prim.x2 = (INT16)((int)prim.x2 + shiftX);
		prim.y2 = (INT16)((int)prim.y2 + shiftY);
	}

	// Видовая нормализация; запись, которую нельзя исправить, не вставляем.
	if (!GuPrimitiveValidateAndClamp(prim, m_displayWidth, m_displayHeight))
		return (size_t)-1;

	const size_t index = scr->InsertPrimitiveAt(scr->GetPrimitiveCount(), prim);
	m_activeScreenIndex = screenIndex;
	m_selectionKind = GuSelection_Primitive;
	m_selectionIndex = (int)index;
	m_selectedElements.clear();
	SetModified(TRUE);
	return index;
}

// Очистить буфер примитивов.
void GuProject::ClearPrimitiveClipboard()
{
	m_primitiveClipboard = GuPrimitive();
	m_primitiveClipboardValid = FALSE;
}

// Снять визуальный стиль примитива в буфер «Копировать стиль». У изображения
// стиля нет (его вид целиком определяется картинкой) — FALSE.
BOOL GuProject::CopyPrimitiveStyle(size_t screenIndex, size_t primitiveIndex)
{
	const GuScreen* scr = GetScreen(screenIndex);
	const GuPrimitive* prim = (scr != NULL) ? scr->GetPrimitive(primitiveIndex) : NULL;
	if (prim == NULL || prim->kind == GuPrim_Image)
		return FALSE;
	m_primitiveStyleClipboard.CaptureFrom(*prim);
	m_primitiveStyleClipboardValid = TRUE;
	return TRUE;
}

// Применить стиль из буфера к примитиву того же вида. Геометрия, текст и
// фиксация не меняются; ссылка на шрифт могла устареть — проверяется по таблице.
// Документ помечается изменённым только при реальном изменении стиля.
BOOL GuProject::PastePrimitiveStyle(size_t screenIndex, size_t primitiveIndex)
{
	if (!m_primitiveStyleClipboardValid)
		return FALSE;
	GuScreen* scr = GetScreen(screenIndex);
	if (scr == NULL)
		return FALSE;
	GuPrimitive* prim = scr->GetPrimitive(primitiveIndex);
	if (prim == NULL || prim->IsLocked())
		return FALSE;
	// Стиль переносится только между примитивами одного вида; у Image стиля нет.
	if (prim->kind == GuPrim_Image
		|| prim->kind != m_primitiveStyleClipboard.kind)
		return FALSE;

	// Копия снимка: шрифт из буфера может быть удалён после копирования.
	GuPrimitiveStyle style = m_primitiveStyleClipboard;
	if (style.kind == GuPrim_Text && !GuFontIsUnset(style.font)
		&& (size_t)style.font >= m_resources.GetFontCount())
		style.font = kGuFontUnset;

	// Применяем к локальной копии и нормализуем: скругление/толщина из стиля
	// большого примитива могут не поместиться в маленький — валидация подрежет.
	GuPrimitive next = *prim;
	style.ApplyTo(next);
	if (!GuPrimitiveValidateAndClamp(next, m_displayWidth, m_displayHeight))
		return FALSE;

	GuPrimitiveStyle before;
	before.CaptureFrom(*prim);
	GuPrimitiveStyle after;
	after.CaptureFrom(next);
	if (before.SameAs(after))
		return TRUE;	// стиль уже такой — документ не меняем

	*prim = next;
	SetModified(TRUE);
	return TRUE;
}

// Очистить буфер стиля примитивов.
void GuProject::ClearPrimitiveStyleClipboard()
{
	m_primitiveStyleClipboard = GuPrimitiveStyle();
	m_primitiveStyleClipboardValid = FALSE;
}

// Выделить элемент активного экрана; недопустимый индекс трактуется как «нет выделения».
void GuProject::SetSelectedElementIndex(int index)
{
	const GuScreen* scr = GetActiveScreen();
	if (scr == NULL || index < 0 || (size_t)index >= scr->GetElementCount())
	{
		// Выделения элемента больше нет. Выбор «Настройки GUI» при этом
		// сохраняется — так было и до общей пары «вид + индекс».
		if (m_selectionKind == GuSelection_Element)
		{
			m_selectionKind = GuSelection_None;
			m_selectionIndex = -1;
			m_selectedElements.clear();
		}
		return;
	}
	m_selectionKind = GuSelection_Element;
	m_selectionIndex = index;
	// Одиночный выбор заменяет прежнюю группу целиком.
	m_selectedElements.assign(1, index);
}

// Выделить примитив фона активного экрана; недопустимый индекс снимает выделение.
void GuProject::SelectPrimitive(int index)
{
	const GuScreen* scr = GetActiveScreen();
	if (scr == NULL || index < 0 || (size_t)index >= scr->GetPrimitiveCount())
	{
		if (m_selectionKind == GuSelection_Primitive)
		{
			m_selectionKind = GuSelection_None;
			m_selectionIndex = -1;
		}
		return;
	}
	m_selectionKind = GuSelection_Primitive;
	m_selectionIndex = index;
	m_selectedElements.clear();
}

// Снять выделение с объекта (экран остаётся активным).
void GuProject::ClearSelection()
{
	m_selectionKind = GuSelection_None;
	m_selectionIndex = -1;
	m_selectedElements.clear();
}

// Выбрать узел «Настройки GUI» в дереве; холст показывает активный экран без выделения элемента.
void GuProject::SelectProjectConfig()
{
	m_selectionKind = GuSelection_Config;
	m_selectionIndex = -1;
	m_selectedElements.clear();
}

// Сделать активным слой холста (элементы или фон).
// Смена слоя снимает выделение: строгий режим (plan.md §7.3) не должен
// оставлять «висящее» выделение объекта из другого слоя.
void GuProject::SetActiveLayer(GuCanvasLayer layer)
{
	if (layer != GuCanvasLayer_Elements && layer != GuCanvasLayer_Background)
		layer = GuCanvasLayer_Elements;
	if (layer == m_activeLayer)
		return;
	m_activeLayer = layer;
	ClearSelection();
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
	m_selectionKind = GuSelection_None;
	m_selectionIndex = -1;
	m_selectedElements.clear();
	ClampElementsToDisplay();
}

// Пройти по всем экранам и прижать прямоугольники элементов и геометрию примитивов
// фона к дисплею (актуально после уменьшения разрешения или загрузки «чужих» файлов).
// Примитивы проверяются теми же инвариантами, что при загрузке (.guip §5.6):
// отрицательные координаты на МК уходят в uint16 и рисуют мусор (§5.1), поэтому
// кламп делается в модели. Непригодную запись (неизвестный kind) здесь не удаляем:
// после загрузки таких записей нет, а молча терять данные при смене разрешения нельзя.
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
		for (size_t p = 0; p < scr->GetPrimitiveCount(); ++p)
		{
			GuPrimitive* prim = scr->GetPrimitive(p);
			if (prim == NULL)
				continue;
			// Примитив-изображение: индекс IMAGE мог оказаться битым после чтения
			// файла или удаления ресурса, а размеры обязаны совпадать с картинкой
			// (после загрузки ресурсы уже прочитаны: AssignResources вызывается
			// до AssignScreens в GuipLoadFile).
			if (prim->kind == GuPrim_Image)
				SyncImagePrimitiveGeometry(*prim);
			GuPrimitiveValidateAndClamp(*prim, m_displayWidth, m_displayHeight);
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

// Сохранить проект в файл; при успехе запоминаем путь и снимаем флаг «изменён».
//
// Порядок важен (fixes.md P0.2): сначала проверяются строки и собирается образ файла
// в памяти, и только потом трогается диск (GuipSaveFile пишет через .tmp + MoveFileEx).
// После E4.5 ресурсы встроены в .guip, поэтому пересчёта/отката путей больше нет:
// неудача записи не меняет ни модель, ни m_path.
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

	// Стартовая папка диалога открытия проекта — каталог сохраняемого файла:
	// после «Сохранить как» следующий диалог откроется там, где лежит проект.
	// При неудаче сохранения прежнее значение возвращается (модель не меняется).
	const CString oldOpenFolder = m_lastFolders[GuProjectFolder_OpenProject];
	CString targetDir;	// каталог файла назначения (абсолютный путь)
	if (GuPathGetContainingDirectory(fullGuip, targetDir))
		m_lastFolders[GuProjectFolder_OpenProject] = targetDir;

	// P2.18: проверить строки до записи. Иначе строка длиннее предела UINT16 валит
	// PutUtf8, и пользователь видит только «Не удалось сохранить файл», не зная,
	// какой экран/элемент править.
	CString validateError;
	if (!GuipValidateProjectStrings(*this, &validateError))
	{
		m_lastFolders[GuProjectFolder_OpenProject] = oldOpenFolder;
		m_lastSaveError = validateError;
		return FALSE;
	}

	// Запись атомарная: старый файл не пострадает, при сбое модель не меняется.
	if (!GuipSaveFile(*this, fullGuip))
	{
		m_lastFolders[GuProjectFolder_OpenProject] = oldOpenFolder;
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
	m_legacyAssetsDropped = 0;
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

	// Нормализованный путь .guip (добавляет расширение при необходимости).
	CString fullGuip;
	if (!GuPathNormalizeGuipFilePath(path, fullGuip))
		fullGuip = path;
	loaded.m_path = fullGuip;
	loaded.m_modified = FALSE;
	// Стартовая папка диалога открытия — каталог загруженного файла. Если в .guip
	// был записан другой путь (v22) или файл старого формата без папок, документ
	// помечается изменённым, чтобы обновлённый путь сохранился при записи.
	CString projectDir;	// каталог открытого .guip (абсолютный путь)
	if (GuPathGetContainingDirectory(fullGuip, projectDir))
		loaded.SetLastFolder(GuProjectFolder_OpenProject, projectDir);
	// После загрузки не выделено ничего: ни элемент, ни корень «Настройки GUI»
	// (иначе property grid мог остаться в режиме TG_CONFIG от прошлого документа).
	loaded.ClearSelection();
	loaded.EnsureDefaultScreen();

	// Переносим прочитанное состояние в текущий документ одним присваиванием:
	// таблицы ресурсов v17 пришли внутри файла, внешних каталогов/путей больше нет.
	*this = loaded;
	// Растры элементов прежнего документа больше не нужны (кэш ключуется индексом
	// и ревизией таблиц: после загрузки ревизия новая, но старые записи всё равно
	// занимают память).
	GuElementBgBmpCache::ClearCache();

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

// Счётчик ссылок на внешние файлы, потерянных при Open v16 → v17.
int GuProject::ConsumeLegacyAssetsDroppedWarning()
{
	const int count = m_legacyAssetsDropped;
	m_legacyAssetsDropped = 0;
	return count;
}

// Учесть обнулённые при загрузке ссылки на внешние файлы (вызывает GuipFile).
void GuProject::AddLegacyAssetsDropped(int count)
{
	if (count > 0)
		m_legacyAssetsDropped += count;
}

// Заменить таблицы ресурсов при загрузке .guip v17 (индексы уже указывают на них).
void GuProject::AssignResources(const GuProjectResources& resources)
{
	m_resources = resources;
}

// ---------------------------------------------------------------------------
// Встроенные ресурсы .guip v17 (§7.4 plan.md)
// ---------------------------------------------------------------------------

namespace
{

// Пересчитать ссылку-индекс на изображение после удаления записи из плотной таблицы:
// ссылка на удалённую запись обнуляется, ссылки на последующие сдвигаются на 1.
// ref — поле модели (0xFFFF — «нет ресурса»), removed — индекс удалённой записи.
static void ShiftImageRefAfterDelete(UINT16& ref, size_t removed)
{
	if (ref == kGuImageNone)
		return;
	if ((size_t)ref == removed)
		ref = kGuImageNone;
	else if ((size_t)ref > removed)
		--ref;
}

// То же для шрифта (0xFF — «не задан»). Таблица шрифтов не длиннее 255 записей,
// поэтому индекс всегда помещается в GuFont (UINT8).
static void ShiftFontRefAfterDelete(GuFont& ref, size_t removed)
{
	if (GuFontIsUnset(ref))
		return;
	if ((size_t)ref == removed)
		ref = kGuFontUnset;
	else if ((size_t)ref > removed)
		ref = (GuFont)((size_t)ref - 1);
}

} // namespace

// Импорт шрифта: имя занято — замена (если разрешена), равное содержимое — «уже есть».
size_t GuProject::ImportFont(const GuFontResource& font, BOOL allowReplace,
	BOOL& outReplaced, BOOL& outUnchanged)
{
	outReplaced = FALSE;
	outUnchanged = FALSE;
	if (font.m_name.IsEmpty() || !font.m_bitmap.IsLoaded())
		return (size_t)-1;

	const int existing = m_resources.IndexOfFont(font.m_name);
	if (existing < 0)
	{
		// 0xFF зарезервирован под «шрифт не задан»: больше 255 записей в таблицу не влезет.
		if (m_resources.GetFontCount() >= GuProjectResources::kMaxFontCount)
			return (size_t)-1;
		const size_t index = m_resources.AddFont(font);
		SetModified(TRUE);
		return index;
	}

	const GuFontResource* current = m_resources.GetFont((size_t)existing);
	if (current != NULL && GuResourceFontsEqual(current->m_bitmap, font.m_bitmap))
	{
		outUnchanged = TRUE;
		return (size_t)existing;
	}
	if (!allowReplace)
		return (size_t)-1;

	m_resources.ReplaceFont((size_t)existing, font.m_bitmap);
	outReplaced = TRUE;
	SetModified(TRUE);
	return (size_t)existing;
}

// Импорт изображения в таблицу IMAGE (замена по тому же имени — только с подтверждением).
size_t GuProject::ImportImage(const GuImageResource& image, BOOL allowReplace,
	BOOL& outReplaced, BOOL& outUnchanged)
{
	outReplaced = FALSE;
	outUnchanged = FALSE;
	if (image.m_name.IsEmpty() || image.m_bytes.empty())
		return (size_t)-1;

	const int existing = m_resources.IndexOfImage(image.m_name);
	if (existing < 0)
	{
		// 0xFFFF зарезервирован под «изображения нет»: больше 65535 записей не влезет.
		if (m_resources.GetImageCount() >= (size_t)kGuImageNone)
			return (size_t)-1;
		const size_t index = m_resources.AddImage(image);
		SetModified(TRUE);
		return index;
	}

	const GuImageResource* current = m_resources.GetImage((size_t)existing);
	if (current != NULL && GuResourceImagesEqual(*current, image))
	{
		outUnchanged = TRUE;
		return (size_t)existing;
	}
	if (!allowReplace)
		return (size_t)-1;

	// Имя существующей записи сохраняется: ссылки модели остаются валидными,
	// а регистр имени не «прыгает» от повторного импорта.
	GuImageResource replacement = image;
	replacement.m_name = current != NULL ? current->m_name : image.m_name;
	m_resources.ReplaceImage((size_t)existing, replacement);
	// У примитивов-изображений, ссылающихся на заменённую запись, размеры
	// обязаны следовать за новым содержимым картинки (её пиксельный размер).
	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		GuScreen* scr = GetScreen(si);
		if (scr == NULL)
			continue;
		for (size_t pi = 0; pi < scr->GetPrimitiveCount(); ++pi)
		{
			GuPrimitive* prim = scr->GetPrimitive(pi);
			if (prim == NULL || prim->kind != GuPrim_Image
				|| prim->imageIndex != (UINT16)existing)
				continue;
			SyncImagePrimitiveGeometry(*prim);
			GuPrimitiveValidateAndClamp(*prim, m_displayWidth, m_displayHeight);
		}
	}
	outReplaced = TRUE;
	SetModified(TRUE);
	return (size_t)existing;
}

// Импорт подложки в таблицу UNDERLAY (отдельный домен индексов).
size_t GuProject::ImportUnderlay(const GuImageResource& underlay, BOOL allowReplace,
	BOOL& outReplaced, BOOL& outUnchanged)
{
	outReplaced = FALSE;
	outUnchanged = FALSE;
	if (underlay.m_name.IsEmpty() || underlay.m_bytes.empty())
		return (size_t)-1;

	const int existing = m_resources.IndexOfUnderlay(underlay.m_name);
	if (existing < 0)
	{
		// 0xFFFF — «подложки нет»: таблица UNDERLAY ограничена тем же пределом.
		if (m_resources.GetUnderlayCount() >= (size_t)kGuImageNone)
			return (size_t)-1;
		const size_t index = m_resources.AddUnderlay(underlay);
		SetModified(TRUE);
		return index;
	}

	const GuImageResource* current = m_resources.GetUnderlay((size_t)existing);
	if (current != NULL && GuResourceImagesEqual(*current, underlay))
	{
		outUnchanged = TRUE;
		return (size_t)existing;
	}
	if (!allowReplace)
		return (size_t)-1;

	GuImageResource replacement = underlay;
	replacement.m_name = current != NULL ? current->m_name : underlay.m_name;
	m_resources.ReplaceUnderlay((size_t)existing, replacement);
	outReplaced = TRUE;
	SetModified(TRUE);
	return (size_t)existing;
}

// Сколько ссылок на шрифт index есть в проекте (TG_CONFIG + экраны + элементы).
int GuProject::CountFontReferences(size_t index) const
{
	if (index >= m_resources.GetFontCount())
		return 0;
	const GuFont font = (GuFont)index;
	int count = 0;
	if (m_tguiConfig.m_scrFont == font)
		++count;
	if (m_tguiConfig.m_btnFont == font)
		++count;
	if (m_tguiConfig.m_mbTextFont == font)
		++count;
	if (m_tguiConfig.m_mbCaptFont == font)
		++count;
	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		const GuScreen& scr = m_screens[si];
		if (scr.GetFont() == font)
			++count;
		for (size_t ei = 0; ei < scr.GetElementCount(); ++ei)
		{
			const GuElement* elem = scr.GetElement(ei);
			if (elem != NULL && elem->GetFont() == font)
				++count;
		}
		// Текстовые примитивы декора тоже ссылаются на шрифт таблицы (v20):
		// их ссылки обязаны попасть в счётчик, иначе удаление шрифта покажет
		// пользователю меньше ссылок, чем будет обнулено.
		for (size_t pi = 0; pi < scr.GetPrimitiveCount(); ++pi)
		{
			const GuPrimitive* prim = scr.GetPrimitive(pi);
			if (prim != NULL && prim->kind == GuPrim_Text && prim->font == font)
				++count;
		}
	}
	return count;
}

// Сколько ссылок на изображение index (фон экрана + 4 фона каждого элемента +
// примитивы фона «Изображение»).
int GuProject::CountImageReferences(size_t index) const
{
	if (index >= m_resources.GetImageCount())
		return 0;
	const UINT16 image = (UINT16)index;
	int count = 0;
	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		const GuScreen& scr = m_screens[si];
		if (scr.GetBgImageIndex() == image)
			++count;
		for (size_t ei = 0; ei < scr.GetElementCount(); ++ei)
		{
			const GuElement* elem = scr.GetElement(ei);
			if (elem == NULL)
				continue;
			if (elem->GetBgImageEnIndex() == image)
				++count;
			if (elem->GetBgImagePressIndex() == image)
				++count;
			if (elem->GetBgImageDisIndex() == image)
				++count;
			if (elem->GetBgImageActIndex() == image)
				++count;
		}
		// Примитивам-изображениям ссылка обязана попасть в счётчик: иначе при
		// удалении ресурса пользователь увидит меньше ссылок, чем будет обнулено.
		for (size_t pi = 0; pi < scr.GetPrimitiveCount(); ++pi)
		{
			const GuPrimitive* prim = scr.GetPrimitive(pi);
			if (prim != NULL && prim->kind == GuPrim_Image && prim->imageIndex == image)
				++count;
		}
	}
	return count;
}

// Сколько экранов используют подложку index.
int GuProject::CountUnderlayReferences(size_t index) const
{
	if (index >= m_resources.GetUnderlayCount())
		return 0;
	const UINT16 underlay = (UINT16)index;
	int count = 0;
	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		if (m_screens[si].GetDesignUnderlayIndex() == underlay)
			++count;
	}
	return count;
}

// Удалить шрифт: ссылки на удалённую запись обнуляются, последующие сдвигаются.
BOOL GuProject::DeleteFont(size_t index)
{
	if (index >= m_resources.GetFontCount())
		return FALSE;

	ShiftFontRefAfterDelete(m_tguiConfig.m_scrFont, index);
	ShiftFontRefAfterDelete(m_tguiConfig.m_btnFont, index);
	ShiftFontRefAfterDelete(m_tguiConfig.m_mbTextFont, index);
	ShiftFontRefAfterDelete(m_tguiConfig.m_mbCaptFont, index);
	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		GuScreen& scr = m_screens[si];
		GuFont scrFont = scr.GetFont();
		ShiftFontRefAfterDelete(scrFont, index);
		scr.SetFont(scrFont);
		for (size_t ei = 0; ei < scr.GetElementCount(); ++ei)
		{
			GuElement* elem = scr.GetElement(ei);
			if (elem == NULL)
				continue;
			GuFont elemFont = elem->GetFont();
			ShiftFontRefAfterDelete(elemFont, index);
			elem->SetFont(elemFont);
		}
		// Текст декора: ссылка на удалённый шрифт обнуляется (0xFF → resolve
		// возьмёт шрифт экрана), у записей ниже индекс сдвигается на 1.
		for (size_t pi = 0; pi < scr.GetPrimitiveCount(); ++pi)
		{
			GuPrimitive* prim = scr.GetPrimitive(pi);
			if (prim == NULL || prim->kind != GuPrim_Text)
				continue;
			ShiftFontRefAfterDelete(prim->font, index);
		}
	}

	m_resources.RemoveFont(index);
	SetModified(TRUE);
	return TRUE;
}

// Удалить изображение: фон экрана и 4 фона элементов переназначаются/сдвигаются.
BOOL GuProject::DeleteImage(size_t index)
{
	if (index >= m_resources.GetImageCount())
		return FALSE;

	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		GuScreen& scr = m_screens[si];
		UINT16 bg = scr.GetBgImageIndex();
		ShiftImageRefAfterDelete(bg, index);
		scr.SetBgImageIndex(bg);
		for (size_t ei = 0; ei < scr.GetElementCount(); ++ei)
		{
			GuElement* elem = scr.GetElement(ei);
			if (elem == NULL)
				continue;
			UINT16 en = elem->GetBgImageEnIndex();
			UINT16 press = elem->GetBgImagePressIndex();
			UINT16 dis = elem->GetBgImageDisIndex();
			UINT16 act = elem->GetBgImageActIndex();
			ShiftImageRefAfterDelete(en, index);
			ShiftImageRefAfterDelete(press, index);
			ShiftImageRefAfterDelete(dis, index);
			ShiftImageRefAfterDelete(act, index);
			elem->SetBgImageEnIndex(en);
			elem->SetBgImagePressIndex(press);
			elem->SetBgImageDisIndex(dis);
			elem->SetBgImageActIndex(act);
		}
		// Примитивы фона «Изображение»: ссылка на удалённую запись обнуляется
		// (примитив остаётся заглушкой), последующие индексы сдвигаются.
		for (size_t pi = 0; pi < scr.GetPrimitiveCount(); ++pi)
		{
			GuPrimitive* prim = scr.GetPrimitive(pi);
			if (prim == NULL || prim->kind != GuPrim_Image)
				continue;
			ShiftImageRefAfterDelete(prim->imageIndex, index);
		}
	}

	m_resources.RemoveImage(index);
	SetModified(TRUE);
	return TRUE;
}

// Удалить подложку: экраны, ссылавшиеся на неё, остаются без подложки.
BOOL GuProject::DeleteUnderlay(size_t index)
{
	if (index >= m_resources.GetUnderlayCount())
		return FALSE;

	for (size_t si = 0; si < m_screens.size(); ++si)
	{
		GuScreen& scr = m_screens[si];
		UINT16 underlay = scr.GetDesignUnderlayIndex();
		ShiftImageRefAfterDelete(underlay, index);
		scr.SetDesignUnderlayIndex(underlay);
	}

	m_resources.RemoveUnderlay(index);
	SetModified(TRUE);
	return TRUE;
}

// Подпись шрифта для property grid: «(не задан)» / имя ресурса / пометка битой ссылки.
CString GuProject::GetFontDisplayName(GuFont fontId) const
{
	if (GuFontIsUnset(fontId))
		return CString(_T("(не задан)"));
	const GuFontResource* font = m_resources.GetFont((size_t)fontId);
	if (font == NULL)
	{
		CString s;
		s.Format(_T("id %u (нет в таблице)"), (unsigned)fontId);
		return s;
	}
	return font->m_name;
}

// Разобрать подпись шрифта; FALSE — строка не является именем ресурса/спецзначением.
BOOL GuProject::ParseFontDisplayName(LPCTSTR name, GuFont& outFontId) const
{
	outFontId = kGuFontUnset;
	if (name == NULL || name[0] == 0)
		return FALSE;
	CString trimmed(name);
	trimmed.Trim();
	if (trimmed.IsEmpty())
		return FALSE;
	if (trimmed == _T("(не задан)"))
	{
		outFontId = kGuFontUnset;
		return TRUE;
	}
	const int index = m_resources.IndexOfFont(trimmed);
	if (index < 0)
		return FALSE;
	outFontId = (GuFont)index;
	return TRUE;
}

// Подпись изображения: «(нет)» / имя ресурса / «index N (нет в таблице)».
CString GuProject::GetImageDisplayName(UINT16 imageIndex) const
{
	if (imageIndex == kGuImageNone)
		return CString(_T("(нет)"));
	const GuImageResource* image = m_resources.GetImage((size_t)imageIndex);
	if (image == NULL)
	{
		CString s;
		s.Format(_T("index %u (нет в таблице)"), (unsigned)imageIndex);
		return s;
	}
	return image->m_name;
}

BOOL GuProject::ParseImageDisplayName(LPCTSTR name, UINT16& outIndex) const
{
	outIndex = kGuImageNone;
	if (name == NULL || name[0] == 0)
		return FALSE;
	CString trimmed(name);
	trimmed.Trim();
	if (trimmed.IsEmpty())
		return FALSE;
	if (trimmed == _T("(нет)"))
	{
		outIndex = kGuImageNone;
		return TRUE;
	}
	const int index = m_resources.IndexOfImage(trimmed);
	if (index < 0)
		return FALSE;
	outIndex = (UINT16)index;
	return TRUE;
}

// Подпись подложки: «(нет)» / имя ресурса / «index N (нет в таблице)».
CString GuProject::GetUnderlayDisplayName(UINT16 underlayIndex) const
{
	if (underlayIndex == kGuImageNone)
		return CString(_T("(нет)"));
	const GuImageResource* underlay = m_resources.GetUnderlay((size_t)underlayIndex);
	if (underlay == NULL)
	{
		CString s;
		s.Format(_T("index %u (нет в таблице)"), (unsigned)underlayIndex);
		return s;
	}
	return underlay->m_name;
}

BOOL GuProject::ParseUnderlayDisplayName(LPCTSTR name, UINT16& outIndex) const
{
	outIndex = kGuImageNone;
	if (name == NULL || name[0] == 0)
		return FALSE;
	CString trimmed(name);
	trimmed.Trim();
	if (trimmed.IsEmpty())
		return FALSE;
	if (trimmed == _T("(нет)"))
	{
		outIndex = kGuImageNone;
		return TRUE;
	}
	const int index = m_resources.IndexOfUnderlay(trimmed);
	if (index < 0)
		return FALSE;
	outIndex = (UINT16)index;
	return TRUE;
}

// Шрифт для отрисовки: элемент → экран → TG_CONFIG::btnfont → первый шрифт таблицы.
// Битые индексы (из старого файла или после удаления) заменяются первым шрифтом,
// 0xFF возвращается только если шрифтов в проекте нет (тогда рисуется GDI-текст).
GuFont GuProject::ResolveElementDrawFont(const GuElement* elem, const GuScreen* scr) const
{
	const size_t fontCount = m_resources.GetFontCount();
	if (fontCount == 0)
		return kGuFontUnset;

	GuFont font = (elem != NULL) ? elem->GetFont() : kGuFontUnset;
	if (GuFontIsUnset(font) && scr != NULL)
		font = scr->GetFont();
	if (GuFontIsUnset(font))
		font = m_tguiConfig.m_btnFont;
	if (GuFontIsUnset(font) || (size_t)font >= fontCount)
		font = 0;	// первый шрифт таблицы
	return font;
}

// Шрифт для текстового примитива: примитив → шрифт экрана → TG_CONFIG::scrfont →
// первый шрифт таблицы. Цепочка начинается с экрана (а не с btnfont), потому что
// текстовый примитив — часть фона, а не кнопки. Битые индексы (из старого файла или
// после удаления шрифта) заменяются первым шрифтом, 0xFF — только если шрифтов нет.
GuFont GuProject::ResolvePrimitiveDrawFont(const GuPrimitive* prim, const GuScreen* scr) const
{
	const size_t fontCount = m_resources.GetFontCount();
	if (fontCount == 0)
		return kGuFontUnset;

	GuFont font = (prim != NULL) ? prim->font : kGuFontUnset;
	if (GuFontIsUnset(font) && scr != NULL)
		font = scr->GetFont();
	if (GuFontIsUnset(font))
		font = m_tguiConfig.m_scrFont;
	if (GuFontIsUnset(font) || (size_t)font >= fontCount)
		font = 0;	// первый шрифт таблицы
	return font;
}

// Растр шрифта по индексу таблицы проекта; NULL — запись отсутствует/не загружена.
const GuLcdUiFontBitmap* GuProject::GetFontBitmapForDraw(GuFont fontId) const
{
	if (GuFontIsUnset(fontId))
		return NULL;
	return m_resources.GetFontBitmap((size_t)fontId);
}
