// GuDesignUnderlayDraw.cpp : отрисовка PNG/JPG/BMP подложки экрана (GDI+).
//
// После E4.5 подложка — ВСТРОЕННЫЙ ресурс .guip (секция UNDERLAY, plan.md §7.4):
// вызывающий отдаёт индекс записи и её байты, внешних путей и ftLastWriteTime нет.
//
// Вывод подложки (fixes.md 2.4):
//   - масштабирование картинки под размер дисплея на холсте и применение
//     прозрачности выполняются ОДИН раз, когда меняется ключ, и складываются в
//     32-битный ARGB-битмап (DIB-секция, премультиплированная альфа);
//   - кадр выводит этот битмап одним AlphaBlend БЕЗ масштабирования (быстрый путь
//     GDI);
//   - ключ подготовленного битмапа — индекс записи + ревизия таблицы ресурсов +
//     прозрачность + размер дисплея в device-пикселях (зависит от zoom). Это ровно
//     те величины, от которых зависит содержимое: повторный импорт подложки с тем же
//     именем меняет ревизию таблицы, смена экрана — индекс, ползунок прозрачности и
//     zoom пересобирают битмап, а перетаскивание элементов — нет.
//   - Если подготовленный битмап держать нельзя (zoom 400–800 % на большом
//     дисплее — сотни мегабайт), остаётся прямой путь DrawImage: он дороже на кадр,
//     но такие масштабы нужны для осмотра, а не для drag.
//
// Кэш декодированных подложек:
//   - ключ записи — «индекс + ревизия таблицы ресурсов», поэтому переключение
//     экранов A → B → A не декодирует A повторно;
//   - байты копируются в HGLOBAL и отдаются GDI+ через поток (CreateStreamOnHGlobal):
//     Bitmap живёт в памяти, файл на диске не участвует;
//   - неудачная загрузка тоже кэшируется по тому же ключу, иначе битый ресурс
//     пытался бы декодироваться на каждом кадре.

#include "stdafx.h"
#include "GuDesignUnderlayDraw.h"
#include "../model/GuTypes.h"
#include "../model/GuFileTrace.h"
#include <gdiplus.h>
#include <objidl.h>
#include <vector>
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "msimg32.lib")	// AlphaBlend

using namespace Gdiplus;

// Инициализация/состояние GDI+ процесса.
static ULONG_PTR g_gdiplusToken = 0;
static BOOL g_gdiplusOk = FALSE;

// Запись кэша подложки: одно изображение с ключом «индекс + ревизия таблицы ресурсов».
struct UnderlayCacheEntry
{
	UINT16    index;			// индекс записи в таблице UNDERLAY/IMAGE
	UINT32    revision;			// ревизия таблицы ресурсов на момент декодирования
	// Домен индекса: FALSE — таблица UNDERLAY, TRUE — таблица IMAGE. У таблиц разные
	// индексные пространства, поэтому без домена запись «подложка 0» и «картинка 0»
	// с одной ревизией считались бы одним ресурсом.
	BOOL      imageDomain;
	Bitmap*   bitmap;			// декодированное изображение; NULL — загрузка уже провалилась
	IStream*  stream;			// поток, из которого прочитан bitmap (держать живым, см. LoadBitmapFromBytes)
	size_t    approxBytes;		// приблизительный объём растра в памяти (w*h*4), для лимита
	ULONGLONG lastUseTick;		// GetTickCount64 последнего обращения (для вытеснения LRU)
};

// Кэш подложек: по записи на виденную подложку.
static std::vector<UnderlayCacheEntry> g_underlayCache;

// Пределы кэша: вытесняем самые давние записи, чтобы подложки многих экранов
// не съели память (1920×1080 ARGB ≈ 8 МБ на подложку).
static const size_t kMaxCachedUnderlayBytes = 64u * 1024u * 1024u;	// 64 МБ
static const size_t kMaxCachedUnderlayCount = 8;					// записей

// Предел размера блоба подложки, который готовы декодировать, байт
// (сама длина проверяется ещё при чтении .guip, здесь — страховка пути отрисовки).
static const size_t kMaxUnderlayBytes = 512u * 1024u * 1024u;

// Пределы подготовленного (пре-масштабированного) битмапа подложки.
//
// Размер подготовленного растра = размер дисплея на холсте, то есть растёт вместе
// с zoom: 1920×1080 при 400–800 % — это 130–530 МБ памяти на одну картинку, поэтому
// выше лимита подготовка пропускается и остаётся прямой путь DrawImage.
// 128 МБ покрывают рабочие масштабы до 300 % на больших дисплеях и 800 % на
// маленьких (800×480 → 6400×3840 ≈ 98 МБ), дальше платить памятью незачем.
static const size_t kMaxPreparedUnderlayBytes = 128u * 1024u * 1024u;	// 128 МБ
static const int    kMaxPreparedUnderlayDimension = 16384;				// px, сторона

// Подготовленная подложка: пре-масштабированный до размера дисплея на холсте
// ARGB-битмап с уже применённой прозрачностью (fixes.md 2.4).
//
// Запись одна намеренно (в отличие от кэша декодированных картинок): одновременно
// виден только один экран, а подготовленный растр 1920×1080 занимает ~8 МБ, то есть
// несколько записей стоили бы десятки мегабайт ради ускорения переключения экранов
// (декодирование и масштабирование при переключении — разовое, не в кадре drag).
struct PreparedUnderlay
{
	UINT16	 index;					// индекс записи UNDERLAY (часть ключа)
	UINT32	 revision;				// ревизия таблицы ресурсов (часть ключа)
	int		 transparencyPercent;	// применённая прозрачность 0..99 (часть ключа)
	int		 width;					// ширина подготовленного растра, device px (часть ключа)
	int		 height;				// высота подготовленного растра, device px
	HBITMAP	 bitmap;				// 32bpp top-down DIB-секция, альфа премультиплирована
	HDC		 hdc;					// memory-DC с выбранным bitmap (источник AlphaBlend)
	HGDIOBJ	 oldBitmap;				// прежний битмап memory-DC (вернуть при освобождении)
	size_t	 approxBytes;			// объём растра (w*h*4) — для диагностики в trace
};

// Единственная подготовленная подложка (см. комментарий к структуре).
static PreparedUnderlay g_prepared;

// --- Фоновое изображение экрана (plan.md §7.3) ---
//
// Подготовленный (масштабированный под текущий зум) растр фона экрана. Одна запись:
// одновременно виден один экран, а подготовка — разовая работа при смене картинки/
// ревизии/зума, не в кадре. Ключ — индекс записи IMAGE + ревизия таблицы ресурсов +
// размер картинки в device-пикселях (натуральный размер × zoom). Домен IMAGE
// отделяет этот кэш от подложки при поиске декодированного Bitmap.
struct PreparedBgImage
{
	UINT16	 index;			// индекс записи IMAGE
	UINT32	 revision;		// ревизия таблицы ресурсов
	int		 width;			// ширина растра картинки в device px (часть ключа)
	int		 height;		// высота растра картинки в device px
	HBITMAP	 bitmap;		// 32bpp top-down DIB-секция (непрозрачная картинка МК)
	HDC		 hdc;			// memory-DC с выбранным bitmap (источник BitBlt)
	HGDIOBJ	 oldBitmap;		// прежний битмап memory-DC (вернуть при освобождении)
};

// Единственное подготовленное фоновое изображение (см. комментарий к структуре).
static PreparedBgImage g_preparedBg = { kGuImageNone, 0, 0, 0, NULL, NULL, NULL };

// Освободить содержимое записи кэша (сама запись остаётся в векторе).
// Освобождает bitmap и поток; после вызова запись непригодна для отрисовки.
static void ReleaseEntry(UnderlayCacheEntry& entry)
{
	if (entry.bitmap != NULL)
	{
		delete entry.bitmap;
		entry.bitmap = NULL;
	}
	if (entry.stream != NULL)
	{
		// Поток создан с fDeleteOnRelease = TRUE: вместе с ним освобождается HGLOBAL.
		entry.stream->Release();
		entry.stream = NULL;
	}
	entry.approxBytes = 0;
}

// Освободить подготовленную подложку (fixes.md 2.4).
// Порядок важен: сначала вернуть memory-DC прежний битмап, иначе DeleteDC с нашим
// выбранным битмапом оставляет GDI-объект «висящим» и DeleteObject его не удалит.
static void ReleasePrepared()
{
	if (g_prepared.hdc != NULL && g_prepared.oldBitmap != NULL)
		::SelectObject(g_prepared.hdc, g_prepared.oldBitmap);
	g_prepared.oldBitmap = NULL;

	if (g_prepared.bitmap != NULL)
	{
		::DeleteObject(g_prepared.bitmap);
		g_prepared.bitmap = NULL;
	}
	if (g_prepared.hdc != NULL)
	{
		::DeleteDC(g_prepared.hdc);
		g_prepared.hdc = NULL;
	}

	// Ключ обнуляем вместе с растром: половина ключа без битмапа — это «кэша нет»,
	// а не попадание.
	g_prepared.index = kGuImageNone;
	g_prepared.revision = 0;
	g_prepared.transparencyPercent = 0;
	g_prepared.width = 0;
	g_prepared.height = 0;
	g_prepared.approxBytes = 0;
}

// Освободить подготовленное фоновое изображение экрана. Порядок тот же, что у
// ReleasePrepared: сначала вернуть memory-DC прежний битмап, иначе DeleteObject
// не удалит выбранный GDI-объект.
static void ReleasePreparedBg()
{
	if (g_preparedBg.hdc != NULL && g_preparedBg.oldBitmap != NULL)
		::SelectObject(g_preparedBg.hdc, g_preparedBg.oldBitmap);
	g_preparedBg.oldBitmap = NULL;

	if (g_preparedBg.bitmap != NULL)
	{
		::DeleteObject(g_preparedBg.bitmap);
		g_preparedBg.bitmap = NULL;
	}
	if (g_preparedBg.hdc != NULL)
	{
		::DeleteDC(g_preparedBg.hdc);
		g_preparedBg.hdc = NULL;
	}
	g_preparedBg.index = kGuImageNone;
	g_preparedBg.revision = 0;
	g_preparedBg.width = 0;
	g_preparedBg.height = 0;
}

void GuDesignUnderlayClearCache()
{
	ReleasePrepared();
	ReleasePreparedBg();
	for (size_t i = 0; i < g_underlayCache.size(); ++i)
		ReleaseEntry(g_underlayCache[i]);
	g_underlayCache.clear();
}

// Загрузить изображение из БАЙТОВ ресурса (файл на диске не участвует).
// outStream — поток, который ОБЯЗАН жить, пока жив возвращённый Bitmap (GDI+ может
//             обращаться к нему при декодировании/отрисовке); владение переходит
//             вызывающему (кэшу). При ошибке — NULL.
// outApproxBytes — оценка памяти растра (w*h*4), 0 при ошибке.
// Возвращает NULL, если байты не являются поддерживаемым изображением.
static Bitmap* LoadBitmapFromBytes(const std::vector<BYTE>& bytes,
	IStream*& outStream, size_t& outApproxBytes)
{
	outStream = NULL;
	outApproxBytes = 0;
	if (bytes.empty() || bytes.size() > kMaxUnderlayBytes)
		return NULL;

	// Байты копируются в HGLOBAL: CreateStreamOnHGlobal с fDeleteOnRelease = TRUE
	// освободит память при Release() потока. Копия нужна, потому что поток живёт
	// дольше вызова, а байты ресурса могут быть заменены повторным импортом.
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

	Bitmap* bmp = Bitmap::FromStream(stream);
	if (bmp == NULL || bmp->GetLastStatus() != Ok)
	{
		delete bmp;
		stream->Release();
		return NULL;
	}

	// Нулевые размеры — вырожденная картинка, рисовать нечего.
	const UINT w = bmp->GetWidth();
	const UINT h = bmp->GetHeight();
	if (w == 0 || h == 0)
	{
		delete bmp;
		stream->Release();
		return NULL;
	}

	outStream = stream;
	outApproxBytes = (size_t)w * (size_t)h * 4u;
	return bmp;
}

// Вытеснить самые давние записи, если кэш вышел за лимиты по памяти или числу.
// Последняя добавленная запись (самая свежая) не удаляется никогда: иначе только
// что загруженную подложку пришлось бы декодировать снова на следующем кадре.
static void TrimCache()
{
	size_t totalBytes = 0;
	for (size_t i = 0; i < g_underlayCache.size(); ++i)
		totalBytes += g_underlayCache[i].approxBytes;

	while (g_underlayCache.size() > 1
		&& (g_underlayCache.size() > kMaxCachedUnderlayCount
			|| totalBytes > kMaxCachedUnderlayBytes))
	{
		size_t oldest = 0;
		for (size_t i = 1; i < g_underlayCache.size(); ++i)
		{
			if (g_underlayCache[i].lastUseTick < g_underlayCache[oldest].lastUseTick)
				oldest = i;
		}
		totalBytes -= g_underlayCache[oldest].approxBytes;
		ReleaseEntry(g_underlayCache[oldest]);
		g_underlayCache.erase(g_underlayCache.begin() + (ptrdiff_t)oldest);
	}
}

// Найти в кэше или декодировать изображение по индексу записи.
// Ключ — «домен таблицы + индекс + ревизия таблицы ресурсов»: повторный импорт
// меняет ревизию и заставляет перечитать байты, а простое переключение экранов — нет.
// imageDomain — FALSE для UNDERLAY, TRUE для IMAGE: индексные пространства разные.
// Возвращает NULL, если байты не декодируются (это тоже кэшируется по ключу,
// чтобы не пытаться декодировать битый ресурс каждый кадр).
static Bitmap* GetCachedBitmap(UINT16 index, const std::vector<BYTE>& bytes,
	UINT32 revision, BOOL imageDomain)
{
	if (index == kGuImageNone || bytes.empty())
		return NULL;

	// 1) Ищем запись по полному ключу.
	for (size_t i = 0; i < g_underlayCache.size(); ++i)
	{
		UnderlayCacheEntry& entry = g_underlayCache[i];
		if (entry.index != index || entry.revision != revision
			|| entry.imageDomain != imageDomain)
			continue;
		entry.lastUseTick = ::GetTickCount64();
		return entry.bitmap;	// NULL — эту версию ресурса уже пробовали загрузить
	}

	// 2) Новая запись: ключ + декодированное изображение (или NULL при сбое).
	UnderlayCacheEntry newEntry;
	newEntry.index = index;
	newEntry.revision = revision;
	newEntry.imageDomain = imageDomain;
	newEntry.lastUseTick = ::GetTickCount64();
	newEntry.bitmap = LoadBitmapFromBytes(bytes, newEntry.stream, newEntry.approxBytes);
	g_underlayCache.push_back(newEntry);

	Bitmap* loaded = g_underlayCache.back().bitmap;
	TrimCache();	// загруженная запись — самая свежая, вытеснение её не тронет
	return loaded;
}

// Матрица прозрачности подложки: t % → альфа (100 − t) / 100.
// transparencyPercent — 0..99 (100 отсекается выше: рисовать нечего).
// outMatrix — заполняемая матрица ColorMatrix (единичная, кроме альфа-канала).
static void MakeTransparencyMatrix(int transparencyPercent, ColorMatrix& outMatrix)
{
	const REAL alpha = (REAL)(100 - transparencyPercent) / 100.0f;
	const REAL m[5][5] = {
		{ 1.0f, 0.0f, 0.0f, 0.0f,    0.0f },
		{ 0.0f, 1.0f, 0.0f, 0.0f,    0.0f },
		{ 0.0f, 0.0f, 1.0f, 0.0f,    0.0f },
		{ 0.0f, 0.0f, 0.0f, alpha,   0.0f },
		{ 0.0f, 0.0f, 0.0f, 0.0f,    1.0f },
	};
	memcpy(outMatrix.m, m, sizeof(m));
}

// Подготовить ARGB-битмап подложки: масштаб под размер дисплея на холсте +
// применённая прозрачность, пиксели премультиплированы (AC_SRC_ALPHA).
//
// Параметры: src — декодированное изображение (живёт в кэше декодирования);
// index/revision — ключ ресурса; width/height — размер дисплея в device-пикселях
// на холсте (зависит от zoom); transparencyPercent — 0..99.
// Возвращает TRUE, если g_prepared готов к AlphaBlend; FALSE — подготовить нельзя
// (слишком большой кадр/нет памяти), вызывающий рисует прямым путём DrawImage.
static BOOL BuildPrepared(Bitmap* src, UINT16 index, UINT32 revision,
	int width, int height, int transparencyPercent)
{
	ReleasePrepared();
	if (index == kGuImageNone || width <= 0 || height <= 0)
		return FALSE;

	// Ключ фиксируем ДО попытки подготовки: неудачу тоже кэшируем по ключу (как и
	// ошибку декодирования). Иначе при слишком большом растре или нехватке памяти
	// мы бы на каждом кадре снова пытались выделить сотни мегабайт — признак
	// «растр не готов» (bitmap == NULL) при совпадении ключа сразу отправляет
	// вызывающего на прямой путь DrawImage.
	g_prepared.index = index;
	g_prepared.revision = revision;
	g_prepared.transparencyPercent = transparencyPercent;
	g_prepared.width = width;
	g_prepared.height = height;

	if (src == NULL)
		return FALSE;

	// Слишком большой кадр в память не берём: подготовка такого растра стоит сотни
	// мегабайт и выигрыш от кэша теряется (см. kMaxPreparedUnderlay*).
	const size_t bytes = (size_t)width * (size_t)height * 4u;
	if (width > kMaxPreparedUnderlayDimension
		|| height > kMaxPreparedUnderlayDimension
		|| bytes > kMaxPreparedUnderlayBytes)
	{
		// Пишем в trace: по этой строке видно, почему при большом zoom подложка
		// снова стоит полного DrawImage на кадр (fixes.md 2.4, запасной путь).
		GuFileTraceWriteF(
			_T("[underlay] prepared skipped: %dx%d (%u MB) > limit"),
			width, height, (unsigned)(bytes / (1024u * 1024u)));
		return FALSE;
	}

	// DIB-секция, а не GDI+ Bitmap(width, height): её же пиксели (через обёртку
	// Bitmap) заполняет GDI+, и её же как обычный битмап выводит AlphaBlend —
	// лишней копии между GDI+ и GDI нет.
	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height;	// top-down: строка 0 — верхняя
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void* bits = NULL;
	HBITMAP hbm = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (hbm == NULL || bits == NULL)
	{
		if (hbm != NULL)
			::DeleteObject(hbm);
		return FALSE;
	}

	// Альфа = 0 = «не рисовать». Пишем нули явно: непокрытые GDI+ пиксели не
	// должны закрывать фон дисплея чёрным, а содержимое новой секции не
	// документировано как нулевое.
	memset(bits, 0, bytes);

	// Обёртка GDI+ над ТОЙ ЖЕ памятью. Владение пикселями остаётся у DIB-секции:
	// Bitmap, созданный по внешнему scan0, память не освобождает.
	// Формат при отрисовке — ARGB (НЕ премультиплированный): так значения пикселей
	// однозначны, а премультиплирование делаем сами ниже — ровно то, что ожидает
	// AlphaBlend с AlphaFormat = AC_SRC_ALPHA.
	BOOL ok = FALSE;
	{
		Bitmap dst(width, height, width * 4, PixelFormat32bppARGB, (BYTE*)bits);
		const INT srcW = (INT)src->GetWidth();
		const INT srcH = (INT)src->GetHeight();
		if (dst.GetLastStatus() == Ok && srcW > 0 && srcH > 0)
		{
			Graphics gfx(&dst);
			// Тот же алгоритм масштабирования, что был при отрисовке в кадр:
			// подготовка не должна менять внешний вид подложки.
			gfx.SetInterpolationMode(InterpolationModeLowQuality);
			// PixelOffsetModeHalf — поведение GDI+ по умолчанию; задано явно,
			// чтобы привязка пикселей не разъехалась с прямым путём.
			gfx.SetPixelOffsetMode(PixelOffsetModeHalf);

			ColorMatrix matrix;
			MakeTransparencyMatrix(transparencyPercent, matrix);
			ImageAttributes attrs;
			attrs.SetColorMatrix(&matrix, ColorMatrixFlagsDefault, ColorAdjustTypeBitmap);

			Rect dest(0, 0, width, height);
			gfx.DrawImage(src, dest, 0, 0, srcW, srcH, UnitPixel, &attrs);
			ok = (dst.GetLastStatus() == Ok);
		}
	}
	if (!ok)
	{
		::DeleteObject(hbm);
		return FALSE;
	}

	// Премультиплирование: RGB *= A / 255 (BGRA в памяти, как у DIB-секции).
	// Шаг строки у 32bpp DIB равен width * 4 без выравнивающих байт, поэтому
	// растр обходится одним плоским массивом. Блеск/цвет в GDI+ при AlphaBlend
	// берётся именно из премультиплированных значений: без этого шага
	// полупрозрачные края подложки светлели бы.
	//
	// GdiFlush — страховка от пакетной записи GDI: пиксели только что заполнены
	// GDI+, а читаем мы их напрямую (один раз на пересборку, не в кадре).
	::GdiFlush();
	{
		BYTE* px = (BYTE*)bits;
		const size_t pixelCount = (size_t)width * (size_t)height;
		for (size_t i = 0; i < pixelCount; ++i, px += 4)
		{
			const BYTE a = px[3];
			if (a == 0)
			{
				px[0] = 0;
				px[1] = 0;
				px[2] = 0;
				continue;
			}
			if (a == 255)
				continue;	// уже непрозрачный: умножение на 1 — no-op
			px[0] = (BYTE)((px[0] * a + 127) / 255);
			px[1] = (BYTE)((px[1] * a + 127) / 255);
			px[2] = (BYTE)((px[2] * a + 127) / 255);
		}
	}

	// Memory-DC нужен только как «источник» AlphaBlend: битмап в него выбирается
	// один раз, на кадр остаётся один вызов AlphaBlend.
	HDC hdcMem = ::CreateCompatibleDC(NULL);
	if (hdcMem == NULL)
	{
		::DeleteObject(hbm);
		return FALSE;
	}
	HGDIOBJ oldBmp = ::SelectObject(hdcMem, hbm);
	if (oldBmp == NULL || oldBmp == HGDI_ERROR)
	{
		::DeleteDC(hdcMem);
		::DeleteObject(hbm);
		return FALSE;
	}

	// Ключ (индекс/ревизия/прозрачность/размер) уже зафиксирован выше — здесь только
	// то, что делает запись пригодной к выводу.
	g_prepared.bitmap = hbm;
	g_prepared.hdc = hdcMem;
	g_prepared.oldBitmap = oldBmp;
	g_prepared.approxBytes = bytes;

	// Одна строка на пересборку (смена подложки/прозрачности/zoom), а не на кадр:
	// по ней проверяется, что в кадре drag подложка не пересчитывается.
	GuFileTraceWriteF(
		_T("[underlay] prepared %dx%d transparency=%d%% (%u MB) index=%u rev=%u"),
		width, height, transparencyPercent,
		(unsigned)(bytes / (1024u * 1024u)), (unsigned)index, (unsigned)revision);
	return TRUE;
}

// Отдать подготовленный битмап подложки, при необходимости пересобрав его.
//
// Ключ — индекс + ревизия таблицы ресурсов + прозрачность + размер дисплея
// (device px, зависит от zoom). Все величины приходят из вызывающего кода, поэтому
// пересборка происходит только при реальном изменении картинки или её настройки,
// а не на каждом кадре. Возвращает NULL, если подготовить нельзя (слишком большой
// растр, нет памяти) — тогда вызывающий рисует прямым путём DrawImage.
static const PreparedUnderlay* GetPreparedUnderlay(Bitmap* src, UINT16 index,
	UINT32 revision, int width, int height, int transparencyPercent)
{
	// Попадание по всем четырём частям ключа. Совпадение ключа при bitmap == NULL
	// означает «этот вариант уже пробовали и подготовить не удалось» — повторять
	// попытку на каждом кадре незачем (см. BuildPrepared).
	const BOOL keyMatches =
		g_prepared.index == index
		&& g_prepared.revision == revision
		&& g_prepared.width == width
		&& g_prepared.height == height
		&& g_prepared.transparencyPercent == transparencyPercent;

	if (keyMatches)
		return (g_prepared.bitmap != NULL) ? &g_prepared : NULL;

	if (!BuildPrepared(src, index, revision, width, height, transparencyPercent))
		return NULL;
	return &g_prepared;
}

// Прямой путь: DrawImage с ColorMatrix прямо в DC кадра (как было до 2.4).
//
// Нужен, когда подготовленный растр не помещается в лимит памяти (очень большой
// zoom: 400 % на 1920×1080 и выше, см. kMaxPreparedUnderlayBytes). Платим
// масштабированием и блендингом на каждый кадр, но на таких масштабах подложка
// нужна для осмотра, а не для drag.
static void DrawUnderlayDirect(HDC hdc, const CRect& deviceRect, Bitmap* src, int transparencyPercent)
{
	if (src == NULL)
		return;
	const INT srcW = (INT)src->GetWidth();
	const INT srcH = (INT)src->GetHeight();
	if (srcW <= 0 || srcH <= 0)
		return;

	Graphics gfx(hdc);
	gfx.SetInterpolationMode(InterpolationModeLowQuality);

	ColorMatrix matrix;
	MakeTransparencyMatrix(transparencyPercent, matrix);
	ImageAttributes attrs;
	attrs.SetColorMatrix(&matrix, ColorMatrixFlagsDefault, ColorAdjustTypeBitmap);

	Rect dest(deviceRect.left, deviceRect.top, deviceRect.Width(), deviceRect.Height());
	gfx.DrawImage(src, dest, 0, 0, srcW, srcH, UnitPixel, &attrs);
}

BOOL GuDesignUnderlayInitGdiplus()
{
	if (g_gdiplusOk)
		return TRUE;
	GdiplusStartupInput input;
	const Status st = GdiplusStartup(&g_gdiplusToken, &input, NULL);
	g_gdiplusOk = (st == Ok);
	return g_gdiplusOk;
}

void GuDesignUnderlayShutdownGdiplus()
{
	GuDesignUnderlayClearCache();
	if (g_gdiplusToken != 0)
	{
		GdiplusShutdown(g_gdiplusToken);
		g_gdiplusToken = 0;
	}
	g_gdiplusOk = FALSE;
}

// Нарисовать подложку в прямоугольник дисплея (device-координаты).
//
// hdc — контекст кадра (буфер кадра, см. fixes.md 2.2); deviceRect — прямоугольник
// дисплея на холсте; underlayIndex — индекс записи в таблице UNDERLAY (.guip),
// kGuImageNone — не рисовать; bytes — байты этой записи (PNG/BMP/JPG как есть);
// resourcesRevision — ревизия таблицы ресурсов (вторая часть ключа кэша);
// transparencyPercent — 0 непрозрачно .. 100 невидимо; disabled — TRUE —
// подложка отключена в свойствах экрана.
//
// Основной путь (fixes.md 2.4): подготовленный ARGB-битмап того же размера, что
// deviceRect, выводится одним AlphaBlend 1:1 — без масштабирования и без
// GDI+/ColorMatrix на кадр. При частичной инвалидации (перетаскивание элемента)
// GDI сам обрежет вывод по клипу DC, поэтому стоимость кадра пропорциональна
// видимой полосе, а не площади дисплея.
void GuDrawScreenDesignUnderlay(
	HDC hdc,
	const CRect& deviceRect,
	UINT16 underlayIndex,
	const std::vector<BYTE>& bytes,
	UINT32 resourcesRevision,
	int transparencyPercent,
	BOOL disabled)
{
	if (disabled || underlayIndex == kGuImageNone || bytes.empty())
		return;
	if (!g_gdiplusOk || hdc == NULL)
		return;
	if (deviceRect.IsRectEmpty())
		return;

	// Нормализуем прозрачность: 0 — непрозрачно, 100 — невидимо (рисовать нечего).
	int t = transparencyPercent;
	if (t < 0)
		t = 0;
	if (t > 100)
		t = 100;
	if (t >= 100)
		return;

	// Декодированное изображение из кэша по ключу «индекс + ревизия таблицы».
	Bitmap* bmp = GetCachedBitmap(underlayIndex, bytes, resourcesRevision, FALSE);
	if (bmp == NULL)
		return;

	const int destW = deviceRect.Width();
	const int destH = deviceRect.Height();

	// Подготовленный растр под текущий размер дисплея на холсте (zoom).
	const PreparedUnderlay* prepared =
		GetPreparedUnderlay(bmp, underlayIndex, resourcesRevision, destW, destH, t);
	if (prepared == NULL)
	{
		// Слишком большой кадр/нет памяти — прежний путь с масштабированием на кадр.
		DrawUnderlayDirect(hdc, deviceRect, bmp, t);
		return;
	}

	// Один AlphaBlend без масштабирования: источник уже нужного размера,
	// прозрачность запечена в альфа-канал, пиксели премультиплированы.
	// SourceConstantAlpha = 255 — прозрачность уже в пикселях, второй раз её
	// применять нельзя (иначе возведение в квадрат и подложка бледнеет).
	BLENDFUNCTION bf;
	bf.BlendOp = AC_SRC_OVER;
	bf.BlendFlags = 0;
	bf.SourceConstantAlpha = 255;
	bf.AlphaFormat = AC_SRC_ALPHA;

	::AlphaBlend(
		hdc,
		deviceRect.left, deviceRect.top, destW, destH,
		prepared->hdc, 0, 0, prepared->width, prepared->height,
		bf);
}

// --- Фоновое изображение экрана: подготовка и вывод (plan.md §7.3) ---

// Собрать подготовленный растр фона экрана: картинка масштабируется под текущий
// зум канвы (натуральный размер × zoom/100) в 32-битную DIB-секцию.
//
// width/height — размер картинки в device-пикселях (уже умноженный на зум).
// Возвращает TRUE, если g_preparedBg готов к выводу; FALSE — подготовить нельзя
// (нет памяти или растр слишком велик), тогда вызывающий рисует прямым DrawImage.
static BOOL BuildPreparedBg(Bitmap* src, UINT16 index, UINT32 revision,
	int width, int height)
{
	ReleasePreparedBg();
	if (index == kGuImageNone || src == NULL || width <= 0 || height <= 0)
		return FALSE;

	// Ключ фиксируем ДО попытки: неудачу тоже кэшируем (bitmap == NULL), иначе
	// при слишком большом растре на каждом кадре снова выделялись бы сотни МБ.
	g_preparedBg.index = index;
	g_preparedBg.revision = revision;
	g_preparedBg.width = width;
	g_preparedBg.height = height;

	const size_t bytes = (size_t)width * (size_t)height * 4u;
	if (width > kMaxPreparedUnderlayDimension
		|| height > kMaxPreparedUnderlayDimension
		|| bytes > kMaxPreparedUnderlayBytes)
	{
		// Тот же предел, что у подложки: это такой же подготовленный растр.
		return FALSE;
	}

	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height;	// top-down: строка 0 — верхняя
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void* bits = NULL;
	HBITMAP hbm = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (hbm == NULL || bits == NULL)
	{
		if (hbm != NULL)
			::DeleteObject(hbm);
		return FALSE;
	}
	memset(bits, 0, bytes);

	// GDI+ рисует прямо в пиксели DIB-секции (обёртка Bitmap по внешней памяти).
	// Фон экрана на МК непрозрачный (RGB565), поэтому 32bpp RGB без альфы.
	BOOL ok = FALSE;
	{
		Bitmap dst(width, height, width * 4, PixelFormat32bppRGB, (BYTE*)bits);
		const INT srcW = (INT)src->GetWidth();
		const INT srcH = (INT)src->GetHeight();
		if (dst.GetLastStatus() == Ok && srcW > 0 && srcH > 0)
		{
			Graphics gfx(&dst);
			// Тот же алгоритм, что у подложки: подготовка не должна менять вид.
			gfx.SetInterpolationMode(InterpolationModeLowQuality);
			gfx.SetPixelOffsetMode(PixelOffsetModeHalf);
			gfx.DrawImage(src, Rect(0, 0, width, height), 0, 0, srcW, srcH, UnitPixel);
			ok = (dst.GetLastStatus() == Ok);
		}
	}
	if (!ok)
	{
		::DeleteObject(hbm);
		return FALSE;
	}

	// Memory-DC как источник BitBlt: битмап выбирается один раз, на кадр остаётся
	// один BitBlt. Порядок возврата oldBitmap важен при освобождении (см. Release).
	HDC hdcMem = ::CreateCompatibleDC(NULL);
	if (hdcMem == NULL)
	{
		::DeleteObject(hbm);
		return FALSE;
	}
	HGDIOBJ oldBmp = ::SelectObject(hdcMem, hbm);
	if (oldBmp == NULL || oldBmp == HGDI_ERROR)
	{
		::DeleteDC(hdcMem);
		::DeleteObject(hbm);
		return FALSE;
	}

	g_preparedBg.bitmap = hbm;
	g_preparedBg.hdc = hdcMem;
	g_preparedBg.oldBitmap = oldBmp;
	return TRUE;
}

// Отдать подготовленный растр фона, при необходимости пересобрав его.
// Ключ — индекс записи IMAGE + ревизия таблицы ресурсов + размер в device-пикселях
// (натуральный размер × zoom). Совпадение ключа при bitmap == NULL означает «этот
// вариант уже пробовали и не смогли» — повторять попытку на каждом кадре незачем.
static const PreparedBgImage* GetPreparedBg(Bitmap* src, UINT16 index,
	UINT32 revision, int width, int height)
{
	const BOOL keyMatches =
		g_preparedBg.index == index
		&& g_preparedBg.revision == revision
		&& g_preparedBg.width == width
		&& g_preparedBg.height == height;

	if (keyMatches)
		return (g_preparedBg.bitmap != NULL) ? &g_preparedBg : NULL;

	if (!BuildPreparedBg(src, index, revision, width, height))
		return NULL;
	return &g_preparedBg;
}

// Нарисовать фоновое изображение экрана (TG_SCREEN::bgimage) на холсте.
//
// Печать идёт от (0,0) в НАТУРАЛЬНОМ размере (масштабируется только зумом канвы),
// остаток обрезается краем дисплея — так же, как _tgui_DrawCimgBackground на МК.
// Подложка «Дизайн» ведёт себя иначе (растягивается под дисплей и полупрозрачна),
// поэтому это отдельная функция, а не режим подложки.
//
// hdc — контекст кадра; deviceRect — прямоугольник дисплея на холсте;
// imageIndex — индекс записи IMAGE; bytes — её байты; resourcesRevision — ревизия
// таблицы ресурсов (часть ключа кэша); zoomPercent — масштаб канвы, %.
void GuDrawScreenBgImage(
	HDC hdc,
	const CRect& deviceRect,
	UINT16 imageIndex,
	const std::vector<BYTE>& bytes,
	UINT32 resourcesRevision,
	int zoomPercent)
{
	if (imageIndex == kGuImageNone || bytes.empty() || hdc == NULL)
		return;
	if (!g_gdiplusOk || deviceRect.IsRectEmpty())
		return;

	Bitmap* bmp = GetCachedBitmap(imageIndex, bytes, resourcesRevision, TRUE);
	if (bmp == NULL)
		return;

	const INT srcW = (INT)bmp->GetWidth();
	const INT srcH = (INT)bmp->GetHeight();
	if (srcW <= 0 || srcH <= 0)
		return;

	int zoom = zoomPercent;
	if (zoom < 1)
		zoom = 1;
	if (zoom > 800)
		zoom = 800;
	const int destW = max(1, MulDiv(srcW, zoom, 100));
	const int destH = max(1, MulDiv(srcH, zoom, 100));

	const PreparedBgImage* prepared =
		GetPreparedBg(bmp, imageIndex, resourcesRevision, destW, destH);
	if (prepared != NULL)
	{
		// Обрезаем картинку краем дисплея: за его пределами на холсте серый фон,
		// и фон экрана туда попадать не должен.
		const int copyW = min(prepared->width, deviceRect.Width());
		const int copyH = min(prepared->height, deviceRect.Height());
		if (copyW > 0 && copyH > 0)
		{
			::BitBlt(hdc, deviceRect.left, deviceRect.top, copyW, copyH,
				prepared->hdc, 0, 0, SRCCOPY);
		}
		return;
	}

	// Запасной путь (растр не помещается в лимит памяти): GDI+ DrawImage с обрезкой
	// по прямоугольнику дисплея. Используется на очень больших зумах.
	Graphics gfx(hdc);
	gfx.SetInterpolationMode(InterpolationModeLowQuality);
	gfx.SetPixelOffsetMode(PixelOffsetModeHalf);
	gfx.SetClip(Rect(deviceRect.left, deviceRect.top,
		deviceRect.Width(), deviceRect.Height()));
	gfx.DrawImage(bmp, Rect(deviceRect.left, deviceRect.top, destW, destH),
		0, 0, srcW, srcH, UnitPixel);
}
