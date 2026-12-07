// GuFileTrace.h : запись отладочного журнала в файл (диагностика lcd_ui / шрифты).
//
// В конфигурации Debug включено по умолчанию (GU_FILE_TRACE=1).
// Для Release: в свойствах проекта задать препроцессор GU_FILE_TRACE=1.
// Файл: <каталог exe>\gui_construct_trace.log (пересоздаётся при каждом запуске).
// Кодировка журнала — UTF-8 с BOM: строки содержат кириллицу, а CStdioFile в
// Unicode-сборке обрывал их на первом несводимом символе (см. GuFileTrace.cpp).
// Запись идёт без CFile::Flush (это FlushFileBuffers — синхронный сброс на носитель);
// журнал виден сразу через файловый кэш, но не тормозит UI на каждой строке.

#pragma once

#ifndef GU_FILE_TRACE
#if defined(_DEBUG)
#define GU_FILE_TRACE 1
#else
#define GU_FILE_TRACE 0
#endif
#endif

// Тестовая проверка парсера fnt14 при старте: отдельный флаг, по умолчанию ВЫКЛЮЧЕН
// (fixes.md P3.25). Это диагностика для отладки парсера lcd_ui: путь жёстко задан
// относительно каталога exe (..\..\EXAMPLE_PROJECT\fonts\fnt14.cpp), к продукту
// отношения не имеет. Включать точечно в свойствах проекта (препроцессор
// GU_FONT_PARSER_SMOKE_TEST=1), а не держать в InitInstance постоянно.
#ifndef GU_FONT_PARSER_SMOKE_TEST
#define GU_FONT_PARSER_SMOKE_TEST 0
#endif

#if GU_FILE_TRACE

// Открыть журнал (вызвать один раз из InitInstance).
void GuFileTraceInit();
// Закрыть журнал (ExitInstance).
void GuFileTraceShutdown();
// Строка с меткой времени; fmt — как для CString::Format.
void GuFileTraceWriteF(LPCTSTR fmt, ...);
// Проверка парсера fnt14 (выполняется только при GU_FONT_PARSER_SMOKE_TEST=1).
void GuFileTraceFontParserSmokeTest();

#else
inline void GuFileTraceFontParserSmokeTest() {}

inline void GuFileTraceInit() {}
inline void GuFileTraceShutdown() {}
inline void GuFileTraceWriteF(LPCTSTR fmt, ...) { (void)fmt; }

#endif