// GuPropertyGridColorProperty.h : свойство-цвет панели с диалогом выбора цвета.
//
// Строка выглядит как текстовое поле с квадратиком цвета слева, и клики
// разделены по назначению:
//   квадратик цвета — модальный диалог CGuColorPickerDlg (S/V-квадрат + оттенок);
//   текст значения  — обычное поле ввода hex-цвета RRGGBB (in-place edit MFC).
// Штатное CMFCPropertyGridColorProperty открывает палитру CMFCColorPopupMenu
// (60 готовых цветов) и не даёт задать произвольный оттенок, а кнопка-стрелка
// справа дублировала бы квадратик — поэтому её у строки нет.

#pragma once

// Свойство-цвет: квадратик открывает диалог выбора цвета, текст — поле ввода.
class CGuPropertyGridColorProperty : public CMFCPropertyGridColorProperty
{
	DECLARE_DYNAMIC(CGuPropertyGridColorProperty)

public:
	// name — подпись строки в property grid; rgb565 — цвет из модели (RGB565,
	// как на МК, показывается в диалоге как COLORREF); dwData — GuPropId;
	// desc — описание строки (у цветовых свойств панели пустое).
	CGuPropertyGridColorProperty(const CString& name, UINT16 rgb565,
		DWORD_PTR dwData = 0, LPCTSTR desc = _T(""));

	// Клик по кнопке строки: модальный диалог, затем запись цвета в свойство.
	// Вызывается из OnClickValue при клике по квадратику цвета.
	virtual void OnClickButton(CPoint point);

	// Клик по значению: квадратик — диалог, текст — фокус в поле ввода.
	// Штатный OnClickValue здесь не годится: он открывал диалог на любой клик.
	virtual BOOL OnClickValue(UINT uiMsg, CPoint point);

	// Создание in-place редактора значения: вместо штатного CMFCMaskedEdit
	// используется его наследник с исправленной вставкой из буфера обмена
	// (штатный OnPaste при выделении не заменяет его, а дописывает старый текст).
	virtual BOOL OnEdit(LPPOINT lptClick);

	// Разбор введённого текста: цвет из маски RRGGBB приводится к RGB565 модели,
	// чтобы строка показывала тот же цвет, что уйдёт на холст и МК.
	virtual BOOL OnUpdateValue();

	// Отрисовка значения. Для смешанного состояния (разные цвета у выделенных
	// элементов) рисуется серый квадратик, перечёркнутый по обеим диагоналям,
	// а текст значения пустой.
	virtual void OnDrawValue(CDC* pDC, CRect rect);
	// Текст значения: для смешанного состояния пустая строка.
	virtual CString FormatProperty();

	// Смешанное состояние цвета (множественное выделение): значения у элементов
	// различаются — показываем нейтральный перечёркнутый квадратик. Любая правка
	// (диалог или ввод hex) снимает флаг и применяет выбранный цвет ко всем.
	void SetMixed(BOOL mixed) { m_bMixed = (mixed != FALSE); }
	BOOL IsMixed() const { return m_bMixed; }

	// Геометрия in-place редактора: поле значения идёт от текста до правого края
	// ячейки (кнопки-стрелки у строки нет).
	virtual void AdjustInPlaceEditRect(CRect& rectEdit, CRect& rectSpin);

protected:
	// Кнопки-стрелки у строки нет: диалог открывает квадратик цвета, а текст
	// значения остаётся обычным полем ввода (штатный цвет-контрол рисует стрелку
	// справа и открывает по ней палитру).
	virtual BOOL HasButton() const { return FALSE; }

private:
	// Прямоугольник квадратика цвета в клиентских координатах property grid:
	// левая часть ячейки значения шириной в высоту строки (как в OnDrawValue).
	CRect GetSwatchRect() const;
	// Точка клика попала в квадратик цвета (а не в текст значения).
	BOOL IsSwatchPoint(CPoint point) const;

	BOOL m_bMixed;	// TRUE — у выделенных элементов цвет разный (смешанное значение)
};
