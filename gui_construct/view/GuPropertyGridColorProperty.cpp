// GuPropertyGridColorProperty.cpp : свойство-цвет с диалогом S/V + оттенок.

#include "stdafx.h"
#include "GuPropertyGridColorProperty.h"
#include "GuColorPickerDlg.h"
#include <afxmaskededit.h>
#include "../model/GuRgb565.h"

// Допустимые символы значения цвета RRGGBB (как у штатного цвет-контрола,
// без дубликата '0' в исходной строке MFC).
static const TCHAR kGuColorEditValidChars[] = _T("0123456789ABCDEFabcdef");

// Прочитать текст из буфера обмена: сначала CF_UNICODETEXT, при его отсутствии —
// CF_TEXT с перекодировкой из ANSI. Возвращает TRUE, если в буфере есть
// непустой текст; hOwner — владелец открытого буфера (обычно окно поля ввода).
static BOOL GuReadClipboardText(HWND hOwner, CString& strText)
{
	strText.Empty();
	if (!::OpenClipboard(hOwner))
		return FALSE;

	BOOL bRead = FALSE;
	if (::IsClipboardFormatAvailable(CF_UNICODETEXT))
	{
		HGLOBAL hData = ::GetClipboardData(CF_UNICODETEXT);
		if (hData != NULL)
		{
			LPCTSTR pszText = static_cast<LPCTSTR>(::GlobalLock(hData));
			if (pszText != NULL)
			{
				strText = pszText;
				::GlobalUnlock(hData);
				bRead = TRUE;
			}
		}
	}
	else if (::IsClipboardFormatAvailable(CF_TEXT))
	{
		HGLOBAL hData = ::GetClipboardData(CF_TEXT);
		if (hData != NULL)
		{
			const char* pszText = static_cast<const char*>(::GlobalLock(hData));
			if (pszText != NULL)
			{
				// Старые приложения кладут в буфер ANSI-текст: переводим его
				// в TCHAR (в Unicode-сборке — UTF-16) по текущей ANSI-кодировке.
				const int nSrcLen = (int)strlen(pszText);
				const int nDstLen = (nSrcLen > 0)
					? ::MultiByteToWideChar(CP_ACP, 0, pszText, nSrcLen, NULL, 0)
					: 0;
				if (nDstLen > 0)
				{
					::MultiByteToWideChar(CP_ACP, 0, pszText, nSrcLen,
						strText.GetBuffer(nDstLen), nDstLen);
					strText.ReleaseBuffer(nDstLen);
				}
				::GlobalUnlock(hData);
				bRead = TRUE;
			}
		}
	}

	::CloseClipboard();
	return bRead && !strText.IsEmpty();
}

// In-place редактор значения цвета (наследник CMFCMaskedEdit).
//
// Штатный CMFCMaskedEdit::OnPaste в MFC VS2012 при отсутствии маски (только
// список допустимых символов) ищет заменяемый фрагмент в устаревшем m_str:
// DoUpdate/OnUpdateR во время вставки заблокированы флагом m_bPasteProcessing,
// поэтому GetValue() возвращает СТАРОЕ значение, которое затем дописывается к
// вставленному тексту. В результате выделение не заменяется, а скопированный
// текст вставляется перед прежним значением. Здесь вставка сделана заново:
// выделенный диапазон заменяется содержимым буфера (только допустимые для
// RRGGBB символы), m_str обновляется через SetValue, каретка ставится после
// вставленного фрагмента.
class CGuPropGridColorEdit : public CMFCMaskedEdit
{
public:
	CGuPropGridColorEdit() {}

protected:
	// WM_PASTE: заменить выделение отфильтрованным текстом буфера обмена.
	// Возвращает 0 (результат обработчика WM_PASTE; значение не используется).
	afx_msg LRESULT OnPaste(WPARAM wParam, LPARAM lParam);

	DECLARE_MESSAGE_MAP()
};

BEGIN_MESSAGE_MAP(CGuPropGridColorEdit, CMFCMaskedEdit)
	// Перехватываем WM_PASTE до CMFCMaskedEdit::OnPaste (см. комментарий к классу).
	ON_MESSAGE(WM_PASTE, &CGuPropGridColorEdit::OnPaste)
END_MESSAGE_MAP()

LRESULT CGuPropGridColorEdit::OnPaste(WPARAM /*wParam*/, LPARAM /*lParam*/)
{
	// Выделение до вставки; нормализуем порядок концов и отрицательные значения.
	int nBegin = 0, nEnd = 0;
	CEdit::GetSel(nBegin, nEnd);
	if (nBegin < 0 || nEnd < 0)
		nBegin = nEnd = 0;
	if (nBegin > nEnd)
	{
		const int nSwap = nBegin;
		nBegin = nEnd;
		nEnd = nSwap;
	}

	CString strClip;
	if (!GuReadClipboardText(GetSafeHwnd(), strClip))
	{
		MessageBeep((UINT)-1);
		return 0;
	}

	// Оставляем только символы hex: так вставка "#FF00AA" или "RRGGBB "
	// ведёт себя как ввод с клавиатуры, а мусор из буфера не проходит в поле.
	CString strPaste;
	for (int i = 0; i < strClip.GetLength(); ++i)
	{
		const TCHAR ch = strClip[i];
		if (_tcschr(kGuColorEditValidChars, ch) != NULL)
			strPaste += ch;
	}
	if (strPaste.IsEmpty())
	{
		MessageBeep((UINT)-1);
		return 0;
	}

	// Текущий текст берём из поля (m_str синхронизирован вводом/вставкой),
	// выделенный фрагмент заменяем, хвост строки сохраняем.
	CString strOld;
	GetWindowText(strOld);
	const CString strNew = strOld.Left(nBegin) + strPaste + strOld.Mid(nEnd);

	// SetValue обновляет m_str (GetValue) и проверяет допустимые символы;
	// WM_SETTEXT штатного CMFCMaskedEdit::OnSetText применяет строку к полю.
	if (!SetValue(strNew, TRUE))
	{
		MessageBeep((UINT)-1);
		return 0;
	}
	SetWindowText(GetValue());

	// Каретка — сразу после вставленного фрагмента (штатное поведение Edit).
	const int nCaret = nBegin + strPaste.GetLength();
	CEdit::SetSel(nCaret, nCaret);
	return 0;
}

IMPLEMENT_DYNAMIC(CGuPropertyGridColorProperty, CMFCPropertyGridColorProperty)

// Конструктор: RGB565 модели раскрывается в COLORREF — в этом виде цвет
// показывают диалог и сама строка property grid.
CGuPropertyGridColorProperty::CGuPropertyGridColorProperty(const CString& name,
	UINT16 rgb565, DWORD_PTR dwData, LPCTSTR desc)
	: CMFCPropertyGridColorProperty(name, GuRgb565ToColorRef(rgb565), NULL, desc, dwData)
	, m_bMixed(FALSE)
{
	// Штатный цвет-контрол рисует справа кнопку-стрелку и открывает диалог по
	// любому месту значения. Нам нужна одна точка входа — квадратик цвета слева
	// от текста: кнопку убирает HasButton() = FALSE (см. заголовок), а текст
	// значения остаётся обычным полем ввода.
}

// Прямоугольник квадратика цвета: ячейка значения начинается после колонки
// имён, квадратик занимает её левую часть шириной в высоту строки — ровно так
// его рисует CMFCPropertyGridColorProperty::OnDrawValue.
CRect CGuPropertyGridColorProperty::GetSwatchRect() const
{
	CRect rectSwatch(0, 0, 0, 0);
	if (m_pWndList == NULL)
		return rectSwatch;

	rectSwatch = m_Rect;
	rectSwatch.left = m_pWndList->GetListRect().left + m_pWndList->GetPropertyColumnWidth();
	rectSwatch.right = rectSwatch.left + m_Rect.Height();
	return rectSwatch;
}

// Клик пришёлся на квадратик цвета (координаты — клиентские property grid).
// По высоте берётся вся строка: клик мимо строки в OnClickValue и не попадёт.
BOOL CGuPropertyGridColorProperty::IsSwatchPoint(CPoint point) const
{
	const CRect rectSwatch = GetSwatchRect();
	return rectSwatch.PtInRect(point) ? TRUE : FALSE;
}

// Клик по кнопке строки: вместо палитры MFC открываем свой диалог.
void CGuPropertyGridColorProperty::OnClickButton(CPoint /*point*/)
{
	if (m_pWndList == NULL)
		return;

	CGuColorPickerDlg dlg(GetColor(), m_pWndList);
	if (dlg.DoModal() == IDOK)
	{
		// Выбранный цвет применяется ко всем элементам группы — строку показываем
		// уже без смешанного состояния.
		m_bMixed = FALSE;
		SetColor(dlg.GetColor());
		// То же уведомление, которое грид посылает после правки значения:
		// панель получит AFX_WM_PROPERTY_CHANGED и запишет цвет в модель.
		m_pWndList->OnPropertyChanged(this);
	}

	// Возвращаем фокус списку: диалог модальный, и без этого клавиатура после
	// закрытия осталась бы «потерянной» до следующего клика по гриду.
	m_pWndList->SetFocus();
}

// Создание in-place редактора значения цвета. Повторяет
// CMFCPropertyGridColorProperty::OnEdit (поле без маски со списком допустимых
// символов), но создаёт CGuPropGridColorEdit с исправленной вставкой из буфера.
BOOL CGuPropertyGridColorProperty::OnEdit(LPPOINT /*lptClick*/)
{
	if (m_pWndList == NULL)
		return FALSE;

	m_pWndInPlace = NULL;

	// Геометрия поля — та же, что у штатного цвет-контрола (AdjustInPlaceEditRect
	// уже учитывает отсутствие кнопки-стрелки).
	CRect rectEdit;
	CRect rectSpin;
	AdjustInPlaceEditRect(rectEdit, rectSpin);

	CGuPropGridColorEdit* pWndEdit = new CGuPropGridColorEdit;
	DWORD dwStyle = WS_VISIBLE | WS_CHILD;
	if (!m_bEnabled)
		dwStyle |= ES_READONLY;

	// Только допустимые символы hex, маска не нужна: поле RRGGBB произвольной длины.
	pWndEdit->SetValidChars(kGuColorEditValidChars);

	pWndEdit->Create(dwStyle, rectEdit, m_pWndList, AFX_PROPLIST_ID_INPLACE);
	m_pWndInPlace = pWndEdit;

	// Показ текущего цвета в том же формате, что FormatProperty().
	m_pWndInPlace->SetWindowText(FormatProperty());

	// Жирный шрифт у изменённого свойства — как в штатном OnEdit (через
	// публичные аксессоры грида: m_bMarkModifiedProperties/m_fontBold защищены).
	const BOOL bBold = IsModified() && m_pWndList->IsMarkModifiedProperties();
	m_pWndInPlace->SetFont(bBold ? &m_pWndList->GetBoldFont() : m_pWndList->GetFont());
	m_pWndInPlace->SetFocus();

	m_bInPlaceEdit = TRUE;
	return TRUE;
}

// Клик по значению: квадратик цвета — диалог, текст — обычное поле ввода.
BOOL CGuPropertyGridColorProperty::OnClickValue(UINT uiMsg, CPoint point)
{
	if (uiMsg == WM_LBUTTONDOWN && m_bEnabled)
	{
		if (IsSwatchPoint(point))
		{
			// Сначала фиксируем возможную правку и закрываем in-place редактор:
			// за модальным диалогом не должно остаться активной ячейки.
			if (m_pWndList != NULL && m_bInPlaceEdit)
				m_pWndList->EndEditItem(TRUE);
			OnClickButton(point);
			return TRUE;
		}

		// Текст значения — штатное поведение MFC: фокус и каретка в поле ввода.
		// Грид создаёт in-place edit ДО вызова OnClickValue, здесь остаётся только
		// переслать ему клик (без открытия диалога).
		return CMFCPropertyGridColorProperty::OnClickValue(uiMsg, point);
	}
	return CMFCPropertyGridColorProperty::OnClickValue(uiMsg, point);
}

// Разбор введённого значения (RRGGBB). После разбора округляем цвет до RGB565,
// как диалог на OK: в модели цвет 16-битный, и строка должна показывать ровно то,
// что уйдёт на холст и МК (иначе «808080» в поле расходился бы с картинкой).
BOOL CGuPropertyGridColorProperty::OnUpdateValue()
{
	if (m_bMixed)
	{
		// Смешанное состояние: пустое поле означает «ничего не менять» (остаёмся
		// в смешанном виде). Введённый hex применяется ко всем: снимаем флаг и
		// подставляем заведомо отличный от нового цвет, чтобы базовый
		// OnUpdateValue гарантированно отправил уведомление об изменении.
		if (m_pWndInPlace == NULL)
			return FALSE;
		CString strText;
		m_pWndInPlace->GetWindowText(strText);
		if (strText.IsEmpty())
			return TRUE;
		m_bMixed = FALSE;
		m_Color = (COLORREF)-1;
		if (!CMFCPropertyGridColorProperty::OnUpdateValue())
			return FALSE;
		const COLORREF shownMixed = GetColor();
		if (shownMixed != (COLORREF)-1)
		{
			const UINT32 rgb24 = ((UINT32)GetRValue(shownMixed) << 16)
				| ((UINT32)GetGValue(shownMixed) << 8) | (UINT32)GetBValue(shownMixed);
			const COLORREF rounded = GuRgb565ToColorRef(GuRgb565FromColor24(rgb24));
			if (rounded != shownMixed)
				SetColor(rounded);
		}
		return TRUE;
	}

	if (!CMFCPropertyGridColorProperty::OnUpdateValue())
		return FALSE;

	const COLORREF shown = GetColor();
	// (COLORREF)-1 — «автоматический» цвет MFC, у нас такой не используется.
	if (shown != (COLORREF)-1)
	{
		const UINT32 rgb24 = ((UINT32)GetRValue(shown) << 16)
			| ((UINT32)GetGValue(shown) << 8) | (UINT32)GetBValue(shown);
		const COLORREF rounded = GuRgb565ToColorRef(GuRgb565FromColor24(rgb24));
		if (rounded != shown)
		{
			// Модель уже получила значение (уведомление ушло из базового метода),
			// поэтому SetColor здесь только перерисовывает строку и текст в поле.
			SetColor(rounded);
		}
	}
	return TRUE;
}

// Текст значения: для смешанного состояния пустой, иначе штатный hex RRGGBB.
CString CGuPropertyGridColorProperty::FormatProperty()
{
	if (m_bMixed)
		return CString();
	return CMFCPropertyGridColorProperty::FormatProperty();
}

// Отрисовка значения: для смешанного состояния — серый квадратик, перечёркнутый
// по обеим диагоналям (без текста). Обычное состояние рисует базовый класс.
void CGuPropertyGridColorProperty::OnDrawValue(CDC* pDC, CRect rect)
{
	if (!m_bMixed)
	{
		CMFCPropertyGridColorProperty::OnDrawValue(pDC, rect);
		return;
	}

	CRect rectColor = rect;
	rect.left += rect.Height();
	// Базовая отрисовка текста: FormatProperty() для смешанного состояния пуст.
	CMFCPropertyGridProperty::OnDrawValue(pDC, rect);

	rectColor.right = rectColor.left + rectColor.Height();
	rectColor.DeflateRect(1, 1);
	rectColor.top++;
	rectColor.left++;

	const COLORREF gray = RGB(128, 128, 128);
	CBrush br(gray);
	pDC->FillRect(rectColor, &br);
	pDC->Draw3dRect(rectColor, 0, 0);

	// Диагонали крест-накрест внутри квадратика (плюс-минус 1 px от рамки).
	CPen pen(PS_SOLID, 1, RGB(40, 40, 40));
	CPen* pOldPen = pDC->SelectObject(&pen);
	pDC->MoveTo(rectColor.left, rectColor.top);
	pDC->LineTo(rectColor.right - 1, rectColor.bottom - 1);
	pDC->MoveTo(rectColor.right - 1, rectColor.top);
	pDC->LineTo(rectColor.left, rectColor.bottom - 1);
	pDC->SelectObject(pOldPen);
}

// Геометрия in-place редактора: текст значения начинается сразу за квадратиком
// цвета (как у базового цвет-контрола), а справа тянется до края ячейки —
// кнопки-стрелки у строки нет, и место под неё оставлять незачем.
void CGuPropertyGridColorProperty::AdjustInPlaceEditRect(CRect& rectEdit, CRect& rectSpin)
{
	CMFCPropertyGridColorProperty::AdjustInPlaceEditRect(rectEdit, rectSpin);

	// Базовый метод считает правый край по прямоугольнику кнопки; здесь кнопки нет.
	m_rectButton.SetRectEmpty();
	rectEdit.right = m_Rect.right - 1;
}
