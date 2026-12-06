// GuProjectPath.cpp : относительные пути ресурсов проекта.

#include "stdafx.h"
#include "GuProjectPath.h"
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")

CString GuPathGetProjectDirectory(LPCTSTR projectGuipPath)
{
	if (projectGuipPath == NULL || projectGuipPath[0] == 0)
		return CString();

	TCHAR dir[MAX_PATH];
	_tcsncpy_s(dir, projectGuipPath, _TRUNCATE);
	if (!PathRemoveFileSpec(dir))
		return CString();
	return CString(dir);
}

// Получить полный нормализованный путь; при ошибке — исходная строка.
static void GuPathToFull(LPCTSTR input, CString& outFull)
{
	if (input == NULL || input[0] == 0)
	{
		outFull.Empty();
		return;
	}
	TCHAR full[MAX_PATH];
	const DWORD n = GetFullPathName(input, MAX_PATH, full, NULL);
	if (n == 0 || n >= MAX_PATH)
		outFull = input;
	else
		outFull = full;
}

BOOL GuPathMakeRelativeToProjectDir(LPCTSTR projectGuipPath, LPCTSTR inputPath, CString& outRelative)
{
	outRelative.Empty();
	if (inputPath == NULL || inputPath[0] == 0)
		return TRUE;

	CString fullInput;
	GuPathToFull(inputPath, fullInput);

	CString baseFull;
	const CString projectDir = GuPathGetProjectDirectory(projectGuipPath);
	if (projectDir.IsEmpty())
	{
		TCHAR cwd[MAX_PATH];
		if (GetCurrentDirectory(MAX_PATH, cwd) == 0)
		{
			outRelative = fullInput;
			return TRUE;
		}
		GuPathToFull(cwd, baseFull);
	}
	else
		GuPathToFull(projectDir, baseFull);

	TCHAR rel[MAX_PATH];
	if (PathRelativePathTo(
		rel,
		baseFull,
		FILE_ATTRIBUTE_DIRECTORY,
		fullInput,
		FILE_ATTRIBUTE_NORMAL))
	{
		outRelative = rel;
		return TRUE;
	}

	// Разные тома — в .guip остаётся полный путь (редкий случай).
	outRelative = fullInput;
	return TRUE;
}

BOOL GuPathResolveFromProjectDir(LPCTSTR projectGuipPath, LPCTSTR storedPath, CString& outAbsolute)
{
	outAbsolute.Empty();
	if (storedPath == NULL || storedPath[0] == 0)
		return TRUE;

	if (!PathIsRelative(storedPath))
	{
		GuPathToFull(storedPath, outAbsolute);
		return TRUE;
	}

	const CString projectDir = GuPathGetProjectDirectory(projectGuipPath);
	TCHAR combined[MAX_PATH];
	if (projectDir.IsEmpty())
	{
		if (GetFullPathName(storedPath, MAX_PATH, combined, NULL) == 0)
			return FALSE;
		outAbsolute = combined;
		return TRUE;
	}

	if (PathCombine(combined, projectDir, storedPath) == NULL)
		return FALSE;
	GuPathToFull(combined, outAbsolute);
	return TRUE;
}