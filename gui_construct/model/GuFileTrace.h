// GuFileTrace.h : запись отладочного журнала в файл (диагностика lcd_ui / шрифты).
//
// В конфигурации Debug включено по умолчанию (GU_FILE_TRACE=1).
// Для Release: в свойствах проекта задать препроцессор GU_FILE_TRACE=1.
// Файл: <каталог exe>\gui_construct_trace.log (пересоздаётся при каждом запуске).

#pragma once

#ifndef GU_FILE_TRACE
#if defined(_DEBUG)
#define GU_FILE_TRACE 1
#else
#define GU_FILE_TRACE 0
#endif
#endif

#if GU_FILE_TRACE

// Открыть журнал (вызвать один раз из InitInstance).
void GuFileTraceInit();
// Закрыть журнал (ExitInstance).
void GuFileTraceShutdown();
// Строка с меткой времени; fmt — как для CString::Format.
void GuFileTraceWriteF(LPCTSTR fmt, ...);
// Проверка парсера fnt14 при старте (относительно каталога exe).
void GuFileTraceFontParserSmokeTest();

#else
inline void GuFileTraceFontParserSmokeTest() {}

inline void GuFileTraceInit() {}
inline void GuFileTraceShutdown() {}
inline void GuFileTraceWriteF(LPCTSTR fmt, ...) { (void)fmt; }

#endif