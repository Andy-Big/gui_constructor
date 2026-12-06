// GuipFile.cpp : сериализация проекта в бинарный .guip и обратно.
//
// Порядок байт фиксирован (см. GuipFormat.h): заголовок, затем тело с экранами
// и элементами. Чтение поддерживает все версии v1..v16, запись — только v16.

#include "stdafx.h"
#include "GuipFile.h"
#include "GuipFormat.h"
#include "GuProject.h"
#include "GuElement.h"
#include "GuScreen.h"
#include "GuTguiConfig.h"
#include "GuTypes.h"
#include <vector>

// Объявления хелперов работы со строками (определены ниже).
static BOOL WriteUtf8String(CFile& file, const CString& text);
static BOOL ReadUtf8String(CFile& file, CString& outText);

// Заполнить блок v14 из модели GuTguiConfig.
static void FillGuipConfigFromModel(const GuTguiConfig& cfg, GuipProjectConfigV14& out)
{
	memset(&out, 0, sizeof(out));
	out.scrtextcolor = cfg.m_scrTextColor;
	out.scrbackcolor = cfg.m_scrBackColor;
	out.scrfont = (UINT8)cfg.m_scrFont;

	out.btntextcolor_en = cfg.m_btnTextColorEn;
	out.btntextcolor_press = cfg.m_btnTextColorPress;
	out.btntextcolor_dis = cfg.m_btnTextColorDis;
	out.btntextcolor_act = cfg.m_btnTextColorAct;
	out.btnbackcolor_en = cfg.m_btnBackColorEn;
	out.btnbackcolor_press = cfg.m_btnBackColorPress;
	out.btnbackcolor_dis = cfg.m_btnBackColorDis;
	out.btnbackcolor_act = cfg.m_btnBackColorAct;
	out.btnbordercolor_en = cfg.m_btnBorderColorEn;
	out.btnbordercolor_press = cfg.m_btnBorderColorPress;
	out.btnbordercolor_dis = cfg.m_btnBorderColorDis;
	out.btnbordercolor_act = cfg.m_btnBorderColorAct;
	out.btnfont = (UINT8)cfg.m_btnFont;

	out.btncorner_radius = cfg.m_btnCornerRadius;
	out.btnborder_width = cfg.m_btnBorderWidth;

	out.mb_text_font = (UINT8)cfg.m_mbTextFont;
	out.mb_capt_font = (UINT8)cfg.m_mbCaptFont;
	out.mb_text_color = cfg.m_mbTextColor;
	out.mb_box_backcolor = cfg.m_mbBoxBackColor;
	out.mb_capt_textcolor = cfg.m_mbCaptTextColor;
	out.mb_capt_backcolor = cfg.m_mbCaptBackColor;
}

// Перенести блок v14 в GuTguiConfig.
static void ApplyGuipConfigToModel(const GuipProjectConfigV14& in, GuTguiConfig& cfg)
{
	cfg.m_scrTextColor = in.scrtextcolor;
	cfg.m_scrBackColor = in.scrbackcolor;
	cfg.m_scrFont = (GuFont)in.scrfont;

	cfg.m_btnTextColorEn = in.btntextcolor_en;
	cfg.m_btnTextColorPress = in.btntextcolor_press;
	cfg.m_btnTextColorDis = in.btntextcolor_dis;
	cfg.m_btnTextColorAct = in.btntextcolor_act;
	cfg.m_btnBackColorEn = in.btnbackcolor_en;
	cfg.m_btnBackColorPress = in.btnbackcolor_press;
	cfg.m_btnBackColorDis = in.btnbackcolor_dis;
	cfg.m_btnBackColorAct = in.btnbackcolor_act;
	cfg.m_btnBorderColorEn = in.btnbordercolor_en;
	cfg.m_btnBorderColorPress = in.btnbordercolor_press;
	cfg.m_btnBorderColorDis = in.btnbordercolor_dis;
	cfg.m_btnBorderColorAct = in.btnbordercolor_act;
	cfg.m_btnFont = (GuFont)in.btnfont;

	cfg.m_btnCornerRadius = in.btncorner_radius;
	cfg.m_btnBorderWidth = in.btnborder_width;

	cfg.m_mbTextFont = (GuFont)in.mb_text_font;
	cfg.m_mbCaptFont = (GuFont)in.mb_capt_font;
	cfg.m_mbTextColor = in.mb_text_color;
	cfg.m_mbBoxBackColor = in.mb_box_backcolor;
	cfg.m_mbCaptTextColor = in.mb_capt_textcolor;
	cfg.m_mbCaptBackColor = in.mb_capt_backcolor;
}

static BOOL WriteProjectConfigV14(CFile& file, const GuTguiConfig& cfg)
{
	GuipProjectConfigV14 blob;
	FillGuipConfigFromModel(cfg, blob);
	file.Write(&blob, sizeof(blob));
	return TRUE;
}

static BOOL ReadProjectConfigV14(CFile& file, GuTguiConfig& cfg)
{
	GuipProjectConfigV14 blob;
	if (file.Read(&blob, sizeof(blob)) != sizeof(blob))
		return FALSE;
	ApplyGuipConfigToModel(blob, cfg);
	return TRUE;
}

// Записать блок атрибутов экрана v13 (после UTF-8 имени экрана).
static BOOL WriteScreenBlock(CFile& file, const GuScreen& scr)
{
	GuipScreenAttrsV8 attrs;
	memset(&attrs, 0, sizeof(attrs));
	attrs.backcolor = scr.GetBackColor();
	attrs.textcolor = scr.GetTextColor();
	attrs.font = (UINT8)scr.GetFont();
	file.Write(&attrs, sizeof(attrs));
	if (!WriteUtf8String(file, scr.GetBgImage()))
		return FALSE;

	GuipScreenFuncsV13 funcs;
	memset(&funcs, 0, sizeof(funcs));
	funcs.call_paint = (UINT8)scr.GetCallPaintKind();
	funcs.call_process = (UINT8)scr.GetCallProcessKind();
	file.Write(&funcs, sizeof(funcs));
	if (!WriteUtf8String(file, scr.GetCustomCallPaintName()))
		return FALSE;
	if (!WriteUtf8String(file, scr.GetCustomCallProcessName()))
		return FALSE;
	if (!WriteUtf8String(file, scr.GetPrevScreenName()))
		return FALSE;
	if (!WriteUtf8String(file, scr.GetDesignUnderlayPath()))
		return FALSE;
	GuipScreenDesignV15 design;
	memset(&design, 0, sizeof(design));
	design.underlay_transparency = (UINT8)scr.GetDesignUnderlayTransparency();
	design.underlay_disabled = scr.IsDesignUnderlayDisabled() ? 1 : 0;
	file.Write(&design, sizeof(design));
	return TRUE;
}

// Прочитать атрибуты экрана v8; для версий < 8 оставить дефолты конструктора GuScreen.
static BOOL ReadScreenBody(CFile& file, UINT formatVersion, GuScreen& scr)
{
	if (formatVersion >= 8)
	{
		GuipScreenAttrsV8 attrs;
		if (file.Read(&attrs, sizeof(attrs)) != sizeof(attrs))
			return FALSE;
		scr.SetBackColor(attrs.backcolor);
		scr.SetTextColor(attrs.textcolor);
		scr.SetFont((GuFont)attrs.font);
		CString bg;
		if (!ReadUtf8String(file, bg))
			return FALSE;
		scr.SetBgImage(bg);

		if (formatVersion >= 13)
		{
			GuipScreenFuncsV13 funcs;
			if (file.Read(&funcs, sizeof(funcs)) != sizeof(funcs))
				return FALSE;
			CString paintName;
			CString processName;
			CString prevName;
			if (!ReadUtf8String(file, paintName))
				return FALSE;
			if (!ReadUtf8String(file, processName))
				return FALSE;
			if (!ReadUtf8String(file, prevName))
				return FALSE;
			scr.SetCallPaintKind((GuScreenFuncKind)funcs.call_paint);
			scr.SetCallProcessKind((GuScreenFuncKind)funcs.call_process);
			scr.SetCustomCallPaintName(paintName);
			scr.SetCustomCallProcessName(processName);
			scr.SetPrevScreenName(prevName);

			if (formatVersion >= 15)
			{
				CString underlayPath;
				GuipScreenDesignV15 design;
				if (!ReadUtf8String(file, underlayPath))
					return FALSE;
				if (file.Read(&design, sizeof(design)) != sizeof(design))
					return FALSE;
				scr.SetDesignUnderlayPath(underlayPath);
				scr.SetDesignUnderlayTransparency((int)design.underlay_transparency);
				scr.SetDesignUnderlayDisabled(design.underlay_disabled != 0);
			}
		}
		else
		{
			// v8..v12: одна UTF-8 строка — legacy имя кастомного _process.
			CString proc;
			if (!ReadUtf8String(file, proc))
				return FALSE;
			if (proc.IsEmpty())
			{
				scr.SetCallProcessKind(GuScreenFunc_Default);
				scr.SetCustomCallProcessName(_T(""));
			}
			else
			{
				scr.SetCallProcessKind(GuScreenFunc_Custom);
				scr.SetCustomCallProcessName(proc);
			}
			scr.SetCallPaintKind(GuScreenFunc_Default);
			scr.SetCustomCallPaintName(_T(""));
			scr.SetPrevScreenName(_T(""));
		}
	}
	return TRUE;
}

// Заполнить структуру атрибутов из элемента модели (для записи в файл).
// attrs — выходная структура, полностью перезаписывается.
static void FillAttrsFromElement(const GuElement& elem, GuipElementAttrsV3& attrs)
{
	memset(&attrs, 0, sizeof(attrs));
	attrs.textcolor_en = elem.GetTextColorEn();
	attrs.textcolor_press = elem.GetTextColorPress();
	attrs.textcolor_dis = elem.GetTextColorDis();
	attrs.textcolor_act = elem.GetTextColorAct();
	attrs.backcolor_en = elem.GetBackColorEn();
	attrs.backcolor_press = elem.GetBackColorPress();
	attrs.backcolor_dis = elem.GetBackColorDis();
	attrs.backcolor_act = elem.GetBackColorAct();
	// В файле текст хранится в абсолютных координатах дисплея (TG_RECT).
	const GuRect tr = elem.GetTextPosition();
	attrs.text_left = tr.left;
	attrs.text_top = tr.top;
	attrs.text_right = tr.right;
	attrs.text_bottom = tr.bottom;
	attrs.font = (UINT8)elem.GetFont();
	attrs.bgpaint = (UINT8)elem.GetBgPaint();
	attrs.align_h = (UINT8)elem.GetTextAlignH();
	attrs.align_v = (UINT8)elem.GetTextAlignV();
	attrs.group_id = elem.GetGroupId();
	attrs.button_id = elem.GetButtonId();
	attrs.reserved = elem.GetTextFullElement() ? 1 : 0;	// v5: флаг «Весь элемент»
}

// Перенести атрибуты из файла в элемент модели.
// formatVersion — версия файла: до v5 флаг «Весь элемент» не хранился
// и выводится по совпадению прямоугольника текста с прямоугольником элемента.
static void ApplyAttrsToElement(const GuipElementAttrsV3& attrs, GuElement& elem, UINT formatVersion)
{
	elem.SetTextColorEn(attrs.textcolor_en);
	elem.SetTextColorPress(attrs.textcolor_press);
	elem.SetTextColorDis(attrs.textcolor_dis);
	elem.SetTextColorAct(attrs.textcolor_act);
	elem.SetBackColorEn(attrs.backcolor_en);
	elem.SetBackColorPress(attrs.backcolor_press);
	elem.SetBackColorDis(attrs.backcolor_dis);
	elem.SetBackColorAct(attrs.backcolor_act);
	// Абсолютные координаты текста → смещение относительно угла элемента.
	GuRect tr(attrs.text_left, attrs.text_top, attrs.text_right, attrs.text_bottom);
	GuRectNormalize(tr);
	elem.SetTextPositionAbs(tr);
	elem.SetFont((GuFont)attrs.font);
	elem.SetBgPaint((GuBgPaint)attrs.bgpaint);
	elem.SetTextAlignH((GuTextAlignH)attrs.align_h);
	elem.SetTextAlignV((GuTextAlignV)attrs.align_v);
	elem.SetGroupId(attrs.group_id);
	elem.SetButtonId(attrs.button_id);

	// До v5 флаг не хранился: «Весь элемент» = текстовый прямоугольник совпадает с элементом.
	BOOL full = FALSE;
	if (formatVersion >= 5)
		full = (attrs.reserved != 0);
	else
	{
		const GuRect& pos = elem.GetPosition();
		full = (tr.left == pos.left && tr.top == pos.top
			&& tr.right == pos.right && tr.bottom == pos.bottom);
	}
	elem.SetTextFullElement(full);
}

// Записать один элемент в формате v3+ (это же тело пишет актуальная v5).
// Формат: GuipElementRecord, GuipElementAttrsV3, затем 5 UTF-8 строк.
// Возвращает FALSE при ошибке записи строки.
static BOOL WriteElementV3(CFile& file, const GuElement& elem, const GuElementDesignData& design)
{
	// 1) Геометрия элемента.
	const GuRect& rc = elem.GetPosition();
	GuipElementRecord rec;
	rec.left = rc.left;
	rec.top = rc.top;
	rec.right = rc.right;
	rec.bottom = rc.bottom;
	file.Write(&rec, sizeof(rec));

	// 2) Цвета, шрифт, выравнивание, id и флаг «Весь элемент».
	GuipElementAttrsV3 attrs;
	FillAttrsFromElement(elem, attrs);
	file.Write(&attrs, sizeof(attrs));

	// 2b) v6: группа «Дизайн» (предпросмотр и фиксация).
	GuipElementDesignV6 designV6;
	memset(&designV6, 0, sizeof(designV6));
	designV6.previewState = (UINT8)design.previewState;
	if (design.locked != 0)
		designV6.flags |= kGuipDesignFlagLocked;
	file.Write(&designV6, sizeof(designV6));

	// 2c) v7: имя элемента (UTF-8).
	if (!WriteUtf8String(file, elem.GetElementName()))
		return FALSE;

	// 2d) v10: граница и форма (btnbordercolor_*, corner_radius, border_width).
	GuipElementBorderV10 border;
	border.bordercolor_en = elem.GetBorderColorEn();
	border.bordercolor_press = elem.GetBorderColorPress();
	border.bordercolor_dis = elem.GetBorderColorDis();
	border.bordercolor_act = elem.GetBorderColorAct();
	border.corner_radius = elem.GetCornerRadius();
	border.border_width = elem.GetBorderWidth();
	file.Write(&border, sizeof(border));

	// 2e) v11: funcs.* и имена кастомных обработчиков.
	GuipElementFuncsV11 funcs;
	funcs.call_paint = (UINT8)elem.GetCallPaint();
	funcs.call_process = (UINT8)elem.GetCallProcess();
	funcs.call_press = (UINT8)elem.GetCallPress();
	funcs.call_longpress = (UINT8)elem.GetCallLongpress();
	file.Write(&funcs, sizeof(funcs));
	if (!WriteUtf8String(file, elem.GetCustomCallPaintName()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetCustomCallProcessName()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetCustomCallPressName()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetCustomCallLongpressName()))
		return FALSE;

	// 2f) v12: childscreen — имя экрана проекта (UTF-8, пусто → NULL).
	if (!WriteUtf8String(file, elem.GetChildScreenName()))
		return FALSE;

	// 3) Строки: текст и BMP-фоны по состояниям (порядок важен при чтении).
	if (!WriteUtf8String(file, elem.GetTextUtf8()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetBgImageEn()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetBgImagePress()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetBgImageDis()))
		return FALSE;
	if (!WriteUtf8String(file, elem.GetBgImageAct()))
		return FALSE;
	return TRUE;
}

// Прочитать один элемент. formatVersion определяет, есть ли атрибуты (v3+)
// и как трактовать флаг «Весь элемент».
// Возвращает FALSE при нехватке данных или ошибке чтения.
static BOOL ReadElementBody(CFile& file, UINT formatVersion, GuElement& elem, GuElementDesignData& design)
{
	// 1) Геометрия элемента.
	GuipElementRecord rec;
	if (file.Read(&rec, sizeof(rec)) != sizeof(rec))
		return FALSE;
	GuRect rc(rec.left, rec.top, rec.right, rec.bottom);
	GuRectNormalize(rc);
	elem.SetPosition(rc);

	// v1/v2: атрибутов нет — область текста занимала весь элемент.
	if (formatVersion < 3)
	{
		elem.SetTextPositionAbs(rc);
		elem.SetTextFullElement(TRUE);
		design.previewState = GuVisualState_En;
		design.locked = 0;
		return TRUE;
	}

	// 2) Атрибуты (цвета, шрифт, координаты текста, id).
	GuipElementAttrsV3 attrs;
	if (file.Read(&attrs, sizeof(attrs)) != sizeof(attrs))
		return FALSE;
	ApplyAttrsToElement(attrs, elem, formatVersion);

	// 2b) v6+: поля группы «Дизайн»; в v5 и ниже — значения по умолчанию.
	if (formatVersion >= 6)
	{
		GuipElementDesignV6 designV6;
		if (file.Read(&designV6, sizeof(designV6)) != sizeof(designV6))
			return FALSE;
		if (designV6.previewState < GuVisualState_Count)
			design.previewState = (GuVisualState)designV6.previewState;
		else
			design.previewState = GuVisualState_En;
		design.locked = (designV6.flags & kGuipDesignFlagLocked) != 0 ? 1 : 0;
	}
	else
	{
		design.previewState = GuVisualState_En;
		design.locked = 0;
	}

	// 2c) v7+: имя элемента; в v6 и ниже задаётся при загрузке (element_N).
	if (formatVersion >= 7)
	{
		CString elemName;
		if (!ReadUtf8String(file, elemName))
			return FALSE;
		elem.SetElementName(elemName);
	}

	// 2d) v9+: цвета рамки; v10+ — ещё corner_radius и border_width.
	if (formatVersion >= 10)
	{
		GuipElementBorderV10 border;
		if (file.Read(&border, sizeof(border)) != sizeof(border))
			return FALSE;
		elem.SetBorderColorEn(border.bordercolor_en);
		elem.SetBorderColorPress(border.bordercolor_press);
		elem.SetBorderColorDis(border.bordercolor_dis);
		elem.SetBorderColorAct(border.bordercolor_act);
		elem.SetCornerRadius(border.corner_radius);
		elem.SetBorderWidth(border.border_width);
	}
	else if (formatVersion >= 9)
	{
		GuipElementBorderV9 border;
		if (file.Read(&border, sizeof(border)) != sizeof(border))
			return FALSE;
		elem.SetBorderColorEn(border.bordercolor_en);
		elem.SetBorderColorPress(border.bordercolor_press);
		elem.SetBorderColorDis(border.bordercolor_dis);
		elem.SetBorderColorAct(border.bordercolor_act);
	}

	// 2e) v11+: funcs.*; в v10 и ниже — дефолты конструктора GuElement.
	if (formatVersion >= 11)
	{
		GuipElementFuncsV11 funcs;
		if (file.Read(&funcs, sizeof(funcs)) != sizeof(funcs))
			return FALSE;
		if (funcs.call_paint < GuElementFunc_Count)
			elem.SetCallPaint((GuElementFuncKind)funcs.call_paint);
		if (funcs.call_process < GuElementFunc_Count)
			elem.SetCallProcess((GuElementFuncKind)funcs.call_process);
		if (funcs.call_press < GuElementFunc_Count)
			elem.SetCallPress((GuElementFuncKind)funcs.call_press);
		if (funcs.call_longpress < GuElementFunc_Count)
			elem.SetCallLongpress((GuElementFuncKind)funcs.call_longpress);
		CString namePaint, nameProcess, namePress, nameLong;
		if (!ReadUtf8String(file, namePaint))
			return FALSE;
		if (!ReadUtf8String(file, nameProcess))
			return FALSE;
		if (!ReadUtf8String(file, namePress))
			return FALSE;
		if (!ReadUtf8String(file, nameLong))
			return FALSE;
		elem.SetCustomCallPaintName(namePaint);
		elem.SetCustomCallProcessName(nameProcess);
		elem.SetCustomCallPressName(namePress);
		elem.SetCustomCallLongpressName(nameLong);
	}

	// 2f) v12+: childscreen; в v11 и ниже — пусто (NULL).
	if (formatVersion >= 12)
	{
		CString childScreen;
		if (!ReadUtf8String(file, childScreen))
			return FALSE;
		elem.SetChildScreenName(childScreen);
	}

	// 3) Строки в том же порядке, в каком их пишет WriteElementV3.
	CString text;
	CString bgEn, bgPress, bgDis, bgAct;
	if (!ReadUtf8String(file, text))
		return FALSE;
	if (!ReadUtf8String(file, bgEn))
		return FALSE;
	if (!ReadUtf8String(file, bgPress))
		return FALSE;
	if (!ReadUtf8String(file, bgDis))
		return FALSE;
	if (!ReadUtf8String(file, bgAct))
		return FALSE;
	elem.SetTextUtf8(text);
	elem.SetBgImageEn(bgEn);
	elem.SetBgImagePress(bgPress);
	elem.SetBgImageDis(bgDis);
	elem.SetBgImageAct(bgAct);

	if (formatVersion < 9)
		elem.SyncBorderColorsFromBack();
	if (formatVersion < 10)
	{
		elem.SetCornerRadius(3);
		elem.SetBorderWidth(1);
	}

	return TRUE;
}

// Записать строку в UTF-8 с префиксом длины (UINT16, байт).
// Пустая строка пишется как один UINT16 = 0.
// Возвращает FALSE, если строка длиннее 65535 байт или конвертация не удалась.
static BOOL WriteUtf8String(CFile& file, const CString& text)
{
	const int wideLen = text.GetLength();
	if (wideLen == 0)
	{
		const UINT16 zero = 0;
		file.Write(&zero, sizeof(zero));
		return TRUE;
	}
	// Сначала узнаём длину в байтах UTF-8, затем конвертируем в буфер.
	const int byteLen = WideCharToMultiByte(CP_UTF8, 0, (LPCWSTR)(LPCTSTR)text, wideLen, NULL, 0, NULL, NULL);
	if (byteLen <= 0)
		return FALSE;
	if (byteLen > 0xFFFF)
		return FALSE;	// длина поля — UINT16
	const UINT16 lenField = (UINT16)byteLen;
	file.Write(&lenField, sizeof(lenField));
	CArray<char, char> utf8;
	utf8.SetSize(byteLen);
	const int written = WideCharToMultiByte(CP_UTF8, 0, (LPCWSTR)(LPCTSTR)text, wideLen, utf8.GetData(), byteLen, NULL, NULL);
	if (written != byteLen)
		return FALSE;
	file.Write(utf8.GetData(), byteLen);
	return TRUE;
}

// Прочитать UTF-8 строку с префиксом длины (UINT16, байт) в CString.
// Возвращает FALSE при нехватке данных или некорректном UTF-8.
static BOOL ReadUtf8String(CFile& file, CString& outText)
{
	UINT16 byteLen = 0;
	if (file.Read(&byteLen, sizeof(byteLen)) != sizeof(byteLen))
		return FALSE;
	if (byteLen == 0)
	{
		outText.Empty();
		return TRUE;
	}
	CArray<char, char> utf8;
	utf8.SetSize(byteLen);
	if (file.Read(utf8.GetData(), byteLen) != byteLen)
		return FALSE;
	// Двухпроходная конвертация UTF-8 → UTF-16.
	const int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8.GetData(), byteLen, NULL, 0);
	if (wideLen <= 0)
		return FALSE;
	CArray<WCHAR, WCHAR> wide;
	wide.SetSize(wideLen);
	MultiByteToWideChar(CP_UTF8, 0, utf8.GetData(), byteLen, wide.GetData(), wideLen);
	outText = CString(wide.GetData(), wideLen);
	return TRUE;
}

// Сохранить проект в файл .guip (версия kGuipFormatVersion = 5).
// Возвращает TRUE, если файл записан полностью.
BOOL GuipSaveFile(const GuProject& project, LPCTSTR path)
{
	// 1) Заголовок: сигнатура, версия, размер дисплея, число экранов.
	GuipFileHeader header;
	memset(&header, 0, sizeof(header));
	header.magic[0] = 'G';
	header.magic[1] = 'U';
	header.magic[2] = 'I';
	header.magic[3] = 'P';
	header.formatVersion = (UINT16)kGuipFormatVersion;
	header.displayWidth = (UINT16)project.GetDisplayWidth();
	header.displayHeight = (UINT16)project.GetDisplayHeight();
	header.screenCount = (UINT32)project.GetScreenCount();
	header.assetCount = 0;
	header.directoryOffset = (header.screenCount > 0) ? (UINT32)kGuipHeaderSize : 0;

	CFile file;
	if (!file.Open(path, CFile::modeCreate | CFile::modeWrite | CFile::shareExclusive))
		return FALSE;

	file.Write(&header, sizeof(header));

	// 2) Тело: активный экран, настройки сетки, затем экраны с элементами.
	if (header.screenCount > 0)
	{
		const UINT32 activeIndex = (UINT32)project.GetActiveScreenIndex();
		file.Write(&activeIndex, sizeof(activeIndex));

		// Настройки редактора: шаг сетки и флаги (в файл как UINT16 0/1).
		const UINT16 gridSize = (UINT16)project.GetGridSize();
		const UINT16 gridSnap = project.IsGridSnapEnabled() ? 1 : 0;
		const UINT16 gridVisible = project.IsGridVisible() ? 1 : 0;
		file.Write(&gridSize, sizeof(gridSize));
		file.Write(&gridSnap, sizeof(gridSnap));
		file.Write(&gridVisible, sizeof(gridVisible));

		if (!WriteProjectConfigV14(file, project.GetTguiConfig()))
			return FALSE;

		if (!WriteUtf8String(file, project.GetFontsCatalogPath()))
			return FALSE;

		for (UINT32 s = 0; s < header.screenCount; ++s)
		{
			const GuScreen* scr = project.GetScreen(s);
			if (scr == NULL)
				return FALSE;
			// Имя экрана (UTF-8) и количество элементов.
			if (!WriteUtf8String(file, scr->GetName()))
				return FALSE;
			if (!WriteScreenBlock(file, *scr))
				return FALSE;

			const UINT32 elemCount = (UINT32)scr->GetElementCount();
			file.Write(&elemCount, sizeof(elemCount));
			for (UINT32 e = 0; e < elemCount; ++e)
			{
				const GuElement* elem = scr->GetElement(e);
				if (elem == NULL)
					return FALSE;
				if (!WriteElementV3(file, *elem, scr->GetElementDesignData(e)))
					return FALSE;
			}
		}
	}

	file.Close();
	return TRUE;
}

// Загрузить проект из файла .guip. Понимает v1..v15.
// Возвращает TRUE при успехе; при любой ошибке — FALSE (проект может быть частично изменён).
BOOL GuipLoadFile(GuProject& project, LPCTSTR path)
{
	CFile file;
	if (!file.Open(path, CFile::modeRead | CFile::shareDenyWrite))
		return FALSE;

	// Проверяем, что файл хотя бы не короче заголовка.
	ULONGLONG length = file.GetLength();
	if (length < kGuipHeaderSize)
		return FALSE;

	GuipFileHeader header;
	if (file.Read(&header, sizeof(header)) != sizeof(header))
		return FALSE;

	// Сигнатура и поддерживаемая версия формата.
	if (!GuipHeaderIsValid(header))
		return FALSE;

	if (!project.SetDisplaySize(header.displayWidth, header.displayHeight))
		return FALSE;

	// Файл без тела (v1, только параметры дисплея): один пустой экран.
	if (header.screenCount == 0 || header.directoryOffset == 0)
	{
		std::vector<GuScreen> empty;
		empty.push_back(GuScreen());
		project.AssignScreens(empty, 0);
		project.SetEditorSettings(GuProject::kDefaultGridSize, TRUE);
		file.Close();
		return TRUE;
	}

	// Тело поддерживается только сразу за заголовком (без каталога ресурсов).
	if (header.directoryOffset != (UINT32)kGuipHeaderSize)
	{
		file.Close();
		return FALSE;
	}

	if (length < kGuipHeaderSize + sizeof(UINT32))
		return FALSE;

	// 1) Индекс активного экрана.
	UINT32 activeIndex = 0;
	if (file.Read(&activeIndex, sizeof(activeIndex)) != sizeof(activeIndex))
		return FALSE;

	// 2) Настройки сетки: v2+ — шаг и привязка, v4+ — ещё и показ сетки.
	UINT gridSize = GuProject::kDefaultGridSize;
	BOOL gridSnap = TRUE;
	BOOL gridVisible = TRUE;
	if (header.formatVersion >= 2)
	{
		UINT16 gridSizeField = 0;
		UINT16 gridSnapField = 0;
		if (file.Read(&gridSizeField, sizeof(gridSizeField)) != sizeof(gridSizeField))
			return FALSE;
		if (file.Read(&gridSnapField, sizeof(gridSnapField)) != sizeof(gridSnapField))
			return FALSE;
		gridSize = gridSizeField;
		gridSnap = (gridSnapField != 0);
	}
	if (header.formatVersion >= 4)
	{
		UINT16 gridVisibleField = 0;
		if (file.Read(&gridVisibleField, sizeof(gridVisibleField)) != sizeof(gridVisibleField))
			return FALSE;
		gridVisible = (gridVisibleField != 0);
	}
	project.SetEditorSettings(gridSize, gridSnap, gridVisible);

	if (header.formatVersion >= 14)
	{
		if (!ReadProjectConfigV14(file, project.GetTguiConfig()))
			return FALSE;
	}
	else
		project.GetTguiConfig().ApplyFirmwareDefaults();

	if (header.formatVersion >= 16)
	{
		CString fontsCatalogPath;
		if (!ReadUtf8String(file, fontsCatalogPath))
			return FALSE;
		project.SetFontsCatalogStoragePath(fontsCatalogPath);
	}
	else
		project.SetFontsCatalogStoragePath(CString());

	// 3) Экраны: имя, количество элементов, сами элементы.
	std::vector<GuScreen> screens;
	screens.reserve(header.screenCount);

	for (UINT32 s = 0; s < header.screenCount; ++s)
	{
		GuScreen scr;
		CString name;
		if (!ReadUtf8String(file, name))
			return FALSE;
		scr.SetName(name);
		if (!ReadScreenBody(file, header.formatVersion, scr))
			return FALSE;

		UINT32 elemCount = 0;
		if (file.Read(&elemCount, sizeof(elemCount)) != sizeof(elemCount))
			return FALSE;

		for (UINT32 e = 0; e < elemCount; ++e)
		{
			const size_t idx = scr.AddElement();
			GuElement* elem = scr.GetElement(idx);
			if (elem == NULL)
				return FALSE;
			if (!ReadElementBody(file, header.formatVersion, *elem, scr.GetElementDesignData(idx)))
				return FALSE;
			if (header.formatVersion < 7 || elem->GetElementName().IsEmpty())
				elem->SetElementName(scr.AllocateDefaultElementName());
			else
				elem->SetElementName(scr.MakeUniqueElementName(elem->GetElementName(), idx));
		}
		screens.push_back(scr);
	}

	// 4) Применить прочитанные экраны (внутри проверится активный индекс).
	project.AssignScreens(screens, (size_t)activeIndex);
	file.Close();
	return TRUE;
}
