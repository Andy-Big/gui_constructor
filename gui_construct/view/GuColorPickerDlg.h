// GuColorPickerDlg.h : диалог выбора цвета в стиле Photoshop — квадрат
// «насыщенность/яркость» и вертикальная полоса оттенка.
//
// Зачем свой диалог: штатное свойство-цвет MFC открывает палитру
// CMFCColorPopupMenu (60 готовых цветов) и системный диалог. Для RGB565-дисплея
// нужен произвольный оттенок с точной насыщенностью и яркостью — палитра такого
// выбора не даёт.
//
// Шаблона в .rc нет (файл ресурсов держим в CP1251): DLGTEMPLATE собирается
// в памяти (BuildTemplate), все элементы создаются кодом в OnInitDialog.

#pragma once

#include <vector>

// Модальный диалог выбора цвета: S/V-квадрат, полоса оттенка, поля R/G/B и
// HTML (RRGGBB), образцы «Было» / «Будет» / «На дисплее».
class CGuColorPickerDlg : public CDialogEx
{
public:
	// initial — исходный цвет (COLORREF, 0x00BBGGRR — как в property grid);
	// pParent — окно-владелец модального диалога (рамка главного окна).
	explicit CGuColorPickerDlg(COLORREF initial, CWnd* pParent = NULL);

	// Цвет, выбранный после DoModal() == IDOK. Уже округлён до RGB565
	// (GuRgb565ToColorRef), поэтому совпадает с отрисовкой на холсте и с МК.
	COLORREF GetColor() const { return m_result; }

protected:
	// Создать контролы, разложить их и выставить размер окна.
	virtual BOOL OnInitDialog();
	// Принять выбор: запомнить цвет, округлённый до RGB565.
	virtual void OnOK();

	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnDestroy();
	// Ручной ввод: поля R/G/B правят m_color (пустое поле — прежний байт).
	afx_msg void OnEditRgbChange();
	// Поле HTML: применяется только полный RRGGBB (6 шестнадцатеричных цифр).
	afx_msg void OnEditHexChange();
	DECLARE_MESSAGE_MAP()

private:
	// Собрать шаблон диалога (DLGTEMPLATE в памяти) — .rc не используется.
	void BuildTemplate();
	// Создать дочерние контролы (поля ввода, кнопки) со шрифтом диалога.
	void CreateChildControls();
	// Пиксельная раскладка: квадрат S/V, полоса оттенка, поля, образцы, кнопки.
	void LayoutControls();
	// Вычислить m_sat/m_val по точке клика в квадрате (координаты приводятся к полю).
	void SetSatValFromPoint(CPoint point);
	// Вычислить m_hue по точке клика в полосе оттенка.
	void SetHueFromPoint(CPoint point);
	// Пересчитать m_color из m_hue/m_sat/m_val, обновить поля и перерисовать.
	void SyncFromHsv();
	// Пересчитать m_hue/m_sat/m_val из m_color (для серого оттенок сохраняется).
	void SyncHsvFromColor();
	// Записать m_color в поля ввода. forceAll == FALSE (ввод с клавиатуры) —
	// поле с фокусом не трогаем, иначе SetWindowText сбил бы каретку и подменил
	// недописанное значение; forceAll == TRUE (клик в квадрате/полосе) — пишем
	// все поля, иначе поле, где остался фокус, показывало бы старый цвет.
	void SyncEdits(BOOL forceAll = FALSE);
	// «На дисплее» — m_color, упакованный в RGB565 и распакованный обратно.
	COLORREF QuantizedColor() const;
	// Подпись слева от поля ввода, по высоте поля (Statics в .rc нет — рисуем сами).
	void DrawFieldLabel(CDC& dc, LPCTSTR text, CEdit& edit, int width);
	// Кэш растра квадрата под текущий оттенок и размер (пересобирается при смене).
	void EnsureSvBitmap();
	// Кэш растра полосы оттенка под текущую высоту.
	void EnsureHueBitmap();
	// Масштабировать величину в px под текущий DPI (100 — 96 dpi).
	int Scale(int value) const;

	COLORREF m_initial;		// цвет на момент открытия — образец «Было»
	COLORREF m_color;		// текущий цвет (COLORREF, 0x00BBGGRR)
	COLORREF m_result;		// цвет после OK, округлённый до RGB565
	int m_hue;				// оттенок 0..359 (°)
	int m_sat;				// насыщенность 0..255
	int m_val;				// яркость (value) 0..255
	int m_dragMode;			// 0 — нет, 1 — перетаскивание в квадрате, 2 — в полосе
	int m_dpiPercent;		// масштаб интерфейса, % (100 — 96 dpi)
	BOOL m_updating;		// TRUE — поля меняются кодом, EN_CHANGE игнорируется

	CRect m_svRect;			// квадрат «насыщенность (X) / яркость (Y)»
	CRect m_hueRect;		// вертикальная полоса оттенка
	CRect m_captionRect;	// строка подписей над образцами цветов
	CRect m_oldSwatch;		// образец исходного цвета
	CRect m_newSwatch;		// образец текущего цвета
	CRect m_dispSwatch;		// образец цвета после округления в RGB565
	CRect m_noteRect;		// подпись про округление до RGB565

	HBITMAP m_svBmp;		// 32-битный DIB квадрата для m_svBmpHue (квадратный: cx == cy)
	int m_svBmpHue;			// оттенок, для которого построен m_svBmp (-1 — нет)
	int m_svBmpSize;		// сторона квадрата в px для m_svBmp
	HBITMAP m_hueBmp;		// 32-битный DIB полосы оттенка
	int m_hueBmpHeight;		// высота полосы в px для m_hueBmp

	CEdit m_wndEditR;		// поле «R»: 0..255
	CEdit m_wndEditG;		// поле «G»: 0..255
	CEdit m_wndEditB;		// поле «B»: 0..255
	CEdit m_wndEditHex;		// поле «HTML»: RRGGBB (шестнадцатеричное)
	CButton m_wndOk;		// кнопка «OK» (IDOK)
	CButton m_wndCancel;	// кнопка «Отмена» (IDCANCEL)

	std::vector<BYTE> m_template;	// буфер DLGTEMPLATE — живёт до конца DoModal()
};
