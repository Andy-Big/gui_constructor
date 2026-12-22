// GuScreen.h : экран проекта (аналог TG_SCREEN) — имя и набор элементов.

#pragma once

#include <vector>
#include "GuElement.h"
#include "GuPrimitive.h"
#include "GuTypes.h"

// Поля группы «Дизайн» для одного элемента (хранятся отдельно от GuElement — см. m_elementDesign).
struct GuElementDesignData
{
	GuVisualState previewState;	// состояние отображения: предпросмотр на холсте и начальные options.* в export
	BYTE          locked;			// 1 — зафиксирован в редакторе, 0 — нет

	GuElementDesignData();
};

// Экран: имя + упорядоченный список элементов.
// Порядок в векторе = порядок отрисовки на холсте и в кодогене (последний — сверху).
class GuScreen
{
public:
	// Создать экран с именем по умолчанию "Screen_1" и без элементов.
	GuScreen();

	const CString& GetName() const { return m_name; }
	// Задать имя экрана напрямую (проверка политики/уникальности — в GuProject::SetScreenName;
	// загрузка .guip вызывает SetName после GuIdentifierSanitize).
	void SetName(const CString& name);

	// --- Поля TG_SCREEN для редактора и export (см. .guip v8) ---

	UINT16 GetBackColor() const { return m_backColor; }		// RGB565 фона экрана
	void SetBackColor(UINT16 c) { m_backColor = c; }
	UINT16 GetTextColor() const { return m_textColor; }		// RGB565 текста по умолчанию на экране
	void SetTextColor(UINT16 c) { m_textColor = c; }
	GuFont GetFont() const { return m_font; }
	void SetFont(GuFont font) { m_font = font; }
	// Индекс изображения фона экрана в таблице IMAGE проекта (0xFFFF — нет).
	// Сам файл хранится в ресурсах проекта: внешних путей в модели больше нет.
	UINT16 GetBgImageIndex() const { return m_bgImageIndex; }
	// Задать фон-картинку экрана и привести _callpaint к инварианту фона:
	// при наличии картинки экран получает свою generated-отрисовку.
	void SetBgImageIndex(UINT16 index);

	// funcs._callpaint / _process (режим + имя при GuScreenFunc_Custom).
	GuScreenFuncKind GetCallPaintKind() const { return m_callPaintKind; }
	// Задать режим отрисовки. Пока в фоне есть примитивы или фон-картинка,
	// режим принудительно остаётся Custom: фон/декор печатается только
	// собственной функцией экрана (plan_export.md, «Инвариант декора»).
	void SetCallPaintKind(GuScreenFuncKind kind);
	// Производное имя функции отрисовки декора: "_tgui_<Screen>ScreenPaint".
	// В .guip не хранится как отдельная сущность — это имя и есть custom paint.
	CString MakeDecorPaintName() const;
	// Привести _callpaint к инварианту фона/декора:
	//   * есть примитивы или фон-картинка — Custom + MakeDecorPaintName();
	//   * ни того, ни другого, а имя совпадает с декорным — Default и пустое имя.
	// Возвращает TRUE, если была заменена ПОЛЬЗОВАТЕЛЬСКАЯ функция отрисовки
	// (имя не пустое и не декорное) — вызывающий может предупредить об этом.
	BOOL SyncDecorPaintInvariant();
	// TRUE — в фоне экрана есть примитивы (декор требует своей отрисовки).
	BOOL HasDecor() const { return !m_primitives.empty(); }
	// TRUE — экрану нужна собственная generated-функция отрисовки
	// _tgui_<Screen>ScreenPaint: есть примитивы фона или фон-картинка экрана
	// (штатный _tgui_DefaultScreenPaint прошивки фон-картинку не рисует).
	BOOL RequiresGeneratedPaint() const
	{
		return !m_primitives.empty() || m_bgImageIndex != kGuImageNone;
	}
	const CString& GetCustomCallPaintName() const { return m_customCallPaintName; }
	void SetCustomCallPaintName(const CString& name) { m_customCallPaintName = name; }
	GuScreenFuncKind GetCallProcessKind() const { return m_callProcessKind; }
	void SetCallProcessKind(GuScreenFuncKind kind);
	const CString& GetCustomCallProcessName() const { return m_customCallProcessName; }
	void SetCustomCallProcessName(const CString& name) { m_customCallProcessName = name; }

	// Имя пользовательской функции по умолчанию для слота: <имя экрана>_<Paint|Process>Func.
	// Нужно панели свойств при переключении обработчика на «Своя», когда имя ещё пустое.
	CString MakeDefaultCustomFuncName(GuScreenFuncSlot slot) const;

	// prevscreen: имя экрана проекта (пусто → NULL).
	const CString& GetPrevScreenName() const { return m_prevScreenName; }
	void SetPrevScreenName(const CString& screenName) { m_prevScreenName = screenName; }

	// --- Подложка «Дизайн» экрана (только редактор, не export tgui) ---

	static const int kDefaultDesignUnderlayTransparency = 70;	// 0 непрозрачно, 100 невидимо

	// Индекс подложки «Дизайн» в таблице UNDERLAY проекта (0xFFFF — нет).
	UINT16 GetDesignUnderlayIndex() const { return m_designUnderlayIndex; }
	void SetDesignUnderlayIndex(UINT16 index) { m_designUnderlayIndex = index; }
	// Прозрачность подложки, %: 0 — непрозрачна, 100 — не отображается.
	int GetDesignUnderlayTransparency() const { return m_designUnderlayTransparency; }
	void SetDesignUnderlayTransparency(int percent);
	// TRUE — подложку не рисовать («Отключить подложку»).
	BOOL IsDesignUnderlayDisabled() const { return m_designUnderlayDisabled; }
	void SetDesignUnderlayDisabled(BOOL disabled) { m_designUnderlayDisabled = disabled; }

	// Сбросить стиль экрана к базовым дефолтам tgui (как Main Screen).
	// Значения из «Настроек GUI» (TG_CONFIG) накладывает проект при создании
	// нового экрана — см. GuProject::ApplyTguiConfigToScreen.
	void ApplyDefaultScreenStyle();

	size_t GetElementCount() const { return m_elements.size(); }
	// Элемент по индексу; NULL, если индекс вне диапазона.
	GuElement* GetElement(size_t index);
	const GuElement* GetElement(size_t index) const;

	// Добавить новый элемент в конец списка и вернуть его индекс.
	size_t AddElement();
	// Вставить новый элемент в позицию insertIndex (0..GetElementCount();
	// GetElementCount() — в конец, то есть поверх остальных).
	// Запись «Дизайн» вставляется параллельно с дефолтами. Возвращает индекс нового элемента.
	size_t InsertElement(size_t insertIndex);
	// Удалить элемент по индексу; FALSE, если индекса нет.
	BOOL RemoveElement(size_t index);
	// Переместить элемент внутри экрана (порядок в векторе = порядок отрисовки:
	// последний элемент рисуется поверх остальных; тот же порядок уходит в export).
	// slotIndex — позиция вставки в ТЕКУЩЕМ списке: 0..GetElementCount().
	// Элемент встаёт перед элементом с индексом slotIndex,
	// slotIndex == GetElementCount() — в конец списка.
	// Запись «Дизайн» перемещается вместе с элементом (индексы остаются согласованными).
	// Возвращает новый индекс элемента или (size_t)-1, если порядок не изменился
	// (в т.ч. fromIndex вне диапазона, slotIndex вне 0..count или вставка на своё место).
	size_t MoveElementToSlot(size_t fromIndex, size_t slotIndex);
	// Массовая перестановка элементов для группового порядка отрисовки:
	// selected — индексы выбранных элементов (до сортировки допускаются любые
	// валидные уникальные индексы); toFront = TRUE — выбранные уходят в конец
	// списка (поверх остальных), FALSE — в начало (под всеми). Взаимный порядок
	// выбранных и невыбранных сохраняется; параллельный массив «Дизайн» едет вместе.
	// newIndices — новые индексы выбранных в порядке возрастания (если передано).
	// Возвращает TRUE, если порядок действительно изменился; FALSE — ошибка
	// (пустой/невалидный набор) или порядок уже был таким.
	BOOL ReorderElementsStable(std::vector<size_t> selected, BOOL toFront,
		std::vector<size_t>* newIndices = NULL);

	// --- Графические примитивы фона (декоративный слой, .guip v18) ---
	//
	// Отдельный вектор, а не общий список с дискриминатором: иначе затрагивался бы
	// весь ChildView (hit-test, выделение, drag), дерево и панель свойств
	// (plan.md §7.3). Порядок вектора = порядок перекрытия: поздний
	// примитив рисуется поверх раннего. Элементы всегда рисуются поверх примитивов.

	size_t GetPrimitiveCount() const { return m_primitives.size(); }
	// Примитив по индексу; NULL, если индекс вне диапазона.
	GuPrimitive* GetPrimitive(size_t index);
	const GuPrimitive* GetPrimitive(size_t index) const;
	// Добавить примитив в конец списка (он окажется поверх остальных).
	// Возвращает индекс вставленной записи.
	size_t AddPrimitive(const GuPrimitive& prim);
	// Вставить примитив на позицию insertIndex (0..GetPrimitiveCount()).
	// Позиция вне диапазона зажимается в конец. Возвращает фактический индекс —
	// по нему вызывающий выделяет созданный объект (как у InsertElement).
	size_t InsertPrimitiveAt(size_t insertIndex, const GuPrimitive& prim);
	// Удалить примитив по индексу; FALSE — такого индекса нет.
	// Индексы записей после удалённой сдвигаются на единицу.
	BOOL RemovePrimitive(size_t index);
	// Переместить примитив на позицию вставки slotIndex (0..GetPrimitiveCount()).
	// Возвращает новый индекс или (size_t)-1, если порядок не изменился
	// (правила те же, что у MoveElementToSlot).
	size_t MovePrimitiveToSlot(size_t fromIndex, size_t slotIndex);
	// Удалить все примитивы (загрузка экрана из .guip).
	// После очистки _callpaint возвращается к «По умолчанию», если был декорным.
	void ClearPrimitives();

	// --- Группа «Дизайн» (параллельно m_elements, тот же индекс) ---

	GuVisualState GetElementDesignPreviewState(size_t index) const;
	void SetElementDesignPreviewState(size_t index, GuVisualState state);
	BOOL GetElementDesignLocked(size_t index) const;
	void SetElementDesignLocked(size_t index, BOOL locked);
	// Сброс «Дизайн» для нового элемента: Enabled, не зафиксирован.
	void ResetElementDesignDefaults(size_t index);
	// Данные «Дизайн» для сериализации; индекс должен быть валиден.
	// При индексе вне диапазона константная версия отдаёт статический дефолт
	// (Enabled, не зафиксирован), неконстантная — «пустышку» экрана (fixes.md P3.25):
	// в release ASSERT не срабатывает, и без проверки было бы чтение за концом вектора.
	const GuElementDesignData& GetElementDesignData(size_t index) const;
	GuElementDesignData& GetElementDesignData(size_t index);

	// Имя элемента: уникальность на экране (для группы «Дизайн» и export).
	// exceptIndex — индекс, который не учитывается (текущий элемент); (size_t)-1 — ни один.
	BOOL IsElementNameTaken(const CString& name, size_t exceptIndex) const;
	// Подобрать свободное имя element_N (N с 1) — допустимый идентификатор C.
	CString AllocateDefaultElementName() const;
	// Привести desired к идентификатору C (GuIdentifierSanitize) и сделать уникальным
	// на экране: при коллизии добавляет _1, _2, … . selfIndex из проверки исключается.
	CString MakeUniqueElementName(const CString& desired, size_t selfIndex) const;
	// Записать имя элементу с проверкой политики/уникальности; возвращает итоговую строку.
	CString SetElementNameUnique(size_t index, const CString& desired);

private:
	// Инвариант: m_elementDesign.size() == m_elements.size().
	// При нарушении «Дизайн» самовосстанавливается (resize), а не только ASSERT.
	void EnsureDesignSizeSync();

	CString m_name;							// имя экрана (UTF-16 в памяти, UTF-8 в .guip)
	UINT16  m_backColor;					// цвет фона экрана, RGB565
	UINT16  m_textColor;					// цвет текста экрана по умолчанию, RGB565
	GuFont  m_font;							// шрифт экрана по умолчанию
	UINT16 m_bgImageIndex;					// индекс изображения фона в таблице IMAGE (0xFFFF — нет)
	GuScreenFuncKind m_callPaintKind;		// funcs._callpaint
	GuScreenFuncKind m_callProcessKind;		// funcs._process
	CString m_customCallPaintName;			// имя при Custom для _callpaint (UTF-8)
	CString m_customCallProcessName;		// имя при Custom для _process (UTF-8)
	CString m_prevScreenName;				// prevscreen, UTF-8 в .guip v13+
	UINT16  m_designUnderlayIndex;			// индекс подложки в таблице UNDERLAY (0xFFFF — нет)
	int     m_designUnderlayTransparency;	// 0..100, см. kDefaultDesignUnderlayTransparency
	BOOL    m_designUnderlayDisabled;		// не рисовать подложку
	std::vector<GuElement> m_elements;		// элементы экрана в порядке отрисовки
	std::vector<GuElementDesignData> m_elementDesign;	// «Дизайн» по индексу элемента
	std::vector<GuPrimitive> m_primitives;	// примитивы фона в порядке перекрытия
	// Приёмник записи GetElementDesignData() для индекса вне диапазона: вектор
	// остаётся нетронутым, «пустышка» живёт на экране (fixes.md P3.25).
	GuElementDesignData m_designFallback;
};
