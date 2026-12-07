// GuDesignUnderlayDraw.cpp : отрисовка PNG/JPG/BMP подложки экрана (GDI+).
//
// Вывод подложки (fixes.md 2.4):
//   - масштабирование картинки под размер дисплея на холсте и применение
//     прозрачности выполняются ОДИН раз, когда меняется ключ, и складываются в
//     32-битный ARGB-битмап (DIB-секция, премультиплированная альфа);
//   - кадр выводит этот битмап одним AlphaBlend БЕЗ масштабирования (быстрый путь
//     GDI). Раньше на каждый paint шёл Graphics::DrawImage с ColorMatrix и
//     InterpolationModeLowQuality по всему дисплею — при drag это самый дорогой
//     вызов после заливки элементов, плюс Graphics/ImageAttributes/ColorMatrix
//     создавались заново на каждый кадр;
//   - ключ подготовленного битмапа — путь + ftLastWriteTime файла + прозрачность +
//     размер дисплея в device-пикселях (зависит от zoom). Это ровно те величины,
//     от которых зависит содержимое: правка файла внешним редактором, смена
//     экрана (путь), ползунок прозрачности и zoom пересобирают битмап, а
//     перетаскивание элементов — нет.
//   - Если подготовленный битмап держать нельзя (zoom 400–800 % на большом
//     дисплее — сотни мегабайт), остаётся прежний прямой путь DrawImage:
//     он дороже на кадр, но такие масштабы нужны для осмотра, а не для drag.
//
// Кэш подложек (fixes.md P2.20):
//   - ключ записи — абсолютный путь + ftLastWriteTime файла, поэтому правка PNG/BMP
//     внешним редактором подхватывается на следующем кадре (раньше путь был
//     единственным ключом, и картинка «не обновлялась» до смены пути/перезапуска);
//   - кэш хранит НЕСКОЛЬКО записей: переключение экранов A → B → A больше не
//     декодирует A повторно (раньше была одна запись на всё приложение);
//   - файл читается в память и отдаётся GDI+ через поток (CreateStreamOnHGlobal):
//     Bitmap::FromFile удерживает файл открытым, пока жива картинка, и внешний
//     редактор не мог перезаписать подложку;
//   - неудачная загрузка тоже кэшируется по тому же ключу, иначе битый/недописанный
//     файл пытался бы декодироваться на каждом кадре.

#include "stdafx.h"
#include "GuDesignUnderlayDraw.h"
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

// Запись кэша подложки: одно изображение с ключом «путь + время изменения».
struct UnderlayCacheEntry
{
	CString   path;			// абсолютный путь к файлу подложки
	FILETIME  writeTime;	// ftLastWriteTime файла на момент загрузки (часть ключа)
	Bitmap*   bitmap;		// декодированное изображение; NULL — загрузка уже провалилась
	IStream*  stream;		// поток, из которого прочитан bitmap (держать живым, см. LoadBitmap…)
	size_t    approxBytes;	// приблизительный объём растра в памяти (w*h*4), для лимита
	ULONGLONG lastUseTick;	// GetTickCount64 последнего обращения (для вытеснения LRU)
};

// Кэш подложек: по записи на экран (путь у каждого экрана свой).
static std::vector<UnderlayCacheEntry> g_underlayCache;

// Пределы кэша: вытесняем самые давние записи, чтобы подложки многих экранов
// не съели память (1920×1080 ARGB ≈ 8 МБ на подложку).
static const size_t kMaxCachedUnderlayBytes = 64u * 1024u * 1024u;	// 64 МБ
static const size_t kMaxCachedUnderlayCount = 8;					// записей

// Предел размера файла подложки, который готовы прочитать целиком, байт.
static const ULONGLONG kMaxUnderlayFileBytes = 64ull * 1024ull * 1024ull;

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
	CString	 path;					// абсолютный путь источника (часть ключа)
	FILETIME writeTime;				// ftLastWriteTime файла (часть ключа; 0 — кэша нет)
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

// Время последнего изменения файла; FALSE — файла нет/нет доступа.
static BOOL GetFileLastWriteTime(LPCTSTR path, FILETIME& outTime)
{
	WIN32_FILE_ATTRIBUTE_DATA fad;
	if (path == NULL || path[0] == 0)
		return FALSE;
	if (!GetFileAttributesEx(path, GetFileExInfoStandard, &fad))
		return FALSE;
	outTime = fad.ftLastWriteTime;
	return TRUE;
}

// Сравнить два FILETIME (побайтово: для ключа кэша этого достаточно).
static BOOL FileTimeEqual(const FILETIME& a, const FILETIME& b)
{
	return a.dwLowDateTime == b.dwLowDateTime && a.dwHighDateTime == b.dwHighDateTime;
}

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
	g_prepared.path.Empty();
	g_prepared.writeTime.dwLowDateTime = 0;
	g_prepared.writeTime.dwHighDateTime = 0;
	g_prepared.transparencyPercent = 0;
	g_prepared.width = 0;
	g_prepared.height = 0;
	g_prepared.approxBytes = 0;
}

void GuDesignUnderlayClearCache()
{
	ReleasePrepared();
	for (size_t i = 0; i < g_underlayCache.size(); ++i)
		ReleaseEntry(g_underlayCache[i]);
	g_underlayCache.clear();
}

// Прочитать файл целиком в память.
// outBytes — выходной буфер; прежнее содержимое очищается.
// Возвращает TRUE, если файл прочитан полностью.
static BOOL ReadFileBytes(LPCTSTR path, std::vector<BYTE>& outBytes)
{
	outBytes.clear();
	if (path == NULL || path[0] == 0)
		return FALSE;

	CFile file;
	// shareDenyNone: не мешать внешнему редактору (сам файл остаётся открытым лишь
	// на время чтения — картинка дальше живёт в памяти, а не в файле).
	if (!file.Open(path, CFile::modeRead | CFile::shareDenyNone))
		return FALSE;

	const ULONGLONG length = file.GetLength();
	if (length == 0 || length > kMaxUnderlayFileBytes)
		return FALSE;

	outBytes.resize((size_t)length);
	const UINT read = file.Read(&outBytes[0], (UINT)length);
	return read == (UINT)length;
}

// Загрузить изображение из файла без удержания файла на диске.
// outStream — поток, который ОБЯЗАН жить, пока жив возвращённый Bitmap (GDI+ может
//             обращаться к нему при декодировании/отрисовке); владение переходит
//             вызывающему (кэшу). При ошибке — NULL.
// outApproxBytes — оценка памяти растра (w*h*4), 0 при ошибке.
// Возвращает NULL, если файл не читается или это не поддерживаемое изображение.
static Bitmap* LoadBitmapFromFileNoLock(LPCTSTR path, IStream*& outStream, size_t& outApproxBytes)
{
	outStream = NULL;
	outApproxBytes = 0;

	std::vector<BYTE> bytes;
	if (!ReadFileBytes(path, bytes))
		return NULL;

	// Байты копируются в HGLOBAL: CreateStreamOnHGlobal с fDeleteOnRelease = TRUE
	// освободит память при Release() потока.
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

// Найти в кэше или загрузить изображение подложки по абсолютному пути.
// Ключ — путь + время изменения файла: правка файла на диске или смена пути
// автоматически приводят к перезагрузке нужной записи.
// outWriteTime — время изменения файла, по которому получена запись (нужно второй
//               половине кэша — подготовленному битмапу, fixes.md 2.4); при ошибке
//               обнуляется.
// Возвращает NULL, если файл недоступен/не является изображением (это тоже
// кэшируется по ключу, чтобы не пытаться декодировать его каждый кадр).
static Bitmap* GetCachedBitmap(LPCTSTR path, FILETIME& outWriteTime)
{
	outWriteTime.dwLowDateTime = 0;
	outWriteTime.dwHighDateTime = 0;
	if (path == NULL || path[0] == 0)
		return NULL;

	// Время изменения — первая часть ключа. Нет файла — рисовать нечего,
	// а закэшированную копию (уже не существующего файла) держать незачем.
	FILETIME ft;
	if (!GetFileLastWriteTime(path, ft))
	{
		for (size_t i = 0; i < g_underlayCache.size(); )
		{
			if (g_underlayCache[i].path.CompareNoCase(path) == 0)
			{
				ReleaseEntry(g_underlayCache[i]);
				g_underlayCache.erase(g_underlayCache.begin() + (ptrdiff_t)i);
				continue;
			}
			++i;
		}
		return NULL;
	}

	// 1) Ищем запись по пути; сравниваем и время файла.
	for (size_t i = 0; i < g_underlayCache.size(); ++i)
	{
		UnderlayCacheEntry& entry = g_underlayCache[i];
		if (entry.path.CompareNoCase(path) != 0)
			continue;
		if (!FileTimeEqual(entry.writeTime, ft))
		{
			// Файл перезаписан — старую картинку (или запомненную ошибку) выбрасываем,
			// чтобы ниже загрузить актуальную версию.
			ReleaseEntry(entry);
			g_underlayCache.erase(g_underlayCache.begin() + (ptrdiff_t)i);
			break;
		}
		entry.lastUseTick = ::GetTickCount64();
		outWriteTime = entry.writeTime;
		return entry.bitmap;	// NULL — эту версию файла уже пробовали загрузить
	}

	// 2) Новая запись: путь + время + декодированное изображение (или NULL при сбое).
	UnderlayCacheEntry newEntry;
	newEntry.path = path;
	newEntry.writeTime = ft;
	newEntry.lastUseTick = ::GetTickCount64();
	newEntry.bitmap = LoadBitmapFromFileNoLock(path, newEntry.stream, newEntry.approxBytes);
	g_underlayCache.push_back(newEntry);

	Bitmap* loaded = g_underlayCache.back().bitmap;
	TrimCache();	// загруженная запись — самая свежая, вытеснение её не тронет
	if (loaded != NULL)
		outWriteTime = ft;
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
// path — абсолютный путь (часть ключа); ft — время изменения файла (часть ключа);
// width/height — размер дисплея в device-пикселях на холсте (зависит от zoom);
// transparencyPercent — 0..99.
// Возвращает TRUE, если g_prepared готов к AlphaBlend; FALSE — подготовить нельзя
// (слишком большой кадр/нет памяти), вызывающий рисует прямым путём DrawImage.
static BOOL BuildPrepared(Bitmap* src, LPCTSTR path, const FILETIME& ft,
	int width, int height, int transparencyPercent)
{
	ReleasePrepared();
	if (path == NULL || width <= 0 || height <= 0)
		return FALSE;

	// Ключ фиксируем ДО попытки подготовки: неудачу тоже кэшируем по ключу (как и
	// ошибку декодирования в кэше P2.20). Иначе при слишком большом растре или
	// нехватке памяти мы бы на каждом кадре снова пытались выделить сотни мегабайт —
	// признак «растр не готов» (bitmap == NULL) при совпадении ключа сразу
	// отправляет вызывающего на прямой путь DrawImage.
	g_prepared.path = path;
	g_prepared.writeTime = ft;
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

	// Ключ (путь/время/прозрачность/размер) уже зафиксирован выше — здесь только
	// то, что делает запись пригодной к выводу.
	g_prepared.bitmap = hbm;
	g_prepared.hdc = hdcMem;
	g_prepared.oldBitmap = oldBmp;
	g_prepared.approxBytes = bytes;

	// Одна строка на пересборку (смена пути/файла/прозрачности/zoom), а не на кадр:
	// по ней проверяется, что в кадре drag подложка не пересчитывается.
	GuFileTraceWriteF(
		_T("[underlay] prepared %dx%d transparency=%d%% (%u MB) path=%s"),
		width, height, transparencyPercent,
		(unsigned)(bytes / (1024u * 1024u)), path);
	return TRUE;
}

// Отдать подготовленный битмап подложки, при необходимости пересобрав его.
//
// Ключ — путь + ftLastWriteTime файла + прозрачность + размер дисплея (device px,
// зависит от zoom). Все величины приходят из вызывающего кода, поэтому пересборка
// происходит только при реальном изменении картинки или её настройки, а не на
// каждом кадре. Возвращает NULL, если подготовить нельзя (слишком большой растр,
// нет памяти) — тогда вызывающий рисует прямым путём DrawImage.
static const PreparedUnderlay* GetPreparedUnderlay(Bitmap* src, LPCTSTR path,
	const FILETIME& ft, int width, int height, int transparencyPercent)
{
	// Попадание по всем четырём частям ключа. Совпадение ключа при bitmap == NULL
	// означает «этот вариант уже пробовали и подготовить не удалось» — повторять
	// попытку на каждом кадре незачем (см. BuildPrepared).
	const BOOL keyMatches =
		g_prepared.path.CompareNoCase(path) == 0
		&& g_prepared.width == width
		&& g_prepared.height == height
		&& g_prepared.transparencyPercent == transparencyPercent
		&& FileTimeEqual(g_prepared.writeTime, ft);

	if (keyMatches)
		return (g_prepared.bitmap != NULL) ? &g_prepared : NULL;

	if (!BuildPrepared(src, path, ft, width, height, transparencyPercent))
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
// дисплея на холсте; imagePath — абсолютный путь к файлу подложки (пусто — не
// рисовать); transparencyPercent — 0 непрозрачно .. 100 невидимо; disabled — TRUE —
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
	LPCTSTR imagePath,
	int transparencyPercent,
	BOOL disabled)
{
	if (disabled || imagePath == NULL || imagePath[0] == 0)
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

	// Декодированное изображение из кэша по ключу «путь + ftLastWriteTime».
	FILETIME ft;
	Bitmap* bmp = GetCachedBitmap(imagePath, ft);
	if (bmp == NULL)
		return;

	const int destW = deviceRect.Width();
	const int destH = deviceRect.Height();

	// Подготовленный растр под текущий размер дисплея на холсте (zoom).
	const PreparedUnderlay* prepared =
		GetPreparedUnderlay(bmp, imagePath, ft, destW, destH, t);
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
