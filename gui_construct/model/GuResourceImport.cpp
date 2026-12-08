// GuResourceImport.cpp : чтение файлов изображений и сравнение содержимого ресурсов.

#include "stdafx.h"
#include "GuResourceImport.h"
#include "GuIdentifier.h"
#include "GuFileTrace.h"
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")

namespace
{

// Максимальный размер файла изображения: поле длины блоба в .guip — UINT32 (§7.2),
// больше 4 ГБ записать нельзя. Отдельного «лимита размера» подложки нет (plan.md §7.4),
// но и выделять память под заведомо неверную длину не нужно.
static const ULONGLONG kMaxImageFileBytes = 0xFFFFFFFFull;

// Определить формат изображения по первым байтам файла (сигнатура, а не расширение:
// пользователь может выбрать .png с неверным именем — декодеру важен только формат).
// bytes — содержимое файла; возвращает GuImageFormat_Unknown, если сигнатура не распознана.
static UINT8 DetectImageFormat(const std::vector<BYTE>& bytes)
{
	if (bytes.size() >= 2 && bytes[0] == 'B' && bytes[1] == 'M')
		return GuImageFormat_Bmp;
	if (bytes.size() >= 8
		&& bytes[0] == 0x89 && bytes[1] == 'P' && bytes[2] == 'N' && bytes[3] == 'G'
		&& bytes[4] == 0x0D && bytes[5] == 0x0A && bytes[6] == 0x1A && bytes[7] == 0x0A)
		return GuImageFormat_Png;
	if (bytes.size() >= 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF)
		return GuImageFormat_Jpeg;
	return GuImageFormat_Unknown;
}

// Имя ресурса из пути: стем файла, приведённый к политике идентификатора C
// (GuIdentifierSanitize транслитерирует кириллицу и заменяет недопустимые символы).
// fallback («image»/«underlay») используется, если из имени ничего не осталось.
static CString NameFromFilePath(LPCTSTR path, LPCTSTR fallback)
{
	const LPCTSTR fileName = PathFindFileName(path);
	CString stem = (fileName != NULL) ? fileName : CString();
	const int dot = stem.ReverseFind(_T('.'));
	if (dot > 0)
		stem = stem.Left(dot);
	return GuIdentifierSanitize(stem, fallback);
}

// Записать причину отказа в errorText (если он передан) и в журнал.
static BOOL FailImageRead(LPCTSTR path, LPCTSTR reason, CString* errorText)
{
	if (errorText != NULL)
	{
		errorText->Format(_T("Файл «%s»: %s"), path != NULL ? path : _T("?"), reason);
	}
	GuFileTraceWriteF(_T("[imageimport] FAIL reason=%s path=%s"),
		reason != NULL ? reason : _T("?"), path != NULL ? path : _T("?"));
	return FALSE;
}

} // namespace

BOOL GuResourceReadImageFile(LPCTSTR path, GuImageResource& outImage, CString* errorText)
{
	outImage.m_name.Empty();
	outImage.m_format = GuImageFormat_Unknown;
	outImage.m_bytes.clear();
	if (errorText != NULL)
		errorText->Empty();
	if (path == NULL || path[0] == 0)
		return FailImageRead(path, _T("пустой путь"), errorText);

	// Изображение НЕ перекодируется: байты файла сохраняются как есть (plan.md §7.4).
	// shareDenyNone — не мешать внешним редакторам; файл читается целиком за один раз.
	CFile file;
	if (!file.Open(path, CFile::modeRead | CFile::shareDenyNone | CFile::typeBinary))
		return FailImageRead(path, _T("не удалось открыть файл"), errorText);

	const ULONGLONG length = file.GetLength();
	if (length == 0 || length > kMaxImageFileBytes)
	{
		file.Close();
		return FailImageRead(path, _T("файл пустой или слишком большой"), errorText);
	}

	// Длина проверена ДО выделения памяти (защита от «бомбы»/битой длины).
	outImage.m_bytes.resize((size_t)length);
	const UINT read = file.Read(&outImage.m_bytes[0], (UINT)length);
	file.Close();
	if (read != (UINT)length)
	{
		outImage.m_bytes.clear();
		return FailImageRead(path, _T("не удалось прочитать файл"), errorText);
	}

	const UINT8 format = DetectImageFormat(outImage.m_bytes);
	if (format == GuImageFormat_Unknown)
	{
		outImage.m_bytes.clear();
		return FailImageRead(path, _T("формат не поддерживается (нужен BMP, PNG или JPEG)"), errorText);
	}
	outImage.m_format = format;
	outImage.m_name = NameFromFilePath(path, _T("image"));

	GuFileTraceWriteF(_T("[imageimport] OK name=%s format=%u bytes=%u path=%s"),
		(LPCTSTR)outImage.m_name, (unsigned)format, (unsigned)length, path);
	return TRUE;
}

BOOL GuResourceImagesEqual(const GuImageResource& a, const GuImageResource& b)
{
	if (a.m_bytes.size() != b.m_bytes.size())
		return FALSE;
	if (a.m_bytes.empty())
		return TRUE;
	return memcmp(&a.m_bytes[0], &b.m_bytes[0], a.m_bytes.size()) == 0;
}

BOOL GuResourceFontsEqual(const GuLcdUiFontBitmap& a, const GuLcdUiFontBitmap& b)
{
	if (a.GetHeight() != b.GetHeight())
		return FALSE;
	if (a.GetSymCount() != b.GetSymCount())
		return FALSE;
	if (a.GetWidthTable() != b.GetWidthTable())
		return FALSE;
	return a.GetData() == b.GetData();
}
