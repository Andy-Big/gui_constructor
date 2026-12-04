#pragma once

#include "GuTypes.h"

// Элемент экрана (поля TG_BUTTON — E4+).
class GuElement
{
public:
	GuElement();

	const GuRect& GetPosition() const { return m_position; }
	GuRect& GetPosition() { return m_position; }
	void SetPosition(const GuRect& rc);

	const GuRect& GetTextPosition() const { return m_textPosition; }
	void SetTextPosition(const GuRect& rc);

	const CString& GetTextUtf8() const { return m_textUtf8; }
	void SetTextUtf8(const CString& text);

	GuFont GetFont() const { return m_font; }
	void SetFont(GuFont font);

	GuBgPaint GetBgPaint() const { return m_bgPaint; }
	void SetBgPaint(GuBgPaint mode);

	GuTextAlignH GetTextAlignH() const { return m_alignH; }
	void SetTextAlignH(GuTextAlignH align);
	GuTextAlignV GetTextAlignV() const { return m_alignV; }
	void SetTextAlignV(GuTextAlignV align);

	UINT8 GetButtonId() const { return m_buttonId; }
	void SetButtonId(UINT8 id);
	INT8 GetGroupId() const { return m_groupId; }
	void SetGroupId(INT8 id);

	UINT16 GetTextColorEn() const { return m_textColorEn; }
	UINT16 GetTextColorPress() const { return m_textColorPress; }
	UINT16 GetTextColorDis() const { return m_textColorDis; }
	UINT16 GetTextColorAct() const { return m_textColorAct; }
	void SetTextColorEn(UINT16 c) { m_textColorEn = c; }
	void SetTextColorPress(UINT16 c) { m_textColorPress = c; }
	void SetTextColorDis(UINT16 c) { m_textColorDis = c; }
	void SetTextColorAct(UINT16 c) { m_textColorAct = c; }

	UINT16 GetBackColorEn() const { return m_backColorEn; }
	UINT16 GetBackColorPress() const { return m_backColorPress; }
	UINT16 GetBackColorDis() const { return m_backColorDis; }
	UINT16 GetBackColorAct() const { return m_backColorAct; }
	void SetBackColorEn(UINT16 c) { m_backColorEn = c; }
	void SetBackColorPress(UINT16 c) { m_backColorPress = c; }
	void SetBackColorDis(UINT16 c) { m_backColorDis = c; }
	void SetBackColorAct(UINT16 c) { m_backColorAct = c; }

	const CString& GetBgImageEn() const { return m_bgImageEn; }
	const CString& GetBgImagePress() const { return m_bgImagePress; }
	const CString& GetBgImageDis() const { return m_bgImageDis; }
	const CString& GetBgImageAct() const { return m_bgImageAct; }
	void SetBgImageEn(const CString& path) { m_bgImageEn = path; }
	void SetBgImagePress(const CString& path) { m_bgImagePress = path; }
	void SetBgImageDis(const CString& path) { m_bgImageDis = path; }
	void SetBgImageAct(const CString& path) { m_bgImageAct = path; }

	// После задания position: textposition = position, дефолты tgui.
	void SyncAfterNewPlacement();

private:
	void ApplyDefaultStyle();

	GuRect  m_position;
	GuRect  m_textPosition;
	CString m_textUtf8;

	GuFont m_font;
	GuBgPaint m_bgPaint;
	GuTextAlignH m_alignH;
	GuTextAlignV m_alignV;

	UINT8 m_buttonId;
	INT8  m_groupId;

	UINT16 m_textColorEn;
	UINT16 m_textColorPress;
	UINT16 m_textColorDis;
	UINT16 m_textColorAct;
	UINT16 m_backColorEn;
	UINT16 m_backColorPress;
	UINT16 m_backColorDis;
	UINT16 m_backColorAct;

	CString m_bgImageEn;
	CString m_bgImagePress;
	CString m_bgImageDis;
	CString m_bgImageAct;
};