// GuProjectPath.cpp : служебные пути приложения (см. GuProjectPath.h).
//
// Внешних путей к ресурсам в v17 нет, поэтому здесь только две утилиты:
// нормализация пути `.guip` и каталог exe (для журнала диагностики).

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
