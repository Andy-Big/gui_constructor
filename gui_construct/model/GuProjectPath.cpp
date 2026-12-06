// GuProjectPath.cpp : относительные пути ресурсов проекта.

#include "stdafx.h"
#include "GuProjectPath.h"
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")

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

void GuPathSanitizeRelativeForStorage(CString& relativePath)
{
	relativePath.Trim();
	relativePath.Remove(_T('\r'));
	relativePath.Remove(_T('\n'));
	relativePath.Replace(_T('/'), _T('\\'));
	while (relativePath.GetLength() >= 2 && relativePath[0] == _T('.')
		&& (relativePath[1] == _T('\\') || relativePath[1] == _T('/')))
	{
		relativePath = relativePath.Mid(2);
	}
	relativePath.Trim();
}

CString GuPathGetProjectDirectory(LPCTSTR projectGuipPath)
{
	if (projectGuipPath == NULL || projectGuipPath[0] == 0)
		return CString();

	CString fullGuip;
	if (!GuPathNormalizeGuipFilePath(projectGuipPath, fullGuip))
	{
		TCHAR dir[MAX_PATH];
		_tcsncpy_s(dir, projectGuipPath, _TRUNCATE);
		if (!PathRemoveFileSpec(dir))
			return CString();
		return CString(dir);
	}

	TCHAR dir[MAX_PATH];
	_tcsncpy_s(dir, fullGuip, _TRUNCATE);
	if (!PathRemoveFileSpec(dir))
		return CString();
	TCHAR dirFull[MAX_PATH];
	if (GetFullPathName(dir, MAX_PATH, dirFull, NULL) != 0)
		return CString(dirFull);
	return CString(dir);
}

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

// База для resolve/normalize: каталог .guip или каталог exe, если проект ещё не сохранён.
static CString GuPathGetAssetBaseDirectory(LPCTSTR projectGuipPath)
{
	const CString projectDir = GuPathGetProjectDirectory(projectGuipPath);
	if (!projectDir.IsEmpty())
		return projectDir;
	return GuPathGetExecutableDirectory();
}

// Получить полный нормализованный путь; при ошибке — исходная строка.
// Истинно абсолютный путь (диск или UNC). ".\\foo" — не абсолютный, база .guip обязательна.
static BOOL GuPathIsAbsoluteStoragePath(LPCTSTR path)
{
	if (path == NULL || path[0] == 0)
		return FALSE;
	if (PathIsUNC(path))
		return TRUE;
	if (_tcsncmp(path, _T("\\\\?\\"), 4) == 0)
		return TRUE;
	if (_tcslen(path) >= 2 && path[1] == _T(':'))
	{
		const TCHAR c0 = path[0];
		if ((c0 >= _T('A') && c0 <= _T('Z')) || (c0 >= _T('a') && c0 <= _T('z')))
			return TRUE;
	}
	return FALSE;
}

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

BOOL GuPathAbsoluteFromProjectDir(LPCTSTR projectGuipPath, LPCTSTR path, CString& outAbsolute)
{
	outAbsolute.Empty();
	if (path == NULL || path[0] == 0)
		return TRUE;

	if (GuPathIsAbsoluteStoragePath(path))
	{
		GuPathToFull(path, outAbsolute);
		return TRUE;
	}
	return GuPathResolveFromProjectDir(projectGuipPath, path, outAbsolute);
}

BOOL GuPathMakeRelativeToProjectDir(LPCTSTR projectGuipPath, LPCTSTR inputPath, CString& outRelative)
{
	outRelative.Empty();
	if (inputPath == NULL || inputPath[0] == 0)
		return TRUE;

	CString fullInput;
	if (!GuPathAbsoluteFromProjectDir(projectGuipPath, inputPath, fullInput))
	{
		GuPathToFull(inputPath, fullInput);
	}

	CString baseFull;
	const CString baseDir = GuPathGetAssetBaseDirectory(projectGuipPath);
	if (baseDir.IsEmpty())
	{
		outRelative = fullInput;
		return TRUE;
	}
	GuPathToFull(baseDir, baseFull);

	TCHAR rel[MAX_PATH];
	if (PathRelativePathTo(
		rel,
		baseFull,
		FILE_ATTRIBUTE_DIRECTORY,
		fullInput,
		FILE_ATTRIBUTE_NORMAL))
	{
		outRelative = rel;
		GuPathSanitizeRelativeForStorage(outRelative);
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

	if (GuPathIsAbsoluteStoragePath(storedPath))
	{
		GuPathToFull(storedPath, outAbsolute);
		return TRUE;
	}

	CString relStored = storedPath;
	GuPathSanitizeRelativeForStorage(relStored);

	const CString baseDir = GuPathGetAssetBaseDirectory(projectGuipPath);
	TCHAR combined[MAX_PATH];
	if (baseDir.IsEmpty())
	{
		if (GetFullPathName(relStored, MAX_PATH, combined, NULL) == 0)
			return FALSE;
		outAbsolute = combined;
		return TRUE;
	}

	CString merged;
	merged.Format(_T("%s\\%s"), (LPCTSTR)baseDir, (LPCTSTR)relStored);
	if (GetFullPathName(merged, MAX_PATH, combined, NULL) == 0)
	{
		if (PathCombine(combined, baseDir, relStored) == NULL)
			return FALSE;
		GuPathToFull(combined, outAbsolute);
	}
	else
		outAbsolute = combined;
	return TRUE;
}