// GuPropertiesPane.h : панель свойств выбранного элемента (E4).
//
// Внутри — CMFCPropertyGridCtrl: «Дизайн», «Позиция», «Текст», «Фон», «ID/group».
// Панель живёт в клиентской области CDesignHostWnd справа от холста.

#pragma once

#include <vector>
#include "../model/GuTypes.h"

class GuTguiConfig;
class CGuPropertyGridListProperty;
class GuScreen;
class GuProject;
class CGuPropertiesPane;

// Список свойств панели. Отличается от CMFCPropertyGridCtrl только обработкой Tab.
// Штатный грид ловит клавишу в PreTranslateMessage → OnActivateByTab, то есть
// ДО панели: он начинал бы править текущую же строку, а у строки с кнопкой
// переключал фокус на кнопку. Здесь Tab отдаётся панели — переход к следующей
// строке панели (см. CGuPropertiesPane::MoveFocusToAdjacentProperty).
class CGuPropertyGridCtrl : public CMFCPropertyGridCtrl
{
public:
	// m_pTabHost = NULL до SetTabHost(): панель-владелец появится после Create.
	CGuPropertyGridCtrl();

	// Панель-владелец, которой передаётся Tab из полей свойств
	// (NULL — клавиша обрабатывается штатно).
	void SetTabHost(CGuPropertiesPane* pTabHost) { m_pTabHost = pTabHost; }

	// Перехват Tab/Shift+Tab раньше базового обработчика.
	// Возвращает TRUE, если клавиша уже отработана (переход к соседнему полю).
	virtual BOOL PreTranslateMessage(MSG* pMsg);

private:
	CGuPropertiesPane* m_pTabHost;	// панель свойств, выполняющая переход по Tab
};

// Панель CMFCPropertyGridCtrl: свойства выбранного элемента или активного экрана (E4).
class CGuPropertiesPane : public CWnd
{
	// Переход по Tab выполняет панель, а вызывает его грид (см. CGuPropertyGridCtrl).
	friend class CGuPropertyGridCtrl;

public:
	CGuPropertiesPane();

	// Создать окно-обёртку панели (внутри создаётся сам property grid).
	BOOL Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID);
	// Перестроить список свойств по выделению элемента или активному экрану.
	void RefreshFromSelection();
	// Обновить X/Y/Ш/В в уже открытой панели (move/resize на холсте, без RemoveAll).
	void SyncGridGeometryFromElement();

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	// Уведомление property grid об изменении значения — применить к модели.
	afx_msg LRESULT OnPropertyChanged(WPARAM wParam, LPARAM lParam);
	DECLARE_MESSAGE_MAP()

private:
	// Идентификаторы свойств: хранятся в CMFCPropertyGridProperty::SetData()
	// и по ним ApplyPropertyChange понимает, какое поле элемента менять.
	enum GuPropId
	{
		PropPosX = 1,			// X элемента
		PropPosY,				// Y элемента
		PropPosW,				// ширина элемента
		PropPosH,				// высота элемента
		PropTextUtf8,			// текст элемента (UTF-8 на МК)
		PropTextFullElement,	// флаг «Весь элемент»
		PropTextX,				// X области текста (относительно элемента)
		PropTextY,				// Y области текста
		PropTextW,				// ширина области текста
		PropTextH,				// высота области текста
		PropFont,				// шрифт (GuFont)
		PropBgPaint,			// способ заливки фона (GuBgPaint)
		PropAlignH,				// горизонтальное выравнивание текста
		PropAlignV,				// вертикальное выравнивание текста
		PropRepaintOnPress,		// options.repaintonpress (перерисовка при нажатии)
		PropChildScreen,		// childscreen: имя экрана проекта
		PropTextColorEn,		// цвет текста, Enabled
		PropTextColorPress,		// цвет текста, Pressed
		PropTextColorDis,		// цвет текста, Disabled
		PropTextColorAct,		// цвет текста, Active
		PropBackColorEn,		// цвет фона, Enabled
		PropBackColorPress,		// цвет фона, Pressed
		PropBackColorDis,		// цвет фона, Disabled
		PropBackColorAct,		// цвет фона, Active
		PropBgImageEn,			// BMP-фон, Enabled
		PropBgImagePress,		// BMP-фон, Pressed
		PropBgImageDis,			// BMP-фон, Disabled
		PropBgImageAct,			// BMP-фон, Active
		PropBorderColorEn,		// цвет рамки, Enabled
		PropBorderColorPress,	// цвет рамки, Pressed
		PropBorderColorDis,		// цвет рамки, Disabled
		PropBorderColorAct,		// цвет рамки, Active
		PropCornerRadius,		// corner_radius, px
		PropBorderWidth,		// border_width, px
		PropCallPaint,			// funcs._call_paint (GuElementFuncKind)
		PropCallProcess,		// funcs._call_process
		PropCallPress,			// funcs._call_press
		PropCallLongpress,		// funcs._call_longpress
		PropCustomCallPaint,	// имя при «Своя» для paint
		PropCustomCallProcess,
		PropCustomCallPress,
		PropCustomCallLongpress,
		PropDesignPreviewState,	// «Состояние отображения» (.guip v6+, export options.active/pressed/disabled)
		PropDesignLocked,		// «Зафиксирован» (.guip v6+)
		PropDesignElementName,	// «Имя» элемента (.guip v7+)

		// Примитивы фона (plan.md §7.3). Набор строк зависит от вида:
		// у Rect — углы и radius, у Circle — центр и радиус, у Line — два конца.
		PropPrimKind = 300,		// вид (только для чтения)
		PropPrimLocked,			// «Зафиксирован»
		PropPrimFillOn,			// стиль Fill
		PropPrimBorderOn,		// стиль Border
		PropPrimFillColor,		// цвет заливки (RGB565)
		PropPrimBorderColor,	// цвет контура/линии (RGB565)
		PropPrimBorderWidth,	// толщина контура/линии, px
		PropPrimCornerRadius,	// радиус скругления Rect, px
		PropPrimX,				// Rect: X левого края; Circle: X центра
		PropPrimY,				// Rect: Y верхнего края; Circle: Y центра
		PropPrimW,				// Rect: ширина
		PropPrimH,				// Rect: высота
		PropPrimRadius,			// Circle: радиус
		PropPrimLineX1,			// Line: X первого конца
		PropPrimLineY1,			// Line: Y первого конца
		PropPrimLineX2,			// Line: X второго конца
		PropPrimLineY2,			// Line: Y второго конца
		PropPrimText,			// Text: строка надписи (UTF-8 в .guip)
		PropPrimFont,			// Text: шрифт (GuFont)
		PropPrimAlignH,			// Text: горизонтальное выравнивание
		PropPrimAlignV,			// Text: вертикальное выравнивание
		PropPrimImage,			// Image: индекс изображения в таблице IMAGE
		PropScreenName = 100,	// имя активного экрана
		PropScreenId,			// вычисляемый id экрана (только чтение)
		PropElementId,			// вычисляемый id элемента (только чтение)
		PropScreenBackColor,	// цвет фона экрана (RGB565)
		PropScreenTextColor,	// цвет текста экрана (RGB565)
		PropScreenFont,			// шрифт экрана по умолчанию
		PropScreenBgImage,		// BMP фона экрана
		PropScreenCallPaint,		// funcs._callpaint (GuScreenFuncKind)
		PropScreenCallProcess,		// funcs._process
		PropScreenCustomCallPaint,	// имя при «Своя» для _callpaint
		PropScreenCustomCallProcess,
		PropScreenPrevScreen,		// prevscreen: имя экрана проекта
		PropScreenDesignUnderlay,	// подложка экрана (PNG/JPG/BMP)
		PropScreenDesignUnderlayTransparency,	// 0..100
		PropScreenDesignUnderlayDisabled,		// не рисовать подложку

		// GuTguiConfig (TG_CONFIG), узел «Настройки GUI».
		PropCfgScrTextColor = 200,
		PropCfgScrBackColor,
		PropCfgScrFont,
		PropCfgBtnTextEn,
		PropCfgBtnTextPress,
		PropCfgBtnTextDis,
		PropCfgBtnTextAct,
		PropCfgBtnBackEn,
		PropCfgBtnBackPress,
		PropCfgBtnBackDis,
		PropCfgBtnBackAct,
		PropCfgBtnBorderEn,
		PropCfgBtnBorderPress,
		PropCfgBtnBorderDis,
		PropCfgBtnBorderAct,
		PropCfgBtnFont,
		PropCfgBtnCornerRadius,
		PropCfgBtnBorderWidth,
		PropCfgMbTextFont,
		PropCfgMbCaptFont,
		PropCfgMbTextColor,
		PropCfgMbBoxBackColor,
		PropCfgMbCaptTextColor,
		PropCfgMbCaptBackColor,
	};

	// Полностью пересоздать дерево свойств (смена выделения, загрузка .guip).
	// Обычные правки значений модель принимает без перестроения — см. SyncGrid*.
	void RebuildGrid();
	// Построить свойства группы элементов (множественное выделение): одинаковые
	// значения показываются как у одного элемента, различающиеся — пустыми;
	// правка применяется ко всем элементам группы.
	void RebuildMultiElementGrid(const GuScreen* scr, const std::vector<int>& indices);
	// Построить свойства активного экрана (когда элемент не выделен).
	void RebuildScreenGrid(const GuScreen* scr);
	// Построить свойства TG_CONFIG (узел «Настройки GUI»).
	void RebuildProjectConfigGrid(const GuProject& project);
	// Построить свойства примитива фона: вид (только чтение), фиксация,
	// геометрия по виду и стиль (plan.md §7.3).
	void RebuildPrimitiveGrid(const GuScreen* scr, size_t primitiveIndex);
	// Применить изменение свойства активного экрана.
	BOOL ApplyScreenPropertyChange(CMFCPropertyGridProperty* pProp, GuScreen* scr, GuProject& project);
	BOOL ApplyProjectConfigPropertyChange(CMFCPropertyGridProperty* pProp, GuProject& project);
	// Применить изменение свойства выделенного примитива фона (активный экран).
	BOOL ApplyPrimitivePropertyChange(CMFCPropertyGridProperty* pProp, GuProject& project);
	// Переписать числовое свойство примитива фактическим значением из модели
	// (после нормализации/клэмпа). FALSE — поле не числовое (флаг, цвет),
	// его в панели не переписываем.
	BOOL SyncPrimitiveIntProp(CMFCPropertyGridProperty* pProp, GuPropId id);
	// Переписать в панели числовые строки выделенного примитива (после drag/resize
	// на холсте). Состав строк зависит от вида, поэтому перебираются все id.
	void SyncPrimitiveGeometryRows();
	// Применить изменившееся свойство к модели.
	// Возвращает TRUE, если изменение принято и нужно перерисовать холст/статус.
	BOOL ApplyPropertyChange(CMFCPropertyGridProperty* pProp);
	// Применить изменение свойства к группе выделенных элементов (множественное
	// выделение): новое значение записывается во все элементы группы.
	BOOL ApplyMultiElementPropertyChange(CMFCPropertyGridProperty* pProp, GuScreen* scr,
		GuProject& project, const std::vector<int>& indices);
	// Создать свойство-цвет (RGB565 элемента показывается как COLORREF, кнопка
	// строки открывает диалог с S/V-квадратом и полосой оттенка).
	static CMFCPropertyGridProperty* AddColorProp(LPCTSTR name, UINT16 rgb565, GuPropId id);
	// Создать целочисленное свойство, привязанное к GuPropId.
	static CMFCPropertyGridProperty* AddIntProp(LPCTSTR name, int value, GuPropId id);
	// Создать целочисленное/цветовое/булево свойство для группы: при одинаковом
	// значении — обычное свойство, при разном — пустое/смешанное (серый
	// перечёркнутый квадратик для цвета, пустой список «Да/Нет» для флага).
	CMFCPropertyGridProperty* AddIntPropMixed(LPCTSTR name, BOOL same, int value, GuPropId id);
	CMFCPropertyGridProperty* AddColorPropMixed(LPCTSTR name, BOOL same, UINT16 rgb565, GuPropId id);
	static CMFCPropertyGridProperty* AddBoolFlagPropMixed(LPCTSTR name, LPCTSTR desc,
		BOOL same, BOOL value, GuPropId id);
	// Добавить вариант в выпадающий список свойства (если свойство не NULL).
	static void AddComboOption(CMFCPropertyGridProperty* p, LPCTSTR option);
	// Только выбор из списка AddOption, без ручного ввода в ячейке значения.
	static void SetListOnlyProperty(CMFCPropertyGridProperty* p);
	// Включить/выключить свойство и все вложенные пункты.
	static void SetPropertyTreeEnabled(CMFCPropertyGridProperty* p, BOOL enable);

	// Идентификатор свойства группы «Дизайн» (доступны при фиксации элемента).
	static BOOL IsDesignGroupPropertyId(GuPropId id);
	// Свойство со списком: клик по всей ячейке значения открывает выпадающий список.
	static CGuPropertyGridListProperty* NewListProperty(
		LPCTSTR name, const COleVariant& value, LPCTSTR desc, GuPropId id);
	// Строки группы «Функции» (funcs._call_*). mixed — у группы значения различаются
	// (показываем пустой список).
	CMFCPropertyGridProperty* AddElementFuncCombo(
		LPCTSTR label, GuElementFuncKind current, BOOL withNavigation, GuPropId id,
		BOOL mixed = FALSE);
	CMFCPropertyGridProperty* AddElementFuncCustomName(
		LPCTSTR suffixLabel, const CString& value, BOOL enabled, GuPropId id);
	// Строки группы «Функции» экрана (funcs._callpaint / _process).
	CMFCPropertyGridProperty* AddScreenFuncCombo(
		LPCTSTR label, GuScreenFuncKind current, GuPropId id);

	CGuPropertyGridCtrl m_wndPropGrid;	// сам список свойств (дочернее окно панели)
	BOOL m_refreshing;					// TRUE — идёт перестроение, изменения игнорируются
	// Свернутые группы property grid (ключ — имя группы, для вложенных «родитель|…|имя»).
	CMap<CString, LPCTSTR, BOOL, BOOL> m_collapsedGroups;

	// Запомнить Expand(FALSE) перед RemoveAll; восстановить после построения.
	void SaveGroupExpandState();
	void RestoreGroupExpandState();

	// Найти существующую строку property grid по GuPropId (без пересоздания дерева).
	CMFCPropertyGridProperty* FindPropertyById(GuPropId id) const;
	// Combobox шрифта из таблицы шрифтов проекта (отключён, если шрифтов нет).
	// mixed — значения группы различаются (начальное значение пустое).
	static CMFCPropertyGridProperty* CreateFontListProperty(
		LPCTSTR label, GuFont currentId, GuPropId propId, const GuProject& project,
		BOOL mixed = FALSE);
	// Combobox изображения/подложки из таблицы ресурсов проекта («(нет)» + имена).
	static CMFCPropertyGridProperty* CreateImageListProperty(
		LPCTSTR label, UINT16 currentIndex, GuPropId propId,
		const GuProject& project, BOOL underlay, BOOL mixed = FALSE);
	// Включить/выключить строки после смены «Зафиксирован», «Весь элемент», «Своя» в «Функции».
	void SyncGridAfterDesignLockChange(BOOL locked);
	// Синхронизировать доступность и значения строк группы элементов (множественное
	// выделение): блокировка при зафиксированном, запрет имени, текстовая геометрия,
	// имена пользовательских функций.
	void ApplyMultiSelectionEnableRules(const GuScreen* scr, const std::vector<int>& indices);
	void ApplyMultiEnableRulesRecurse(CMFCPropertyGridProperty* pProp, const GuProject& project,
		BOOL anyLocked, BOOL anyFull,
		BOOL allPaintCustom, BOOL allProcessCustom,
		BOOL allPressCustom, BOOL allLongpressCustom);
	// Строки области текста для текущего выделения (одиночный/группа): доступность
	// по «Весь элемент» и значение (общее или пустое).
	void SyncGridTextRectFieldsForSelection();
	void SyncGridTextRectFieldsMulti(const GuScreen* scr, const std::vector<int>& indices);
	// Строки X/Y/Ш/В и области текста для группы (после drag/стрелок/правки свойств).
	void SyncGridGeometryRowsMulti(const GuScreen* scr, const std::vector<int>& indices);
	// Поля имён пользовательских функций для текущего выделения (группа — общее
	// значение или пусто, доступность — когда у всех режим «Своя»).
	void SyncGridFuncCustomFieldsForSelection();
	void SetIntRowValue(GuPropId id, BOOL same, int value);
	// Перевести фокус на соседнее поле панели (bBack — на предыдущее, Shift+Tab);
	// после крайней строки переход замыкается по кругу.
	BOOL MoveFocusToAdjacentProperty(BOOL bBack);
	void SyncGridTextRectFields(const class GuElement* elem);
	void SyncGridFuncCustomFields(const class GuElement* elem);
	void SyncGridScreenFuncCustomFields(const GuScreen* scr);
	void RefreshGridLayout();
};
