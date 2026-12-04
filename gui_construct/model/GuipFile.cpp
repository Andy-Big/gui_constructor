#include "stdafx.h"
#include "GuipFile.h"
#include "GuipFormat.h"
#include "GuProject.h"
#include "GuElement.h"
#include "GuTypes.h"
#include <vector>

static BOOL WriteUtf8String(CFile& file, const CString& text);
static BOOL ReadUtf8String(CFile& file, CString& outText);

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
	const GuRect& tr = elem.GetTextPosition();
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
}

static void ApplyAttrsToElement(const GuipElementAttrsV3& attrs, GuElement& elem)
{
	elem.SetTextColorEn(attrs.textcolor_en);
	elem.SetTextColorPress(attrs.textcolor_press);
	elem.SetTextColorDis(attrs.textcolor_dis);
	elem.SetTextColorAct(attrs.textcolor_act);
	elem.SetBackColorEn(attrs.backcolor_en);
	elem.SetBackColorPress(attrs.backcolor_press);
	elem.SetBackColorDis(attrs.backcolor_dis);
	elem.SetBackColorAct(attrs.backcolor_act);
	GuRect tr(attrs.text_left, attrs.text_top, attrs.text_right, attrs.text_bottom);
	GuRectNormalize(tr);
	elem.SetTextPosition(tr);
	elem.SetFont((GuFont)attrs.font);
	elem.SetBgPaint((GuBgPaint)attrs.bgpaint);
	elem.SetTextAlignH((GuTextAlignH)attrs.align_h);
	elem.SetTextAlignV((GuTextAlignV)attrs.align_v);
	elem.SetGroupId(attrs.group_id);
	elem.SetButtonId(attrs.button_id);
}

static BOOL WriteElementV3(CFile& file, const GuElement& elem)
{
	const GuRect& rc = elem.GetPosition();
	GuipElementRecord rec;
	rec.left = rc.left;
	rec.top = rc.top;
	rec.right = rc.right;
	rec.bottom = rc.bottom;
	file.Write(&rec, sizeof(rec));

	GuipElementAttrsV3 attrs;
	FillAttrsFromElement(elem, attrs);
	file.Write(&attrs, sizeof(attrs));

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

static BOOL ReadElementBody(CFile& file, UINT formatVersion, GuElement& elem)
{
	GuipElementRecord rec;
	if (file.Read(&rec, sizeof(rec)) != sizeof(rec))
		return FALSE;
	GuRect rc(rec.left, rec.top, rec.right, rec.bottom);
	GuRectNormalize(rc);
	elem.SetPosition(rc);

	if (formatVersion < 3)
	{
		elem.SetTextPosition(rc);
		return TRUE;
	}

	GuipElementAttrsV3 attrs;
	if (file.Read(&attrs, sizeof(attrs)) != sizeof(attrs))
		return FALSE;
	ApplyAttrsToElement(attrs, elem);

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
	return TRUE;
}

static BOOL WriteUtf8String(CFile& file, const CString& text)
{
	const int wideLen = text.GetLength();
	if (wideLen == 0)
	{
		const UINT16 zero = 0;
		file.Write(&zero, sizeof(zero));
		return TRUE;
	}
	const int byteLen = WideCharToMultiByte(CP_UTF8, 0, (LPCWSTR)(LPCTSTR)text, wideLen, NULL, 0, NULL, NULL);
	if (byteLen <= 0)
		return FALSE;
	if (byteLen > 0xFFFF)
		return FALSE;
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
	const int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8.GetData(), byteLen, NULL, 0);
	if (wideLen <= 0)
		return FALSE;
	CArray<WCHAR, WCHAR> wide;
	wide.SetSize(wideLen);
	MultiByteToWideChar(CP_UTF8, 0, utf8.GetData(), byteLen, wide.GetData(), wideLen);
	outText = CString(wide.GetData(), wideLen);
	return TRUE;
}

BOOL GuipSaveFile(const GuProject& project, LPCTSTR path)
{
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

	if (header.screenCount > 0)
	{
		const UINT32 activeIndex = (UINT32)project.GetActiveScreenIndex();
		file.Write(&activeIndex, sizeof(activeIndex));

		const UINT16 gridSize = (UINT16)project.GetGridSize();
		const UINT16 gridSnap = project.IsGridSnapEnabled() ? 1 : 0;
		const UINT16 gridVisible = project.IsGridVisible() ? 1 : 0;
		file.Write(&gridSize, sizeof(gridSize));
		file.Write(&gridSnap, sizeof(gridSnap));
		file.Write(&gridVisible, sizeof(gridVisible));

		for (UINT32 s = 0; s < header.screenCount; ++s)
		{
			const GuScreen* scr = project.GetScreen(s);
			if (scr == NULL)
				return FALSE;
			if (!WriteUtf8String(file, scr->GetName()))
				return FALSE;

			const UINT32 elemCount = (UINT32)scr->GetElementCount();
			file.Write(&elemCount, sizeof(elemCount));
			for (UINT32 e = 0; e < elemCount; ++e)
			{
				const GuElement* elem = scr->GetElement(e);
				if (elem == NULL)
					return FALSE;
				if (!WriteElementV3(file, *elem))
					return FALSE;
			}
		}
	}

	file.Close();
	return TRUE;
}

BOOL GuipLoadFile(GuProject& project, LPCTSTR path)
{
	CFile file;
	if (!file.Open(path, CFile::modeRead | CFile::shareDenyWrite))
		return FALSE;

	ULONGLONG length = file.GetLength();
	if (length < kGuipHeaderSize)
		return FALSE;

	GuipFileHeader header;
	if (file.Read(&header, sizeof(header)) != sizeof(header))
		return FALSE;

	if (!GuipHeaderIsValid(header))
		return FALSE;

	if (!project.SetDisplaySize(header.displayWidth, header.displayHeight))
		return FALSE;

	if (header.screenCount == 0 || header.directoryOffset == 0)
	{
		std::vector<GuScreen> empty;
		empty.push_back(GuScreen());
		project.AssignScreens(empty, 0);
		project.SetEditorSettings(GuProject::kDefaultGridSize, TRUE);
		file.Close();
		return TRUE;
	}

	if (header.directoryOffset != (UINT32)kGuipHeaderSize)
	{
		file.Close();
		return FALSE;
	}

	if (length < kGuipHeaderSize + sizeof(UINT32))
		return FALSE;

	UINT32 activeIndex = 0;
	if (file.Read(&activeIndex, sizeof(activeIndex)) != sizeof(activeIndex))
		return FALSE;

	UINT gridSize = GuProject::kDefaultGridSize;
	BOOL gridSnap = TRUE;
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
	project.SetEditorSettings(gridSize, gridSnap);

	std::vector<GuScreen> screens;
	screens.reserve(header.screenCount);

	for (UINT32 s = 0; s < header.screenCount; ++s)
	{
		GuScreen scr;
		CString name;
		if (!ReadUtf8String(file, name))
			return FALSE;
		scr.SetName(name);

		UINT32 elemCount = 0;
		if (file.Read(&elemCount, sizeof(elemCount)) != sizeof(elemCount))
			return FALSE;

		for (UINT32 e = 0; e < elemCount; ++e)
		{
			const size_t idx = scr.AddElement();
			GuElement* elem = scr.GetElement(idx);
			if (elem == NULL)
				return FALSE;
			if (!ReadElementBody(file, header.formatVersion, *elem))
				return FALSE;
		}
		screens.push_back(scr);
	}

	project.AssignScreens(screens, (size_t)activeIndex);
	file.Close();
	return TRUE;
}