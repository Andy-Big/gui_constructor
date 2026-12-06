// GuProjectPath.h : пути к внешним файлам относительно каталога .guip.
//
// В модели и в файле .guip хранятся относительные пути (обратные слэши Windows).
// Для чтения файлов с диска — GuPathResolveFromProjectDir / GuProject::ResolveAssetPath.

#pragma once

// Каталог, в котором лежит файл проекта (без завершающего '\\'); пусто — путь .guip не задан.
CString GuPathGetProjectDirectory(LPCTSTR projectGuipPath);

// Преобразовать путь из диалога (часто абсолютный) в относительный к каталогу .guip.
// При другом диске или ошибке может остаться полный путь (см. plan.md).
// outRelative — результат; TRUE при успешной обработке (в т.ч. пустой input).
BOOL GuPathMakeRelativeToProjectDir(LPCTSTR projectGuipPath, LPCTSTR inputPath, CString& outRelative);

// Собрать абсолютный путь для открытия файла по сохранённой строке.
BOOL GuPathResolveFromProjectDir(LPCTSTR projectGuipPath, LPCTSTR storedPath, CString& outAbsolute);