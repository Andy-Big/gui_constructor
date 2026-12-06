// GuProjectPath.h : пути к внешним файлам проекта (§7.1 plan.md).
//
// Сохранённый .guip: относительные пути в модели и в файле — от каталога .guip.
// Новый несохранённый проект (m_path пуст): относительные пути — от каталога exe конструктора.
// При Save / «Сохранить как» GuProject::SaveToFile пересчитывает все пути к новому каталогу .guip.

#pragma once

// Каталог, в котором лежит файл проекта (без завершающего '\\'); пусто — путь .guip не задан.
CString GuPathGetProjectDirectory(LPCTSTR projectGuipPath);

// Каталог исполняемого файла конструктора (gui_construct.exe), без завершающего '\\'.
CString GuPathGetExecutableDirectory();

// Полный нормализованный путь к файлу .guip (для m_path после Open/Save As).
BOOL GuPathNormalizeGuipFilePath(LPCTSTR path, CString& outFullGuip);

// Очистка строки для хранения: убрать ведущие ".\\", слэши; "fonts" вместо ".\\fonts" (не трогает "..\\").
void GuPathSanitizeRelativeForStorage(CString& relativePath);

// Преобразовать путь из диалога (часто абсолютный) в относительный к каталогу .guip.
// При другом диске или ошибке может остаться полный путь (см. plan.md).
// outRelative — результат; TRUE при успешной обработке (в т.ч. пустой input).
BOOL GuPathMakeRelativeToProjectDir(LPCTSTR projectGuipPath, LPCTSTR inputPath, CString& outRelative);

// Собрать абсолютный путь для открытия файла по сохранённой строке.
BOOL GuPathResolveFromProjectDir(LPCTSTR projectGuipPath, LPCTSTR storedPath, CString& outAbsolute);

// Абсолютный путь к ресурсу: относительные строки — от базы resolve (§7.1), не от CWD процесса.
BOOL GuPathAbsoluteFromProjectDir(LPCTSTR projectGuipPath, LPCTSTR path, CString& outAbsolute);