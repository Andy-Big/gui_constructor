// GuProject.h : состояние редактируемого проекта (экраны, дисплей, сетка, файл .guip).

#pragma once

#include <vector>
#include "GuScreen.h"
#include "GuElementStyle.h"
#include "GuTguiConfig.h"
#include "GuResources.h"

// Вид текущего выделения в модели. Одна пара «вид + индекс» вместо набора
// независимых флагов: иначе возможны противоречивые состояния («выделен элемент
// и примитив одновременно»), а панель свойств не знает, что показывать.
enum GuSelectionKind
{
	GuSelection_None = 0,		// ничего не выделено: холст показывает активный экран
	GuSelection_Config = 1,		// узел «Настройки GUI» (TG_CONFIG)
	GuSelection_Element = 2,	// элемент активного экрана
	GuSelection_Primitive = 3	// графический примитив фона активного экрана
};

// Вид стартовой папки диалога, хранимой в .guip (v22). Порядок фиксирован:
// он же порядок записи пяти UTF-8 строк в файл (см. GuipFile.cpp).
enum GuProjectFolderKind
{
	GuProjectFolder_OpenProject = 0,		// открытие проекта (.guip) и «Сохранить как»
	GuProjectFolder_ImportFonts = 1,		// импорт шрифтов lcd_ui
	GuProjectFolder_ImportImages = 2,		// импорт изображений (IMAGE)
	GuProjectFolder_ImportUnderlays = 3,	// импорт подложек «Дизайн» (UNDERLAY)
	GuProjectFolder_Export = 4,				// экспорт generated-набора
	GuProjectFolder_Count = 5				// число хранимых папок (не значение вида)
};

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

	// --- Стартовые папки диалогов (.guip v22) ---
	// Хранятся в модели как абсолютные пути; пустая строка — папка не задана
	// (диалог открывается по умолчанию Windows). GetLastFolder(kind) возвращает
	// пустую строку для недопустимого kind.
	const CString& GetLastFolder(GuProjectFolderKind kind) const;
	// Запомнить абсолютный путь папки (нормализуется: относительный путь
	// приводится к полному, хвостовые '\\' убираются). Если значение реально
	// изменилось, документ помечается изменённым — путь входит в .guip.
	void SetLastFolder(GuProjectFolderKind kind, const CString& folder);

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

	// --- Вычисляемые идентификаторы (экспорт/панель свойств) ---
	// id экрана — индекс в списке экранов проекта (сквозная нумерация без пропусков);
	// id элемента — сквозной индекс по обходу проекта: экраны в порядке списка,
	// внутри экрана элементы в порядке списка. В .guip не хранятся.
	// Возвращает -1, если объект не найден.
	int GetScreenId(const GuScreen* scr) const;
	int GetElementId(const GuScreen* scr, size_t elementIndex) const;
	// Общее число элементов проекта (все экраны).
	size_t GetElementCountTotal() const;

	// --- Глобальная уникальность имён элементов (без учёта регистра) ---
	// Имена элементов должны быть уникальны по всему проекту: из них строятся
	// enum-константы TGE_<NAME>_ID в tgui_generated.h.
	// TRUE — имя занято другим элементом; exceptScreen/exceptIndex — исключаемый
	// элемент (NULL/(size_t)-1 — не исключать ни одного).
	BOOL IsElementNameTaken(const CString& name, const GuScreen* exceptScreen,
		size_t exceptIndex) const;
	// Подобрать свободное имя element_N (N с 1) по всему проекту.
	CString AllocateDefaultElementName() const;
	// Привести desired к идентификатору C (GuIdentifierSanitize) и сделать
	// уникальным по проекту (без учёта регистра): при коллизии — _1, _2, …
	CString MakeUniqueElementName(const CString& desired, const GuScreen* exceptScreen,
		size_t exceptIndex) const;
	// Записать элементу scr/index имя с глобальной проверкой уникальности;
	// возвращает итоговую строку. Пустая строка — элемента нет.
	CString SetElementNameUnique(GuScreen* scr, size_t index, const CString& desired);

	// Добавить экран и сделать его активным; возвращает индекс нового экрана.
	size_t AddScreen();
	// Вставить новый экран в позицию insertIndex (0..GetScreenCount();
	// GetScreenCount() — в конец списка). Имя — свободное Screen_N.
	// Новый экран становится активным. Возвращает индекс вставленного экрана.
	size_t InsertScreenAt(size_t insertIndex);
	// Дублировать экран screenIndex: копия полей и всех элементов вставляется
	// сразу за исходным (ниже в дереве) и становится активной.
	// Имя копии — свободное Screen_N; имена элементов копии делаются
	// уникальными по проекту (суффикс _1, _2, … при совпадении).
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
	// отрисовки). Функции-колбэки (funcs.*) не копируются: у копии дефолты нового
	// элемента (paint/process — Default, press/longpress — None, имена custom пустые).
	// Имя копии делается уникальным на экране (суффикс _1, _2, …).
	// Экран становится активным, копия — выделенной.
	// Возвращает индекс копии или (size_t)-1, если исходного элемента нет.
	size_t DuplicateElement(size_t screenIndex, size_t elementIndex);

	// --- Буфер стиля элемента (сессионный, в .guip не пишется) ---
	//
	// «Копировать стиль» снимает копируемые настройки элемента (GuElementStyle:
	// цвета, шрифт, выравнивание, заливка, фон-изображения, граница, repaintOnPress
	// и флаг «Весь элемент»). Имя, геометрия, текст, функции,
	// childscreen и группа «Дизайн» в снимок не входят.
	// Снимок один на проект; сбрасывается при новом документе и загрузке .guip
	// (таблицы ресурсов другого проекта другие).

	// Снять стиль элемента в буфер. FALSE — такого экрана/элемента нет.
	BOOL CopyElementStyle(size_t screenIndex, size_t elementIndex);
	// Применить стиль из буфера к элементу. Зафиксированный элемент не меняется
	// (править у него можно только группу «Дизайн»). Индексные ссылки на шрифт и
	// изображения проверяются по актуальным таблицам проекта (битые сбрасываются
	// в «не задан»/«нет»). Документ помечается изменённым, только если стиль цели
	// реально изменился.
	// FALSE — буфер пуст, экрана/элемента нет или элемент зафиксирован;
	// TRUE — стиль применён (возможно, значения уже совпадали).
	BOOL PasteElementStyle(size_t screenIndex, size_t elementIndex);
	// Применить стиль из буфера ко ВСЕМ выделенным элементам активного экрана
	// (одиночное выделение — тот же путь, что PasteElementStyle). Если среди
	// выделенных есть зафиксированный, операция отклоняется целиком без частичных
	// изменений (как остальные групповые команды). Документ помечается изменённым
	// только у изменившихся элементов (см. PasteElementStyle).
	// FALSE — буфер пуст, выделены не элементы, нет активного экрана или есть
	// зафиксированный элемент; TRUE — стиль применён ко всей группе (возможно,
	// какие-то элементы уже имели такой же стиль).
	BOOL PasteElementStyleToSelectedElements();
	// TRUE — в буфере есть снятый стиль («Вставить стиль» доступно).
	BOOL HasStyleClipboard() const { return m_styleClipboardValid; }
	// Очистить буфер стиля (новый документ, загрузка проекта).
	void ClearStyleClipboard();

	// --- Буфер элемента (сессионный, в .guip не пишется) ---
	//
	// Аналог DuplicateElement, но через буфер: копируются свойства элемента
	// (GuElement + «Состояние отображения» группы «Дизайн»), КРОМЕ флага
	// «Зафиксирован» (вставленный элемент всегда незафиксирован) и функций-колбэков
	// (у нового элемента дефолтные обработчики, как при создании: paint/process —
	// Default, press/longpress — None, имена custom пустые). Имя копируется
	// с суффиксом уникальности, как при дублировании. Индексы шрифта/изображений
	// при вставке проверяются по таблицам текущего проекта.

	// Снять копию элемента в буфер «Копировать». FALSE — такого экрана/элемента нет.
	BOOL CopyElement(size_t screenIndex, size_t elementIndex);
	// Вставить новый элемент из буфера на экран screenIndex в конец списка
	// (поверх остальных) с центром в логической точке (centerLogicalX, centerLogicalY).
	// Позиция привязывается к сетке (если включена) и клэмпится к дисплею, как при
	// создании нового элемента. Новый элемент становится выделенным, экран — активным;
	// документ помечается изменённым.
	// Возвращает индекс нового элемента или (size_t)-1, если буфер пуст/экрана нет.
	size_t PasteElement(size_t screenIndex, int centerLogicalX, int centerLogicalY);
	// TRUE — в буфере есть скопированный элемент («Вставить» доступно).
	BOOL HasElementClipboard() const { return m_elementClipboardValid; }
	// Очистить буфер элемента (новый документ, загрузка проекта).
	void ClearElementClipboard();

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

	// --- Примитивы фона (.guip v18, plan.md §7.3) ---
	//
	// Создание всегда идёт через "центр" в логических пикселях: габарит нового
	// примитива одинаков для всех видов (kNewPrimitiveSize × kNewPrimitiveSize,
	// как у нового элемента), а видовая геометрия выводится из этого квадрата.
	// Цвета — из «Настроек GUI» (btnbackcolor_en / btnbordercolor_en), привязка
	// к сетке и клэмп к дисплею — те же помощники, что у элементов.

	// Габарит нового примитива по обеим осям, логические px (фигуры).
	static const int kNewPrimitiveSize = 20;
	// Ширина региона нового текстового примитива, логические px: в квадрат
	// 20×20 не влезает даже короткая надпись, а по высоте хватает строки шрифта.
	static const int kNewTextPrimitiveWidth = 80;

	// Собрать примитив вида kind с центром (centerX, centerY): квадрат 20×20,
	// привязка к сетке (если включена) и клэмп к дисплею, затем видовая
	// нормализация GuPrimitiveValidateAndClamp. Результат всегда валиден.
	GuPrimitive MakeDefaultPrimitive(GuPrimitiveKind kind, int centerX, int centerY) const;
	// Вставить примитив на активный экран в позицию insertIndex (в конец, если
	// insertIndex вне диапазона); примитив становится выделенным, документ —
	// изменённым. Возвращает индекс или (size_t)-1, если экрана нет или запись
	// отвергнута валидацией.
	size_t AddPrimitiveOnActiveScreen(GuPrimitiveKind kind, int centerX, int centerY,
		size_t insertIndex);
	// То же для явно заданного экрана; экран становится активным.
	size_t InsertPrimitiveOnScreen(size_t screenIndex, GuPrimitiveKind kind,
		int centerX, int centerY, size_t insertIndex);
	// Дублировать примитив: копия вставляется сразу за исходной (выше в порядке
	// перекрытия) и становится выделенной. (size_t)-1 — исходной записи нет.
	size_t DuplicatePrimitive(size_t screenIndex, size_t primitiveIndex);
	// Удалить примитив; выделение активного экрана корректируется так же, как
	// при удалении элемента (следующий на месте удалённого или последний).
	BOOL DeletePrimitive(size_t screenIndex, size_t primitiveIndex);
	// Удалить выделенный примитив; FALSE — выделен не примитив.
	BOOL DeleteSelectedPrimitive();
	// Переместить примитив в позицию вставки slotIndex (порядок = порядок
	// перекрытия). Индекс выделения пересчитывается, чтобы выделение осталось
	// на перемещённом объекте.
	BOOL MovePrimitive(size_t screenIndex, size_t fromIndex, size_t slotIndex);

	// Создать примитив вида kind по протяжке/прямоугольнику (x1, y1)-(x2, y2) в
	// логических пикселях. Для Line это концы отрезка (направление сохраняется),
	// для остальных видов — углы габарита (normalize внутри). Круг вписывается
	// в меньшую сторону габарита (центр — центр габарита). Для Image картинка НЕ
	// назначается (imageIndex = kGuImageNone): до назначения картинки допустим
	// произвольный размер (шахматка-заглушка), при назначении размер подгонит
	// SyncImagePrimitiveGeometry. Привязка к сетке выполняется вызывающим холстом
	// (точки уже привязаны) — здесь только видовая нормализация
	// GuPrimitiveValidateAndClamp. Новый примитив становится выделенным, экран —
	// активным, документ — изменённым. Возвращает индекс или (size_t)-1.
	size_t InsertPrimitiveFromDragOnScreen(size_t screenIndex, GuPrimitiveKind kind,
		int x1, int y1, int x2, int y2, size_t insertIndex);

	// --- Буфер примитивов (сессионный, в .guip не пишется) ---
	// Отдельный от буфера элементов общий на проект буфер «Копировать/Вырезать/
	// Вставить» для примитивов слоя «Фон». Хранит снимок GuPrimitive целиком
	// (включая геометрию и imageIndex); при вставке фиксация снимается, ссылка
	// на IMAGE и шрифт проверяются по таблицам проекта, позиция центрируется в
	// переданной точке с привязкой к сетке и клэмпом.
	// Снять копию примитива; FALSE — такого экрана/примитива нет.
	BOOL CopyPrimitive(size_t screenIndex, size_t primitiveIndex);
	// Вставить примитив из буфера на экран screenIndex с центром габарита в
	// (centerLogicalX, centerLogicalY), в конец списка (поверх остальных).
	// Новый примитив выделяется, экран становится активным, документ — изменённым.
	// Возвращает индекс или (size_t)-1 (буфер пуст или экрана нет).
	size_t PastePrimitive(size_t screenIndex, int centerLogicalX, int centerLogicalY);
	// TRUE — в буфере есть скопированный примитив.
	BOOL HasPrimitiveClipboard() const { return m_primitiveClipboardValid; }
	// Очистить буфер примитивов (новый документ, загрузка проекта).
	void ClearPrimitiveClipboard();

	// --- Буфер стиля примитивов (сессионный, в .guip не пишется) ---
	// Отдельный от стиля элементов буфер. Копируется только визуальный стиль
	// вида (GuPrimitiveStyle); переносится только на примитив того же вида.
	// У вида Image стиля нет — копирование/вставка для него недоступны.
	// Снять стиль примитива; FALSE — экрана/примитива нет или это Image.
	BOOL CopyPrimitiveStyle(size_t screenIndex, size_t primitiveIndex);
	// Применить стиль из буфера к примитиву того же вида; зафиксированный
	// примитив не меняется, геометрия и текст остаются прежними.
	// FALSE — буфер пуст, вида нет/он не совпадает, примитив зафиксирован.
	BOOL PastePrimitiveStyle(size_t screenIndex, size_t primitiveIndex);
	// TRUE — в буфере есть снятый стиль примитива.
	BOOL HasPrimitiveStyleClipboard() const { return m_primitiveStyleClipboardValid; }
	// Снимок стиля примитива в буфере (действителен при HasPrimitiveStyleClipboard).
	// Нужен панели/меню для проверки совпадения вида с выделенным примитивом.
	const GuPrimitiveStyle& GetPrimitiveStyleClipboard() const { return m_primitiveStyleClipboard; }
	// Очистить буфер стиля примитивов (новый документ, загрузка проекта).
	void ClearPrimitiveStyleClipboard();

	// Текущее выделение: вид + primary-индекс одной парой. Два независимых флага
	// (элемент / настройки GUI) допускали противоречивое состояние «выделены оба»,
	// а с появлением примитивов фона флагов стало бы три. Индекс относится
	// к активному экрану; -1 — выделения нет.
	//
	// Для элементов поддерживается МНОЖЕСТВЕННОЕ выделение (слой «Элементы»):
	// m_selectedElements — отсортированный набор индексов выбранных элементов
	// активного экрана; m_selectionIndex (primary) всегда входит в набор и задаёт
	// «основной» элемент для дерева/одиночных команд. Инвариант:
	//   kind == Element  → m_selectedElements непуст и содержит m_selectionIndex;
	//   kind != Element  → m_selectedElements пуст.
	GuSelectionKind GetSelectionKind() const { return m_selectionKind; }
	int GetSelectionIndex() const { return m_selectionIndex; }
	// Обёртка: primary-индекс выделенного элемента активного экрана, -1 — выделен не элемент.
	int GetSelectedElementIndex() const
	{
		return (m_selectionKind == GuSelection_Element) ? m_selectionIndex : -1;
	}
	// Выделить один элемент по индексу (сбрасывает прежнюю группу);
	// недопустимый индекс снимает выделение.
	void SetSelectedElementIndex(int index);
	// Все выбранные элементы активного экрана (отсортированные индексы).
	// Пустой вектор — выделены не элементы (или ничего).
	const std::vector<int>& GetSelectedElementIndices() const { return m_selectedElements; }
	// Число выбранных элементов (0 — не элементы).
	int GetSelectedElementCount() const { return (int)m_selectedElements.size(); }
	// TRUE — элемент с индексом index входит в текущее выделение.
	BOOL IsElementSelected(int index) const;
	// TRUE — среди выбранных элементов есть зафиксированный («Зафиксирован»):
	// перемещение/удаление/правка свойств группы блокируются (кроме самого флага).
	BOOL HasLockedSelectedElement() const;
	// Ctrl+клик: добавить элемент в выделение или убрать из него. Первый элемент
	// создаёт одиночное выделение; снятие последнего снимает выделение целиком;
	// primary переходит на добавленный (или первый оставшийся) элемент.
	void ToggleElementSelection(int index);
	// Удалить ВСЕ выбранные элементы активного экрана (групповое удаление).
	// FALSE — выделены не элементы или среди них есть зафиксированный (ничего
	// не меняется); после успеха выделение снимается полностью.
	BOOL DeleteSelectedElements();
	// Переместить выбранные элементы на передний/задний план (порядок отрисовки),
	// сохранив их взаимный порядок; индексы выделения пересчитываются.
	// FALSE — порядка не изменилось или выделение не групповое.
	BOOL MoveSelectedElementsToFront();
	BOOL MoveSelectedElementsToBack();
	// Обёртка: индекс выделенного примитива фона активного экрана, -1 — не примитив.
	int GetSelectedPrimitiveIndex() const
	{
		return (m_selectionKind == GuSelection_Primitive) ? m_selectionIndex : -1;
	}
	// Выделить примитив фона активного экрана; недопустимый индекс снимает выделение.
	void SelectPrimitive(int index);
	// Снять выделение (вид None).
	void ClearSelection();

	// Выбор в дереве проекта: узел «Настройки GUI» (TG_CONFIG).
	BOOL IsProjectConfigSelected() const { return m_selectionKind == GuSelection_Config; }
	void SelectProjectConfig();

	// --- Активный слой холста (state инструмента, профиль приложения) ---

	GuCanvasLayer GetActiveLayer() const { return m_activeLayer; }
	// Сделать слой активным. Смена слоя СНИМАЕТ выделение: строгий режим
	// (plan.md §7.3) не допускает состояния «выделен примитив,
	// а активны элементы» — иначе непонятно, чьи свойства показывает панель.
	// Повторная установка того же слоя ничего не меняет.
	void SetActiveLayer(GuCanvasLayer layer);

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
	// После Open:v16 и старше хранили ПУТИ ресурсов, а v17 встраивает файлы.
	// Возвращает число потерянных ссылок (фон экрана/элемента, подложка) и обнуляет
	// счётчик; 0 — миграция ничего не потеряла (предупреждать не о чем).
	int ConsumeLegacyAssetsDroppedWarning();

	// Прижать все элементы и примитивы фона всех экранов к текущим размерам дисплея.
	void ClampElementsToDisplay();

	// --- Встроенные ресурсы .guip v17 (§7.1–7.4 plan.md) ---

	const GuProjectResources& GetResources() const { return m_resources; }
	// Ревизия таблиц ресурсов: ключ кэшей растров (фон элемента, подложка).
	UINT32 GetResourcesRevision() const { return m_resources.GetRevision(); }

	// Импорт шрифта: свободное имя — добавление, занятое — замена (только если allowReplace).
	// Равное содержимое существующего шрифта — молчаливое «уже есть» (unchanged).
	// replaced/unchanged — что именно произошло (для сообщения пользователю).
	// Возвращает индекс шрифта или (size_t)-1, если импорт отклонён/не удался.
	size_t ImportFont(const GuFontResource& font, BOOL allowReplace,
		BOOL& outReplaced, BOOL& outUnchanged);
	// Импорт изображения в таблицу IMAGE (тот же протокол замены, что у шрифта).
	size_t ImportImage(const GuImageResource& image, BOOL allowReplace,
		BOOL& outReplaced, BOOL& outUnchanged);
	// Импорт подложки в таблицу UNDERLAY (тот же протокол замены).
	size_t ImportUnderlay(const GuImageResource& underlay, BOOL allowReplace,
		BOOL& outReplaced, BOOL& outUnchanged);

	// Удалить ресурс и обнулить/сдвинуть все ссылки на него (таблицы остаются плотными).
	// FALSE — индекса нет. При успехе документ помечается изменённым.
	BOOL DeleteFont(size_t index);
	BOOL DeleteImage(size_t index);
	BOOL DeleteUnderlay(size_t index);

	// Сколько ссылок обнулится/сдвинется при удалении ресурса (для подтверждения).
	// Индекс вне диапазона — 0.
	int CountFontReferences(size_t index) const;
	int CountImageReferences(size_t index) const;
	int CountUnderlayReferences(size_t index) const;

	// Пиксельные размеры изображения таблицы IMAGE (для примитива «Изображение»).
	// imageIndex — индекс IMAGE (0xFFFF — нет); outWidth/outHeight — пиксели
	// (0 при ошибке). Возвращает FALSE, если ресурса нет или картинка не декодируется.
	BOOL GetImagePixelSize(UINT16 imageIndex, UINT& outWidth, UINT& outHeight) const;
	// Привести геометрию примитива-изображения к размеру его картинки:
	// левый верхний угол (x1, y1) сохраняется, x2/y2 = x1+width-1 / y1+height-1.
	// Битый/отсутствующий индекс IMAGE обнуляется в kGuImageNone, размеры при
	// этом не меняются (заглушка). Для остальных видов — без действий.
	void SyncImagePrimitiveGeometry(GuPrimitive& prim) const;

	// Подписи ресурсов для property grid / панели ресурсов.
	// Шрифт: "(не задан)" для 0xFF, имя ресурса, "id N (нет в таблице)" для битой ссылки.
	CString GetFontDisplayName(GuFont fontId) const;
	// Разобрать подпись шрифта; FALSE — строка не соответствует ни одному варианту.
	BOOL ParseFontDisplayName(LPCTSTR name, GuFont& outFontId) const;
	// Изображение/подложка: "(нет)" для 0xFFFF, иначе имя ресурса или "index N (нет в таблице)".
	CString GetImageDisplayName(UINT16 imageIndex) const;
	BOOL ParseImageDisplayName(LPCTSTR name, UINT16& outIndex) const;
	CString GetUnderlayDisplayName(UINT16 underlayIndex) const;
	BOOL ParseUnderlayDisplayName(LPCTSTR name, UINT16& outIndex) const;
	// TRUE — в проекте есть хотя бы один шрифт (текст можно рисовать растром lcd_ui).
	BOOL IsFontSelectionEnabled() const { return m_resources.GetFontCount() > 0; }
	// Индекс шрифта для отрисовки кнопки: элемент → экран → TG_CONFIG::btnfont →
	// первый шрифт таблицы. 0xFF — шрифтов в проекте нет (рисуется GDI-текстом).
	GuFont ResolveElementDrawFont(const GuElement* elem, const GuScreen* scr) const;
	// Индекс шрифта для текстового примитива: примитив → шрифт экрана →
	// TG_CONFIG::scrfont → первый шрифт таблицы. 0xFF — шрифтов в проекте нет
	// (текст примитива не рисуется, регион остаётся залитым цветом фона).
	GuFont ResolvePrimitiveDrawFont(const GuPrimitive* prim, const GuScreen* scr) const;
	// Растр шрифта по индексу таблицы проекта; NULL — индекса нет.
	const GuLcdUiFontBitmap* GetFontBitmapForDraw(GuFont fontId) const;

	// Заменить все экраны (после загрузки файла); активный индекс проверяется и правится.
	void AssignScreens(const std::vector<GuScreen>& screens, size_t activeScreenIndex);
	// Задать настройки редактора (сетка) при загрузке; gridSize вне диапазона игнорируется.
	void SetEditorSettings(UINT gridSize, BOOL gridSnap, BOOL gridVisible = TRUE);

	// Заменить таблицы ресурсов при загрузке файла (индексы уже ссылаются на них).
	void AssignResources(const GuProjectResources& resources);

	// Учесть обнулённые при загрузке ссылки на внешние файлы (v16 → v17, см.
	// ConsumeLegacyAssetsDroppedWarning).
	void AddLegacyAssetsDropped(int count);

private:
	// Гарантировать наличие хотя бы одного экрана и корректный активный индекс.
	void EnsureDefaultScreen();
	// Стиль нового экрана из TG_CONFIG («Настройки GUI»): цвет фона (scrbackcolor),
	// цвет текста (scrtextcolor) и шрифт (scrfont). В прошивке эти поля копируются
	// в TG_SCREEN при _tgui_*ScreenInit, поэтому новый экран редактора выглядит так же,
	// как окажется на МК, и не тащит палитру Main Screen.
	void ApplyTguiConfigToScreen(GuScreen& screen) const;
	// Стиль нового элемента из TG_CONFIG: цвета текста/фона/рамки по состояниям
	// (en/press/dis/act), шрифт (btnfont), радиус углов и толщину границы (btn*).
	// Аналог инициализации TG_BUTTON из TG_CONFIG при _tgui_*ScreenInit.
	void ApplyTguiConfigToElement(GuElement& element) const;
	// Цвета нового примитива фона из TG_CONFIG: заливка — btnbackcolor_en,
	// контур/линия — btnbordercolor_en. Это дефолты при создании, а не ссылки:
	// правка «Настроек GUI» на уже созданные примитивы не влияет.
	void ApplyTguiConfigToPrimitive(GuPrimitive& primitive) const;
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
	CString m_lastFolders[GuProjectFolder_Count];	// стартовые папки диалогов (.guip v22), абсолютные пути
	std::vector<GuScreen> m_screens;	// экраны проекта (индекс = номер в списке слева)
	size_t  m_activeScreenIndex;	// индекс активного экрана
	GuSelectionKind m_selectionKind;	// вид выделения (None/Config/Element/Primitive)
	int     m_selectionIndex;		// primary-индекс элемента/примитива активного экрана (-1 — нет)
	std::vector<int> m_selectedElements;	// все выбранные элементы (отсортированы; только kind == Element)
	GuCanvasLayer m_activeLayer;	// активный слой холста (элементы или фон), не в .guip
	GuTguiConfig m_tguiConfig;		// глобальные настройки GUI (TG_CONFIG)
	GuProjectResources m_resources;	// встроенные ресурсы v17: шрифты, изображения, подложки
	int     m_nameNormalizeCount;	// имён исправлено при последнем Open (P2.10, для предупреждения)
	int     m_legacyAssetsDropped;	// ссылок на внешние файлы потеряно при Open v16 → v17
	CString m_lastSaveError;		// причина последней неудачи сохранения (P2.18, пусто — нет)
	GuElementStyle m_styleClipboard;	// снимок стиля для «Вставить стиль» (сессия, не .guip)
	BOOL m_styleClipboardValid;		// TRUE — в снимке есть стиль элемента
	GuElement m_elementClipboard;	// копия элемента для «Вставить» (сессия, не .guip)
	GuVisualState m_elementClipboardPreviewState;	// «Состояние отображения» скопированного элемента
	BOOL m_elementClipboardValid;	// TRUE — в буфере есть скопированный элемент
	GuPrimitive m_primitiveClipboard;	// копия примитива фона для «Вставить» (сессия, не .guip)
	BOOL m_primitiveClipboardValid;	// TRUE — в буфере есть скопированный примитив
	GuPrimitiveStyle m_primitiveStyleClipboard;	// снимок стиля примитива для «Вставить стиль»
	BOOL m_primitiveStyleClipboardValid;	// TRUE — в снимке есть стиль примитива
};

// Глобальный (на приложение) экземпляр проекта.
GuProject& GuGetProject();
