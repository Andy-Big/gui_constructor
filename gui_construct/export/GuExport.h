// GuExport.h : экспорт проекта в C++ для tgui (E5, docs/plan_export.md).
//
// Экспорт НЕ меняет .guip: всё генерируется из уже загруженной модели в памяти.
// Пользователь выбирает одну папку, внутри создаются три каталога:
//   tgui/   — tgui_generated* (экраны, общая инициализация, пользовательские funcs);
//   fonts/  — lcd_ui_fonts.h и <font>.cpp только используемых шрифтов;
//   images/ — пока пустой: картинки/cimg отложены до E6 (bgimagename* = NULL).
//
// Сначала выполняется preflight (ошибки и предупреждения), запись начинается только
// если ошибок нет — частично записанного набора не бывает.

#pragma once

#include <vector>

class GuProject;

// Один созданный/обновлённый файл экспорта.
struct GuExportFileInfo
{
	CString m_relativePath;	// путь от корня экспорта, например "tgui/tgui_generated.h"
	SIZE_T	m_bytes;		// размер записанного файла в байтах
	BOOL	m_userFile;		// TRUE — create-once funcs-файл: в манифест не попадает
							// и повторным экспортом не удаляется
};

// Отчёт об экспорте: показывается пользователю и используется в тестах.
struct GuExportReport
{
	std::vector<GuExportFileInfo> m_files;		// записанные файлы (только успешные)
	std::vector<CString> m_keptFiles;			// существующие funcs-заглушки (не перезаписывались)
	std::vector<CString> m_warnings;			// предупреждения: экспорт выполнен
	std::vector<CString> m_errors;				// ошибки: экспорт не выполнен
	std::vector<CString> m_usedFonts;			// имена шрифтов, попавших в generated
	std::vector<CString> m_unusedFonts;			// импортированные, но не используемые шрифты
	std::vector<CString> m_deletedFiles;		// старые generated-файлы, удалённые по манифесту
	int		m_screenCount;						// экранов в проекте
	int		m_elementCount;						// элементов во всех экранах
	int		m_primitiveCount;					// примитивов декора во всех экранах
	int		m_imageRefs;						// ссылок на изображения (в E5 не выгружаются)
	CString	m_rootDir;							// выбранный пользователем корень экспорта

	GuExportReport()
		: m_screenCount(0)
		, m_elementCount(0)
		, m_primitiveCount(0)
		, m_imageRefs(0)
	{
	}

	// TRUE — preflight нашёл ошибки, писать нельзя.
	BOOL HasErrors() const { return !m_errors.empty(); }
	// TRUE — отчёт содержит предупреждения.
	BOOL HasWarnings() const { return !m_warnings.empty(); }
};

// Выполнить экспорт проекта в папку rootDir.
//
// rootDir — существующая папка (её выбирает пользователь); подкаталоги tgui/,
// fonts/, images/ создаются при необходимости.
// report — выходной отчёт: ошибки, предупреждения, список файлов.
// Возвращает TRUE, если preflight прошёл и весь набор записан; FALSE — смотри report.
BOOL GuExportProject(const GuProject& project, const CString& rootDir, GuExportReport& report);
