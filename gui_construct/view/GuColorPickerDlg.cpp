// GuColorPickerDlg.cpp : диалог выбора цвета (S/V-квадрат + полоса оттенка).
//
// Раскладка строится в пикселях (а не в DLU): квадрат должен быть квадратным
// при любом DPI, поэтому размеры умножаются на Scale(). Квадрат S/V и полоса
// оттенка рисуются 32-битными DIB-секциями, которые пересобираются только при
// смене оттенка (квадрат) или высоты (полоса) — перетаскивание курсора их не
// пересчитывает.

#include "stdafx.h"
#include "GuColorPickerDlg.h"
#include "../model/GuRgb565.h"

// Идентификаторы программно созданных контролов (в .rc их нет).
enum
{
	kIdEditR = 2100,
	kIdEditG,
	kIdEditB,
	kIdEditHex,
};

// Геометрия при 96 dpi; реальные размеры умножаются на Scale().
static const int kPad = 12;				// поля от края диалога
static const int kFieldSide = 242;		// сторона квадрата S/V
static const int kHueWidth = 24;		// ширина полосы оттенка
static const int kFieldGap = 10;		// зазор между квадратом и полосой
static const int kRowHeight = 21;		// высота строки полей ввода
static const int kEditWidth = 60;		// ширина поля R/G/B
static const int kHexWidth = 120;		// ширина поля HTML (RRGGBB)
static const int kGroupWidth = 88;		// шаг группы «подпись + поле R/G/B»
static const int kSwatchWidth = 88;		// ширина образца цвета
static const int kSwatchHeight = 26;	// высота образца цвета
static const int kSwatchGap = 6;		// зазор между образцами
static const int kCaptionHeight = 13;	// строка подписей над образцами
static const int kButtonWidth = 75;		// ширина кнопок OK/Отмена
static const int kButtonHeight = 24;	// высота кнопок

// HSV → RGB. hue — оттенок 0..359 (°), sat и val — насыщенность и яркость 0..255.
// Возвращает COLORREF (0x00BBGGRR). Используется и полосой оттенка, и квадратом.
static COLORREF GuHsvToRgb(int hue, int sat, int val)
{
	hue %= 360;
	if (hue < 0)
		hue += 360;
	if (sat < 0)
		sat = 0;
	if (sat > 255)
		sat = 255;
	if (val < 0)
		val = 0;
	if (val > 255)
		val = 255;

	const int region = hue / 60;	// сектор по 60°: 0 — красный … 5 — маджента
	const int rem = hue % 60;		// остаток внутри сектора, 0..59
	// Классическая формула HSV без ветвления по сектору на каждый пиксель:
	// p — «нижняя» компонента, q — спуск от val к p, t — подъём от p к val.
	const int p = val * (255 - sat) / 255;
	const int q = val * (255 - sat * rem / 60) / 255;
	const int t = val * (255 - sat * (60 - rem) / 60) / 255;

	int r = 0;
	int g = 0;
	int b = 0;
	switch (region)
	{
	case 0: r = val; g = t; b = p; break;
	case 1: r = q; g = val; b = p; break;
	case 2: r = p; g = val; b = t; break;
	case 3: r = p; g = q; b = val; break;
	case 4: r = t; g = p; b = val; break;
	default: r = val; g = p; b = q; break;
	}
	return RGB(r, g, b);
}

// COLORREF → HSV. hue/sat/val — выходные: 0..359 (°) / 0..255 / 0..255.
// Для серого (delta == 0) оттенок не определён и возвращается как 0: вызывающий
// код сохраняет прежний оттенок, чтобы полоса не «прыгала» на красный.
static void GuRgbToHsv(COLORREF color, int& hue, int& sat, int& val)
{
	const int r = GetRValue(color);
	const int g = GetGValue(color);
	const int b = GetBValue(color);
	const int maxValue = max(r, max(g, b));
	const int minValue = min(r, min(g, b));
	const int delta = maxValue - minValue;

	val = maxValue;
	sat = (maxValue > 0) ? delta * 255 / maxValue : 0;

	if (delta == 0)
	{
		hue = 0;
		return;
	}

	// Целочисленный аналог классической формулы: каждая ветвь даёт -359..359,
	// отрицательные значения приводятся к 0..359.
	int h = 0;
	if (maxValue == r)
		h = 60 * (g - b) / delta;
	else if (maxValue == g)
		h = 120 + 60 * (b - r) / delta;
	else
		h = 240 + 60 * (r - g) / delta;
	if (h < 0)
		h += 360;
	hue = h;
}

// COLORREF (0x00BBGGRR) → 0x00RRGGBB — формат, в котором проект квантует цвет.
static UINT32 GuColor24FromColorRef(COLORREF color)
{
	return ((UINT32)GetRValue(color) << 16) | ((UINT32)GetGValue(color) << 8) | (UINT32)GetBValue(color);
}

// Создать 32-битную top-down DIB-секцию размера cx×cy.
// pBits (может быть NULL) получает указатель на верхнюю строку пикселей.
// Формат пикселя — 0x00RRGGBB: BitBlt с SRCCOPY старший байт игнорирует.
static HBITMAP GuCreateColorDib(int cx, int cy, void** pBits)
{
	if (pBits != NULL)
		*pBits = NULL;
	if (cx <= 0 || cy <= 0)
		return NULL;

	BITMAPINFO bmi;
	ZeroMemory(&bmi, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = cx;
	bmi.bmiHeader.biHeight = -cy;	// отрицательная высота — строки сверху вниз
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void* bits = NULL;
	HBITMAP bmp = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (pBits != NULL)
		*pBits = bits;
	return bmp;
}

// Залить растр квадрата S/V для оттенка hue: X — насыщенность 0..255 слева
// направо, Y — яркость 255..0 сверху вниз (как в Photoshop: сверху белый).
// Сектор и остаток оттенка считаются один раз на весь растр, поэтому на пиксель
// остаются только деления — 58 000 пикселей собираются за единицы миллисекунд.
static void GuFillSvPixels(DWORD* pixels, int cx, int cy, int hue)
{
	const int region = (hue / 60) % 6;
	const int rem = hue % 60;
	const int denomX = (cx > 1) ? cx - 1 : 1;
	const int denomY = (cy > 1) ? cy - 1 : 1;

	for (int y = 0; y < cy; ++y)
	{
		const int val = (cy > 1) ? (cy - 1 - y) * 255 / denomY : 255;
		DWORD* row = pixels + (size_t)y * cx;
		for (int x = 0; x < cx; ++x)
		{
			const int sat = (cx > 1) ? x * 255 / denomX : 0;
			const int p = val * (255 - sat) / 255;
			const int q = val * (255 - sat * rem / 60) / 255;
			const int t = val * (255 - sat * (60 - rem) / 60) / 255;

			int r = 0;
			int g = 0;
			int b = 0;
			switch (region)
			{
			case 0: r = val; g = t; b = p; break;
			case 1: r = q; g = val; b = p; break;
			case 2: r = p; g = val; b = t; break;
			case 3: r = p; g = q; b = val; break;
			case 4: r = t; g = p; b = val; break;
			default: r = val; g = p; b = q; break;
			}
			row[x] = ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
		}
	}
}

// Залить растр полосы оттенка: сверху 0° (красный), снизу 359° (снова красный).
static void GuFillHuePixels(DWORD* pixels, int cx, int cy)
{
	const int denom = (cy > 1) ? cy - 1 : 1;
	for (int y = 0; y < cy; ++y)
	{
		int hue = (cy > 1) ? y * 359 / denom : 0;
		if (hue > 359)
			hue = 359;
		const COLORREF color = GuHsvToRgb(hue, 255, 255);
		const DWORD pixel = ((DWORD)GetRValue(color) << 16) | ((DWORD)GetGValue(color) << 8) | (DWORD)GetBValue(color);
		DWORD* row = pixels + (size_t)y * cx;
		for (int x = 0; x < cx; ++x)
			row[x] = pixel;
	}
}

// Дописать байты в буфер шаблона диалога.
static void GuDlgAppend(std::vector<BYTE>& buf, const void* data, size_t size)
{
	const size_t pos = buf.size();
	buf.resize(pos + size);
	memcpy(&buf[pos], data, size);
}

// Дописать WORD/DWORD (поля DLGTEMPLATE идут подряд, выравнивание по словам).
static void GuDlgAppendWord(std::vector<BYTE>& buf, WORD value)
{
	GuDlgAppend(buf, &value, sizeof(value));
}

static void GuDlgAppendDword(std::vector<BYTE>& buf, DWORD value)
{
	GuDlgAppend(buf, &value, sizeof(value));
}

// Дописать строку UTF-16 с завершающим нулём (заголовок диалога, гарнитура).
static void GuDlgAppendString(std::vector<BYTE>& buf, LPCTSTR text)
{
	GuDlgAppend(buf, text, (size_t)(lstrlen(text) + 1) * sizeof(WCHAR));
}

// Разобрать поле 0..255. Пустое или битое значение — fallback (прежний байт):
// пока пользователь печатает, поле может быть неполным, и цвет не должен «дрожать».
static int GuReadByteEdit(CEdit& edit, int fallback)
{
	CString text;
	edit.GetWindowText(text);
	text.Trim();
	if (text.IsEmpty())
		return fallback;
	const int value = _ttoi(text);
	if (value < 0 || value > 255)
		return fallback;
	return value;
}

// Залить образец цвета и обвести его рамкой; подпись рисуется в OnPaint.
static void GuDrawSwatch(CDC& dc, const CRect& rc, COLORREF color)
{
	dc.FillSolidRect(&rc, color);
	dc.Draw3dRect(&rc, ::GetSysColor(COLOR_3DSHADOW), ::GetSysColor(COLOR_3DHILIGHT));
}

// Конструктор: исходный цвет, шаблон диалога и регистрация его как модального.
CGuColorPickerDlg::CGuColorPickerDlg(COLORREF initial, CWnd* pParent)
	: CDialogEx()
	, m_initial(initial)
	, m_color(initial)
	, m_result(initial)
	, m_hue(0)
	, m_sat(0)
	, m_val(0)
	, m_dragMode(0)
	, m_dpiPercent(100)
	, m_updating(FALSE)
	, m_svBmp(NULL)
	, m_svBmpHue(-1)
	, m_svBmpSize(0)
	, m_hueBmp(NULL)
	, m_hueBmpHeight(0)
{
	// Оттенок/насыщенность/яркость из цвета модели: образец «Было» и поля
	// сразу показывают текущее значение свойства.
	GuRgbToHsv(m_color, m_hue, m_sat, m_val);

	BuildTemplate();
	// InitModalIndirect принимает указатель на собранный шаблон; буфер обязан
	// жить до конца DoModal(), поэтому он член класса, а не локальная переменная.
	InitModalIndirect((LPCDLGTEMPLATE)&m_template[0], pParent);
}

// Собрать DLGTEMPLATE в памяти: стиль, размер в DLU, заголовок, шрифт.
// Элементов нет (cdit == 0) — контролы создаются кодом в OnInitDialog.
void CGuColorPickerDlg::BuildTemplate()
{
	m_template.clear();
	m_template.reserve(512);

	// WS_CLIPCHILDREN — чтобы перерисовка клиента в OnPaint не затирала поля ввода.
	GuDlgAppendDword(m_template, WS_POPUP | WS_CAPTION | WS_SYSMENU
		| DS_MODALFRAME | DS_SETFONT | WS_CLIPCHILDREN);
	GuDlgAppendDword(m_template, 0);		// dwExtendedStyle
	GuDlgAppendWord(m_template, 0);			// cdit — элементов нет
	GuDlgAppendWord(m_template, 0);			// x
	GuDlgAppendWord(m_template, 0);			// y
	GuDlgAppendWord(m_template, 200);		// cx в DLU (точный размер — LayoutControls)
	GuDlgAppendWord(m_template, 260);		// cy в DLU
	GuDlgAppendWord(m_template, 0);			// меню нет
	GuDlgAppendWord(m_template, 0);			// класс окна по умолчанию
	GuDlgAppendString(m_template, _T("Выбор цвета"));
	// DS_SETFONT: кегль в пунктах и гарнитура — от неё зависит шрифт диалога,
	// который наследуют поля ввода.
	GuDlgAppendWord(m_template, 8);
	GuDlgAppendString(m_template, _T("MS Shell Dlg"));
}

BOOL CGuColorPickerDlg::OnInitDialog()
{
	if (!CDialogEx::OnInitDialog())
		return FALSE;

	// DLU-размер шаблона считается по шрифту, а контролы раскладываются в
	// пикселях: без учёта DPI на 120 dpi поля были бы мелкими, а квадрат — не квадратным.
	CDC* pDC = GetDC();
	if (pDC != NULL)
	{
		m_dpiPercent = MulDiv(pDC->GetDeviceCaps(LOGPIXELSX), 100, 96);
		if (m_dpiPercent < 100)
			m_dpiPercent = 100;
		ReleaseDC(pDC);
	}

	// Растры полей зависят от размера: при повторном открытии кэш сбрасывается.
	if (m_svBmp != NULL)
	{
		::DeleteObject(m_svBmp);
		m_svBmp = NULL;
	}
	if (m_hueBmp != NULL)
	{
		::DeleteObject(m_hueBmp);
		m_hueBmp = NULL;
	}
	m_svBmpHue = -1;
	m_svBmpSize = 0;
	m_hueBmpHeight = 0;

	CreateChildControls();
	LayoutControls();
	SyncEdits();
	return TRUE;
}

// Создать поля ввода и кнопки: шаблона в .rc нет, поэтому всё создаётся кодом.
void CGuColorPickerDlg::CreateChildControls()
{
	const DWORD editStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_AUTOHSCROLL;
	const CRect rcInit(0, 0, 10, 10);	// реальные размеры задаст LayoutControls

	m_wndEditR.Create(editStyle | ES_NUMBER, rcInit, this, kIdEditR);
	m_wndEditG.Create(editStyle | ES_NUMBER, rcInit, this, kIdEditG);
	m_wndEditB.Create(editStyle | ES_NUMBER, rcInit, this, kIdEditB);
	m_wndEditHex.Create(editStyle | ES_UPPERCASE | ES_CENTER, rcInit, this, kIdEditHex);

	// Шрифт диалога: у контролов из DLGTEMPLATE его выставляет менеджер диалога,
	// у созданных кодом — нет, иначе поля получили бы системный шрифт 7 pt.
	m_wndEditR.SetFont(GetFont());
	m_wndEditG.SetFont(GetFont());
	m_wndEditB.SetFont(GetFont());
	m_wndEditHex.SetFont(GetFont());
	m_wndEditR.SetLimitText(3);		// 0..255
	m_wndEditG.SetLimitText(3);
	m_wndEditB.SetLimitText(3);
	m_wndEditHex.SetLimitText(7);	// «#RRGGBB»

	const DWORD btnStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP;
	m_wndOk.Create(_T("OK"), btnStyle | BS_DEFPUSHBUTTON, rcInit, this, IDOK);
	m_wndCancel.Create(_T("Отмена"), btnStyle | BS_PUSHBUTTON, rcInit, this, IDCANCEL);
	m_wndOk.SetFont(GetFont());
	m_wndCancel.SetFont(GetFont());
}

// Пиксельная раскладка. Клиентская ширина задаётся квадратом, полосой оттенка
// и полями; высота — суммой строк, поэтому диалог не «прыгает» при открытии.
void CGuColorPickerDlg::LayoutControls()
{
	const int pad = Scale(kPad);
	const int field = Scale(kFieldSide);
	const int hueW = Scale(kHueWidth);
	const int gap = Scale(kFieldGap);
	const int rowH = Scale(kRowHeight);
	const int editW = Scale(kEditWidth);
	const int groupW = Scale(kGroupWidth);
	const int swW = Scale(kSwatchWidth);
	const int swH = Scale(kSwatchHeight);
	const int swGap = Scale(kSwatchGap);
	const int capH = Scale(kCaptionHeight);
	const int btnW = Scale(kButtonWidth);
	const int btnH = Scale(kButtonHeight);

	const int clientW = pad + field + gap + hueW + pad;

	// Верх: квадрат S/V и полоса оттенка одинаковой высоты.
	m_svRect.SetRect(pad, pad, pad + field, pad + field);
	m_hueRect.SetRect(m_svRect.right + gap, pad, m_svRect.right + gap + hueW, pad + field);

	// Строка R/G/B: подпись рисуется в OnPaint слева от своего поля.
	int y = m_svRect.bottom + Scale(12);
	m_wndEditR.MoveWindow(pad + Scale(18), y, editW, rowH);
	m_wndEditG.MoveWindow(pad + groupW + Scale(18), y, editW, rowH);
	m_wndEditB.MoveWindow(pad + 2 * groupW + Scale(18), y, editW, rowH);

	// Строка HTML: RRGGBB в шестнадцатеричном виде.
	y += rowH + Scale(8);
	m_wndEditHex.MoveWindow(pad + Scale(44), y, Scale(kHexWidth), rowH);

	// Образцы цветов и строка подписей над ними.
	y += rowH + Scale(10);
	m_captionRect.SetRect(pad, y, clientW - pad, y + capH);
	y += capH;
	m_oldSwatch.SetRect(pad, y, pad + swW, y + swH);
	m_newSwatch.SetRect(m_oldSwatch.right + swGap, y, m_oldSwatch.right + swGap + swW, y + swH);
	m_dispSwatch.SetRect(m_newSwatch.right + swGap, y, m_newSwatch.right + swGap + swW, y + swH);

	// Подпись про округление (может занять две строки — DT_WORDBREAK в OnPaint).
	y += swH + Scale(10);
	m_noteRect.SetRect(pad, y, clientW - pad, y + Scale(30));
	y += Scale(30) + Scale(4);

	// Кнопки: «OK» левее «Отмена» — стандартный порядок Windows.
	m_wndOk.MoveWindow(clientW - pad - 2 * btnW - Scale(6), y, btnW, btnH);
	m_wndCancel.MoveWindow(clientW - pad - btnW, y, btnW, btnH);

	const int clientH = y + btnH + pad;

	// Размер окна — вместе с заголовком и рамкой, затем центрирование по владельцу.
	CRect rcWindow(0, 0, clientW, clientH);
	AdjustWindowRectEx(&rcWindow, GetStyle(), FALSE, GetExStyle());
	SetWindowPos(NULL, 0, 0, rcWindow.Width(), rcWindow.Height(),
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	CenterWindow();
}

// Перерисовать клиент: фон, квадрат, полоса, образцы, подписи и курсоры.
void CGuColorPickerDlg::OnPaint()
{
	CPaintDC dc(this);
	CRect client;
	GetClientRect(&client);
	if (client.IsRectEmpty())
		return;

	// Двойная буферизация: квадрат и полоса — это BitBlt нескольких сотен
	// килобайт, без буфера при перетаскивании курсора заметно мерцание.
	CDC mem;
	mem.CreateCompatibleDC(&dc);
	CBitmap back;
	back.CreateCompatibleBitmap(&dc, client.Width(), client.Height());
	CBitmap* pOldBmp = mem.SelectObject(&back);
	mem.FillSolidRect(&client, ::GetSysColor(COLOR_3DFACE));
	mem.SetBkMode(TRANSPARENT);
	CFont* pOldFont = mem.SelectObject(GetFont());

	// Квадрат «насыщенность/яркость»: DIB пересобирается только при смене оттенка.
	EnsureSvBitmap();
	if (m_svBmp != NULL)
	{
		CDC src;
		src.CreateCompatibleDC(&mem);
		HGDIOBJ hOldSrc = src.SelectObject(m_svBmp);
		mem.BitBlt(m_svRect.left, m_svRect.top, m_svRect.Width(), m_svRect.Height(),
			&src, 0, 0, SRCCOPY);
		src.SelectObject(hOldSrc);
	}
	mem.Draw3dRect(&m_svRect, RGB(120, 120, 120), RGB(120, 120, 120));

	// Полоса оттенка (0° сверху … 359° снизу).
	EnsureHueBitmap();
	if (m_hueBmp != NULL)
	{
		CDC src;
		src.CreateCompatibleDC(&mem);
		HGDIOBJ hOldSrc = src.SelectObject(m_hueBmp);
		mem.BitBlt(m_hueRect.left, m_hueRect.top, m_hueRect.Width(), m_hueRect.Height(),
			&src, 0, 0, SRCCOPY);
		src.SelectObject(hOldSrc);
	}
	mem.Draw3dRect(&m_hueRect, RGB(120, 120, 120), RGB(120, 120, 120));

	// Курсор квадрата: белое кольцо в чёрной окантовке — видно на любом цвете.
	const int cursorX = m_svRect.left + MulDiv(m_sat, m_svRect.Width() - 1, 255);
	const int cursorY = m_svRect.top + MulDiv(255 - m_val, m_svRect.Height() - 1, 255);
	const int radius = Scale(6);
	CPen penBlack(PS_SOLID, 1, RGB(0, 0, 0));
	CPen penWhite(PS_SOLID, 1, RGB(255, 255, 255));
	CGdiObject* pOldBrush = mem.SelectStockObject(NULL_BRUSH);
	CPen* pOldPen = mem.SelectObject(&penBlack);
	mem.Ellipse(cursorX - radius, cursorY - radius, cursorX + radius + 1, cursorY + radius + 1);
	mem.SelectObject(&penWhite);
	mem.Ellipse(cursorX - radius + 1, cursorY - radius + 1, cursorX + radius, cursorY + radius);

	// Отметка выбранного оттенка на полосе: 5 px с чёрной рамкой и белым «светом».
	const int hueY = m_hueRect.top + MulDiv(m_hue, m_hueRect.Height() - 1, 359);
	CRect rcHueMark(m_hueRect.left, hueY - Scale(2), m_hueRect.right, hueY + Scale(3));
	mem.Draw3dRect(&rcHueMark, RGB(0, 0, 0), RGB(255, 255, 255));
	mem.SelectObject(pOldPen);
	mem.SelectObject(pOldBrush);

	// Образцы: исходный, текущий и то, что реально попадёт на дисплей (RGB565).
	GuDrawSwatch(mem, m_oldSwatch, m_initial);
	GuDrawSwatch(mem, m_newSwatch, m_color);
	GuDrawSwatch(mem, m_dispSwatch, QuantizedColor());

	// Подписи над образцами.
	const int capTop = m_captionRect.top;
	const int capBottom = m_captionRect.bottom;
	CRect rcCap(m_oldSwatch.left, capTop, m_oldSwatch.right, capBottom);
	mem.DrawText(_T("Было"), &rcCap, DT_CENTER | DT_TOP | DT_SINGLELINE);
	rcCap.SetRect(m_newSwatch.left, capTop, m_newSwatch.right, capBottom);
	mem.DrawText(_T("Будет"), &rcCap, DT_CENTER | DT_TOP | DT_SINGLELINE);
	rcCap.SetRect(m_dispSwatch.left, capTop, m_dispSwatch.right, capBottom);
	mem.DrawText(_T("На дисплее"), &rcCap, DT_CENTER | DT_TOP | DT_SINGLELINE);

	// Подписи слева от полей ввода (Statics не создаём — их пришлось бы
	// расставлять отдельно, а текст всё равно рисуется одним проходом).
	DrawFieldLabel(mem, _T("R"), m_wndEditR, Scale(18));
	DrawFieldLabel(mem, _T("G"), m_wndEditG, Scale(18));
	DrawFieldLabel(mem, _T("B"), m_wndEditB, Scale(18));
	DrawFieldLabel(mem, _T("HTML"), m_wndEditHex, Scale(44));

	// Подпись про квантование: пользователь видит, какой цвет уйдёт в прошивку.
	CString note;
	note.Format(_T("На дисплее цвет округляется до RGB565: %s"),
		(LPCTSTR)GuRgb565FormatHex(GuRgb565FromColor24(GuColor24FromColorRef(m_color))));
	CRect rcNote = m_noteRect;
	mem.DrawText(note, &rcNote, DT_LEFT | DT_TOP | DT_WORDBREAK);

	// Кадр копируется на экран ДО восстановления старого битмапа в mem: если
	// сначала вернуть pOldBmp, mem снова станет 1×1 монохромным, и BitBlt
	// зальёт клиент белым — диалог выглядел пустым (белое поле).
	dc.BitBlt(0, 0, client.Width(), client.Height(), &mem, 0, 0, SRCCOPY);

	mem.SelectObject(pOldFont);
	mem.SelectObject(pOldBmp);
}

// Фон полностью рисует OnPaint в буфер — стирание дало бы мерцание.
BOOL CGuColorPickerDlg::OnEraseBkgnd(CDC* /*pDC*/)
{
	return TRUE;
}

// Подпись слева от поля ввода: текст прижат к правому краю полосы шириной width
// и выровнен по вертикали с полем. Полоса заканчивается ЛЕВЕЕ поля (минус
// kLabelGap): иначе DT_RIGHT прижимал бы текст к правому краю самого поля и
// подпись оказывалась бы под дочерним контролом — невидимой.
void CGuColorPickerDlg::DrawFieldLabel(CDC& dc, LPCTSTR text, CEdit& edit, int width)
{
	CRect rc;
	edit.GetWindowRect(&rc);
	ScreenToClient(&rc);

	const int gap = Scale(3);	// зазор между подписью и полем, px
	rc.right = rc.left - gap;
	rc.left = rc.right - width;
	dc.DrawText(text, &rc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
}

// Кэш растра квадрата: пересобирается при смене оттенка или стороны квадрата.
void CGuColorPickerDlg::EnsureSvBitmap()
{
	const int side = m_svRect.Width();
	if (m_svBmp != NULL && m_svBmpSize == side && m_svBmpHue == m_hue)
		return;

	if (m_svBmp != NULL)
	{
		::DeleteObject(m_svBmp);
		m_svBmp = NULL;
	}
	m_svBmpSize = 0;
	m_svBmpHue = -1;

	void* bits = NULL;
	HBITMAP bmp = GuCreateColorDib(side, side, &bits);	// квадрат: cx == cy
	if (bmp == NULL || bits == NULL)
	{
		if (bmp != NULL)
			::DeleteObject(bmp);
		return;
	}

	GuFillSvPixels((DWORD*)bits, side, side, m_hue);
	m_svBmp = bmp;
	m_svBmpSize = side;
	m_svBmpHue = m_hue;
}

// Кэш растра полосы оттенка: пересобирается только при смене высоты.
void CGuColorPickerDlg::EnsureHueBitmap()
{
	const int width = m_hueRect.Width();
	const int height = m_hueRect.Height();
	if (m_hueBmp != NULL && m_hueBmpHeight == height)
		return;

	if (m_hueBmp != NULL)
	{
		::DeleteObject(m_hueBmp);
		m_hueBmp = NULL;
	}
	m_hueBmpHeight = 0;

	void* bits = NULL;
	HBITMAP bmp = GuCreateColorDib(width, height, &bits);
	if (bmp == NULL || bits == NULL)
	{
		if (bmp != NULL)
			::DeleteObject(bmp);
		return;
	}

	GuFillHuePixels((DWORD*)bits, width, height);
	m_hueBmp = bmp;
	m_hueBmpHeight = height;
}

// Точка в квадрате → насыщенность (X) и яркость (Y). Координаты приводятся к
// полю, поэтому уход курсора за край «прилипает» к 0/255, а не теряет выбор.
void CGuColorPickerDlg::SetSatValFromPoint(CPoint point)
{
	const int w = m_svRect.Width() - 1;
	const int h = m_svRect.Height() - 1;
	int x = point.x - m_svRect.left;
	int y = point.y - m_svRect.top;
	if (x < 0)
		x = 0;
	if (x > w)
		x = w;
	if (y < 0)
		y = 0;
	if (y > h)
		y = h;

	const int sat = (w > 0) ? x * 255 / w : 0;
	const int val = (h > 0) ? (h - y) * 255 / h : 255;
	if (sat == m_sat && val == m_val)
		return;		// выбор не изменился — кадр не перерисовываем

	m_sat = sat;
	m_val = val;
	SyncFromHsv();
}

// Точка в полосе → оттенок 0..359; координата так же приводится к полосе.
void CGuColorPickerDlg::SetHueFromPoint(CPoint point)
{
	const int h = m_hueRect.Height() - 1;
	int y = point.y - m_hueRect.top;
	if (y < 0)
		y = 0;
	if (y > h)
		y = h;

	const int hue = (h > 0) ? y * 359 / h : 0;
	if (hue == m_hue)
		return;

	m_hue = hue;
	SyncFromHsv();
}

// Пересчитать цвет из HSV и обновить поля/кадр (после клика или перетаскивания).
void CGuColorPickerDlg::SyncFromHsv()
{
	m_color = GuHsvToRgb(m_hue, m_sat, m_val);
	// Выбор сделан мышью — обновляем все поля, включая то, где остался фокус.
	SyncEdits(TRUE);
	Invalidate(FALSE);
}

// Пересчитать HSV из введённого цвета. Для серого (sat == 0) оттенок не
// определён — оставляем прежний, иначе полоса «прыгала» бы на красный.
void CGuColorPickerDlg::SyncHsvFromColor()
{
	int hue = 0;
	int sat = 0;
	int val = 0;
	GuRgbToHsv(m_color, hue, sat, val);
	if (sat > 0)
		m_hue = hue;
	m_sat = sat;
	m_val = val;
}

// Записать текущий цвет в поля ввода. При вводе с клавиатуры (forceAll == FALSE)
// поле с фокусом не трогаем: SetWindowText сбросил бы каретку и подменил
// недописанное значение прямо под пользователем. При клике мышью (forceAll)
// обновляются все поля — выбор мышью не «ввод», и старое значение в поле с
// фокусом показывало бы цвет, которого уже нет.
void CGuColorPickerDlg::SyncEdits(BOOL forceAll)
{
	CWnd* pFocus = GetFocus();
	CString text;

	m_updating = TRUE;
	if (forceAll || pFocus != &m_wndEditR)
	{
		text.Format(_T("%d"), GetRValue(m_color));
		m_wndEditR.SetWindowText(text);
	}
	if (forceAll || pFocus != &m_wndEditG)
	{
		text.Format(_T("%d"), GetGValue(m_color));
		m_wndEditG.SetWindowText(text);
	}
	if (forceAll || pFocus != &m_wndEditB)
	{
		text.Format(_T("%d"), GetBValue(m_color));
		m_wndEditB.SetWindowText(text);
	}
	if (forceAll || pFocus != &m_wndEditHex)
	{
		text.Format(_T("%02X%02X%02X"),
			GetRValue(m_color), GetGValue(m_color), GetBValue(m_color));
		m_wndEditHex.SetWindowText(text);
	}
	m_updating = FALSE;
}

// Цвет в том виде, в котором его увидит холст и МК: упаковка в RGB565 и обратно.
COLORREF CGuColorPickerDlg::QuantizedColor() const
{
	return GuRgb565ToColorRef(GuRgb565FromColor24(GuColor24FromColorRef(m_color)));
}

// Правка R/G/B: незаполненные поля дают прежние байты, поэтому промежуточный
// ввод («1» → «12» → «128») не сбрасывает цвет и не дёргает квадрат.
void CGuColorPickerDlg::OnEditRgbChange()
{
	if (m_updating)
		return;

	const int r = GuReadByteEdit(m_wndEditR, GetRValue(m_color));
	const int g = GuReadByteEdit(m_wndEditG, GetGValue(m_color));
	const int b = GuReadByteEdit(m_wndEditB, GetBValue(m_color));
	const COLORREF color = RGB(r, g, b);
	if (color == m_color)
		return;

	m_color = color;
	SyncHsvFromColor();
	SyncEdits();
	Invalidate(FALSE);
}

// Правка HTML: применяем только полный RRGGBB (6 шестнадцатеричных цифр),
// промежуточные значения игнорируем — иначе цвет «прыгал» бы на каждой цифре.
void CGuColorPickerDlg::OnEditHexChange()
{
	if (m_updating)
		return;

	CString text;
	m_wndEditHex.GetWindowText(text);
	text.Trim();
	if (!text.IsEmpty() && text[0] == _T('#'))
		text = text.Mid(1);
	if (text.GetLength() != 6)
		return;

	for (int i = 0; i < text.GetLength(); ++i)
	{
		if (_istxdigit((_TCHAR)text[i]) == 0)
			return;
	}

	const UINT32 rgb24 = (UINT32)_tcstoul(text, NULL, 16);
	const COLORREF color = RGB((int)((rgb24 >> 16) & 0xFF),
		(int)((rgb24 >> 8) & 0xFF), (int)(rgb24 & 0xFF));
	if (color == m_color)
		return;

	m_color = color;
	SyncHsvFromColor();
	SyncEdits();
	Invalidate(FALSE);
}

// Нажатие: квадрат — выбор S/V, полоса — выбор оттенка. Фокус переводится на
// сам диалог, чтобы поле, где он был, тоже обновилось (см. SyncEdits).
void CGuColorPickerDlg::OnLButtonDown(UINT nFlags, CPoint point)
{
	if (m_svRect.PtInRect(point))
	{
		m_dragMode = 1;
		SetFocus();
		SetCapture();
		SetSatValFromPoint(point);
		return;
	}
	if (m_hueRect.PtInRect(point))
	{
		m_dragMode = 2;
		SetFocus();
		SetCapture();
		SetHueFromPoint(point);
		return;
	}
	CDialogEx::OnLButtonDown(nFlags, point);
}

// Перетаскивание отслеживается только при нажатой левой кнопке: захват мыши
// поставлен в OnLButtonDown, и без этой проверки движение после отпускания
// продолжало бы менять цвет.
void CGuColorPickerDlg::OnMouseMove(UINT nFlags, CPoint point)
{
	if (m_dragMode == 1 && (nFlags & MK_LBUTTON) != 0)
	{
		SetSatValFromPoint(point);
		return;
	}
	if (m_dragMode == 2 && (nFlags & MK_LBUTTON) != 0)
	{
		SetHueFromPoint(point);
		return;
	}
	CDialogEx::OnMouseMove(nFlags, point);
}

void CGuColorPickerDlg::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (m_dragMode != 0)
	{
		m_dragMode = 0;
		if (::GetCapture() == GetSafeHwnd())
			ReleaseCapture();
		return;
	}
	CDialogEx::OnLButtonUp(nFlags, point);
}

// Принять выбор. В модель и на холст цвет попадает в RGB565, поэтому возвращаем
// уже округлённое значение — образец в property grid совпадёт с отрисовкой.
void CGuColorPickerDlg::OnOK()
{
	m_result = QuantizedColor();
	CDialogEx::OnOK();
}

void CGuColorPickerDlg::OnDestroy()
{
	if (m_svBmp != NULL)
	{
		::DeleteObject(m_svBmp);
		m_svBmp = NULL;
	}
	if (m_hueBmp != NULL)
	{
		::DeleteObject(m_hueBmp);
		m_hueBmp = NULL;
	}
	CDialogEx::OnDestroy();
}

// Масштаб интерфейса: 100 % при 96 dpi, 125 % при 120 dpi и т. д.
int CGuColorPickerDlg::Scale(int value) const
{
	return MulDiv(value, m_dpiPercent, 100);
}

BEGIN_MESSAGE_MAP(CGuColorPickerDlg, CDialogEx)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_DESTROY()
	ON_EN_CHANGE(kIdEditR, &CGuColorPickerDlg::OnEditRgbChange)
	ON_EN_CHANGE(kIdEditG, &CGuColorPickerDlg::OnEditRgbChange)
	ON_EN_CHANGE(kIdEditB, &CGuColorPickerDlg::OnEditRgbChange)
	ON_EN_CHANGE(kIdEditHex, &CGuColorPickerDlg::OnEditHexChange)
END_MESSAGE_MAP()
