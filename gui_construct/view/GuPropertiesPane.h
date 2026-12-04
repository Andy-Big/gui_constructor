// GuPropertiesPane.h : панель свойств выбранного элемента (E4).
//
// Внутри — CMFCPropertyGridCtrl: группы «Позиция», «Текст», «Положение текста»,
// «Шрифт», «Фон», «Выравнивание», «ID/group», цвета и BMP-фоны.
// Панель живёт в клиентской области CDesignHostWnd справа от холста.

#pragma once

// Панель CMFCPropertyGridCtrl для выбранного элемента (E4).
class CGuPropertiesPane : public CWnd
{
public:
	CGuPropertiesPane();

	// Создать окно-обёртку панели (внутри создаётся сам property grid).
	BOOL Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID);
	// Перестроить список свойств по текущему выделению элемента.
	void RefreshFromSelection();

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	// Уведомление property grid об изменении значения — применить к модели.
	afx_msg LRESULT OnPropertyChanged(WPARAM wParam, LPARAM lParam);
	// Отложенное перестроение панели (нельзя удалять свойства внутри их уведомления).
	afx_msg LRESULT OnDeferredRebuild(WPARAM wParam, LPARAM lParam);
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
		PropButtonId,			// button_id tgui
		PropGroupId,			// group_id радиогруппы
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
	};

	// Полностью пересоздать содержимое property grid по выделенному элементу.
	void RebuildGrid();
	// Применить изменившееся свойство к модели.
	// Возвращает TRUE, если изменение принято и нужно перерисовать холст/статус.
	BOOL ApplyPropertyChange(CMFCPropertyGridProperty* pProp);
	// Создать свойство-цвет (RGB565 элемента показывается как COLORREF).
	static CMFCPropertyGridProperty* AddColorProp(LPCTSTR name, UINT16 rgb565, GuPropId id);
	// Создать целочисленное свойство, привязанное к GuPropId.
	static CMFCPropertyGridProperty* AddIntProp(LPCTSTR name, int value, GuPropId id);
	// Добавить вариант в выпадающий список свойства (если свойство не NULL).
	static void AddComboOption(CMFCPropertyGridProperty* p, LPCTSTR option);

	CMFCPropertyGridCtrl m_wndPropGrid;	// сам список свойств (дочернее окно панели)
	BOOL m_refreshing;					// TRUE — идёт перестроение, изменения игнорируются
};
