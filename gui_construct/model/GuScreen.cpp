// GuScreen.cpp : реализация экрана проекта.

#include "stdafx.h"
#include "GuScreen.h"
#include "GuRgb565.h"
#include "GuIdentifier.h"

// Дефолты группы «Дизайн» для нового узла.
GuElementDesignData::GuElementDesignData()
	: previewState(GuVisualState_En)
	, locked(0)
{
}

// Новый экран: имя по умолчанию, элементов нет, стиль — как у tgui Main Screen.
GuScreen::GuScreen()
	: m_name(_T("Screen_1"))
{
	ApplyDefaultScreenStyle();
}

// Дефолты экрана из tgui.cpp (TG_CONFIG scr* / scrfont H14).
void GuScreen::ApplyDefaultScreenStyle()
{
	m_backColor = GuRgb565FromColor24(0x648E62);
	m_textColor = GuRgb565FromColor24(0x00272E);
	m_font = kGuFontUnset;
	m_bgImageIndex = kGuImageNone;
	m_callPaintKind = GuScreenFunc_Default;
	m_callProcessKind = GuScreenFunc_Default;
	m_customCallPaintName.Empty();
	m_customCallProcessName.Empty();
	m_prevScreenName.Empty();
	m_designUnderlayIndex = kGuImageNone;
	m_designUnderlayTransparency = kDefaultDesignUnderlayTransparency;
	m_designUnderlayDisabled = TRUE;
}

void GuScreen::SetDesignUnderlayTransparency(int percent)
{
	if (percent < 0)
		percent = 0;
	if (percent > 100)
		percent = 100;
	m_designUnderlayTransparency = percent;
}

void GuScreen::SetCallPaintKind(GuScreenFuncKind kind)
{
	if (kind < GuScreenFunc_Default || kind >= GuScreenFunc_Count)
		kind = GuScreenFunc_Default;
	// Фон/декор печатается только своей функцией экрана: пока в экране есть
	// примитивы или фон-картинка, «По умолчанию» выставить нельзя (plan_export.md).
	if (kind == GuScreenFunc_Default && RequiresGeneratedPaint())
		return;
	m_callPaintKind = kind;
	// При наличии фона/декора имя custom paint всегда производное от имени экрана.
	if (m_callPaintKind == GuScreenFunc_Custom && RequiresGeneratedPaint())
		m_customCallPaintName = MakeDecorPaintName();
}

// Задать фон-картинку экрана. Наличие картинки требует собственной отрисовки
// экрана: штатный _tgui_DefaultScreenPaint прошивки её не рисует (E6), поэтому
// режим _callpaint переводится в декорную generated-функцию.
void GuScreen::SetBgImageIndex(UINT16 index)
{
	m_bgImageIndex = index;
	SyncDecorPaintInvariant();
}

// Производное имя функции отрисовки декора.
// Имя экрана — C-идентификатор (GuIdentifier), поэтому префикс/суффикс
// безопасны: получается символ вида `_tgui_MyScreenScreenPaint`.
CString GuScreen::MakeDecorPaintName() const
{
	CString name;
	name.Format(_T("_tgui_%sScreenPaint"), (LPCTSTR)m_name);
	return name;
}

// Привести режим отрисовки к инварианту фона/декора (см. GuScreen.h).
BOOL GuScreen::SyncDecorPaintInvariant()
{
	const CString decorName = MakeDecorPaintName();
	if (RequiresGeneratedPaint())
	{
		// Пользовательская функция отрисовки заменяется декорной — сообщаем об этом.
		const BOOL replacedUserPaint = (m_callPaintKind == GuScreenFunc_Custom
			&& !m_customCallPaintName.IsEmpty()
			&& m_customCallPaintName != decorName);
		m_callPaintKind = GuScreenFunc_Custom;
		if (m_customCallPaintName != decorName)
			m_customCallPaintName = decorName;
		return replacedUserPaint;
	}

	// Ни примитивов, ни фон-картинки нет: декорная функция больше не нужна,
	// режим освобождается (возврат к штатной отрисовке экрана).
	if (m_callPaintKind == GuScreenFunc_Custom && m_customCallPaintName == decorName)
	{
		m_callPaintKind = GuScreenFunc_Default;
		m_customCallPaintName.Empty();
	}
	return FALSE;
}

void GuScreen::SetCallProcessKind(GuScreenFuncKind kind)
{
	if (kind < GuScreenFunc_Default || kind >= GuScreenFunc_Count)
		kind = GuScreenFunc_Default;
	m_callProcessKind = kind;
}

// Задать имя экрана (переименование).
// Декорное имя _callpaint производно от имени экрана, поэтому синхронизируется.
void GuScreen::SetName(const CString& name)
{
	m_name = name;
	SyncDecorPaintInvariant();
}

// Имя пользовательской функции по умолчанию: <имя экрана>_<Paint|Process>Func.
// slot — какой обработчик экрана заполняется (у экрана их два, см. GuScreenFuncSlot).
// Имя экрана — C-идентификатор (GuIdentifier), поэтому результат тоже C-идентификатор
// и годится в generated без переименования.
CString GuScreen::MakeDefaultCustomFuncName(GuScreenFuncSlot slot) const
{
	const LPCTSTR suffix = (slot == GuScreenSlot_Process) ? _T("Process") : _T("Paint");
	CString name;
	name.Format(_T("%s_%sFunc"), (LPCTSTR)m_name, suffix);
	return name;
}

// Элемент по индексу для изменения; NULL — индекс вне диапазона.
GuElement* GuScreen::GetElement(size_t index)
{
	if (index >= m_elements.size())
		return NULL;
	return &m_elements[index];
}

// Элемент по индексу только для чтения; NULL — индекс вне диапазона.
const GuElement* GuScreen::GetElement(size_t index) const
{
	if (index >= m_elements.size())
		return NULL;
	return &m_elements[index];
}

// Примитив фона по индексу для изменения; NULL — индекс вне диапазона.
GuPrimitive* GuScreen::GetPrimitive(size_t index)
{
	if (index >= m_primitives.size())
		return NULL;
	return &m_primitives[index];
}

// Примитив фона по индексу только для чтения; NULL — индекс вне диапазона.
const GuPrimitive* GuScreen::GetPrimitive(size_t index) const
{
	if (index >= m_primitives.size())
		return NULL;
	return &m_primitives[index];
}

// Добавить примитив в конец списка (поверх ранее добавленных) и вернуть его индекс.
// Наличие декора переводит отрисовку экрана в собственную функцию (инвариант декора).
size_t GuScreen::AddPrimitive(const GuPrimitive& prim)
{
	m_primitives.push_back(prim);
	SyncDecorPaintInvariant();
	return m_primitives.size() - 1;
}

// Вставить примитив на позицию insertIndex (0..count, то есть как у элементов) и
// вернуть фактический индекс. Позиция за концом зажимается в конец: команда
// создания приходит из UI, где индекс уже проверен, но защита не лишняя.
size_t GuScreen::InsertPrimitiveAt(size_t insertIndex, const GuPrimitive& prim)
{
	if (insertIndex > m_primitives.size())
		insertIndex = m_primitives.size();
	const ptrdiff_t pos = (ptrdiff_t)insertIndex;
	m_primitives.insert(m_primitives.begin() + pos, prim);
	// Первый примитив включает собственную отрисовку экрана (инвариант декора).
	SyncDecorPaintInvariant();
	return insertIndex;
}

// Удалить примитив по индексу; FALSE — такого индекса нет.
// Индексы записей после удалённой сдвигаются на единицу (как у RemoveElement).
BOOL GuScreen::RemovePrimitive(size_t index)
{
	if (index >= m_primitives.size())
		return FALSE;
	m_primitives.erase(m_primitives.begin() + index);
	// Удаление последнего примитива возвращает отрисовку к «По умолчанию».
	SyncDecorPaintInvariant();
	return TRUE;
}

// Удалить все примитивы (загрузка/новый документ) и снять инвариант декора.
void GuScreen::ClearPrimitives()
{
	m_primitives.clear();
	SyncDecorPaintInvariant();
}

// Переместить примитив на позицию slotIndex (0..count).
// Алгоритм тот же, что у MoveElementToSlot: после erase целевой индекс
// уменьшается на единицу, если элемент переезжает вниз. Возвращает новый
// индекс или (size_t)-1, если порядок не изменился.
size_t GuScreen::MovePrimitiveToSlot(size_t fromIndex, size_t slotIndex)
{
	const size_t count = m_primitives.size();
	if (fromIndex >= count || slotIndex > count)
		return (size_t)-1;
	if (slotIndex == fromIndex || slotIndex == fromIndex + 1)
		return (size_t)-1;

	size_t toIndex = slotIndex;
	if (fromIndex < slotIndex)
		--toIndex;

	// Копия (не ссылка): erase меняет вектор и инвалидирует ссылки.
	GuPrimitive moved = m_primitives[fromIndex];
	m_primitives.erase(m_primitives.begin() + fromIndex);
	m_primitives.insert(m_primitives.begin() + toIndex, moved);
	return toIndex;
}

// Проверка и САМОВОССТАНОВЛЕНИЕ согласованности векторов элементов и «Дизайн».
//
// Штатно размеры совпадают (InsertElement/RemoveElement/MoveElementToSlot правят
// оба вектора). В release ASSERT ничего не делает, и при нарушенном инварианте
// обращение к m_elementDesign по индексу элемента читало бы за концом вектора.
// Поэтому «Дизайн» подгоняется под элементы: не хватает записей — добавляются с
// дефолтами (Enabled, не зафиксирован), лишние — отбрасываются. Потеря настройки
// «Дизайн» заметно дешевле порчи памяти при выходе за границу.
void GuScreen::EnsureDesignSizeSync()
{
	if (m_elementDesign.size() == m_elements.size())
		return;
	// В отладке обязаны сюда попадать только при настоящей ошибке кода.
	ASSERT(FALSE);
	m_elementDesign.resize(m_elements.size());
}

// Добавить элемент в конец списка (то есть поверх остальных).
// Параллельно добавляется запись «Дизайн» с дефолтами. Возвращает индекс.
size_t GuScreen::AddElement()
{
	return InsertElement(m_elements.size());
}

// Вставить элемент в позицию insertIndex (0..count; больше count — в конец).
// Параллельно вставляется запись «Дизайн» с дефолтами. Возвращает индекс.
size_t GuScreen::InsertElement(size_t insertIndex)
{
	if (insertIndex > m_elements.size())
		insertIndex = m_elements.size();
	const ptrdiff_t pos = (ptrdiff_t)insertIndex;
	m_elements.insert(m_elements.begin() + pos, GuElement());
	m_elementDesign.insert(m_elementDesign.begin() + pos, GuElementDesignData());
	EnsureDesignSizeSync();
	return insertIndex;
}

// Удалить элемент по индексу; FALSE — такого индекса нет.
// Внимание: индексы элементов после удалённого сдвигаются на единицу.
BOOL GuScreen::RemoveElement(size_t index)
{
	if (index >= m_elements.size())
		return FALSE;
	m_elements.erase(m_elements.begin() + index);
	m_elementDesign.erase(m_elementDesign.begin() + index);
	EnsureDesignSizeSync();
	return TRUE;
}

// Переместить элемент на позицию вставки slotIndex (0..count, см. GuScreen.h).
// Алгоритм: запоминаем элемент и его «Дизайн», удаляем с исходного места,
// вставляем в новое. Позиция для вставки пересчитывается после erase: если
// элемент переезжает вниз (fromIndex < slotIndex), индексы ниже исходного
// сдвигаются на -1, поэтому целевой индекс уменьшается на единицу.
// Возвращает новый индекс элемента или (size_t)-1, если порядок не изменился.
size_t GuScreen::MoveElementToSlot(size_t fromIndex, size_t slotIndex)
{
	const size_t count = m_elements.size();
	// Исходный индекс должен существовать, позиция вставки — от 0 до count включительно.
	if (fromIndex >= count || slotIndex > count)
		return (size_t)-1;
	// Вставка на своё же место или сразу за собой порядок не меняет.
	if (slotIndex == fromIndex || slotIndex == fromIndex + 1)
		return (size_t)-1;

	// Целевой индекс в списке ПОСЛЕ удаления перемещаемого элемента.
	size_t toIndex = slotIndex;
	if (fromIndex < slotIndex)
		--toIndex;

	// Копии (не ссылки): erase/insert меняют вектор и инвалидируют ссылки.
	GuElement moved = m_elements[fromIndex];
	GuElementDesignData movedDesign = m_elementDesign[fromIndex];
	m_elements.erase(m_elements.begin() + fromIndex);
	m_elementDesign.erase(m_elementDesign.begin() + fromIndex);
	m_elements.insert(m_elements.begin() + toIndex, moved);
	m_elementDesign.insert(m_elementDesign.begin() + toIndex, movedDesign);
	EnsureDesignSizeSync();
	return toIndex;
}

// Стабильная групповая перестановка (порядок отрисовки).
// Строится перестановка order[]: сначала/последними группы, внутри каждой —
// исходный порядок; по ней копируются и элементы, и записи «Дизайн», поэтому
// индексы остаются согласованными. newIndices заполняется по карте old→new.
BOOL GuScreen::ReorderElementsStable(std::vector<size_t> selected, BOOL toFront,
	std::vector<size_t>* newIndices)
{
	if (newIndices != NULL)
		newIndices->clear();
	const size_t count = m_elements.size();
	if (count == 0 || selected.empty())
		return FALSE;

	// Отметки выбранных: невалидный индекс или дубликат — ошибка вызова.
	std::vector<char> isSel(count, 0);
	for (size_t i = 0; i < selected.size(); ++i)
	{
		const size_t idx = selected[i];
		if (idx >= count || isSel[idx])
			return FALSE;
		isSel[idx] = 1;
	}

	// Итоговый порядок старых индексов: две группы, внутри — как было.
	std::vector<size_t> order;
	order.reserve(count);
	for (int pass = 0; pass < 2; ++pass)
	{
		// В первую очередь пишется группа, которая должна оказаться в начале.
		const BOOL wantSelected = (toFront != FALSE) ? (pass == 1) : (pass == 0);
		for (size_t i = 0; i < count; ++i)
		{
			if ((isSel[i] != 0) == (wantSelected != FALSE))
				order.push_back(i);
		}
	}
	if (order.size() != count)
		return FALSE;

	// Порядок уже целевой — модель не трогаем (вызывающий не пометит изменённым).
	BOOL changed = FALSE;
	for (size_t ni = 0; ni < count; ++ni)
	{
		if (order[ni] != ni)
		{
			changed = TRUE;
			break;
		}
	}

	// Карта old→new нужна и для выделения, и для возврата новых индексов.
	std::vector<size_t> oldToNew(count, 0);
	for (size_t ni = 0; ni < count; ++ni)
		oldToNew[order[ni]] = ni;
	if (newIndices != NULL)
	{
		for (size_t ni = 0; ni < count; ++ni)
		{
			if (isSel[order[ni]] != 0)
				newIndices->push_back(ni);
		}
	}
	if (!changed)
		return FALSE;

	std::vector<GuElement> newElems;
	std::vector<GuElementDesignData> newDesign;
	newElems.reserve(count);
	newDesign.reserve(count);
	for (size_t ni = 0; ni < count; ++ni)
	{
		const size_t oi = order[ni];
		newElems.push_back(m_elements[oi]);
		newDesign.push_back(m_elementDesign[oi]);
	}
	m_elements.swap(newElems);
	m_elementDesign.swap(newDesign);
	EnsureDesignSizeSync();
	return TRUE;
}

GuVisualState GuScreen::GetElementDesignPreviewState(size_t index) const
{
	if (index >= m_elementDesign.size())
		return GuVisualState_En;
	return m_elementDesign[index].previewState;
}

void GuScreen::SetElementDesignPreviewState(size_t index, GuVisualState state)
{
	if (index >= m_elementDesign.size())
		return;
	if (state >= GuVisualState_En && state < GuVisualState_Count)
		m_elementDesign[index].previewState = state;
}

BOOL GuScreen::GetElementDesignLocked(size_t index) const
{
	if (index >= m_elementDesign.size())
		return FALSE;
	return m_elementDesign[index].locked != 0;
}

void GuScreen::SetElementDesignLocked(size_t index, BOOL locked)
{
	if (index >= m_elementDesign.size())
		return;
	m_elementDesign[index].locked = (locked != FALSE) ? 1 : 0;
}

void GuScreen::ResetElementDesignDefaults(size_t index)
{
	if (index >= m_elementDesign.size())
		return;
	m_elementDesign[index].previewState = GuVisualState_En;
	m_elementDesign[index].locked = 0;
}

const GuElementDesignData& GuScreen::GetElementDesignData(size_t index) const
{
	// Индекс приходит из UI/файла, поэтому в release нужна реальная проверка
	// (ASSERT в release не работает — fixes.md P3.25). При выходе за диапазон
	// отдаём статический дефолт: Enabled, не зафиксирован, без порчи памяти.
	if (index >= m_elementDesign.size())
	{
		ASSERT(FALSE);
		static const GuElementDesignData kDefaultDesign;
		return kDefaultDesign;
	}
	return m_elementDesign[index];
}

GuElementDesignData& GuScreen::GetElementDesignData(size_t index)
{
	// Сначала восстанавливаем инвариант размера (самовосстановление вместо ASSERT).
	EnsureDesignSizeSync();
	if (index < m_elementDesign.size())
		return m_elementDesign[index];
	// Запись по неверному индексу девать некуда: отдаём «пустышку» экрана,
	// чтобы вызывающий не испортил вектор и не вышел за его границу.
	ASSERT(FALSE);
	return m_designFallback;
}

// Проверить, занято ли имя другим элементом на этом экране.
BOOL GuScreen::IsElementNameTaken(const CString& name, size_t exceptIndex) const
{
	if (name.IsEmpty())
		return FALSE;
	for (size_t i = 0; i < m_elements.size(); ++i)
	{
		if (i == exceptIndex)
			continue;
		const GuElement* elem = GetElement(i);
		if (elem != NULL && elem->GetElementName() == name)
			return TRUE;
	}
	return FALSE;
}

// Сгенерировать свободное имя element_1, element_2, …
//
// Перебор ограничен count + 1 элементами, и этого достаточно ГАРАНТИРОВАННО:
// имён вида element_N существует ровно N вариантов, а элементов на экране count,
// поэтому среди номеров 1..count+1 хотя бы один не занят (принцип Дирихле).
// Раньше цикл шёл до 1e6 с проверкой каждого имени по всему списку — O(n²) на
// массовой вставке (fixes.md P3.25), а после лимита возвращалось «element_1»,
// возможно уже занятое. Имена могут быть произвольными (переименование), но и
// тогда занятых номеров не больше count, так что граница остаётся верной.
CString GuScreen::AllocateDefaultElementName() const
{
	const size_t count = m_elements.size();
	for (size_t n = 1; n <= count + 1; ++n)
	{
		CString cand;
		cand.Format(_T("element_%u"), (unsigned)n);
		if (!IsElementNameTaken(cand, (size_t)-1))
			return cand;
	}
	return _T("element_1");	// недостижимо: граница перебора гарантирует свободное имя
}

// Привести имя к идентификатору C и сделать уникальным на экране (fixes.md P2.10).
// Сначала GuIdentifierSanitize (транслитерация кириллицы, '_' вместо недопустимых
// символов, ключевые слова C), затем суффикс _1, _2, … при коллизии с другим
// элементом; selfIndex из проверки исключается.
CString GuScreen::MakeUniqueElementName(const CString& desired, size_t selfIndex) const
{
	const CString base = GuIdentifierSanitize(desired, _T("element"));

	// Занятые имена других элементов экрана (сам переименовываемый не учитываем).
	std::vector<CString> taken;
	taken.reserve(m_elements.size());
	for (size_t i = 0; i < m_elements.size(); ++i)
	{
		if (i == selfIndex)
			continue;
		taken.push_back(m_elements[i].GetElementName());
	}
	return GuIdentifierMakeUnique(base, taken);
}

// Установить имя с автоматической уникализацией; возвращает записанное значение.
CString GuScreen::SetElementNameUnique(size_t index, const CString& desired)
{
	GuElement* elem = GetElement(index);
	if (elem == NULL)
		return CString();
	const CString unique = MakeUniqueElementName(desired, index);
	elem->SetElementName(unique);
	return unique;
}