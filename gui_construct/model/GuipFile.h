// GuipFile.h : чтение и запись бинарного файла проекта .guip.

#pragma once

class GuProject;

// Загрузить проект из файла path (форматы v1..v7).
// Возвращает TRUE при успехе; при ошибке проект остаётся частично заполненным,
// поэтому вызывающий (GuProject::LoadFromFile) сбрасывает состояние.
BOOL GuipLoadFile(GuProject& project, LPCTSTR path);

// Сохранить проект в файл path в актуальной версии формата (v7).
// Возвращает FALSE, если файл не удалось открыть или записать данные.
BOOL GuipSaveFile(const GuProject& project, LPCTSTR path);
