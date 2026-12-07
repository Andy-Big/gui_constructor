// GuLcdUiText.cpp : порт DrawChar/DrawText/GetTextWidth (ili9341.cpp) и _tgui_DrawStringInRect.
//
// fixes.md 2.5 — кэш текста. Раньше на КАЖДЫЙ кадр и на каждый элемент с надписью:
//   * строка заново перекодировалась UTF-16 → UTF-8 (WideTextToUtf8Bytes);
//   * ширина строки считалась повторно (ComputeTextOrigin для Center/Right, а затем
//     ещё раз в раскладке DrawTextUtf8), причём с повторным Utf8ToAnsiChar на символ;
//   * MeasureDrawnRect (частичная инвалидация) повторял всю раскладку и прокручивал
//     пиксели каждого глифа, хотя границы считаются по ЯЧЕЙКАМ, а не по битам.
// Теперь строка декодируется в ANSI-коды один раз, измеряется один раз, а раскладка
// (позиции глифов + объединённые границы) вычисляется один раз на геометрию и
// переиспользуется и отрисовкой (DrawStringInRect), и инвалидацией (MeasureDrawnRect).

#include "stdafx.h"
#include "GuLcdUiText.h"
#include "GuLogicalPixelDraw.h"
#include "GuLogicalSurface.h"
#include <vector>

namespace
{

// Как unicode_utils.cpp::UTF8toANSI — один UTF-8 символ по указателю на начало.
static char Utf8ToAnsiChar(const char* utfChar)
{
	if (utfChar == NULL || utfChar[0] == 0)
		return 0;
	if ((utfChar[0] & 0x80) == 0)
		return utfChar[0];

	UINT32 t1 = ((UINT16)(UINT8)utfChar[0] << 8) | (UINT8)utfChar[1];
	UINT32 t2 = 32;
	if (t1 > 0xD08F && t1 < 0xD0C0)
		t2 = t1 - 0xCFD0;
	if (t1 > 0xD17F && t1 < 0xD190)
		t2 = t1 - 0xD090;
	return (char)t2;
}

static BOOL WideTextToUtf8Bytes(const CString& textWide, std::vector<char>& outUtf8)
{
	outUtf8.clear();
	if (textWide.IsEmpty())
	{
		outUtf8.push_back('\0');
		return TRUE;
	}
	const int wideLen = textWide.GetLength();
	const int byteLen = WideCharToMultiByte(
		CP_UTF8, 0, textWide, wideLen, NULL, 0, NULL, NULL);
	if (byteLen <= 0)
		return FALSE;
	outUtf8.resize((size_t)byteLen + 1);
	const int written = WideCharToMultiByte(
		CP_UTF8, 0, textWide, wideLen, outUtf8.data(), byteLen, NULL, NULL);
	if (written != byteLen)
		return FALSE;
	outUtf8[byteLen] = '\0';
	return TRUE;
}

// Декодировать строку в массив ANSI-кодов (тот же обход, что в DrawTextUtf8/
// MeasureTextWidth до 2.5: шаг 1 байт для ASCII, 2 байта для символа со старшим битом).
//
// Параметры: textWide — строка модели (UTF-16 в памяти); outCodes — коды в порядке
// строки (терминирующий '\0' в массив не входит). Возвращает FALSE, если строку не
// удалось перекодировать в UTF-8.
static BOOL DecodeTextToAnsiCodes(const CString& textWide, std::vector<UINT8>& outCodes)
{
	outCodes.clear();
	std::vector<char> utf8;
	if (!WideTextToUtf8Bytes(textWide, utf8))
		return FALSE;

	const char* str = utf8.data();
	for (size_t i = 0; str[i] != 0; )
	{
		const char ansi = Utf8ToAnsiChar(str + i);
		if (ansi == 0)
			break;		// терминатор (перекодировка могла его не поставить только при ошибке)
		outCodes.push_back((UINT8)ansi);
		if ((str[i] & 0x80) == 0)
			++i;
		else
			i += 2;
	}
	return TRUE;
}

// Один глиф готовой раскладки: какой символ и где рисовать.
//
// x/y — левый верхний угол ЯЧЕЙКИ глифа в логических пикселях дисплея. Координаты
// знаковые: при выравнивании Center/Right строка может начинаться левее нуля
// (знаковые координаты — сознательное отличие редактора от uint16-координат прошивки).
struct GuTextGlyph
{
	int    x;		// X левого верхнего угла ячейки, логические px
	int    y;		// Y левого верхнего угла ячейки, логические px
	UINT16 width;	// ширина глифа, px
	UINT8  ansi;	// ANSI-код символа (индекс глифа в растре шрифта)
};

// Готовая раскладка строки: глифы и объединённые границы их ВИДИМЫХ частей.
//
// Одна и та же структура используется отрисовкой (DrawStringInRect) и измерением
// для инвалидации (MeasureDrawnRect): расхождение между «где нарисовали» и «где
// инвалидировали» давало бы следы на холсте.
struct GuTextLayout
{
	std::vector<GuTextGlyph> glyphs;	// глифы, ячейка которых пересекает дисплей
	BOOL hasBounds;		// TRUE — границы ниже заполнены (есть хотя бы один видимый глиф)
	int  boundLeft;		// объединённая видимая часть глифов, логические px (inclusive)
	int  boundTop;
	int  boundRight;
	int  boundBottom;
};

// Ёмкости кэшей. Раскладок нужно не меньше, чем надписей на активном экране:
// DrawElements перерисовывает ВСЕ элементы каждый кадр, поэтому при малом кэше
// промахи были бы на каждом кадре. 64 записи с запасом покрывают типичный экран
// и оба положения перетаскиваемого элемента (до и после правки геометрии).
const size_t kDecodedCacheEntries = 64;
const size_t kWidthCacheEntries = 64;
const size_t kLayoutCacheEntries = 64;

// Запись кэша декодирования: текст → ANSI-коды.
struct GuDecodedEntry
{
	GuDecodedEntry() : valid(FALSE), stamp(0) {}

	BOOL valid;					// TRUE — запись занята и пригодна
	CString text;				// ключ: исходная строка (UTF-16 в памяти)
	std::vector<UINT8> codes;	// значение: ANSI-коды строки
	UINT32 stamp;				// счётчик обращений: меньше — раньше вытесняется
};

// Запись кэша ширины: (ревизия растра шрифта, текст) → ширина строки.
struct GuWidthEntry
{
	GuWidthEntry() : valid(FALSE), fontRevision(0), width(0), stamp(0) {}

	BOOL valid;				// TRUE — запись занята и пригодна
	UINT32 fontRevision;	// ключ: GetRevision() растра (меняется при переразборе шрифта)
	CString text;			// ключ: строка
	UINT32 width;			// значение: ширина строки, логические px
	UINT32 stamp;			// счётчик обращений
};

// Запись кэша раскладки: полный ключ, от которого зависит расположение глифов.
struct GuLayoutEntry
{
	GuLayoutEntry()
		: valid(FALSE), fontRevision(0), tx(0), ty(0)
		, lcdWidth(0), lcdHeight(0), stamp(0) {}

	BOOL valid;				// TRUE — запись занята и пригодна
	UINT32 fontRevision;	// ключ: ревизия растра шрифта
	CString text;			// ключ: строка
	int tx;					// ключ: X начала текста, логические px
	int ty;					// ключ: Y начала текста, логические px
	int lcdWidth;			// ключ: ширина дисплея (край переноса x2), px
	int lcdHeight;			// ключ: высота дисплея (предел строк y2), px
	GuTextLayout layout;	// значение: глифы и границы
	UINT32 stamp;			// счётчик обращений
};

// Кэш декодирования, ширины и раскладки строк lcd_ui (fixes.md 2.5).
//
// Ключи:
//   * декодирование — сам текст: от шрифта не зависит;
//   * ширина — (ревизия растра шрифта, текст);
//   * раскладка — (ревизия растра, текст, tx, ty, размер дисплея).
// Ревизия (GuLcdUiFontBitmap::GetRevision) меняется при каждом переразборе шрифта,
// поэтому новый растр с другими метриками не даст ложного попадания, а адрес
// объекта в ключе не нужен.
//
// Почему в ключ входят tx/ty: прошивка переносит строку по правому краю дисплея
// (x2 = lcdWidth - 1), поэтому сдвиг текста меняет доступную ширину и точки переноса.
// От zoom/панорамы холста раскладка не зависит: она считается в логических пикселях.
//
// Почему выравнивания в ключе НЕТ: горизонтальное выравнивание уже «впечено» в tx
// (ComputeTextOrigin), потому что _tgui_DrawStringInRect считает tx по области и
// передаёт в DrawText draw_options БЕЗ флагов LCDUI_TEXT_ALIGN*; внутренняя
// перецентровка DrawText при этом не работает.
class GuTextCache
{
public:
	GuTextCache();

	// ANSI-коды строки (UTF-16 → UTF-8 → UTF8toANSI).
	// outCodes действителен до следующего обращения, способного вытеснить запись.
	// Возвращает FALSE, если строку не удалось перекодировать.
	BOOL GetCodes(const CString& text, const std::vector<UINT8>** outCodes);

	// Ширина строки в логических px (как GetTextWidth на МК, без учёта переноса).
	// Возвращает FALSE, если строку не удалось перекодировать.
	BOOL GetWidth(const GuLcdUiFontBitmap& font, const CString& text, UINT32& outWidth);

	// Раскладка строки; NULL — строку не удалось перекодировать.
	// tx/ty — начало текста из ComputeTextOrigin (выравнивание уже учтено в tx).
	const GuTextLayout* GetLayout(const GuLcdUiFontBitmap& font, const CString& text,
		int tx, int ty, int lcdWidth, int lcdHeight);

private:
	// Выбрать запись под новое значение: сначала свободную, иначе самую давнюю
	// (минимальный stamp). Выбранная запись помечается недействительной.
	// Возвращает NULL, если кэш пуст (нулевой размер).
	template <class TEntry>
	TEntry* PickSlot(std::vector<TEntry>& entries)
	{
		TEntry* pOldest = NULL;
		for (size_t i = 0; i < entries.size(); ++i)
		{
			TEntry& e = entries[i];
			if (!e.valid)
			{
				pOldest = &e;
				break;
			}
			if (pOldest == NULL || e.stamp < pOldest->stamp)
				pOldest = &e;
		}
		if (pOldest == NULL)
			return NULL;
		pOldest->valid = FALSE;
		pOldest->stamp = ++m_stamp;
		return pOldest;
	}

	std::vector<GuDecodedEntry> m_decoded;	// кэш декодирования строк
	std::vector<GuWidthEntry> m_width;		// кэш измеренной ширины
	std::vector<GuLayoutEntry> m_layout;	// кэш раскладок
	UINT32 m_stamp;							// общий счётчик обращений (для вытеснения)
};

GuTextCache::GuTextCache()
	: m_stamp(0)
{
	m_decoded.resize(kDecodedCacheEntries);
	m_width.resize(kWidthCacheEntries);
	m_layout.resize(kLayoutCacheEntries);
}

BOOL GuTextCache::GetCodes(const CString& text, const std::vector<UINT8>** outCodes)
{
	if (outCodes == NULL)
		return FALSE;

	// Поиск: сравнение строк дешевле перекодирования UTF-16 → UTF-8.
	for (size_t i = 0; i < m_decoded.size(); ++i)
	{
		GuDecodedEntry& e = m_decoded[i];
		if (!e.valid || e.text != text)
			continue;
		e.stamp = ++m_stamp;		// запись «свежая»: её не вытеснят раньше прочих
		*outCodes = &e.codes;
		return TRUE;
	}

	// Промах: декодируем во временный массив и только при успехе кладём в кэш
	// (битую строку не запоминаем — иначе один сбой кэшировался бы навсегда).
	std::vector<UINT8> codes;
	if (!DecodeTextToAnsiCodes(text, codes))
		return FALSE;

	GuDecodedEntry* pEntry = PickSlot(m_decoded);
	if (pEntry == NULL)
		return FALSE;
	pEntry->text = text;
	pEntry->codes.swap(codes);
	pEntry->valid = TRUE;
	*outCodes = &pEntry->codes;
	return TRUE;
}

BOOL GuTextCache::GetWidth(const GuLcdUiFontBitmap& font, const CString& text, UINT32& outWidth)
{
	const UINT32 revision = font.GetRevision();
	for (size_t i = 0; i < m_width.size(); ++i)
	{
		GuWidthEntry& e = m_width[i];
		if (!e.valid || e.fontRevision != revision || e.text != text)
			continue;
		e.stamp = ++m_stamp;
		outWidth = e.width;
		return TRUE;
	}

	const std::vector<UINT8>* pCodes = NULL;
	if (!GetCodes(text, &pCodes) || pCodes == NULL)
		return FALSE;

	// Как GetTextWidth на МК: управляющие коды (в т.ч. '\n' = 10) ширины не дают.
	// Код берётся как UINT8: в прошивке (ARM) `char` беззнаковый, поэтому кириллица
	// (0xC0…0xFF) учитывается. Раньше здесь был знаковый `char` и ширина кириллицы
	// молча пропускалась — при Center/Right текст уезжал вбок.
	UINT32 width = 0;
	for (size_t i = 0; i < pCodes->size(); ++i)
	{
		const UINT8 code = (*pCodes)[i];
		if (code > 31)
			width += font.GetCharWidth(code);
	}

	GuWidthEntry* pEntry = PickSlot(m_width);
	if (pEntry == NULL)
		return FALSE;
	pEntry->fontRevision = revision;
	pEntry->text = text;
	pEntry->width = width;
	pEntry->valid = TRUE;
	outWidth = width;
	return TRUE;
}

// Кэш один на процесс: надписи разных элементов/экранов с одинаковыми ключами
// переиспользуют готовую раскладку.
static GuTextCache s_textCache;

// Записать один глиф в раскладку (порт DrawCharEnv без вывода пикселей).
//
// Параметры: out — раскладка, в которую добавляется глиф; font/fontHeight — растр и
// его высота в px; ansi — ANSI-код символа; x — текущий курсор (левый верхний угол
// ячейки), сдвигается на ширину глифа; y — верх ячейки; lcdWidth/lcdHeight — размер
// дисплея для отсечения видимой части.
static void EmitGlyph(GuTextLayout& out, const GuLcdUiFontBitmap& font, int fontHeight,
	UINT8 ansi, int& x, int y, int lcdWidth, int lcdHeight)
{
	// Управляющие символы не рисуются и курсор не сдвигают (как DrawCharEnv).
	if (ansi < 32)
		return;
	const UINT16 cw = font.GetCharWidth(ansi);
	if (cw == 0)
		return;		// символа нет в шрифте — курсор остаётся на месте
	if (font.GetCharData(ansi) == NULL)
		return;

	// Как DrawCharEnv: курсор правее/ниже дисплея — глиф пропускается (и курсор
	// не сдвигается, что на видимые пиксели уже не влияет).
	if (x > lcdWidth || y > lcdHeight)
		return;

	// Видимая часть ячейки: за краем дисплея физических пикселей нет.
	const int visLeft = max(x, 0);
	const int visTop = max(y, 0);
	const int visRight = min(x + (int)cw - 1, lcdWidth - 1);
	const int visBottom = min(y + fontHeight - 1, lcdHeight - 1);

	// Глиф целиком за краем не рисуется и в границы инвалидации не попадает.
	// Глифы-«пустышки» (cw == 0) в раскладку не попадают вовсе.
	if (visRight >= visLeft && visBottom >= visTop)
	{
		GuTextGlyph glyph;
		glyph.x = x;
		glyph.y = y;
		glyph.width = cw;
		glyph.ansi = ansi;
		out.glyphs.push_back(glyph);

		if (!out.hasBounds)
		{
			out.boundLeft = visLeft;
			out.boundTop = visTop;
			out.boundRight = visRight;
			out.boundBottom = visBottom;
			out.hasBounds = TRUE;
		}
		else
		{
			if (visLeft < out.boundLeft)
				out.boundLeft = visLeft;
			if (visTop < out.boundTop)
				out.boundTop = visTop;
			if (visRight > out.boundRight)
				out.boundRight = visRight;
			if (visBottom > out.boundBottom)
				out.boundBottom = visBottom;
		}
	}

	x += (int)cw;
}

// Построить раскладку строки в логических пикселях дисплея (порт DrawTextUtf8).
//
// Параметры: codes — ANSI-коды строки; font — растр шрифта; tx/ty — начало текста
// из ComputeTextOrigin (горизонтальное выравнивание уже учтено в tx); lcdWidth/
// lcdHeight — размер дисплея (границы переноса x2/y2). outLayout перезаписывается
// целиком (глифы + границы).
//
// Алгоритм 1:1 с прошивкой: строка рвётся по последнему пробелу/знаку препинания,
// при переполнении `cw > x2 - x1`, и по правому краю дисплея; перенос строки — по
// '\n'; передний пробел следующей строки не рисуется. Менять поведение нельзя —
// иначе превью разойдётся с МК.
//
// Выравнивания внутри НЕТ. В прошивке перецентровка по `opt & LCDUI_TEXT_ALIGN*`
// возможна, но `_tgui_DrawStringInRect` вызывает `DrawText(str, draw_options, tx, ty)`
// с `draw_options` из настроек отрисовки — без этих флагов, поэтому каждая строка
// начинается от `x1 = tx` (левого края уже выровненного текста). Если применить
// выравнивание здесь ещё раз, каждая строка выровняется по правому краю ДИСПЛЕЯ и
// текст уедет за пределы элемента.
static void BuildLayout(const std::vector<UINT8>& codes, const GuLcdUiFontBitmap& font,
	int tx, int ty, int lcdWidth, int lcdHeight, GuTextLayout& outLayout)
{
	outLayout.glyphs.clear();
	outLayout.hasBounds = FALSE;
	outLayout.boundLeft = 0;
	outLayout.boundTop = 0;
	outLayout.boundRight = 0;
	outLayout.boundBottom = 0;

	// DrawTextUtf8: начало правее/ниже дисплея — рисовать нечего.
	if (tx > lcdWidth - 1 || ty > lcdHeight - 1)
		return;

	const int fontHeight = (int)font.GetHeight();
	if (fontHeight <= 0)
		return;

	const int x1 = tx;					// левая граница текста для строк
	const int x2 = lcdWidth - 1;		// правый край дисплея (x2 = -1 → lcdWidth - 1)
	const int y2 = lcdHeight - 1;		// нижний край дисплея
	const int lineSpace = x2 - x1;		// доступная ширина строки (как x2 - x1)

	int cursorX = tx;		// текущий X глифа, логические px
	int cursorY = ty;		// текущий Y строки, логические px
	size_t lineStart = 0;	// первый символ текущей строки (аналог cp)
	size_t i = 0;			// индекс текущего символа от lineStart
	size_t breakPos = 0;	// индекс переноса от lineStart (аналог sp)
	int lineWidth = 0;		// накопленная ширина строки (аналог cw)

	const size_t count = codes.size();
	for (;;)
	{
		// Символ за концом строки считается '\0' — так же, как Utf8ToAnsiChar по
		// указателю на терминатор в исходном порте.
		const BOOL atEnd = (lineStart + i >= count);
		const UINT8 c = atEnd ? 0 : codes[lineStart + i];

		// Пробел или конец строки — запоминаем место возможного переноса.
		if (c == 0 || c == ' ')
			breakPos = i;
		lineWidth += (int)font.GetCharWidth(c);

		// '\n', переполнение по ширине или конец строки — вывести накопленную строку.
		if (c == '\n' || lineWidth > lineSpace || c == 0)
		{
			// Ширину строки после переноса (аналог `cw = sw` в прошивке) здесь
			// применять не нужно: в DrawText она нужна только для перецентровки по
			// opt & LCDUI_TEXT_ALIGN*, а в превью выравнивание уже в tx.
			if (breakPos == 0)
				breakPos = i;				// переносить не по чему — рвём по символу
			if (c == '\n')
				breakPos = i;				// сам '\n' не рисуется

			// Строка начинается от текущего курсора (для первой строки — уже
			// выровненный tx, для последующих — x1).
			for (size_t j = 0; j < breakPos; ++j)
				EmitGlyph(outLayout, font, fontHeight, codes[lineStart + j],
					cursorX, cursorY, lcdWidth, lcdHeight);

			lineWidth = 0;
			lineStart += breakPos;
			i = 0;
			breakPos = 0;
			// Начальные пробелы следующей строки не рисуются (i == 0 в этот момент).
			while (lineStart < count && codes[lineStart] == ' ')
				++lineStart;

			if (c != 0)
			{
				cursorY += fontHeight;
				cursorX = x1;
			}
			if (c == 0 || cursorY + fontHeight > y2)
				break;
			if (c == '\n')
				++i;			// перейти через сам '\n'
			continue;
		}

		++i;
		// Знаки, после которых перенос предпочтителен (как в прошивке).
		if (c == '.' || c == ',' || c == ':' || c == ';' || c == '!' || c == '?'
			|| c == '_' || c == '-' || c == '(' || c == ')')
			breakPos = i;
	}
}

const GuTextLayout* GuTextCache::GetLayout(const GuLcdUiFontBitmap& font, const CString& text,
	int tx, int ty, int lcdWidth, int lcdHeight)
{
	const UINT32 revision = font.GetRevision();
	for (size_t i = 0; i < m_layout.size(); ++i)
	{
		GuLayoutEntry& e = m_layout[i];
		if (!e.valid || e.fontRevision != revision
			|| e.tx != tx || e.ty != ty
			|| e.lcdWidth != lcdWidth || e.lcdHeight != lcdHeight)
			continue;
		if (e.text != text)
			continue;
		e.stamp = ++m_stamp;
		return &e.layout;
	}

	const std::vector<UINT8>* pCodes = NULL;
	if (!GetCodes(text, &pCodes) || pCodes == NULL)
		return NULL;

	GuLayoutEntry* pEntry = PickSlot(m_layout);
	if (pEntry == NULL)
		return NULL;
	pEntry->fontRevision = revision;
	pEntry->text = text;
	pEntry->tx = tx;
	pEntry->ty = ty;
	pEntry->lcdWidth = lcdWidth;
	pEntry->lcdHeight = lcdHeight;
	BuildLayout(*pCodes, font, tx, ty, lcdWidth, lcdHeight, pEntry->layout);
	pEntry->valid = TRUE;
	return &pEntry->layout;
}

// Вывести один глиф раскладки в растр дисплея (порт DrawCharEnv в части пикселей).
//
// Параметры: surface — растр дисплея; font — шрифт; glyph — глиф раскладки;
// transBack — TRUE: фон не заливается (рисуются только биты символа); fg/bg — цвета
// текста и фона; lcdWidth/lcdHeight — размер растра (отсечение по краю дисплея).
static void DrawGlyph(GuLogicalSurface& surface, const GuLcdUiFontBitmap& font,
	const GuTextGlyph& glyph, BOOL transBack, COLORREF fg, COLORREF bg,
	int lcdWidth, int lcdHeight)
{
	const UINT8* data = font.GetCharData(glyph.ansi);
	if (data == NULL)
		return;

	const int cw = (int)glyph.width;
	const int ch = (int)font.GetHeight();
	const int startX = glyph.x;		// возврат каретки глифа (начало его строки)
	int xc = glyph.x;
	int yc = glyph.y;

	UINT8 c = data[0];
	UINT8 sh = 0;
	int ptr = 1;

	for (int i = 0; i < cw * ch; ++i)
	{
		const UINT8 bit = (UINT8)((c >> sh) & 0x01);
		// Отсечение по краю дисплея: за его пределами физических пикселей нет
		// (на холсте там серый фон вокруг дисплея, а на TFT — ничего).
		const BOOL visible = (xc >= 0 && yc >= 0 && xc < lcdWidth && yc < lcdHeight);
		if (transBack)
		{
			if (bit && visible)
				GuFillLogicalPixel(surface, xc, yc, fg);
		}
		else if (visible)
			GuFillLogicalPixel(surface, xc, yc, bit ? fg : bg);

		++xc;
		if (xc == startX + cw)
		{
			xc = startX;
			++yc;
		}
		++sh;
		if (sh == 8)
		{
			c = data[ptr++];
			sh = 0;
		}
	}
}

// Начало отрисовки (курсор) в логических px с учётом выравнивания.
//
// Та же арифметика используется и при рисовании (DrawStringInRect), и при
// измерении (MeasureDrawnRect): если бы формулы расходились, инвалидация
// считалась бы по одному месту, а надпись рисовалась в другом — и следы вернулись.
static void ComputeTextOrigin(
	const GuLcdUiFontBitmap& font,
	const CString& textWide,
	const GuRect& textRectLogical,
	GuTextAlignH alignH,
	GuTextAlignV alignV,
	short& outTx,
	short& outTy)
{
	const short textLeft = (short)textRectLogical.left;
	const short textTop = (short)textRectLogical.top;
	const short rectRight = (short)textRectLogical.right;
	const short rectBottom = (short)textRectLogical.bottom;
	// TG_RECT inclusive: высота/ширина области текста в логических px.
	const short rectWidth = (short)(rectRight - textLeft + 1);
	const short rectHeight = (short)(rectBottom - textTop + 1);

	outTx = textLeft;
	outTy = textTop;

	if (alignH == GuAlignH_Center)
	{
		// Ширина берётся из кэша (fixes.md 2.5): ранее пересчитывалась на каждый вызов.
		const UINT32 tw = GuLcdUiText::MeasureTextWidth(font, textWide);
		outTx = (short)(textLeft + ((int)rectWidth - (int)tw) / 2);
	}
	else if (alignH == GuAlignH_Right)
	{
		const UINT32 tw = GuLcdUiText::MeasureTextWidth(font, textWide);
		// Последний столбец строки — rectRight (inclusive).
		outTx = (short)(rectRight - (int)tw + 1);
	}

	if (alignV == GuAlignV_Center)
	{
		// Глиф рисуется сверху вниз на font.GetHeight() строк; нижний ряд = ty + th - 1.
		const short th = (short)font.GetHeight();
		outTy = (short)(textTop + (rectHeight - th) / 2);
	}
	else if (alignV == GuAlignV_Bottom)
	{
		const short th = (short)font.GetHeight();
		// Нижний ряд битмапа совпадает с rectBottom (inclusive), без сдвига th/8 из _tgui_DrawStringInRect.
		outTy = (short)(rectBottom - th + 1);
	}
}

} // namespace

UINT8 GuLcdUiText::GetFontHeight(const GuLcdUiFontBitmap& font)
{
	return font.GetHeight();
}

UINT32 GuLcdUiText::MeasureTextWidth(const GuLcdUiFontBitmap& font, const CString& textWide)
{
	// Ширина кэшируется по (ревизия шрифта, текст): за кадр она нужна и для
	// выравнивания (ComputeTextOrigin), и при инвалидации (MeasureDrawnRect).
	UINT32 width = 0;
	if (!s_textCache.GetWidth(font, textWide, width))
		return 0;
	return width;
}

void GuLcdUiText::DrawStringInRect(
	GuLogicalSurface& surface,
	const GuLcdUiFontBitmap& font,
	const CString& textWide,
	const GuRect& textRectLogical,
	GuTextAlignH alignH,
	GuTextAlignV alignV,
	UINT16 drawOpt,
	COLORREF foreground,
	COLORREF background)
{
	if (!font.IsLoaded() || textWide.IsEmpty())
		return;

	// Границы дисплея — размер растра: растр и есть логический экран проекта.
	// Пиксели вне него не рисуются, а раскладка (перенос по x2/y2) должна видеть
	// те же lcdWidth/lcdHeight, что и MeasureDrawnRect.
	const int displayWidth = surface.GetWidth();
	const int displayHeight = surface.GetHeight();
	if (displayWidth < 1 || displayHeight < 1)
		return;

	// Начало отрисовки — та же функция, что использует MeasureDrawnRect.
	short tx = 0;
	short ty = 0;
	ComputeTextOrigin(font, textWide, textRectLogical, alignH, alignV, tx, ty);

	// Раскладка из кэша: для этой же геометрии её получит MeasureDrawnRect, поэтому
	// инвалидация гарантированно совпадает с тем, что нарисовано. Выравнивание уже
	// учтено в tx (ComputeTextOrigin) — в раскладку оно не передаётся: в прошивке
	// DrawText получает draw_options без LCDUI_TEXT_ALIGN*, поэтому каждая следующая
	// строка начинается от tx, а не перецентруется по дисплею.
	const GuTextLayout* pLayout = s_textCache.GetLayout(
		font, textWide, (int)tx, (int)ty, displayWidth, displayHeight);
	if (pLayout == NULL)
		return;

	const BOOL transBack = (drawOpt & GuLcdUiText_TransBack) != 0;
	for (size_t i = 0; i < pLayout->glyphs.size(); ++i)
		DrawGlyph(surface, font, pLayout->glyphs[i], transBack,
			foreground, background, displayWidth, displayHeight);
}

// Измерить прямоугольник, который займут глифы при отрисовке.
//
// Реализация: та же раскладка (GetLayout), что и у DrawStringInRect, но пиксели не
// выводятся. До 2.5 здесь повторялся весь DrawTextUtf8 с прокруткой пикселей каждого
// глифа — на каждый кадр и на каждый элемент с текстом (fixes.md 2.5).
BOOL GuLcdUiText::MeasureDrawnRect(
	const GuLcdUiFontBitmap& font,
	const CString& textWide,
	const GuRect& textRectLogical,
	GuTextAlignH alignH,
	GuTextAlignV alignV,
	UINT16 drawOpt,
	int displayWidth,
	int displayHeight,
	GuRect& outRect)
{
	// drawOpt на раскладку не влияет (TransBack — только способ заливки фона),
	// параметр оставлен для симметрии с DrawStringInRect.
	UNREFERENCED_PARAMETER(drawOpt);

	if (!font.IsLoaded() || textWide.IsEmpty())
		return FALSE;

	short tx = 0;
	short ty = 0;
	ComputeTextOrigin(font, textWide, textRectLogical, alignH, alignV, tx, ty);

	const GuTextLayout* pLayout = s_textCache.GetLayout(
		font, textWide, (int)tx, (int)ty, displayWidth, displayHeight);
	if (pLayout == NULL || !pLayout->hasBounds)
		return FALSE;

	// Границы уже отсечены краем дисплея (см. EmitGlyph), поэтому заведомо лежат
	// в 0..displayWidth-1 / 0..displayHeight-1 и в INT16 укладываются без искажений.
	outRect.left = (INT16)pLayout->boundLeft;
	outRect.top = (INT16)pLayout->boundTop;
	outRect.right = (INT16)pLayout->boundRight;
	outRect.bottom = (INT16)pLayout->boundBottom;
	return TRUE;
}
