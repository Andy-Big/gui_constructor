// GuipFile.cpp : сериализация проекта в бинарный .guip и обратно.
//
// Порядок байт фиксирован (см. GuipFormat.h): заголовок, затем тело с экранами
// и элементами. Чтение поддерживает все версии от v1 до kGuipFormatVersion,
// запись — только актуальную (kGuipFormatVersion).

#include "stdafx.h"
#include "GuipFile.h"
#include "GuipFormat.h"
#include "GuProject.h"
#include "GuElement.h"
#include "GuScreen.h"
#include "GuTguiConfig.h"
#include "GuTypes.h"
#include "GuIdentifier.h"
#include <vector>

// Объявления хелперов работы со строками (определены ниже).
static BOOL ReadUtf8String(CFile& file, CString& outText);

// Раскладка записи примитива v18 должна совпадать с объявленной длиной: иначе
// файл, записанный одной версией компилятора, не прочитается другой без ошибки.
static_assert(sizeof(GuipPrimitiveRecordV18) == kGuipPrimitiveRecordSize,
	"GuipPrimitiveRecordV18 must be 20 bytes");
// v20 добавляет 4 поля текста; строка идёт отдельно, поэтому размер структуры
// фиксирован и тоже проверяется на этапе компиляции.
static_assert(sizeof(GuipPrimitiveRecordV20) == kGuipPrimitiveRecordSizeV20,
	"GuipPrimitiveRecordV20 must be 24 bytes");
// v21 добавляет UINT16 imageIndex (индекс таблицы IMAGE для примитива-картинки).
static_assert(sizeof(GuipPrimitiveRecordV21) == kGuipPrimitiveRecordSizeV21,
	"GuipPrimitiveRecordV21 must be 26 bytes");

// Длина строки в байтах UTF-8 без завершающего нуля.
// Возвращает -1, если строку нельзя представить в UTF-8 (битая UTF-16 в CString).
// Нужна и записи файла (предел поля длины UINT16), и панели свойств для раннего отказа.
int GuipUtf8ByteLength(const CString& text)
{
	const int wideLen = text.GetLength();
	if (wideLen == 0)
		return 0;
	const int byteLen = WideCharToMultiByte(
		CP_UTF8, 0, (LPCWSTR)(LPCTSTR)text, wideLen, NULL, 0, NULL, NULL);
	return (byteLen > 0) ? byteLen : -1;
}

// Буферизованный образ файла .guip: все поля копятся в памяти (std::vector<BYTE>),
// а на диск образ уходит ОДНИМ Write (перф. 2.6: не тысячи WriteFile на проект).
//
// Побочная выгода: ошибки подготовки данных (например, строка длиннее 65535 байт)
// обнаруживаются ДО того, как существующий .guip будет тронут на диске — это часть
// атомарного сохранения (fixes.md P0.2).
class GuipImageBuilder
{
public:
	// Добавить блок байт в конец образа (data — начало блока, size — его длина в байтах).
	void PutBytes(const void* data, size_t size)
	{
		if (size == 0)
			return;
		const size_t oldSize = m_bytes.size();
		m_bytes.resize(oldSize + size);
		memcpy(&m_bytes[oldSize], data, size);
	}

	// Добавить POD-значение (заголовок, структура, счётчик UINT32) в конец образа.
	template <typename T>
	void Put(const T& value)
	{
		PutBytes(&value, sizeof(T));
	}

	// Записать UTF-8 строку с префиксом длины (UINT16, байт); пустая — один UINT16 = 0.
	// Возвращает FALSE, если конвертация не удалась или строка не влезает в UINT16.
	BOOL PutUtf8(const CString& text);

	// Забрать образ буфера наружу без копирования (буфер после вызова пуст).
	void MoveTo(std::vector<BYTE>& out) { out.swap(m_bytes); }

private:
	std::vector<BYTE> m_bytes;	// накопленный образ файла (заголовок + тело)
};

// Записать UTF-8 строку в образ с префиксом длины (UINT16, байт).
// Короткие строки конвертируются в стековый буфер, длинные — во временный std::vector
// (перф. 2.6: раньше на каждую строку было две аллокации CArray).
BOOL GuipImageBuilder::PutUtf8(const CString& text)
{
	const int wideLen = text.GetLength();
	if (wideLen == 0)
	{
		const UINT16 zero = 0;
		Put(zero);
		return TRUE;
	}

	// Сначала узнаём длину в байтах UTF-8: она нужна и для поля длины, и для буфера.
	const int byteLen = WideCharToMultiByte(
		CP_UTF8, 0, (LPCWSTR)(LPCTSTR)text, wideLen, NULL, 0, NULL, NULL);
	if (byteLen <= 0)
		return FALSE;
	if (byteLen > kGuipMaxUtf8StringBytes)
		return FALSE;	// длина поля — UINT16, такая строка в формат не влезает

	const UINT16 lenField = (UINT16)byteLen;
	Put(lenField);

	// Подписи кнопок и имена короткие — обычно хватает стекового буфера.
	static const size_t kStackChars = 256;
	char stackBuf[kStackChars];
	std::vector<char> heapBuf;
	char* dest = stackBuf;
	if ((size_t)byteLen > kStackChars)
	{
		heapBuf.resize((size_t)byteLen);
		dest = &heapBuf[0];
	}

	const int written = WideCharToMultiByte(
		CP_UTF8, 0, (LPCWSTR)(LPCTSTR)text, wideLen, dest, byteLen, NULL, NULL);
	if (written != byteLen)
		return FALSE;
	PutBytes(dest, (size_t)byteLen);
	return TRUE;
}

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

static void PutProjectConfigV14(GuipImageBuilder& buf, const GuTguiConfig& cfg)
{
	GuipProjectConfigV14 blob;
	FillGuipConfigFromModel(cfg, blob);
	buf.Put(blob);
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
// Возвращает FALSE, если какая-то строка не влезает в UINT16-длину.
static BOOL PutScreenBlock(GuipImageBuilder& buf, const GuScreen& scr)
{
	GuipScreenAttrsV8 attrs;
	memset(&attrs, 0, sizeof(attrs));
	attrs.backcolor = scr.GetBackColor();
	attrs.textcolor = scr.GetTextColor();
	attrs.font = (UINT8)scr.GetFont();
	buf.Put(attrs);
	// v17: фон экрана — индекс таблицы IMAGE (раньше здесь была UTF-8 строка пути).
	const UINT16 bgImage = scr.GetBgImageIndex();
	buf.Put(bgImage);

	GuipScreenFuncsV13 funcs;
	memset(&funcs, 0, sizeof(funcs));
	funcs.call_paint = (UINT8)scr.GetCallPaintKind();
	funcs.call_process = (UINT8)scr.GetCallProcessKind();
	buf.Put(funcs);
	if (!buf.PutUtf8(scr.GetCustomCallPaintName()))
		return FALSE;
	if (!buf.PutUtf8(scr.GetCustomCallProcessName()))
		return FALSE;
	if (!buf.PutUtf8(scr.GetPrevScreenName()))
		return FALSE;
	// v17: подложка — индекс таблицы UNDERLAY (раньше — UTF-8 путь файла).
	const UINT16 underlay = scr.GetDesignUnderlayIndex();
	buf.Put(underlay);
	GuipScreenDesignV15 design;
	memset(&design, 0, sizeof(design));
	design.underlay_transparency = (UINT8)scr.GetDesignUnderlayTransparency();
	design.underlay_disabled = scr.IsDesignUnderlayDisabled() ? 1 : 0;
	buf.Put(design);

	// v18: примитивы фона экрана. Порядок в векторе = порядок перекрытия;
	// блок идёт сразу после «Дизайна» и не сдвигает поля предыдущих версий.
	// Счётчик — UINT16: экрана с 65536 примитивами не бывает по смыслу формата.
	const size_t primCount = scr.GetPrimitiveCount();
	if (primCount > 0xFFFF)
		return FALSE;
	const UINT16 primCountField = (UINT16)primCount;
	buf.Put(primCountField);
	for (size_t p = 0; p < primCount; ++p)
	{
		const GuPrimitive* prim = scr.GetPrimitive(p);
		if (prim == NULL)
			return FALSE;
		// v21: запись v20 + индекс IMAGE; строка текста по-прежнему пишется сразу
		// за структурой и для фигур/изображений пустая, поэтому следующая запись
		// всегда на известном месте.
		GuipPrimitiveRecordV21 rec;
		memset(&rec, 0, sizeof(rec));
		rec.kind = prim->kind;
		rec.style = prim->style;
		rec.flags = prim->flags;
		rec.borderWidth = prim->borderWidth;
		rec.radius = prim->radius;
		rec.colorFill = prim->colorFill;
		rec.colorBorder = prim->colorBorder;
		rec.x1 = prim->x1;
		rec.y1 = prim->y1;
		rec.x2 = prim->x2;
		rec.y2 = prim->y2;
		rec.font = (UINT8)prim->font;
		rec.alignH = (UINT8)prim->alignH;
		rec.alignV = (UINT8)prim->alignV;
		rec.imageIndex = (prim->kind == GuPrim_Image) ? prim->imageIndex : kGuImageNone;
		buf.Put(rec);
		// Предел длины (UINT16) проверяет GuipValidateProjectStrings до записи;
		// здесь FALSE означает, что строку нельзя представить в UTF-8.
		if (!buf.PutUtf8(prim->text))
			return FALSE;
	}
	return TRUE;
}

// Прочитать атрибуты экрана v8; для версий < 8 оставить дефолты конструктора GuScreen.
// legacyDropped — сюда добавляются ссылки на внешние файлы, потерянные при чтении
// файла версии ниже v17 (у таких файлов в модели хранились строки путей, а не индексы).
// displayWidth/displayHeight — размер дисплея проекта: по нему проверяются и
// прижимаются примитивы фона v18 (инварианты plan.md §7.5.4).
static BOOL ReadScreenBody(CFile& file, UINT formatVersion, GuScreen& scr, int& legacyDropped,
	UINT displayWidth, UINT displayHeight)
{
	if (formatVersion >= 8)
	{
		GuipScreenAttrsV8 attrs;
		if (file.Read(&attrs, sizeof(attrs)) != sizeof(attrs))
			return FALSE;
		scr.SetBackColor(attrs.backcolor);
		scr.SetTextColor(attrs.textcolor);
		scr.SetFont((GuFont)attrs.font);
		if (formatVersion >= 17)
		{
			// v17: индекс изображения фона (0xFFFF — нет).
			UINT16 bgImage = kGuImageNone;
			if (file.Read(&bgImage, sizeof(bgImage)) != sizeof(bgImage))
				return FALSE;
			scr.SetBgImageIndex(bgImage);
		}
		else
		{
			// v8..v16: путь к BMP-фону. Миграции нет: путь становится недействительным,
			// а пользователь получает предупреждение со счётчиком потерянных ссылок.
			CString bg;
			if (!ReadUtf8String(file, bg))
				return FALSE;
			scr.SetBgImageIndex(kGuImageNone);
			if (!bg.IsEmpty())
				++legacyDropped;
		}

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
				GuipScreenDesignV15 design;
				if (formatVersion >= 17)
				{
					UINT16 underlay = kGuImageNone;
					if (file.Read(&underlay, sizeof(underlay)) != sizeof(underlay))
						return FALSE;
					scr.SetDesignUnderlayIndex(underlay);
				}
				else
				{
					CString underlayPath;
					if (!ReadUtf8String(file, underlayPath))
						return FALSE;
					scr.SetDesignUnderlayIndex(kGuImageNone);
					if (!underlayPath.IsEmpty())
						++legacyDropped;
				}
				if (file.Read(&design, sizeof(design)) != sizeof(design))
					return FALSE;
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

		// v18: примитивы фона (после «Дизайна», до количества элементов).
		// Старые файлы (v17 и ниже) примитивов не имеют — блок отсутствует.
		if (formatVersion >= 18)
		{
			UINT16 primCount = 0;
			if (file.Read(&primCount, sizeof(primCount)) != sizeof(primCount))
				return FALSE;
			for (UINT32 p = 0; p < primCount; ++p)
			{
				GuPrimitive prim;
				if (formatVersion >= 21)
				{
					// v21: запись v20 + UINT16 imageIndex, затем UTF-8 строка.
					GuipPrimitiveRecordV21 rec;
					if (file.Read(&rec, sizeof(rec)) != sizeof(rec))
						return FALSE;
					CString text;
					if (!ReadUtf8String(file, text))
						return FALSE;
					prim.kind = rec.kind;
					prim.style = rec.style;
					prim.flags = rec.flags;
					prim.reserved = rec.reserved;
					prim.borderWidth = rec.borderWidth;
					prim.radius = rec.radius;
					prim.colorFill = rec.colorFill;
					prim.colorBorder = rec.colorBorder;
					prim.x1 = rec.x1;
					prim.y1 = rec.y1;
					prim.x2 = rec.x2;
					prim.y2 = rec.y2;
					prim.font = (GuFont)rec.font;
					prim.alignH = (GuTextAlignH)rec.alignH;
					prim.alignV = (GuTextAlignV)rec.alignV;
					prim.imageIndex = rec.imageIndex;
					prim.text = text;
				}
				else if (formatVersion >= 20)
				{
					// v20: запись с полями текста, затем UTF-8 строка; индекса
					// изображения в формате ещё нет (0xFFFF).
					GuipPrimitiveRecordV20 rec;
					if (file.Read(&rec, sizeof(rec)) != sizeof(rec))
						return FALSE;
					CString text;
					if (!ReadUtf8String(file, text))
						return FALSE;
					prim.kind = rec.kind;
					prim.style = rec.style;
					prim.flags = rec.flags;
					prim.reserved = rec.reserved;
					prim.borderWidth = rec.borderWidth;
					prim.radius = rec.radius;
					prim.colorFill = rec.colorFill;
					prim.colorBorder = rec.colorBorder;
					prim.x1 = rec.x1;
					prim.y1 = rec.y1;
					prim.x2 = rec.x2;
					prim.y2 = rec.y2;
					prim.font = (GuFont)rec.font;
					prim.alignH = (GuTextAlignH)rec.alignH;
					prim.alignV = (GuTextAlignV)rec.alignV;
					prim.imageIndex = kGuImageNone;
					prim.text = text;
				}
				else
				{
					// v18/v19: только базовые 20 байт; у записей нет текста,
					// поэтому конструктор GuPrimitive даёт font 0xFF, Left/Top
					// и пустую строку (миграции значений нет).
					GuipPrimitiveRecordV18 rec;
					if (file.Read(&rec, sizeof(rec)) != sizeof(rec))
						return FALSE;
					prim.kind = rec.kind;
					prim.style = rec.style;
					prim.flags = rec.flags;
					prim.reserved = rec.reserved;
					prim.borderWidth = rec.borderWidth;
					prim.radius = rec.radius;
					prim.colorFill = rec.colorFill;
					prim.colorBorder = rec.colorBorder;
					prim.x1 = rec.x1;
					prim.y1 = rec.y1;
					prim.x2 = rec.x2;
					prim.y2 = rec.y2;
					prim.imageIndex = kGuImageNone;
				}
				// Вид «Изображение» появился только в v21: в старых файлах kind=4
				// считался неизвестным и отбрасывался — сохраняем это поведение.
				if (formatVersion < 21 && prim.kind == GuPrim_Image)
					continue;
				// Валидация и кламп при загрузке обязательны (§2.8): битая запись
				// отбрасывается, не портя остальные. Неизвестный kind, пустой style
				// или круг, не помещающийся на дисплее, — FALSE.
				if (GuPrimitiveValidateAndClamp(prim, displayWidth, displayHeight))
					scr.AddPrimitive(prim);
			}
		}

		// Инвариант фона/декора после чтения всех полей: экран с примитивами или
		// фон-картинкой обязан иметь generated-отрисовку _tgui_<Screen>ScreenPaint
		// (старые .guip с фоном-картинкой и «По умолчанию»/своей функцией
		// переводятся на неё при загрузке).
		scr.SyncDecorPaintInvariant();

		// Починка «Своя» с пустым именем (см. такую же починку у элементов):
		// экран с фоном/декором имя уже получил инвариантом, у остальных
		// подставляем <имя экрана>_<Paint|Process>Func. Имя экрана прочитано
		// вызывающей стороной до ReadScreenBody.
		if (scr.GetCallPaintKind() == GuScreenFunc_Custom && !scr.RequiresGeneratedPaint()
			&& scr.GetCustomCallPaintName().IsEmpty())
		{
			scr.SetCustomCallPaintName(
				scr.MakeDefaultCustomFuncName(GuScreenSlot_Paint));
		}
		if (scr.GetCallProcessKind() == GuScreenFunc_Custom
			&& scr.GetCustomCallProcessName().IsEmpty())
		{
			scr.SetCustomCallProcessName(
				scr.MakeDefaultCustomFuncName(GuScreenSlot_Process));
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
	// v22: поля group_id/button_id оставлены в раскладке как резерв:
	// group_id из библиотеки упразднён, button_id теперь вычисляется при экспорте.
	attrs.group_id = 0;
	attrs.button_id = 0;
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
	// attrs.group_id/attrs.button_id не переносятся: групповые элементы упразднены,
	// а button_id вычисляется сквозной нумерацией элементов при экспорте.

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

// Записать один элемент в формате v3+ (это же тело пишет актуальная kGuipFormatVersion).
// Формат: GuipElementRecord, GuipElementAttrsV3, затем 5 UTF-8 строк.
// Возвращает FALSE, если какая-то строка не влезает в UINT16-длину.
static BOOL PutElementV3(GuipImageBuilder& buf, const GuElement& elem, const GuElementDesignData& design)
{
	// 1) Геометрия элемента.
	const GuRect& rc = elem.GetPosition();
	GuipElementRecord rec;
	rec.left = rc.left;
	rec.top = rc.top;
	rec.right = rc.right;
	rec.bottom = rc.bottom;
	buf.Put(rec);

	// 2) Цвета, шрифт, выравнивание, id и флаг «Весь элемент».
	GuipElementAttrsV3 attrs;
	FillAttrsFromElement(elem, attrs);
	buf.Put(attrs);

	// 2b) v6: группа «Дизайн» (состояние отображения и фиксация).
	GuipElementDesignV6 designV6;
	memset(&designV6, 0, sizeof(designV6));
	designV6.previewState = (UINT8)design.previewState;
	if (design.locked != 0)
		designV6.flags |= kGuipDesignFlagLocked;
	buf.Put(designV6);

	// 2c) v7: имя элемента (UTF-8).
	if (!buf.PutUtf8(elem.GetElementName()))
		return FALSE;

	// 2d) v10: граница и форма (btnbordercolor_*, corner_radius, border_width).
	GuipElementBorderV10 border;
	border.bordercolor_en = elem.GetBorderColorEn();
	border.bordercolor_press = elem.GetBorderColorPress();
	border.bordercolor_dis = elem.GetBorderColorDis();
	border.bordercolor_act = elem.GetBorderColorAct();
	border.corner_radius = elem.GetCornerRadius();
	border.border_width = elem.GetBorderWidth();
	buf.Put(border);

	// 2e) v11: funcs.* и имена кастомных обработчиков.
	GuipElementFuncsV11 funcs;
	funcs.call_paint = (UINT8)elem.GetCallPaint();
	funcs.call_process = (UINT8)elem.GetCallProcess();
	funcs.call_press = (UINT8)elem.GetCallPress();
	funcs.call_longpress = (UINT8)elem.GetCallLongpress();
	buf.Put(funcs);
	if (!buf.PutUtf8(elem.GetCustomCallPaintName()))
		return FALSE;
	if (!buf.PutUtf8(elem.GetCustomCallProcessName()))
		return FALSE;
	if (!buf.PutUtf8(elem.GetCustomCallPressName()))
		return FALSE;
	if (!buf.PutUtf8(elem.GetCustomCallLongpressName()))
		return FALSE;

	// 2f) v12: childscreen — имя экрана проекта (UTF-8, пусто → NULL).
	if (!buf.PutUtf8(elem.GetChildScreenName()))
		return FALSE;

	// 3) Строки: текст, затем 4 индекса изображений фона (v17; в файле — UINT16).
	// Раньше здесь были 4 UTF-8 пути — они исчезли вместе с внешними ресурсами.
	if (!buf.PutUtf8(elem.GetTextUtf8()))
		return FALSE;
	buf.Put(elem.GetBgImageEnIndex());
	buf.Put(elem.GetBgImagePressIndex());
	buf.Put(elem.GetBgImageDisIndex());
	buf.Put(elem.GetBgImageActIndex());

	// 3b) v19: поведение кнопки (TG_BUTTON::options.repaintonpress). Поле
	// дописано в конец записи элемента, чтобы не сдвигать более старые блоки.
	GuipElementBehaviorV19 behavior;
	memset(&behavior, 0, sizeof(behavior));
	behavior.repaintOnPress = elem.GetRepaintOnPress() ? 1 : 0;
	buf.Put(behavior);
	return TRUE;
}

// Прочитать один элемент. formatVersion определяет, есть ли атрибуты (v3+)
// и как трактовать флаг «Весь элемент».
// legacyDropped — счётчик ссылок на внешние файлы, потерянных при чтении v16 и ниже.
// Возвращает FALSE при нехватке данных или ошибке чтения.
static BOOL ReadElementBody(CFile& file, UINT formatVersion, GuElement& elem,
	GuElementDesignData& design, int& legacyDropped)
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

	// 3) Строки в том же порядке, в каком их пишет PutElementV3: текст и
	//    4 индекса изображений фона (v17; до v17 — 4 UTF-8 пути, которые обнуляются).
	CString text;
	if (!ReadUtf8String(file, text))
		return FALSE;
	elem.SetTextUtf8(text);
	if (formatVersion >= 17)
	{
		UINT16 en = kGuImageNone;
		UINT16 press = kGuImageNone;
		UINT16 dis = kGuImageNone;
		UINT16 act = kGuImageNone;
		if (file.Read(&en, sizeof(en)) != sizeof(en))
			return FALSE;
		if (file.Read(&press, sizeof(press)) != sizeof(press))
			return FALSE;
		if (file.Read(&dis, sizeof(dis)) != sizeof(dis))
			return FALSE;
		if (file.Read(&act, sizeof(act)) != sizeof(act))
			return FALSE;
		elem.SetBgImageEnIndex(en);
		elem.SetBgImagePressIndex(press);
		elem.SetBgImageDisIndex(dis);
		elem.SetBgImageActIndex(act);
	}
	else
	{
		// v3..v16: пути к BMP-фонам. Миграции нет (§7.4): ссылки обнуляются,
		// а пользователь получает предупреждение со счётчиком потерянных ссылок.
		CString bgEn, bgPress, bgDis, bgAct;
		if (!ReadUtf8String(file, bgEn))
			return FALSE;
		if (!ReadUtf8String(file, bgPress))
			return FALSE;
		if (!ReadUtf8String(file, bgDis))
			return FALSE;
		if (!ReadUtf8String(file, bgAct))
			return FALSE;
		if (!bgEn.IsEmpty())
			++legacyDropped;
		if (!bgPress.IsEmpty())
			++legacyDropped;
		if (!bgDis.IsEmpty())
			++legacyDropped;
		if (!bgAct.IsEmpty())
			++legacyDropped;
		elem.SetBgImageEnIndex(kGuImageNone);
		elem.SetBgImagePressIndex(kGuImageNone);
		elem.SetBgImageDisIndex(kGuImageNone);
		elem.SetBgImageActIndex(kGuImageNone);
	}

	if (formatVersion < 9)
		elem.SyncBorderColorsFromBack();
	if (formatVersion < 10)
	{
		elem.SetCornerRadius(3);
		elem.SetBorderWidth(1);
	}
	// 3b) v19+: поведение кнопки. В v18 и ниже флаг не хранился — остаётся дефолт
	// редактора из ApplyDefaultStyle (перерисовывать при нажатии), поэтому вид
	// старых проектов в предпросмотре не меняется.
	if (formatVersion >= 19)
	{
		GuipElementBehaviorV19 behavior;
		if (file.Read(&behavior, sizeof(behavior)) != sizeof(behavior))
			return FALSE;
		elem.SetRepaintOnPress(behavior.repaintOnPress != 0 ? TRUE : FALSE);
	}

	// 3c) Починка «Своя» с пустым именем: такой проект нельзя экспортировать
	// (preflight требует имя функции). Файлы, сохранённые до автоподстановки имён,
	// могли остаться в этом состоянии — подставляем <имя>_<Paint|Process|Press|Longpress>Func.
	// Имя элемента к этому моменту уже прочитано (шаг 3, v7+).
	if (elem.GetCallPaint() == GuElementFunc_Custom && elem.GetCustomCallPaintName().IsEmpty())
		elem.SetCustomCallPaintName(elem.MakeDefaultCustomFuncName(GuElementSlot_Paint));
	if (elem.GetCallProcess() == GuElementFunc_Custom && elem.GetCustomCallProcessName().IsEmpty())
		elem.SetCustomCallProcessName(elem.MakeDefaultCustomFuncName(GuElementSlot_Process));
	if (elem.GetCallPress() == GuElementFunc_Custom && elem.GetCustomCallPressName().IsEmpty())
		elem.SetCustomCallPressName(elem.MakeDefaultCustomFuncName(GuElementSlot_Press));
	if (elem.GetCallLongpress() == GuElementFunc_Custom && elem.GetCustomCallLongpressName().IsEmpty())
		elem.SetCustomCallLongpressName(elem.MakeDefaultCustomFuncName(GuElementSlot_Longpress));

	return TRUE;
}

// Прочитать UTF-8 строку с префиксом длины (UINT16, байт) в CString.
// Возвращает FALSE при нехватке данных или некорректном UTF-8 (P2.17):
// битая последовательность отвергается, а не превращается молча в «?».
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

	// Защита от испорченной длины: строка не должна выходить за конец файла
	// (иначе CFile::Read вернёт меньше байт, но лучше проверить это заранее).
	const ULONGLONG pos = file.GetPosition();
	const ULONGLONG length = file.GetLength();
	if (pos > length || (ULONGLONG)byteLen > length - pos)
		return FALSE;

	CArray<char, char> utf8;
	utf8.SetSize(byteLen);
	if (file.Read(utf8.GetData(), byteLen) != byteLen)
		return FALSE;

	// Двухпроходная конвертация UTF-8 → UTF-16.
	// MB_ERR_INVALID_CHARS: некорректный UTF-8 — это ошибка файла, а не «?» в тексте.
	const int wideLen = MultiByteToWideChar(
		CP_UTF8, MB_ERR_INVALID_CHARS, utf8.GetData(), byteLen, NULL, 0);
	if (wideLen <= 0)
		return FALSE;
	CArray<WCHAR, WCHAR> wide;
	wide.SetSize(wideLen);
	const int converted = MultiByteToWideChar(
		CP_UTF8, MB_ERR_INVALID_CHARS, utf8.GetData(), byteLen, wide.GetData(), wideLen);
	if (converted != wideLen)
		return FALSE;

	// Встроенный нуль: CString(wide, len) сохранит его внутри, и такая строка
	// дальше ведёт себя неочевидно (сравнения, вывод, длины видимой части).
	// Для .guip это признак битого файла — отвергаем.
	for (int i = 0; i < wideLen; ++i)
	{
		if (wide[i] == 0)
			return FALSE;
	}

	outText = CString(wide.GetData(), wideLen);
	return TRUE;
}

// Проверить одну строку на предел длины формата (P2.18).
// value — проверяемая строка; fieldName — название поля для сообщения;
// objectPath — «экран "X"» / «экран "X", элемент "Y"»;
// errorText — выходное описание проблемы (заполняется только при ошибке).
// Возвращает TRUE, если строку можно записать; FALSE — слишком длинная/битая.
static BOOL CheckGuipStringLength(const CString& value, LPCTSTR fieldName,
	const CString& objectPath, CString& errorText)
{
	const int byteLen = GuipUtf8ByteLength(value);
	if (byteLen >= 0 && byteLen <= kGuipMaxUtf8StringBytes)
		return TRUE;
	if (byteLen < 0)
	{
		errorText.Format(
			_T("Строка «%s» (%s) не может быть сохранена: текст не является корректным UTF-16.\n")
			_T("Проверьте строку и введите её заново."),
			fieldName, (LPCTSTR)objectPath);
		return FALSE;
	}
	// Причина — не «нет прав/места», а конкретное поле: показываем байты и путь объекта,
	// чтобы пользователь знал, где сократить текст (P2.18).
	errorText.Format(
		_T("Строка «%s» (%s) слишком длинная: %d байт UTF-8 при пределе %d.\n\n")
		_T(".guip хранит длину строки в 16 битах (UINT16), поэтому такой текст не сохранится.\n")
		_T("Сократите строку минимум на %d байт и повторите сохранение."),
		fieldName, (LPCTSTR)objectPath, byteLen, kGuipMaxUtf8StringBytes,
		byteLen - kGuipMaxUtf8StringBytes);
	return FALSE;
}

// Путь объекта для сообщений валидации: «экран "X"».
static CString GuipObjectPath(const CString& screenName)
{
	CString path;
	path.Format(_T("экран «%s»"), (LPCTSTR)screenName);
	return path;
}

// Путь объекта для сообщений валидации: «экран "X", элемент "Y"».
static CString GuipObjectPath(const CString& screenName, const CString& elementName)
{
	CString path;
	path.Format(_T("экран «%s», элемент «%s»"), (LPCTSTR)screenName, (LPCTSTR)elementName);
	return path;
}

// Скопировать найденную при проверке ошибку наружу и вернуть FALSE.
// Общий хвост всех проверок, чтобы не повторять запись errorText на месте.
static BOOL FailGuipValidation(const CString& errorText, CString* outError)
{
	if (outError != NULL)
		*outError = errorText;
	return FALSE;
}

// Проверить все строки, которые PutUtf8 пишет в .guip (P2.18).
// Порядок проверок повторяет порядок записи файла: сообщение указывает
// на первый проблемный объект. errorText может быть NULL, если текст ошибки
// нужен только как признак «нельзя сохранить».
BOOL GuipValidateProjectStrings(const GuProject& project, CString* errorText)
{
	if (errorText != NULL)
		errorText->Empty();

	CString err;	// описание первой найденной проблемы
	const CString projectPath(_T("проект"));

	// 1) Экраны: имя и все текстовые поля блока экрана.
	for (size_t si = 0; si < project.GetScreenCount(); ++si)
	{
		const GuScreen* scr = project.GetScreen(si);
		if (scr == NULL)
			continue;
		const CString objectPath = GuipObjectPath(scr->GetName());
		if (!CheckGuipStringLength(scr->GetName(), _T("имя экрана"), objectPath, err)
			|| !CheckGuipStringLength(scr->GetCustomCallPaintName(),
				_T("имя функции отрисовки"), objectPath, err)
			|| !CheckGuipStringLength(scr->GetCustomCallProcessName(),
				_T("имя функции экрана"), objectPath, err)
			|| !CheckGuipStringLength(scr->GetPrevScreenName(),
				_T("род. экран"), objectPath, err))
			return FailGuipValidation(err, errorText);

		// 2) Элементы экрана.
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			const GuElement* elem = scr->GetElement(ei);
			if (elem == NULL)
				continue;
			const CString elemPath = GuipObjectPath(scr->GetName(), elem->GetElementName());
			if (!CheckGuipStringLength(elem->GetElementName(),
					_T("имя элемента"), elemPath, err)
				|| !CheckGuipStringLength(elem->GetCustomCallPaintName(),
					_T("имя функции отрисовки"), elemPath, err)
				|| !CheckGuipStringLength(elem->GetCustomCallProcessName(),
					_T("имя функции обработки"), elemPath, err)
				|| !CheckGuipStringLength(elem->GetCustomCallPressName(),
					_T("имя функции нажатия"), elemPath, err)
				|| !CheckGuipStringLength(elem->GetCustomCallLongpressName(),
					_T("имя функции удержания"), elemPath, err)
				|| !CheckGuipStringLength(elem->GetChildScreenName(),
					_T("дочерний экран"), elemPath, err)
				|| !CheckGuipStringLength(elem->GetTextUtf8(),
					_T("Значение"), elemPath, err))
				return FailGuipValidation(err, errorText);
		}

		// 3) Тексты примитивов фона (v20). Пишется только строка вида Text,
		//    но проверяется через ту же функцию, что и текст элемента.
		for (size_t pi = 0; pi < scr->GetPrimitiveCount(); ++pi)
		{
			const GuPrimitive* prim = scr->GetPrimitive(pi);
			if (prim == NULL || !prim->IsText())
				continue;
			if (!CheckGuipStringLength(prim->text,
					_T("текст примитива"), objectPath, err))
				return FailGuipValidation(err, errorText);
		}
	}

	// 4) Имена ресурсов (§7.4): пользователь их не меняет, но имя всё равно пишется
	//    строкой UTF-8, и предел UINT16 должен быть проверен до записи.
	const GuProjectResources& resources = project.GetResources();
	for (size_t i = 0; i < resources.GetFontCount(); ++i)
	{
		const GuFontResource* font = resources.GetFont(i);
		if (font != NULL && !CheckGuipStringLength(font->m_name,
				_T("имя шрифта"), projectPath, err))
			return FailGuipValidation(err, errorText);
	}
	for (size_t i = 0; i < resources.GetImageCount(); ++i)
	{
		const GuImageResource* image = resources.GetImage(i);
		if (image != NULL && !CheckGuipStringLength(image->m_name,
				_T("имя изображения"), projectPath, err))
			return FailGuipValidation(err, errorText);
	}
	for (size_t i = 0; i < resources.GetUnderlayCount(); ++i)
	{
		const GuImageResource* underlay = resources.GetUnderlay(i);
		if (underlay != NULL && !CheckGuipStringLength(underlay->m_name,
				_T("имя подложки"), projectPath, err))
			return FailGuipValidation(err, errorText);
	}

	// 5) Стартовые папки диалогов (v22): пишутся UTF-8 строками, поэтому предел
	//    UINT16-длины проверяется так же, как у остальных строк.
	static const LPCTSTR kFolderFieldNames[GuProjectFolder_Count] = {
		_T("папка открытия проекта"),
		_T("папка импорта шрифтов"),
		_T("папка импорта изображений"),
		_T("папка импорта подложек"),
		_T("папка экспорта")
	};
	for (int folder = 0; folder < GuProjectFolder_Count; ++folder)
	{
		if (!CheckGuipStringLength(
				project.GetLastFolder((GuProjectFolderKind)folder),
				kFolderFieldNames[folder], projectPath, err))
			return FailGuipValidation(err, errorText);
	}
	return TRUE;
}

// Записать секцию FONT (v17): имя, метрики, таблица ширин и байты глифов.
// Возвращает FALSE, если запись шрифта внутренне противоречива (не загружен растр,
// symCount больше таблицы ширин) или имя не влезает в UINT16-длину.
static BOOL PutFontSection(GuipImageBuilder& buf, const GuProjectResources& resources)
{
	const UINT32 count = (UINT32)resources.GetFontCount();
	buf.Put(count);
	for (UINT32 i = 0; i < count; ++i)
	{
		const GuFontResource* font = resources.GetFont((size_t)i);
		if (font == NULL || !font->m_bitmap.IsLoaded())
			return FALSE;
		if (!buf.PutUtf8(font->m_name))
			return FALSE;

		const std::vector<UINT16>& width = font->m_bitmap.GetWidthTable();
		const std::vector<UINT8>& data = font->m_bitmap.GetData();
		const UINT16 symCount = font->m_bitmap.GetSymCount();
		if ((size_t)symCount > width.size())
			return FALSE;

		GuipFontRecordV17 rec;
		memset(&rec, 0, sizeof(rec));
		rec.symCount = symCount;
		rec.height = font->m_bitmap.GetHeight();
		buf.Put(rec);

		// Пишем РОВНО symCount ширин: при чтении столько же и восстановится,
		// а лишние записи таблицы ширин в растре всё равно не используются.
		if (symCount > 0)
			buf.PutBytes(&width[0], (size_t)symCount * sizeof(UINT16));

		const UINT32 dataBytes = (UINT32)data.size();
		buf.Put(dataBytes);
		if (dataBytes > 0)
			buf.PutBytes(&data[0], (size_t)dataBytes);
	}
	return TRUE;
}

// Записать секцию IMAGE или UNDERLAY (v17): имя, формат и байты файла «как есть».
// underlay — FALSE — изображения фонов элементов, TRUE — подложки экранов.
static BOOL PutImageSection(GuipImageBuilder& buf, const GuProjectResources& resources,
	BOOL underlay)
{
	const size_t total = underlay ? resources.GetUnderlayCount() : resources.GetImageCount();
	// Индекс изображения/подложки в модели — UINT16, 0xFFFF занят под «нет».
	if (total >= (size_t)kGuImageNone)
		return FALSE;
	const UINT32 count = (UINT32)total;
	buf.Put(count);
	for (UINT32 i = 0; i < count; ++i)
	{
		const GuImageResource* image = underlay
			? resources.GetUnderlay((size_t)i)
			: resources.GetImage((size_t)i);
		if (image == NULL || image->m_bytes.empty())
			return FALSE;
		if (!buf.PutUtf8(image->m_name))
			return FALSE;

		GuipImageRecordV17 rec;
		memset(&rec, 0, sizeof(rec));
		rec.format = image->m_format;
		rec.byteLength = (UINT32)image->m_bytes.size();
		buf.Put(rec);
		buf.PutBytes(&image->m_bytes[0], image->m_bytes.size());
	}
	return TRUE;
}

// Собрать образ файла .guip в памяти: заголовок и тело целиком.
// Возвращает FALSE, если модель внутренне противоречива (нет экрана/элемента)
// или какая-то строка не влезает в UINT16-длину.
static BOOL BuildGuipImage(const GuProject& project, std::vector<BYTE>& outImage)
{
	GuipImageBuilder buf;

	// 1) Заголовок: сигнатура, версия, размер дисплея, число экранов и ресурсов.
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
	header.assetCount = (UINT32)project.GetResources().GetTotalCount();
	header.directoryOffset = (header.screenCount > 0) ? (UINT32)kGuipHeaderSize : 0;
	buf.Put(header);

	// 2) Тело: активный экран, настройки сетки, затем экраны с элементами.
	if (header.screenCount > 0)
	{
		const UINT32 activeIndex = (UINT32)project.GetActiveScreenIndex();
		buf.Put(activeIndex);

		// Настройки редактора: шаг сетки и флаги (в файл как UINT16 0/1).
		const UINT16 gridSize = (UINT16)project.GetGridSize();
		const UINT16 gridSnap = project.IsGridSnapEnabled() ? 1 : 0;
		const UINT16 gridVisible = project.IsGridVisible() ? 1 : 0;
		buf.Put(gridSize);
		buf.Put(gridSnap);
		buf.Put(gridVisible);

		PutProjectConfigV14(buf, project.GetTguiConfig());

		for (UINT32 s = 0; s < header.screenCount; ++s)
		{
			const GuScreen* scr = project.GetScreen((size_t)s);
			if (scr == NULL)
				return FALSE;
			// Имя экрана (UTF-8) и количество элементов.
			if (!buf.PutUtf8(scr->GetName()))
				return FALSE;
			if (!PutScreenBlock(buf, *scr))
				return FALSE;

			const UINT32 elemCount = (UINT32)scr->GetElementCount();
			buf.Put(elemCount);
			for (UINT32 e = 0; e < elemCount; ++e)
			{
				const GuElement* elem = scr->GetElement((size_t)e);
				if (elem == NULL)
					return FALSE;
				if (!PutElementV3(buf, *elem, scr->GetElementDesignData((size_t)e)))
					return FALSE;
			}
		}

		// 3) Таблицы ресурсов v17 (порядок секций фиксирован: FONT, IMAGE, UNDERLAY).
		if (!PutFontSection(buf, project.GetResources()))
			return FALSE;
		if (!PutImageSection(buf, project.GetResources(), FALSE))
			return FALSE;
		if (!PutImageSection(buf, project.GetResources(), TRUE))
			return FALSE;

		// 4) Стартовые папки диалогов v22: пять UTF-8 строк в порядке
		//    GuProjectFolderKind (пустая строка — папка не задана).
		for (int folder = 0; folder < GuProjectFolder_Count; ++folder)
		{
			if (!buf.PutUtf8(project.GetLastFolder((GuProjectFolderKind)folder)))
				return FALSE;
		}
	}

	outImage.clear();
	buf.MoveTo(outImage);
	return TRUE;
}

// Сохранить проект в файл .guip (версия kGuipFormatVersion).
//
// Запись атомарная (fixes.md P0.2): данные сначала целиком собираются в памяти,
// затем пишутся в файл "<path>.tmp", и только после успешной записи временный
// файл подменяет целевой через MoveFileEx. Поэтому:
//   - прежняя версия проекта не уничтожается при сбое посреди записи;
//   - ошибки подготовки данных (длинная строка) не трогают файл на диске;
//   - CFileException (нет места, файл занят) не выходит наружу.
// Возвращает TRUE, если файл записан и успешно подменён.
BOOL GuipSaveFile(const GuProject& project, LPCTSTR path)
{
	if (path == NULL || path[0] == 0)
		return FALSE;

	// 1) Образ файла целиком в памяти (одна запись на диск — перф. 2.6).
	std::vector<BYTE> image;
	if (!BuildGuipImage(project, image))
		return FALSE;

	// 2) Временный файл рядом с целевым (та же папка/том — залог атомарного MoveFileEx).
	CString tmpPath = path;
	tmpPath += _T(".tmp");

	try
	{
		CFile file;
		file.Open(tmpPath, CFile::modeCreate | CFile::modeWrite | CFile::shareExclusive);
		if (!image.empty())
			file.Write(&image[0], (UINT)image.size());
		file.Close();
	}
	catch (CFileException* e)
	{
		// Дисковая ошибка: временный файл не нужен, целевой не тронут.
		e->Delete();
		::DeleteFile(tmpPath);
		return FALSE;
	}

	// 3) Атомарная подмена: старый .guip заменяется только целиком записанным новым.
	if (!::MoveFileEx(tmpPath, path, MOVEFILE_REPLACE_EXISTING))
	{
		::DeleteFile(tmpPath);
		return FALSE;
	}
	return TRUE;
}

// Найти исправленное имя экрана по имени, прочитанному из .guip (fixes.md P2.10).
// orig/applied — параллельные списки имён экранов (как в файле / после GuIdentifierSanitize).
// Если имя не найдено (ссылка в никуда), возвращается исходная строка: поведение
// не меняется, а диагностику «висячих» ссылок сделает export E5.
static CString ResolveLoadedScreenName(
	const std::vector<CString>& orig,
	const std::vector<CString>& applied,
	const CString& nameFromFile)
{
	for (size_t i = 0; i < orig.size() && i < applied.size(); ++i)
	{
		if (orig[i] == nameFromFile)
			return applied[i];
	}
	return nameFromFile;
}

// TRUE — имя уже есть в списке без учёта регистра (имена элементов глобально
// уникальны: из них строятся enum-константы TGE_<NAME>_ID).
static BOOL ElementNameListContainsNoCase(const std::vector<CString>& list, const CString& name)
{
	for (size_t i = 0; i < list.size(); ++i)
	{
		if (list[i].CompareNoCase(name) == 0)
			return TRUE;
	}
	return FALSE;
}

// Привести имя элемента к идентификатору C и сделать уникальным по всему проекту
// (без учёта регистра): при коллизии добавляется суффикс _1, _2, … .
// taken — имена уже прочитанных элементов всех экранов в порядке обхода модели.
static CString MakeUniqueLoadedElementName(const CString& desired,
	const std::vector<CString>& taken)
{
	const CString base = GuIdentifierSanitize(desired, _T("element"));
	CString baseName = base.IsEmpty() ? CString(_T("id")) : base;
	if (baseName.GetLength() > kGuIdentifierMaxLength)
		baseName = baseName.Left(kGuIdentifierMaxLength);

	CString candidate = baseName;
	for (int attempt = 0; attempt < 1000000; ++attempt)
	{
		if (!ElementNameListContainsNoCase(taken, candidate))
			return candidate;
		CString suffix;
		suffix.Format(_T("_%d"), attempt + 1);
		int keep = kGuIdentifierMaxLength - suffix.GetLength();
		if (keep < 1)
			keep = 1;
		candidate = baseName.Left(keep) + suffix;
	}
	return candidate;
}

// Прочитать блок байт объявленной длины (v17: содержимое шрифта/изображения).
// byteLength — длина блоба из файла; out — прочитанные байты (очищается при ошибке).
// Длина проверяется по остатку файла ДО выделения памяти — защита от «бомбы»
// (битая/поддельная длина не приводит к многогигабайтному resize).
// Возвращает TRUE, если блоб прочитан целиком.
static BOOL ReadResourceBlob(CFile& file, UINT32 byteLength, std::vector<BYTE>& out)
{
	out.clear();
	// Предел на один блоб: подложка без продуктового лимита размера (§7.4), но
	// больше 512 МБ в память редактора не берём — этого хватает с запасом, а
	// bad_alloc посреди загрузки документа недопустим.
	static const ULONGLONG kMaxBlobBytes = 512ull * 1024ull * 1024ull;
	if (byteLength == 0 || (ULONGLONG)byteLength > kMaxBlobBytes)
		return FALSE;

	const ULONGLONG pos = file.GetPosition();
	const ULONGLONG length = file.GetLength();
	if (pos > length || (ULONGLONG)byteLength > length - pos)
		return FALSE;

	out.resize((size_t)byteLength);
	return file.Read(&out[0], byteLength) == byteLength;
}

// Прочитать секцию FONT (v17). Имя ресурса приводится к политике идентификаторов C:
// имена задаёт импорт, но файл мог быть отредактирован вручную, а из имени в E5
// строятся имена файлов/массивов/макросов.
// Возвращает FALSE при нехватке данных или противоречивой записи.
static BOOL ReadFontSection(CFile& file, GuProjectResources& out)
{
	UINT32 count = 0;
	if (file.Read(&count, sizeof(count)) != sizeof(count))
		return FALSE;
	if (count > (UINT32)GuProjectResources::kMaxFontCount)
		return FALSE;

	std::vector<CString> takenNames;	// имена уже прочитанных шрифтов (для уникальности)
	for (UINT32 i = 0; i < count; ++i)
	{
		CString name;
		if (!ReadUtf8String(file, name))
			return FALSE;

		GuipFontRecordV17 rec;
		if (file.Read(&rec, sizeof(rec)) != sizeof(rec))
			return FALSE;
		if (rec.height == 0 || rec.symCount == 0)
			return FALSE;

		// Таблица ширин: symCount × UINT16.
		std::vector<UINT16> width((size_t)rec.symCount);
		const UINT widthBytes = (UINT)rec.symCount * (UINT)sizeof(UINT16);
		if (file.Read(&width[0], widthBytes) != widthBytes)
			return FALSE;

		UINT32 dataBytes = 0;
		if (file.Read(&dataBytes, sizeof(dataBytes)) != sizeof(dataBytes))
			return FALSE;
		std::vector<BYTE> data;
		if (!ReadResourceBlob(file, dataBytes, data))
			return FALSE;

		GuFontResource font;
		font.m_name = GuIdentifierMakeUnique(
			GuIdentifierSanitize(name, _T("font")), takenNames);
		takenNames.push_back(font.m_name);
		// Assign проверяет инварианты растра (height/symCount/data) и выдаёт новую
		// ревизию содержимого — кэш раскладки текста не спутает его с прежним.
		if (!font.m_bitmap.Assign(width, data, rec.height, rec.symCount))
			return FALSE;
		out.AddFont(font);
	}
	return TRUE;
}

// Прочитать секцию IMAGE или UNDERLAY (v17); underlay — TRUE — подложки экранов.
// Возвращает FALSE при нехватке данных.
static BOOL ReadImageSection(CFile& file, GuProjectResources& out, BOOL underlay)
{
	UINT32 count = 0;
	if (file.Read(&count, sizeof(count)) != sizeof(count))
		return FALSE;
	// Индекс изображения/подложки в модели — UINT16 (0xFFFF = «нет»), поэтому
	// таблица не может быть длиннее 65535 записей.
	if (count >= (UINT32)kGuImageNone)
		return FALSE;

	std::vector<CString> takenNames;	// имена уже прочитанных записей (для уникальности)
	for (UINT32 i = 0; i < count; ++i)
	{
		CString name;
		if (!ReadUtf8String(file, name))
			return FALSE;

		GuipImageRecordV17 rec;
		if (file.Read(&rec, sizeof(rec)) != sizeof(rec))
			return FALSE;

		std::vector<BYTE> bytes;
		if (!ReadResourceBlob(file, rec.byteLength, bytes))
			return FALSE;

		GuImageResource image;
		image.m_name = GuIdentifierMakeUnique(
			GuIdentifierSanitize(name, underlay ? _T("underlay") : _T("image")), takenNames);
		takenNames.push_back(image.m_name);
		// Неизвестный формат не отбрасываем: байты целы, декодер просто не покажет растр.
		image.m_format = (rec.format <= GuImageFormat_Jpeg)
			? rec.format : (UINT8)GuImageFormat_Unknown;
		image.m_bytes.swap(bytes);

		if (underlay)
			out.AddUnderlay(image);
		else
			out.AddImage(image);
	}
	return TRUE;
}

// Загрузить проект из файла .guip. Понимает v1..kGuipFormatVersion (актуальная запись — она же).
// normalizedNameCount (может быть NULL) — количество имён, исправленных до политики
// C-идентификаторов (fixes.md P2.10).
// Возвращает TRUE при успехе; при любой ошибке — FALSE (проект может быть частично изменён).
BOOL GuipLoadFile(GuProject& project, LPCTSTR path, int* normalizedNameCount)
{
	if (normalizedNameCount != NULL)
		*normalizedNameCount = 0;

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

	if (header.formatVersion >= 16 && header.formatVersion < 17)
	{
		// v16: каталог шрифтов lcd_ui больше не существует — строку читаем,
		// чтобы не сбить смещение следующих полей, и отбрасываем (§7.3/§7.4).
		CString fontsCatalogPath;
		if (!ReadUtf8String(file, fontsCatalogPath))
			return FALSE;
	}

	// 3) Экраны: имя, количество элементов, сами элементы.
	std::vector<GuScreen> screens;
	screens.reserve(header.screenCount);
	// Имена экранов — идентификаторы C (fixes.md P2.10). Храним исходные имена из файла
	// и исправленные параллельно, чтобы после чтения всех экранов правильно обновить
	// ссылки prevscreen/childscreen (ссылка разрешается по исходному имени экрана).
	std::vector<CString> loadedOrigNames;	// имена экранов ровно как в файле
	std::vector<CString> loadedScreenNames;	// уже занятые/исправленные имена (для уникальности)
	int normalizedCount = 0;
	// Ссылки на внешние файлы, потерянные в файлах до v17 (пути → индексы).
	int legacyDropped = 0;
	// Все имена элементов всех экранов в порядке обхода (глобальная уникальность).
	std::vector<CString> loadedElementNames;

	for (UINT32 s = 0; s < header.screenCount; ++s)
	{
		GuScreen scr;
		CString loadedName;
		if (!ReadUtf8String(file, loadedName))
			return FALSE;
		// Транслитерация/замена недопустимых символов + уникальность среди уже прочитанных.
		const CString appliedName = GuIdentifierMakeUnique(
			GuIdentifierSanitize(loadedName, _T("Screen")), loadedScreenNames);
		if (appliedName != loadedName)
			++normalizedCount;
		loadedOrigNames.push_back(loadedName);
		loadedScreenNames.push_back(appliedName);
		scr.SetName(appliedName);
		if (!ReadScreenBody(file, header.formatVersion, scr, legacyDropped,
				project.GetDisplayWidth(), project.GetDisplayHeight()))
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
			if (!ReadElementBody(file, header.formatVersion, *elem,
					scr.GetElementDesignData(idx), legacyDropped))
				return FALSE;
			if (header.formatVersion < 7 || elem->GetElementName().IsEmpty())
			{
				// Старый формат: имена не хранились — выдаём свободное element_N
				// по всему проекту (это не «исправление»).
				CString cand;
				for (size_t n = 1; ; ++n)
				{
					cand.Format(_T("element_%u"), (unsigned)n);
					if (!ElementNameListContainsNoCase(loadedElementNames, cand))
						break;
				}
				elem->SetElementName(cand);
				loadedElementNames.push_back(cand);
			}
			else
			{
				// Имя элемента — идентификатор C и уникально по всему проекту
				// (без учёта регистра; дубликаты получают суффикс _1, _2, …).
				const CString loadedElemName = elem->GetElementName();
				const CString appliedElemName =
					MakeUniqueLoadedElementName(loadedElemName, loadedElementNames);
				if (appliedElemName != loadedElemName)
					++normalizedCount;
				elem->SetElementName(appliedElemName);
				loadedElementNames.push_back(appliedElemName);
			}
		}
		screens.push_back(scr);
	}

	// 4) Ссылки по имени (prevscreen/childscreen) → исправленные имена экранов.
	//    Только после чтения ВСЕХ экранов: ссылка может указывать на любой из них,
	//    а разрешаем её по ИСХОДНОМУ имени — так неоднозначности «новое имя совпало
	//    со старым» не возникает.
	for (size_t si = 0; si < screens.size(); ++si)
	{
		GuScreen* scr = &screens[si];
		if (!scr->GetPrevScreenName().IsEmpty())
		{
			scr->SetPrevScreenName(ResolveLoadedScreenName(
				loadedOrigNames, loadedScreenNames, scr->GetPrevScreenName()));
		}
		for (size_t ei = 0; ei < scr->GetElementCount(); ++ei)
		{
			GuElement* elem = scr->GetElement(ei);
			if (elem == NULL || elem->GetChildScreenName().IsEmpty())
				continue;
			elem->SetChildScreenName(ResolveLoadedScreenName(
				loadedOrigNames, loadedScreenNames, elem->GetChildScreenName()));
		}
	}

	// 5) v17: таблицы встроенных ресурсов (после экранов; порядок секций фиксирован).
	if (header.formatVersion >= 17)
	{
		GuProjectResources resources;
		if (!ReadFontSection(file, resources))
			return FALSE;
		if (!ReadImageSection(file, resources, FALSE))
			return FALSE;
		if (!ReadImageSection(file, resources, TRUE))
			return FALSE;
		project.AssignResources(resources);
	}

	// 6) v22: стартовые папки диалогов — пять UTF-8 строк в порядке
	//    GuProjectFolderKind (пустая — папка не задана). Для старых файлов
	//    остаются пустыми (дефолт нового документа).
	if (header.formatVersion >= 22)
	{
		for (int folder = 0; folder < GuProjectFolder_Count; ++folder)
		{
			CString folderPath;
			if (!ReadUtf8String(file, folderPath))
				return FALSE;
			project.SetLastFolder((GuProjectFolderKind)folder, folderPath);
		}
	}

	// 7) Применить прочитанные экраны (внутри проверится активный индекс).
	project.AssignScreens(screens, (size_t)activeIndex);
	// Ссылки на внешние файлы (v16 и ниже) обнулены — сообщаем их число пользователю.
	project.AddLegacyAssetsDropped(legacyDropped);
	file.Close();
	if (normalizedNameCount != NULL)
		*normalizedNameCount = normalizedCount;
	return TRUE;
}
