// GuProjectPath.cpp : служебные пути приложения (см. GuProjectPath.h).
//
// Внешних путей к ресурсам в v17 нет, поэтому здесь утилиты, не относящиеся
// к ресурсам: нормализация пути `.guip`, нормализация каталогов стартовых папок
// диалогов (.guip v22), каталог exe (для журнала диагностики).

#include "stdafx.h"
#include "GuProjectPath.h"
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")

// Полный нормализованный путь к файлу .guip.
// path — путь из диалога открытия/сохранения (обычно абсолютный, но может быть
// относительным к текущему каталогу процесса); outFullGuip — результат.
// Возвращает TRUE при успехе; FALSE — если путь пуст или длиннее MAX_PATH.
BOOL GuPathNormalizeGuipFilePath(LPCTSTR path, CString& outFullGuip)
{
	outFullGuip.Empty();
	if (path == NULL || path[0] == 0)
		return FALSE;

	TCHAR full[MAX_PATH];
	const DWORD n = GetFullPathName(path, MAX_PATH, full, NULL);
	if (n == 0 || n >= MAX_PATH)
		return FALSE;
	outFullGuip = full;
	return TRUE;
}

// Убрать завершающие разделители каталога, сохранив корень тома ("C:\\").
// path — абсолютный путь (меняется на месте); '/' приводятся к '\\'.
static void TrimFolderTrailingSeparators(CString& path)
{
	path.Replace(_T('/'), _T('\\'));
	while (path.GetLength() > 1 && path[path.GetLength() - 1] == _T('\\'))
	{
		// "C:\\" — корень тома: без завершающего '\\' путь стал бы относительным "C:".
		if (path.GetLength() == 3 && path[1] == _T(':'))
			break;
		path.Delete(path.GetLength() - 1);
	}
}

// Нормализовать каталог к абсолютному пути без завершающего '\\'
// (корень тома сохраняет '\\'). Путь из диалога обычно уже абсолютный; функция
// приводит относительные пути к текущему каталогу процесса и убирает хвостовые
// разделители, чтобы одинаковые папки сравнивались и писались одинаково.
BOOL GuPathNormalizeFolder(LPCTSTR folder, CString& outFolder)
{
	outFolder.Empty();
	if (folder == NULL || folder[0] == 0)
		return FALSE;

	TCHAR full[MAX_PATH];
	const DWORD n = GetFullPathName(folder, MAX_PATH, full, NULL);
	if (n == 0 || n >= MAX_PATH)
		return FALSE;
	outFolder = full;
	TrimFolderTrailingSeparators(outFolder);
	return !outFolder.IsEmpty();
}

// Выделить каталог из пути файла: полный абсолютный путь родительской папки.
BOOL GuPathGetContainingDirectory(LPCTSTR filePath, CString& outDir)
{
	outDir.Empty();
	if (filePath == NULL || filePath[0] == 0)
		return FALSE;

	TCHAR full[MAX_PATH];
	const DWORD n = GetFullPathName(filePath, MAX_PATH, full, NULL);
	if (n == 0 || n >= MAX_PATH)
		return FALSE;

	CString path(full);
	path.Replace(_T('/'), _T('\\'));
	// Отделяем последний компонент (имя файла): всё до последнего '\\' — каталог.
	const int slash = path.ReverseFind(_T('\\'));
	if (slash < 0)
		return FALSE;
	if (slash == 0)
		outDir = _T("\\");
	else if (slash == 2 && path[1] == _T(':'))
		outDir = path.Left(3);	// корень тома "C:\\"
	else
		outDir = path.Left(slash);
	return !outDir.IsEmpty();
}

// Каталог exe конструктора без завершающего '\\'; пустая строка при ошибке.
CString GuPathGetExecutableDirectory()
{
	TCHAR modulePath[MAX_PATH];
	const DWORD n = GetModuleFileName(NULL, modulePath, MAX_PATH);
	if (n == 0 || n >= MAX_PATH)
		return CString();
	if (!PathRemoveFileSpec(modulePath))
		return CString();
	return CString(modulePath);
}
