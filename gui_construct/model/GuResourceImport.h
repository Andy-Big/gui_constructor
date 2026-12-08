// GuResourceImport.h : подготовка ресурсов к импорту (чтение файлов, имена, сравнение).
//
// Импорт в модели (§7.4 plan.md) состоит из двух шагов на каждый файл:
//  1) разбор файла в память (здесь): шрифт — GuLcdUiFontParserLoadFile, изображение —
//     GuResourceReadImageFile. Имя ресурса задаёт импорт, пользователь его не меняет;
//  2) применение к таблицам проекта (GuProject::ImportFont/ImportImage/ImportUnderlay),
//     где решается, новое это имя или замена, и нужна ли она вообще (равное содержимое).
// Разделение нужно, чтобы до применения показать пользователю подтверждение замены:
// файл читается один раз, а решение принимается после диалога.

#pragma once

#include "GuResources.h"

// Прочитать файл изображения (BMP/PNG/JPEG) в память «как есть».
// path — полный путь к файлу; outImage — имя (стем файла через GuIdentifierSanitize),
// формат (по сигнатуре) и байты файла без перекодирования.
// errorText — необязательное описание причины отказа по-русски.
// Возвращает TRUE при успехе; FALSE — файл не читается, пуст или формат не распознан.
BOOL GuResourceReadImageFile(LPCTSTR path, GuImageResource& outImage, CString* errorText = NULL);

// Сравнить содержимое двух изображений (байты файла). Имена не учитываются.
BOOL GuResourceImagesEqual(const GuImageResource& a, const GuImageResource& b);

// Сравнить содержимое двух растров шрифта (height, таблица ширин, байты глифов).
// Нужно для «повторный импорт с тем же именем и равным содержимым — молча».
BOOL GuResourceFontsEqual(const GuLcdUiFontBitmap& a, const GuLcdUiFontBitmap& b);
