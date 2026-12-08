// GuResourcePane.cpp : панель ресурсов проекта
// (вкладки «Изображения» / «Шрифты» / «Подложки»).
//
// Панель — только представление модели (GuProject::GetResources()): список строится
// по таблицам IMAGE/UNDERLAY/FONT, а все изменения делает главное окно
// (импорт диалогом и удаление с подтверждением). Файловая система здесь не читается,
// поэтому открытие/сохранение проекта от панели не зависит (§7.4 plan.md).
//
// Строка списка рисуется owner-draw в две строки: имя ресурса и метаданные
// («120×40 · PNG · 2 КБ · ссылок N» для картинки, «14 px · 256 симв. · 40 КБ · ссылок N»
// для шрифта). Миниатюра 24×24 декодируется из байтов ресурса GDI+ и кэшируется
// по ключу «домен+индекс», действительному для текущей ревизии таблиц ресурсов.

#include "stdafx.h"
#include "GuResourcePane.h"
#include "GuDesignUnderlayDraw.h"
#include "../Resource.h"
#include "../model/GuProject.h"
#include "../MainFrm.h"

#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

// using-директива нужна из-за макросов gdipluspixelformats.h: PixelFormat32bppARGB
// раскрывается в выражение с неполными именами (PixelFormatAlpha и т.п.), поэтому
// пространство Gdiplus должно быть видно без квалификации.
using namespace Gdiplus;

// Высота строки списка, px: миниатюра 24×24 и два ряда текста с отступами.
static const int kRowHeightPx = 34;
// Сторона квадрата миниатюры, px (совпадает с §8 plan.md).
static const int kThumbSidePx = 24;
// Отступ содержимого строки от краёв, px.
static const int kRowMarginPx = 4;
// Высота полосы вкладок и полосы поиска, px.
static const int kTabsHeightPx = 24;
static const int kSearchRowHeightPx = 24;
// Ширина квадратной кнопки «+»/«−», px.
static const int kToolButtonWidthPx = 24;

// Префикс ключей профиля приложения для стартовых папок импорта.
static LPCTSTR kProfileFontDir = _T("Import\\FontsDir");
static LPCTSTR kProfileImageDir = _T("Import\\ImagesDir");
// Ключ профиля приложения для активной вкладки панели.
static LPCTSTR kProfileActiveTab = _T("Resources\\ActiveTab");

// Номера вкладок панели. Порядок фиксирован: вкладка «Подложки» добавлена в конец,
// чтобы сохранённый в профиле номер 0/1 по-прежнему означал изображения/шрифты.
static const int kTabImages = 0;		// таблица IMAGE — фон элементов и экранов
static const int kTabFonts = 1;			// таблица FONT — шрифты lcd_ui
static const int kTabUnderlays = 2;		// таблица UNDERLAY — подложки «Дизайн»

namespace
{

// Запись профиля приложения (реестр) для строковых настроек панели.
CString ProfileGetString(LPCTSTR key)
{
	return AfxGetApp()->GetProfileString(_T("Settings"), key, _T(""));
}

void ProfileSetString(LPCTSTR key, const CString& value)
{
	AfxGetApp()->WriteProfileString(_T("Settings"), key, value);
}

// Целая настройка панели из профиля приложения (активная вкладка и т.п.).
int ProfileGetInt(LPCTSTR key, int defaultValue)
{
	return AfxGetApp()->GetProfileInt(_T("Settings"), key, defaultValue);
}

void ProfileSetInt(LPCTSTR key, int value)
{
	AfxGetApp()->WriteProfileInt(_T("Settings"), key, value);
}

// Формат изображения для метаданных строки.
LPCTSTR ImageFormatName(UINT8 format)
{
	switch (format)
	{
	case GuImageFormat_Bmp: return _T("BMP");
	case GuImageFormat_Png: return _T("PNG");
	case GuImageFormat_Jpeg: return _T("JPEG");
	default: return _T("?");
	}
}

// Объём в килобайтах для метаданных: байты округляются вверх, чтобы «0 КБ»
// не показывалось у непустого ресурса.
CString FormatKb(size_t bytes)
{
	CString s;
	s.Format(_T("%u КБ"), (unsigned)((bytes + 1023) / 1024));
	return s;
}

// Создать поток над копией байтов ресурса (GDI+ читает из памяти, файл не участвует).
// Владение потоком переходит вызывающему (Release после декодирования).
IStream* CreateStreamFromBytes(const std::vector<BYTE>& bytes)
{
	if (bytes.empty())
		return NULL;
	HGLOBAL hMem = ::GlobalAlloc(GMEM_MOVEABLE, bytes.size());
	if (hMem == NULL)
		return NULL;
	void* dst = ::GlobalLock(hMem);
	if (dst == NULL)
	{
		::GlobalFree(hMem);
		return NULL;
	}
	memcpy(dst, &bytes[0], bytes.size());
	::GlobalUnlock(hMem);

	IStream* stream = NULL;
	if (FAILED(::CreateStreamOnHGlobal(hMem, TRUE, &stream)) || stream == NULL)
	{
		::GlobalFree(hMem);
		return NULL;
	}
	return stream;
}

// Миниатюра ресурса: 24×24 (или меньше по длинной стороне) ARGB-битмап GDI+.
// bytes — исходный файл PNG/BMP/JPG из таблицы ресурсов; outW/outH — исходные размеры
// (нужны для метаданных строки). Возвращает NULL, если растр не декодируется.
Gdiplus::Bitmap* CreateThumbnail(const std::vector<BYTE>& bytes, int& outW, int& outH)
{
	outW = 0;
	outH = 0;

	IStream* stream = CreateStreamFromBytes(bytes);
	if (stream == NULL)
		return NULL;

	Gdiplus::Bitmap* src = Gdiplus::Bitmap::FromStream(stream);
	if (src == NULL || src->GetLastStatus() != Gdiplus::Ok)
	{
		delete src;
		stream->Release();
		return NULL;
	}

	const int w = (int)src->GetWidth();
	const int h = (int)src->GetHeight();
	if (w <= 0 || h <= 0)
	{
		delete src;
		stream->Release();
		return NULL;
	}
	outW = w;
	outH = h;

	// Вписываем в квадрат kThumbSidePx с сохранением пропорций; мелкие не растягиваем.
	int tw = kThumbSidePx;
	int th = kThumbSidePx;
	if (w >= h)
	{
		tw = kThumbSidePx;
		th = max(1, kThumbSidePx * h / w);
	}
	else
	{
		th = kThumbSidePx;
		tw = max(1, kThumbSidePx * w / h);
	}

	// PixelFormat32bppARGB — макрос gdipluspixelformats.h, префикс Gdiplus:: к нему
	// неприменим (после «::» раскрывается выражение вида «(10 | (32 << 8) | ...)»).
	Gdiplus::Bitmap* thumb = new Gdiplus::Bitmap(tw, th, PixelFormat32bppARGB);
	if (thumb->GetLastStatus() != Gdiplus::Ok)
	{
		delete thumb;
		delete src;
		stream->Release();
		return NULL;
	}
	{
		// Полупрозрачные PNG не должны закрывать фон строки чёрным: подложка
		// миниатюры прозрачная, GDI+ смешает её с тем, что уже нарисовано.
		Gdiplus::Graphics gfx(thumb);
		gfx.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
		gfx.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
		gfx.DrawImage(src, 0, 0, tw, th);
	}
	delete src;
	stream->Release();
	return thumb;
}

} // namespace

// Миниатюра и исходные размеры изображения: кэш панели на текущую ревизию таблиц.
// thumb — ARGB-битмап GDI+ (владелец — запись кэша) или NULL, если растр не декодируется;
// width/height — размеры исходного файла в пикселях (0 — размеры неизвестны).
struct CGuResourcePane::ImageInfo
{
	Gdiplus::Bitmap*	thumb;
	int					width;
	int					height;
};

// --- CGuResourceListCtrl ---------------------------------------------------

CGuResourceListCtrl::CGuResourceListCtrl()
	: m_owner(NULL)
{
}

BEGIN_MESSAGE_MAP(CGuResourceListCtrl, CListCtrl)
	ON_WM_MEASUREITEM_REFLECT()
	ON_WM_DRAWITEM_REFLECT()
END_MESSAGE_MAP()

// Высота строки фиксирована (LVS_OWNERDRAWFIXED): две строки текста и миниатюра.
void CGuResourceListCtrl::MeasureItem(LPMEASUREITEMSTRUCT lpMIS)
{
	lpMIS->itemHeight = (UINT)kRowHeightPx;
}

// Рисование строки: фон, миниатюра (или «Aa» для шрифтов), имя и метаданные.
// Панель-владелец знает домен строки и умеет достать миниатюру из кэша.
void CGuResourceListCtrl::DrawItem(LPDRAWITEMSTRUCT lpDIS)
{
	if (m_owner == NULL || lpDIS == NULL)
		return;
	const CGuResourcePane::Row* row = m_owner->GetRow((int)lpDIS->itemID);
	if (row == NULL)
		return;

	CDC dc;
	dc.Attach(lpDIS->hDC);
	CRect rc(lpDIS->rcItem);
	const BOOL selected = (lpDIS->itemState & ODS_SELECTED) != 0;

	// Фон: у выбранной строки — системный цвет выделения, иначе фон списка.
	dc.FillSolidRect(&rc, ::GetSysColor(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
	const COLORREF textColor = ::GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT);
	const COLORREF metaColor = selected ? textColor : ::GetSysColor(COLOR_GRAYTEXT);
	dc.SetBkMode(TRANSPARENT);

	// Квадрат миниатюры слева: у изображений — сам растр, у шрифтов — «Aa».
	CRect rcThumb(rc.left + kRowMarginPx, rc.top + (rc.Height() - kThumbSidePx) / 2,
		rc.left + kRowMarginPx + kThumbSidePx, rc.top + (rc.Height() - kThumbSidePx) / 2 + kThumbSidePx);

	const GuProject& project = GuGetProject();
	CString name;
	CString meta;
	// Вкладка «Шрифты» — строки таблицы FONT; «Изображения» и «Подложки» рисуются
	// одинаково (миниатюра + метаданные), домен выбирает флаг Row::underlay.
	if (m_owner->GetTabIndex() != kTabFonts)
	{
		const GuImageResource* image = row->underlay
			? project.GetResources().GetUnderlay(row->index)
			: project.GetResources().GetImage(row->index);
		if (image != NULL)
		{
			name = image->m_name;
			meta = m_owner->MakeImageMetaText(*image, row->underlay, row->index);
			// Миниатюра (кэш по ревизии таблиц); ошибка декодирования — пустая рамка.
			CGuResourcePane::ImageInfo info;
			if (m_owner->GetImageInfo(*image, row->underlay, row->index, info)
				&& info.thumb != NULL)
			{
				Gdiplus::Graphics gfx((HDC)dc.GetSafeHdc());
				gfx.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
				const int tw = (int)info.thumb->GetWidth();
				const int th = (int)info.thumb->GetHeight();
				const int tx = rcThumb.left + (kThumbSidePx - tw) / 2;
				const int ty = rcThumb.top + (kThumbSidePx - th) / 2;
				gfx.DrawImage(info.thumb, tx, ty, tw, th);
			}
			else
			{
				dc.Draw3dRect(&rcThumb, metaColor, metaColor);
			}
		}
	}
	else
	{
		const GuFontResource* font = project.GetResources().GetFont(row->index);
		if (font != NULL)
		{
			name = font->m_name;
			meta = m_owner->MakeFontMetaText(*font, row->index);
			CFont* pOld = dc.SelectObject(&m_owner->m_fontSmall);
			dc.SetTextColor(metaColor);
			dc.DrawText(_T("Aa"), &rcThumb, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
			dc.SelectObject(pOld);
		}
	}

	// Текст: имя ресурса (обычный шрифт) и метаданные (мелкий, приглушённый).
	CRect rcText(rcThumb.right + 6, rc.top + 2, rc.right - kRowMarginPx, rc.bottom - 2);
	CFont* pOldFont = dc.SelectObject(&m_owner->m_fontNormal);
	dc.SetTextColor(textColor);
	CRect rcName(rcText);
	rcName.bottom = rcName.top + 16;
	dc.DrawText(name, &rcName, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	dc.SelectObject(&m_owner->m_fontSmall);
	dc.SetTextColor(metaColor);
	CRect rcMeta(rcText);
	rcMeta.top = rcName.bottom;
	dc.DrawText(meta, &rcMeta, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	dc.SelectObject(pOldFont);

	// Фокусная рамка вокруг строки — как у обычного списка с FULLROWSELECT.
	if ((lpDIS->itemState & ODS_FOCUS) != 0 && !selected)
		dc.DrawFocusRect(&rc);

	dc.Detach();
}

// --- CGuResourcePane ------------------------------------------------------

CGuResourcePane::CGuResourcePane()
	: m_refreshing(FALSE)
	, m_imageInfoRevision(0)
{
}

BEGIN_MESSAGE_MAP(CGuResourcePane, CWnd)
	ON_WM_CREATE()
	ON_WM_SIZE()
	ON_WM_SETFOCUS()
	ON_NOTIFY(TCN_SELCHANGE, IDW_GU_RESOURCE_TABS, &CGuResourcePane::OnTabSelChange)
	ON_EN_CHANGE(IDW_GU_RESOURCE_SEARCH, &CGuResourcePane::OnSearchChanged)
	ON_BN_CLICKED(IDW_GU_RESOURCE_IMPORT_BTN, &CGuResourcePane::OnImportButton)
	ON_BN_CLICKED(IDW_GU_RESOURCE_DELETE_BTN, &CGuResourcePane::OnDeleteButton)
	ON_NOTIFY(NM_RCLICK, IDW_GU_RESOURCE_LIST, &CGuResourcePane::OnListRClick)
END_MESSAGE_MAP()

// Создать окно-обёртку панели (дочерние элементы появятся в OnCreate).
BOOL CGuResourcePane::Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID)
{
	return CWnd::Create(NULL, _T(""), dwStyle, rect, pParentWnd, nID);
}

// Создание дочерних элементов: вкладки, поле поиска, кнопки «+»/«−» и список.
// Шрифты строк строятся из системного (NONCLIENTMETRICS) — так кириллица и DPI
// совпадают с остальными панелями.
int CGuResourcePane::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CWnd::OnCreate(lpCreateStruct) == -1)
		return -1;

	// TCS_MULTILINE: три вкладки не всегда помещаются в строку (левая колонка
	// от 180 px) — при нехватке ширины они переносятся, а не прячутся за стрелками.
	if (!m_wndTabs.Create(WS_CHILD | WS_VISIBLE | TCS_FOCUSNEVER | TCS_MULTILINE,
		CRect(0, 0, 0, 0), this, IDW_GU_RESOURCE_TABS))
		return -1;
	m_wndTabs.InsertItem(kTabImages, _T("Изображения"));
	m_wndTabs.InsertItem(kTabFonts, _T("Шрифты"));
	// Подложки «Дизайн» — отдельная таблица UNDERLAY: у них свой набор ссылок и своя
	// секция .guip, поэтому и своя страница панели, а не строка в списке картинок.
	m_wndTabs.InsertItem(kTabUnderlays, _T("Подложки"));
	// Активная вкладка — из профиля приложения (последняя открытая пользователем);
	// в .guip вкладка не хранится: это состояние вида, а не документа. Номер вне
	// диапазона (профиль от старой версии) приводится к «Изображениям».
	int activeTab = ProfileGetInt(kProfileActiveTab, kTabImages);
	if (activeTab < kTabImages || activeTab > kTabUnderlays)
		activeTab = kTabImages;
	m_wndTabs.SetCurSel(activeTab);

	if (!m_wndSearch.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
		CRect(0, 0, 0, 0), this, IDW_GU_RESOURCE_SEARCH))
		return -1;
	// Подсказка в пустом поле (Vista+); на старых системах просто игнорируется.
	m_wndSearch.SendMessage(EM_SETCUEBANNER, FALSE, (LPARAM)_T("Поиск"));

	if (!m_wndImportBtn.Create(_T("+"), WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		CRect(0, 0, 0, 0), this, IDW_GU_RESOURCE_IMPORT_BTN))
		return -1;
	if (!m_wndDeleteBtn.Create(_T("-"), WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
		CRect(0, 0, 0, 0), this, IDW_GU_RESOURCE_DELETE_BTN))
		return -1;
	m_wndImportBtn.SetWindowText(_T("+"));
	m_wndDeleteBtn.SetWindowText(_T("-"));

	if (!m_wndList.Create(
		WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_OWNERDRAWFIXED
			| LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER | LVS_NOSORTHEADER,
		CRect(0, 0, 0, 0), this, IDW_GU_RESOURCE_LIST))
		return -1;
	m_wndList.m_owner = this;
	m_wndList.InsertColumn(0, _T("Ресурс"), LVCFMT_LEFT, 160);
	// FULLROWSELECT — чтобы выделение читалось как одна строка из двух линий;
	// DOUBLEBUFFER убирает мигание при перерисовке миниатюр.
	m_wndList.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

	// Шрифты строк: обычный — из системного сообщения, мелкий — на 2 px ниже.
	CFont* pGuiFont = CFont::FromHandle((HFONT)::GetStockObject(DEFAULT_GUI_FONT));
	LOGFONT lf;
	if (pGuiFont != NULL && pGuiFont->GetLogFont(&lf))
	{
		m_fontNormal.CreateFontIndirect(&lf);
		lf.lfHeight = lf.lfHeight - 2;
		m_fontSmall.CreateFontIndirect(&lf);
	}
	m_wndTabs.SetFont(pGuiFont);
	m_wndSearch.SetFont(pGuiFont);
	m_wndImportBtn.SetFont(pGuiFont);
	m_wndDeleteBtn.SetFont(pGuiFont);
	m_wndList.SetFont(pGuiFont);

	// Подсказки кнопок: панель узкая, подписи «+»/«−» без пояснения неоднозначны.
	if (m_wndToolTip.Create(this, TTS_ALWAYSTIP))
	{
		m_wndToolTip.AddTool(&m_wndImportBtn, _T("Импорт файлов на активную вкладку"));
		m_wndToolTip.AddTool(&m_wndDeleteBtn, _T("Удалить выделенные ресурсы (Del)"));
		m_wndToolTip.Activate(TRUE);
	}

	RefreshFromProject();
	return 0;
}

// Разложить дочерние окна: вкладки сверху, под ними полоса поиска с кнопками,
// остальное — список ресурсов.
void CGuResourcePane::LayoutChildren()
{
	CRect client;
	GetClientRect(&client);
	if (client.IsRectEmpty())
		return;

	// Полоса вкладок: сначала пробная раскладка по минимальной высоте, затем высота
	// по нижней границе последней вкладки — при TCS_MULTILINE узкая панель переносит
	// вкладки на вторую строку, и обрезать их фиксированной высотой нельзя.
	m_wndTabs.MoveWindow(client.left, client.top, client.Width(), kTabsHeightPx);
	int tabsH = kTabsHeightPx;
	CRect rcLastTab;
	if (m_wndTabs.GetItemRect(m_wndTabs.GetItemCount() - 1, &rcLastTab))
		tabsH = max(kTabsHeightPx, rcLastTab.bottom + 2);
	m_wndTabs.MoveWindow(client.left, client.top, client.Width(), tabsH);

	const int rowTop = client.top + tabsH;
	const int btn1Left = client.right - 2 * kToolButtonWidthPx;
	const int searchW = max(0, btn1Left - kRowMarginPx - client.left);
	m_wndSearch.MoveWindow(client.left + kRowMarginPx, rowTop + 1, searchW, kSearchRowHeightPx - 2);
	m_wndImportBtn.MoveWindow(btn1Left, rowTop + 1, kToolButtonWidthPx, kSearchRowHeightPx - 2);
	m_wndDeleteBtn.MoveWindow(client.right - kToolButtonWidthPx, rowTop + 1,
		kToolButtonWidthPx, kSearchRowHeightPx - 2);

	const int listTop = rowTop + kSearchRowHeightPx;
	const int listH = max(0, client.bottom - listTop);
	m_wndList.MoveWindow(client.left, listTop, client.Width(), listH);

	// Колонка списка должна занимать всю ширину панели: строки рисуются owner-draw
	// по rcItem, и при узкой колонке справа оставалась пустая «нересурсная» полоса.
	SyncColumnWidth();
}

// Растянуть единственную колонку списка на всю ширину клиента.
// Ширина берётся из клиентской области списка: рамка WS_BORDER и вертикальная
// полоса прокрутки — не-клиентские части ListView, поэтому они уже исключены,
// а колонка шире клиента просто отсекается (пустой полосы справа не остаётся).
// Вызывается при изменении размера панели и после перезаполнения списка
// (число строк меняет наличие полосы прокрутки, а WM_SIZE панели при этом нет).
void CGuResourcePane::SyncColumnWidth()
{
	if (!m_wndList.GetSafeHwnd())
		return;

	CRect rcList;
	m_wndList.GetClientRect(&rcList);
	const int width = max(0, rcList.Width());
	m_wndList.SetColumnWidth(0, width);
}

void CGuResourcePane::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	LayoutChildren();
}

void CGuResourcePane::OnSetFocus(CWnd* /*pOldWnd*/)
{
	if (m_wndList.GetSafeHwnd())
		m_wndList.SetFocus();
}

// Смена вкладки — перечитать список (у вкладок разные таблицы ресурсов).
void CGuResourcePane::OnTabSelChange(NMHDR* /*pNMHDR*/, LRESULT* pResult)
{
	// Вкладка запоминается в профиле приложения: при следующем запуске панель
	// откроется там же (в .guip это состояние не пишется).
	ProfileSetInt(kProfileActiveTab, GetTabIndex());
	RefreshFromProject();
	*pResult = 0;
}

// Поиск: пересобрать список по подстроке имени (изменение модели не нужно).
void CGuResourcePane::OnSearchChanged()
{
	if (m_refreshing)
		return;
	FillList();
}

// «+ Импорт»: диалог файлов активной вкладки (действие — команда главного окна).
void CGuResourcePane::OnImportButton()
{
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame == NULL)
		return;
	const int tab = GetTabIndex();
	if (tab == kTabFonts)
		pFrame->ImportFontFiles();
	else
		// «Изображения» и «Подложки» — один диалог, различается только таблица-приёмник.
		pFrame->ImportImageFiles(tab == kTabUnderlays);
}

void CGuResourcePane::OnDeleteButton()
{
	DeleteSelectedResources();
}

// Контекстное меню списка: импорт своей вкладки (и подложек — на вкладке изображений),
// удаление выделенных ресурсов. Пункты дублируют кнопки над списком и клавишу Del.
void CGuResourcePane::OnListRClick(NMHDR* pNMHDR, LRESULT* pResult)
{
	NMITEMACTIVATE* pItem = (NMITEMACTIVATE*)pNMHDR;
	// Правый клик по строке сначала выделяет её (выделение других строк не сбрасываем).
	CPoint pt = pItem->ptAction;
	int index = m_wndList.HitTest(pt);
	if (index >= 0 && (m_wndList.GetItemState(index, LVIS_SELECTED) & LVIS_SELECTED) == 0)
	{
		m_wndList.SetItemState(-1, 0, LVIS_SELECTED);
		m_wndList.SetItemState(index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
	}

	CMenu menu;
	menu.CreatePopupMenu();
	const int tab = GetTabIndex();
	// Пункт импорта подписан по активной вкладке: у каждой страницы своя таблица
	// ресурсов, и «Импорт изображений…» на вкладке подложек вводил бы в заблуждение.
	if (tab == kTabFonts)
		menu.AppendMenu(MF_STRING, 1, _T("Импорт шрифтов…"));
	else if (tab == kTabUnderlays)
		menu.AppendMenu(MF_STRING, 1, _T("Импорт подложки…"));
	else
	{
		menu.AppendMenu(MF_STRING, 1, _T("Импорт изображений…"));
		// С вкладки изображений удобно сразу импортировать подложку (соседний домен).
		menu.AppendMenu(MF_STRING, 2, _T("Импорт подложки…"));
	}
	menu.AppendMenu(MF_SEPARATOR);
	menu.AppendMenu(MF_STRING, 3, _T("Удалить"));
	// Удаление без выделения бессмысленно — пункт недоступен.
	menu.EnableMenuItem(3, MF_BYCOMMAND | (m_wndList.GetSelectedCount() > 0 ? MF_ENABLED : MF_GRAYED));

	CPoint screen = pt;
	m_wndList.ClientToScreen(&screen);
	const UINT cmd = (UINT)menu.TrackPopupMenu(TPM_RETURNCMD | TPM_LEFTALIGN, screen.x, screen.y, this);
	if (cmd == 0)
	{
		*pResult = 0;
		return;
	}

	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (cmd == 3)
		DeleteSelectedResources();
	else if (pFrame != NULL)
	{
		if (cmd == 1)
		{
			if (tab == kTabFonts)
				pFrame->ImportFontFiles();
			else
				pFrame->ImportImageFiles(tab == kTabUnderlays);
		}
		else if (cmd == 2)
			pFrame->ImportImageFiles(TRUE);
	}
	*pResult = 0;
}

// Del в списке — удалить выделенные ресурсы (как «−»).
// Здесь же пробрасываются сообщения мыши в подсказки кнопок панели.
BOOL CGuResourcePane::PreTranslateMessage(MSG* pMsg)
{
	if (pMsg != NULL && m_wndToolTip.GetSafeHwnd())
		m_wndToolTip.RelayEvent(pMsg);
	if (pMsg != NULL && pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_DELETE
		&& m_wndList.GetSafeHwnd() && ::GetFocus() == m_wndList.GetSafeHwnd())
	{
		DeleteSelectedResources();
		return TRUE;
	}
	return CWnd::PreTranslateMessage(pMsg);
}

// Перечитать модель и перезаполнить список активной вкладки.
void CGuResourcePane::RefreshFromProject()
{
	if (!m_wndList.GetSafeHwnd())
		return;
	// Ревизия таблиц изменилась (импорт/удаление/загрузка .guip) — кэш миниатюр
	// относится к прежнему содержимому, его нужно выбросить.
	if (CurrentRevision() != m_imageInfoRevision)
		ClearImageInfoCache();

	FillList();
}

// Собрать строки активной вкладки: одна таблица ресурсов на страницу
// («Изображения» — IMAGE, «Шрифты» — FONT, «Подложки» — UNDERLAY), затем
// отфильтровать по строке поиска.
void CGuResourcePane::FillList()
{
	if (!m_wndList.GetSafeHwnd())
		return;

	m_refreshing = TRUE;
	m_rows.clear();

	const GuProject& project = GuGetProject();
	const int tab = GetTabIndex();
	if (tab == kTabFonts)
	{
		const size_t count = project.GetResources().GetFontCount();
		for (size_t i = 0; i < count; ++i)
		{
			Row row;
			row.underlay = FALSE;
			row.index = i;
			const GuFontResource* font = project.GetResources().GetFont(i);
			if (font != NULL && NameMatchesFilter(font->m_name))
				m_rows.push_back(row);
		}
	}
	else if (tab == kTabUnderlays)
	{
		// Подложки «Дизайн» — отдельный домен индексов (секция UNDERLAY в .guip);
		// у них свой счётчик ссылок, а метаданные/миниатюры те же, что у картинок.
		const size_t underlayCount = project.GetResources().GetUnderlayCount();
		for (size_t i = 0; i < underlayCount; ++i)
		{
			Row row;
			row.underlay = TRUE;
			row.index = i;
			const GuImageResource* underlay = project.GetResources().GetUnderlay(i);
			if (underlay != NULL && NameMatchesFilter(underlay->m_name))
				m_rows.push_back(row);
		}
	}
	else
	{
		const size_t imageCount = project.GetResources().GetImageCount();
		for (size_t i = 0; i < imageCount; ++i)
		{
			Row row;
			row.underlay = FALSE;
			row.index = i;
			const GuImageResource* image = project.GetResources().GetImage(i);
			if (image != NULL && NameMatchesFilter(image->m_name))
				m_rows.push_back(row);
		}
	}

	m_wndList.SetRedraw(FALSE);
	m_wndList.DeleteAllItems();
	for (size_t i = 0; i < m_rows.size(); ++i)
	{
		// Текст строки рисуется owner-draw, поэтому в самом элементе он пуст.
		m_wndList.InsertItem((int)i, _T(""));
	}
	m_wndList.SetRedraw(TRUE);
	m_wndList.Invalidate();
	// Число строк могло добавить/убрать вертикальную полосу прокрутки — колонка
	// пересчитывается после перезаполнения, иначе она уезжает под скроллбар.
	SyncColumnWidth();

	m_refreshing = FALSE;
}

// TRUE — имя содержит подстроку поиска (без учёта регистра); пустой фильтр — все.
BOOL CGuResourcePane::NameMatchesFilter(const CString& name) const
{
	if (!m_wndSearch.GetSafeHwnd())
		return TRUE;
	CString filter;
	m_wndSearch.GetWindowText(filter);
	filter.Trim();
	if (filter.IsEmpty())
		return TRUE;
	return name.Find(filter) >= 0;
}

// Метаданные картинки: размер, формат, объём и число ссылок (из модели).
CString CGuResourcePane::MakeImageMetaText(const GuImageResource& image, BOOL underlay, size_t index)
{
	// Константный доступ: метаданные только читают модель (путь отрисовки списка).
	const GuProject& project = GuGetProject();

	ImageInfo info;
	// Размеры берём из записи кэша всегда: даже если миниатюра не построилась,
	// декодированный размер (или 0) уже известен и повторно файл не разбирается.
	GetImageInfo(image, underlay, index, info);
	const int w = info.width;
	const int h = info.height;

	CString s;
	s.Format(_T("%d×%d · %s · %s · ссылок %d"),
		w, h, ImageFormatName(image.m_format), (LPCTSTR)FormatKb(image.m_bytes.size()),
		underlay ? project.CountUnderlayReferences(index) : project.CountImageReferences(index));
	return s;
}

// Метаданные шрифта: высота глифа, число символов, объём битов и число ссылок.
CString CGuResourcePane::MakeFontMetaText(const GuFontResource& font, size_t index)
{
	// Константный доступ: подписи строк только читают модель.
	const GuProject& project = GuGetProject();
	CString s;
	s.Format(_T("%u px · %u симв. · %s · ссылок %d"),
		(unsigned)font.GetHeight(), (unsigned)font.GetSymCount(),
		(LPCTSTR)FormatKb(font.GetDataBytes()), project.CountFontReferences(index));
	return s;
}

	// Миниатюра и размеры изображения: кэш действителен для текущей ревизии таблиц.
BOOL CGuResourcePane::GetImageInfo(const GuImageResource& image, BOOL underlay,
	size_t index, ImageInfo& outInfo)
{
	outInfo.thumb = NULL;
	outInfo.width = 0;
	outInfo.height = 0;

	const UINT key = (underlay ? 0x10000u : 0u) | ((UINT)index & 0xFFFFu);
	std::map<UINT, ImageInfo*>::const_iterator it = m_imageInfo.find(key);
	if (it != m_imageInfo.end())
	{
		outInfo = *it->second;
		return TRUE;
	}

	if (!GuDesignUnderlayInitGdiplus())
		return FALSE;

	ImageInfo* info = new ImageInfo();
	info->thumb = CreateThumbnail(image.m_bytes, info->width, info->height);
	m_imageInfo[key] = info;
	outInfo = *info;
	// Декодирование не удалось — размеров нет, но запись кэша уже есть: повторять
	// разбор битого ресурса на каждую строку незачем.
	return (info->thumb != NULL);
}

// Освободить кэш миниатюр (битмапы GDI+ удаляются здесь же).
void CGuResourcePane::ClearImageInfoCache()
{
	for (std::map<UINT, ImageInfo*>::iterator it = m_imageInfo.begin(); it != m_imageInfo.end(); ++it)
	{
		if (it->second != NULL)
		{
			delete it->second->thumb;
			delete it->second;
		}
	}
	m_imageInfo.clear();
	m_imageInfoRevision = CurrentRevision();
}

// Строка списка по номеру (NULL — номер вне видимого списка).
const CGuResourcePane::Row* CGuResourcePane::GetRow(int listIndex) const
{
	if (listIndex < 0 || (size_t)listIndex >= m_rows.size())
		return NULL;
	return &m_rows[(size_t)listIndex];
}

// Текущая ревизия таблиц ресурсов проекта (0 — окна модели ещё нет).
UINT32 CGuResourcePane::CurrentRevision() const
{
	return GuGetProject().GetResourcesRevision();
}

// Номер активной вкладки: 0 — «Изображения», 1 — «Шрифты», 2 — «Подложки».
// До создания вкладок считаем активными изображения (список ещё пуст).
int CGuResourcePane::GetTabIndex() const
{
	if (!m_wndTabs.GetSafeHwnd())
		return kTabImages;
	const int sel = m_wndTabs.GetCurSel();
	if (sel < kTabImages || sel > kTabUnderlays)
		return kTabImages;
	return sel;
}

// Сделать вкладку активной программно. SetCurSel сам TCN_SELCHANGE не шлёт,
// поэтому профиль и список обновляются здесь же — как в OnTabSelChange.
void CGuResourcePane::ActivateTab(int tab)
{
	if (!m_wndTabs.GetSafeHwnd())
		return;
	if (tab < kTabImages || tab > kTabUnderlays)
		return;
	if (m_wndTabs.SetCurSel(tab) < 0)
		return;
	ProfileSetInt(kProfileActiveTab, tab);
	RefreshFromProject();
}

// Выделить строку ресурса после импорта: домен подложки живёт на отдельной
// вкладке, поэтому сначала открывается её страница (иначе строки в списке нет).
BOOL CGuResourcePane::SelectImageResource(size_t index, BOOL underlay)
{
	const int neededTab = underlay ? kTabUnderlays : kTabImages;
	if (GetTabIndex() != neededTab)
		ActivateTab(neededTab);
	if (SelectRow(index, underlay))
		return TRUE;
	// Ресурс мог не попасть в отфильтрованный список: сбрасываем поиск и пробуем снова
	// (EN_CHANGE от SetWindowText синхронно перезаполняет список).
	CString filter;
	m_wndSearch.GetWindowText(filter);
	if (filter.IsEmpty())
		return FALSE;
	m_wndSearch.SetWindowText(_T(""));
	return SelectRow(index, underlay);
}

// Найти строку в текущем (уже отфильтрованном) списке, выделить и прокрутить к ней.
// TRUE — строка найдена и выделена; FALSE — ресурса в списке нет.
BOOL CGuResourcePane::SelectRow(size_t index, BOOL underlay)
{
	for (size_t i = 0; i < m_rows.size(); ++i)
	{
		if (m_rows[i].underlay == underlay && m_rows[i].index == index)
		{
			m_wndList.SetItemState(-1, 0, LVIS_SELECTED);
			m_wndList.SetItemState((int)i, LVIS_SELECTED | LVIS_FOCUSED,
				LVIS_SELECTED | LVIS_FOCUSED);
			m_wndList.EnsureVisible((int)i, FALSE);
			return TRUE;
		}
	}
	return FALSE;
}

// Домены и индексы выделенных строк (порядок — как в списке).
void CGuResourcePane::GetSelectedResources(std::vector<BOOL>& underlays,
	std::vector<size_t>& indices) const
{
	underlays.clear();
	indices.clear();
	if (!m_wndList.GetSafeHwnd())
		return;
	POSITION pos = m_wndList.GetFirstSelectedItemPosition();
	while (pos != NULL)
	{
		const int item = m_wndList.GetNextSelectedItem(pos);
		const Row* row = GetRow(item);
		if (row != NULL)
		{
			underlays.push_back(row->underlay);
			indices.push_back(row->index);
		}
	}
}

// Удалить выделенные ресурсы: подтверждение с суммарным числом ссылок, затем
// удаление моделью (ссылки в TG_CONFIG/экранах/элементах обнуляются), затем
// перестройка панели свойств и кадра — имена ресурсов могли исчезнуть из списков.
void CGuResourcePane::DeleteSelectedResources()
{
	std::vector<BOOL> underlays;
	std::vector<size_t> indices;
	GetSelectedResources(underlays, indices);
	if (indices.empty())
		return;

	GuProject& project = GuGetProject();
	const BOOL fontTab = (GetTabIndex() == kTabFonts);

	// Суммарное число ссылок и имена — для одного вопроса на всю пачку.
	int refs = 0;
	CString names;
	for (size_t i = 0; i < indices.size(); ++i)
	{
		const CString name = fontTab
			? project.GetFontDisplayName((GuFont)indices[i])
			: (underlays[i] ? project.GetUnderlayDisplayName((UINT16)indices[i])
				: project.GetImageDisplayName((UINT16)indices[i]));
		if (i > 0)
			names += _T(", ");
		names += name;
		refs += fontTab ? project.CountFontReferences(indices[i])
			: (underlays[i] ? project.CountUnderlayReferences(indices[i])
				: project.CountImageReferences(indices[i]));
	}

	CString msg;
	msg.Format(
		_T("Удалить выбранные ресурсы (%d)?\n\n%s\n\n")
		_T("Ссылок будет обнулено: %d.\n")
		_T("Индексы последующих ресурсов сдвинутся, ссылки в проекте будут обновлены."),
		(int)indices.size(), (LPCTSTR)names, refs);
	if (AfxMessageBox(msg, MB_YESNO | MB_ICONWARNING) != IDYES)
		return;

	// Удаляем в порядке убывания индекса внутри каждого домена: модель сдвигает
	// последующие записи, и удаление «сверху вниз» не сбивает индексы ещё не удалённых.
	std::vector<size_t> order(indices.size());
	for (size_t i = 0; i < order.size(); ++i)
		order[i] = i;
	for (size_t a = 0; a < order.size(); ++a)
	{
		for (size_t b = a + 1; b < order.size(); ++b)
		{
			const size_t ia = order[a];
			const size_t ib = order[b];
			if (underlays[ia] == underlays[ib] && indices[ib] > indices[ia])
			{
				const size_t tmp = order[a];
				order[a] = order[b];
				order[b] = tmp;
			}
		}
	}

	for (size_t k = 0; k < order.size(); ++k)
	{
		const size_t i = order[k];
		if (fontTab)
			project.DeleteFont(indices[i]);
		else if (underlays[i])
			project.DeleteUnderlay(indices[i]);
		else
			project.DeleteImage(indices[i]);
	}

	// Обновить панель, свойства (подписи могли стать «(нет)») и холст.
	RefreshFromProject();
	CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, AfxGetMainWnd());
	if (pFrame != NULL)
		pFrame->RefreshAfterSelectionChange();
}

// Стартовая папка импорта шрифтов/картинок хранится в профиле приложения:
// в .guip путей нет, но диалогу удобно открываться там, где пользователь импортировал.
CString CGuResourcePane::GetLastImportDir(BOOL fontImport)
{
	return ProfileGetString(fontImport ? kProfileFontDir : kProfileImageDir);
}

void CGuResourcePane::SetLastImportDir(BOOL fontImport, const CString& dir)
{
	ProfileSetString(fontImport ? kProfileFontDir : kProfileImageDir, dir);
}
