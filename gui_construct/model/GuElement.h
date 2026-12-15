// GuElement.h : элемент экрана конструктора.
//
// Поля элемента соответствуют TG_BUTTON/TG_RECT прошивки tgui: геометрия,
// область текста, шрифт, цвета RGB565, bgpaint, BMP-фоны, group_id/button_id.
//
// Особенность редактора: границы прямоугольников включительные (как TG_RECT),
// поэтому ширина = right - left + 1.

#pragma once

#include "GuTypes.h"

// Элемент экрана (поля TG_BUTTON — E4+).
class GuElement
{
public:
	// Создать элемент 20×20 в точке (0,0) со стилем tgui по умолчанию.
	GuElement();

	// --- Геометрия элемента: X/Y верхнего левого угла + ширина/высота (TG_RECT inclusive) ---

	int GetX() const { return (int)m_position.left; }		// X левого верхнего угла, px
	int GetY() const { return (int)m_position.top; }		// Y левого верхнего угла, px
	int GetWidth() const { return (int)m_position.right - (int)m_position.left + 1; }	// ширина, px
	int GetHeight() const { return (int)m_position.bottom - (int)m_position.top + 1; }	// высота, px

	// Установить X, сохранив ширину (крайняя правая граница пересчитывается).
	void SetX(int x);
	// Установить Y, сохранив высоту.
	void SetY(int y);
	// Установить ширину (минимум 1 px).
	void SetWidth(int width);
	// Установить высоту (минимум 1 px).
	void SetHeight(int height);

	const GuRect& GetPosition() const { return m_position; }
	GuRect& GetPosition() { return m_position; }
	// Задать прямоугольник целиком (ожидаются нормализованные границы).
	void SetPosition(const GuRect& rc);

	// --- Область текста: X/Y относительно левого верхнего угла элемента + ширина/высота ---
	//
	// «Весь элемент»: область текста совпадает с областью элемента
	// (смещение 0,0, размеры равны размерам элемента).

	BOOL GetTextFullElement() const { return m_textFullElement; }
	// Включить/выключить режим «Весь элемент»; при включении прямоугольник
	// текста синхронизируется с элементом.
	void SetTextFullElement(BOOL full);

	int GetTextX() const { return (int)m_textOffsetX; }		// смещение текста по X от элемента
	int GetTextY() const { return (int)m_textOffsetY; }		// смещение текста по Y от элемента
	int GetTextWidth() const { return (int)m_textWidth; }	// ширина области текста
	int GetTextHeight() const { return (int)m_textHeight; }	// высота области текста

	// Ручные сеттеры области текста снимают флаг «Весь элемент»:
	// пользователь задал независимую область.
	void SetTextX(int x);
	void SetTextY(int y);
	void SetTextWidth(int width);
	void SetTextHeight(int height);
	void SetTextRect(int x, int y, int width, int height);

	// Абсолютный прямоугольник текста на дисплее (для холста и экспорта).
	GuRect GetTextPosition() const;
	// Задать область текста абсолютными координатами; флаг «Весь элемент»
	// НЕ меняется (при загрузке .guip его выставляет вызывающая сторона).
	void SetTextPositionAbs(const GuRect& rc);

	// --- Содержимое ---

	const CString& GetTextUtf8() const { return m_textUtf8; }
	// Строка для addparameter на МК; хранится в UTF-8 (в CString — UTF-16).
	void SetTextUtf8(const CString& text);

	GuFont GetFont() const { return m_font; }
	// Установить шрифт; значения вне диапазона GuFont игнорируются.
	void SetFont(GuFont font);

	GuBgPaint GetBgPaint() const { return m_bgPaint; }
	// Установить способ заливки фона; значения вне диапазона игнорируются.
	void SetBgPaint(GuBgPaint mode);

	GuTextAlignH GetTextAlignH() const { return m_alignH; }
	void SetTextAlignH(GuTextAlignH align);
	GuTextAlignV GetTextAlignV() const { return m_alignV; }
	void SetTextAlignV(GuTextAlignV align);

	UINT8 GetButtonId() const { return m_buttonId; }	// идентификатор кнопки tgui (0 — нет)
	void SetButtonId(UINT8 id);
	INT8 GetGroupId() const { return m_groupId; }		// группа радиокнопок (-1/0 — нет)
	void SetGroupId(INT8 id);

	// options.repaintonpress (TG_BUTTON, .guip v19): TRUE — нажатие перерисовывает
	// кнопку press-цветами (индикация нажатия); FALSE — вид при нажатии не меняется,
	// как у обнулённого TG_BUTTON на МК.
	BOOL GetRepaintOnPress() const { return m_repaintOnPress; }
	void SetRepaintOnPress(BOOL repaint) { m_repaintOnPress = repaint ? TRUE : FALSE; }

	// childscreen в TG_BUTTON: имя экрана проекта (пусто → NULL в export); parentscreen — при Init.
	const CString& GetChildScreenName() const { return m_childScreenName; }
	void SetChildScreenName(const CString& screenName) { m_childScreenName = screenName; }

	// Цвета текста для состояний en / press / dis / act (RGB565).
	UINT16 GetTextColorEn() const { return m_textColorEn; }
	UINT16 GetTextColorPress() const { return m_textColorPress; }
	UINT16 GetTextColorDis() const { return m_textColorDis; }
	UINT16 GetTextColorAct() const { return m_textColorAct; }
	void SetTextColorEn(UINT16 c) { m_textColorEn = c; }
	void SetTextColorPress(UINT16 c) { m_textColorPress = c; }
	void SetTextColorDis(UINT16 c) { m_textColorDis = c; }
	void SetTextColorAct(UINT16 c) { m_textColorAct = c; }

	// Цвета фона для состояний en / press / dis / act (RGB565).
	UINT16 GetBackColorEn() const { return m_backColorEn; }
	UINT16 GetBackColorPress() const { return m_backColorPress; }
	UINT16 GetBackColorDis() const { return m_backColorDis; }
	UINT16 GetBackColorAct() const { return m_backColorAct; }
	void SetBackColorEn(UINT16 c) { m_backColorEn = c; }
	void SetBackColorPress(UINT16 c) { m_backColorPress = c; }
	void SetBackColorDis(UINT16 c) { m_backColorDis = c; }
	void SetBackColorAct(UINT16 c) { m_backColorAct = c; }

	// Цвета рамки (btnbordercolor_* в TG_BUTTON), RGB565 по состояниям.
	UINT16 GetBorderColorEn() const { return m_borderColorEn; }
	UINT16 GetBorderColorPress() const { return m_borderColorPress; }
	UINT16 GetBorderColorDis() const { return m_borderColorDis; }
	UINT16 GetBorderColorAct() const { return m_borderColorAct; }
	void SetBorderColorEn(UINT16 c) { m_borderColorEn = c; }
	void SetBorderColorPress(UINT16 c) { m_borderColorPress = c; }
	void SetBorderColorDis(UINT16 c) { m_borderColorDis = c; }
	void SetBorderColorAct(UINT16 c) { m_borderColorAct = c; }
	// Скопировать цвета рамки из цветов фона (дефолт нового элемента и загрузка .guip < v9).
	void SyncBorderColorsFromBack();

	// Радиус скругления углов и толщина границы внутрь position (TG_BUTTON, px).
	UINT16 GetCornerRadius() const { return m_cornerRadius; }
	UINT16 GetBorderWidth() const { return m_borderWidth; }
	void SetCornerRadius(UINT16 radiusPx) { m_cornerRadius = radiusPx; }
	void SetBorderWidth(UINT16 widthPx) { m_borderWidth = widthPx; }

	// Обработчики TG_BUTTON::funcs (режим + имя при GuElementFunc_Custom).
	GuElementFuncKind GetCallPaint() const { return m_callPaint; }
	GuElementFuncKind GetCallProcess() const { return m_callProcess; }
	GuElementFuncKind GetCallPress() const { return m_callPress; }
	GuElementFuncKind GetCallLongpress() const { return m_callLongpress; }
	// Для paint/process значения Next/Prev экрана не допускаются.
	void SetCallPaint(GuElementFuncKind kind);
	void SetCallProcess(GuElementFuncKind kind);
	void SetCallPress(GuElementFuncKind kind);
	void SetCallLongpress(GuElementFuncKind kind);

	const CString& GetCustomCallPaintName() const { return m_customCallPaintName; }
	const CString& GetCustomCallProcessName() const { return m_customCallProcessName; }
	const CString& GetCustomCallPressName() const { return m_customCallPressName; }
	const CString& GetCustomCallLongpressName() const { return m_customCallLongpressName; }
	void SetCustomCallPaintName(const CString& name) { m_customCallPaintName = name; }
	void SetCustomCallProcessName(const CString& name) { m_customCallProcessName = name; }
	void SetCustomCallPressName(const CString& name) { m_customCallPressName = name; }
	void SetCustomCallLongpressName(const CString& name) { m_customCallLongpressName = name; }

	// Сбросить обработчики funcs.* к значениям нового элемента: paint/process —
	// Default, press/longpress — None, имена пользовательских функций пустые.
	// Нужно при копировании/дублировании элемента: колбэки в новый элемент
	// не переносятся (семантика «новой кнопки» без привязанных функций).
	void ResetCallbacksToDefaults();

	// Имя пользовательской функции по умолчанию для слота: <имя>_<Paint|Process|Press|Longpress>Func.
	// Нужно панели свойств при переключении обработчика на «Своя», когда имя ещё пустое.
	CString MakeDefaultCustomFuncName(GuElementFuncSlot slot) const;

	// Индексы изображений фона по состояниям (0xFFFF — картинки нет).
	// В .guip v17 хранятся индексы таблицы IMAGE проекта, внешних путей больше нет.
	UINT16 GetBgImageEnIndex() const { return m_bgImageEn; }
	UINT16 GetBgImagePressIndex() const { return m_bgImagePress; }
	UINT16 GetBgImageDisIndex() const { return m_bgImageDis; }
	UINT16 GetBgImageActIndex() const { return m_bgImageAct; }
	void SetBgImageEnIndex(UINT16 index) { m_bgImageEn = index; }
	void SetBgImagePressIndex(UINT16 index) { m_bgImagePress = index; }
	void SetBgImageDisIndex(UINT16 index) { m_bgImageDis = index; }
	void SetBgImageActIndex(UINT16 index) { m_bgImageAct = index; }

	// После задания position: область текста = элемент (флаг «Весь элемент»), базовый
	// стиль tgui. Вызывается при создании элемента пользователем (не при загрузке файла);
	// цвета/шрифт/границу из «Настроек GUI» (TG_CONFIG) затем накладывает
	// GuProject::InsertElementOnScreen (ApplyTguiConfigToElement).
	void SyncAfterNewPlacement();

	// Имя элемента в редакторе (уникально на экране); для export в идентификаторы C.
	const CString& GetElementName() const { return m_elementName; }
	void SetElementName(const CString& name) { m_elementName = name; }

	// Цвета и BMP для заданного визуального состояния (маппинг на поля tgui en/press/dis/act).
	UINT16 GetTextColorForVisualState(GuVisualState state) const;
	UINT16 GetBackColorForVisualState(GuVisualState state) const;
	UINT16 GetBorderColorForVisualState(GuVisualState state) const;
	// Индекс изображения фона для заданного визуального состояния (0xFFFF — нет).
	UINT16 GetBgImageIndexForVisualState(GuVisualState state) const;
	// Состояние для предпросмотра на холсте: Pressed без options.repaintonpress
	// показывается как Enabled — на МК press-цвета в этом случае не выводятся
	// (_tgui_DefaultButtonPaint проверяет флаг перед выбором цвета).
	GuVisualState GetPreviewVisualState(GuVisualState state) const;

private:
	// Сбросить текст, шрифт, выравнивание и цвета в значения по умолчанию (стиль tgui).
	void ApplyDefaultStyle();
	// Подогнать область текста под размеры элемента: смещение (0,0), ширина/высота = элемент.
	void SyncFullTextRect();

	GuRect  m_position;			// прямоугольник элемента в логических пикселях дисплея
	INT16   m_textOffsetX;		// смещение области текста по X от m_position.left
	INT16   m_textOffsetY;		// смещение области текста по Y от m_position.top
	INT16   m_textWidth;		// ширина области текста, px
	INT16   m_textHeight;		// высота области текста, px
	BOOL    m_textFullElement;	// TRUE — область текста совпадает с элементом («Весь элемент»)
	CString m_textUtf8;			// текст элемента (UTF-16 в памяти, UTF-8 при сохранении)

	GuFont m_font;				// шрифт LCDUI (enum GuFont)
	GuBgPaint m_bgPaint;		// способ заливки фона
	GuTextAlignH m_alignH;		// горизонтальное выравнивание текста
	GuTextAlignV m_alignV;		// вертикальное выравнивание текста

	UINT8 m_buttonId;			// button_id для tgui (0 — не кнопка)
	INT8  m_groupId;			// group_id радиогруппы (0 — вне группы)
	BOOL  m_repaintOnPress;		// options.repaintonpress: перерисовывать ли при нажатии
	CString m_childScreenName;	// childscreen: имя целевого экрана (UTF-8 в .guip v12+)

	UINT16 m_textColorEn;		// цвет текста, состояние Enabled
	UINT16 m_textColorPress;	// цвет текста, состояние Pressed
	UINT16 m_textColorDis;		// цвет текста, состояние Disabled
	UINT16 m_textColorAct;		// цвет текста, состояние Active
	UINT16 m_backColorEn;		// цвет фона, состояние Enabled
	UINT16 m_backColorPress;	// цвет фона, состояние Pressed
	UINT16 m_backColorDis;		// цвет фона, состояние Disabled
	UINT16 m_backColorAct;		// цвет фона, состояние Active
	UINT16 m_borderColorEn;		// цвет рамки, состояние Enabled
	UINT16 m_borderColorPress;	// цвет рамки, состояние Pressed
	UINT16 m_borderColorDis;	// цвет рамки, состояние Disabled
	UINT16 m_borderColorAct;	// цвет рамки, состояние Active
	UINT16 m_cornerRadius;		// corner_radius: радиус углов, px
	UINT16 m_borderWidth;		// border_width: толщина границы внутрь position, px

	UINT16 m_bgImageEn;			// индекс изображения Enabled в таблице IMAGE (0xFFFF — нет)
	UINT16 m_bgImagePress;		// индекс изображения Pressed
	UINT16 m_bgImageDis;		// индекс изображения Disabled
	UINT16 m_bgImageAct;		// индекс изображения Active

	CString m_elementName;		// имя элемента на экране (UTF-8 в .guip v7+)

	GuElementFuncKind m_callPaint;			// funcs._call_paint
	GuElementFuncKind m_callProcess;		// funcs._call_process
	GuElementFuncKind m_callPress;			// funcs._call_press
	GuElementFuncKind m_callLongpress;		// funcs._call_longpress
	CString m_customCallPaintName;			// имя при GuElementFunc_Custom (UTF-8 в export)
	CString m_customCallProcessName;
	CString m_customCallPressName;
	CString m_customCallLongpressName;
};
