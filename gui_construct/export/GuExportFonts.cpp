// GuExportFonts.cpp : генерация fonts/lcd_ui_fonts.h и fonts/<font>.cpp (E5).
//
// В generated попадают ТОЛЬКО используемые шрифты (TG_CONFIG, экраны, элементы):
// прошивке не нужен весь импортированный в проект набор. Значения макросов
// GUIFNT_* детерминированы — позиция шрифта в списке, отсортированном по имени,
// поэтому повторный экспорт того же проекта даёт тот же файл.

#include "stdafx.h"
#include "GuExportInternal.h"

#include <vector>

// Записать один шрифт: массивы ширины/глифов и структуру LCDUI_FONT font_<name>.
// info — запись отсортированной таблицы; bitmap — растр из модели (только чтение).
static BOOL WriteOneFont(GuExportContext& ctx, const GuExportFontInfo& info,
	const GuLcdUiFontBitmap& bitmap)
{
	GuExportWriter writer;

	writer.Line(_T("// Сгенерировано gui_construct (E5). Ручная правка будет перезаписана."));
	writer.Line(_T("#include \"lcd_ui_fonts.h\""));
	writer.Blank();

	// 1) Таблица ширин: по одному значению на символ, порядок как в проекте.
	const std::vector<UINT16>& widths = bitmap.GetWidthTable();
	CString line;
	line.Format(_T("static const uint16_t %s_width[] = {"), (LPCTSTR)info.m_name);
	writer.Line(line);
	line.Empty();
	for (size_t i = 0; i < widths.size(); ++i)
	{
		if ((i % 12) == 0)
			line = _T("\t");
		CString value;
		value.Format(_T("%d"), (int)widths[i]);
		line += value;
		if (i + 1 < widths.size())
			line += _T(", ");
		// 12 значений в строке; последняя строка закрывается без висящего пробела.
		if ((i % 12) == 11 || i + 1 == widths.size())
		{
			writer.Line(line);
			line.Empty();
		}
	}
	writer.Line(_T("};"));
	writer.Blank();

	// 2) Байты глифов: 16 байт в строке. Для высоты > 8 данные уже упакованы
	//    моделью (импорт шрифта), здесь они печатаются как есть, включая 0x8000-биты.
	const std::vector<UINT8>& data = bitmap.GetData();
	line.Format(_T("static const uint8_t %s_data[] = {"), (LPCTSTR)info.m_name);
	writer.Line(line);
	line.Empty();
	for (size_t i = 0; i < data.size(); ++i)
	{
		// Накопление строки ТОЛЬКО через "+=" (как у таблицы ширин): Format()
		// заменяет содержимое целиком, и раньше строка на 16 байт перезаписывалась
		// каждым байтом — в файл попадал один байт из 16 (i == 15, 31, ...), растр
		// выходил в 16 раз короче, и на МК шрифт рисовался мусором из чужой памяти.
		if ((i % 16) == 0)
			line = _T("\t");
		CString value;
		value.Format(_T("0x%02X"), (unsigned int)data[i]);
		line += value;
		if (i + 1 < data.size())
			line += _T(", ");
		// 16 байт в строке; последняя строка закрывается без висящей запятой.
		if ((i % 16) == 15 || i + 1 == data.size())
		{
			writer.Line(line);
			line.Empty();
		}
	}
	writer.Line(_T("};"));
	writer.Blank();

	// 3) Структура шрифта. symcount — из таблицы ширин (равен symCount модели,
	//    это проверено preflight'ом до записи).
	line.Format(_T("LCDUI_FONT font_%s ="),
		(LPCTSTR)info.m_name);
	writer.Line(line);
	writer.Line(_T("{"));
	line.Format(_T("\t%s_width,"), (LPCTSTR)info.m_name);
	writer.Line(line);
	line.Format(_T("\t%s_data,"), (LPCTSTR)info.m_name);
	writer.Line(line);
	line.Format(_T("\t%d,"), (int)bitmap.GetHeight());
	writer.Line(line);
	line.Format(_T("\t(uint16_t)(sizeof(%s_width) / sizeof(uint16_t))"), (LPCTSTR)info.m_name);
	writer.Line(line);
	writer.Line(_T("};"));

	CString rel;
	rel.Format(_T("fonts/%s"), (LPCTSTR)info.m_fileName);
	return GuExportWriteGeneratedFile(ctx, rel, writer);
}

BOOL GuExportContext::WriteFonts()
{
	// 1) Заголовок с макросами и extern'ами — общий для всех шрифтов проекта.
	GuExportWriter header;
	header.Line(_T("// lcd_ui_fonts.h : сгенерировано gui_construct (E5)."));
	header.Line(_T("// Ручная правка будет перезаписана при следующем экспорте."));
	header.Line(_T("// Здесь только шрифты, используемые проектом; порядок и значения"));
	header.Line(_T("// макросов GUIFNT_* детерминированы (сортировка по имени)."));
	header.Line(_T("#ifndef GUI_GENERATED_LCDUI_FONTS_H"));
	header.Line(_T("#define GUI_GENERATED_LCDUI_FONTS_H"));
	header.Blank();
	header.Line(_T("#include <stdint.h>"));
	header.Line(_T("#include <stddef.h>	// NULL для _GetFontByID"));
	header.Blank();
	header.Line(_T("typedef uint8_t LCDUI_FONT_TYPE;"));
	header.Blank();
	header.Line(_T("typedef struct"));
	header.Line(_T("{"));
	header.Line(_T("\tconst uint16_t\t*width;\t// ширины глифов (по символу)"));
	header.Line(_T("\tconst uint8_t\t*data;\t// упакованные строки глифов"));
	header.Line(_T("\tconst uint8_t\theight;\t// высота глифа, px"));
	header.Line(_T("\tconst uint16_t\tsymcount;"));
	header.Line(_T("} LCDUI_FONT;"));
	header.Blank();

	int macroValue = 0;
	for (size_t i = 0; i < m_fonts.size(); ++i)
	{
		if (!m_fonts[i].m_used)
			continue;
		CString line;
		line.Format(_T("#define %s\t\t(LCDUI_FONT_TYPE)%d"),
			(LPCTSTR)m_fonts[i].m_macro, macroValue);
		header.Line(line);
		++macroValue;
	}
	header.Blank();
	header.Line(_T("// Таблицы шрифтов (только используемые)."));
	for (size_t i = 0; i < m_fonts.size(); ++i)
	{
		if (!m_fonts[i].m_used)
			continue;
		CString line;
		line.Format(_T("extern LCDUI_FONT\tfont_%s;"), (LPCTSTR)m_fonts[i].m_name);
		header.Line(line);
	}
	header.Blank();

	// Растровая таблица по идентификатору LCDUI_FONT_TYPE. Прошивке нужен переход
	// «число → LCDUI_FONT*»: setfont/switch в ili9341.cpp принимает только
	// захардкоженные LCDUI_FONT_* и не знает про GUIFNT_*. NULL — идентификатор
	// вне экспортированного набора (например, старый LCDUI_FONT_* из прошивки).
	header.Line(_T("// Растр шрифта по его идентификатору из generated (GUIFNT_*)."));
	header.Line(_T("// NULL — идентификатор не входит в экспортированный набор шрифтов."));
	header.Line(_T("inline LCDUI_FONT *_GetFontByID(LCDUI_FONT_TYPE id)"));
	header.Line(_T("{"));
	header.Line(_T("\tswitch (id)"));
	header.Line(_T("\t{"));
	for (size_t i = 0; i < m_fonts.size(); ++i)
	{
		if (!m_fonts[i].m_used)
			continue;
		CString line;
		line.Format(_T("\t\tcase %s:"), (LPCTSTR)m_fonts[i].m_macro);
		header.Line(line);
		line.Format(_T("\t\t\treturn &font_%s;"), (LPCTSTR)m_fonts[i].m_name);
		header.Line(line);
	}
	header.Line(_T("\t\tdefault:"));
	header.Line(_T("\t\t\treturn NULL;"));
	header.Line(_T("\t}"));
	header.Line(_T("}"));
	header.Blank();
	header.Line(_T("#endif // GUI_GENERATED_LCDUI_FONTS_H"));

	if (!GuExportWriteGeneratedFile(*this, _T("fonts/lcd_ui_fonts.h"), header))
		return FALSE;

	// 2) Таблицы используемых шрифтов.
	const GuProjectResources& res = m_project.GetResources();
	for (size_t i = 0; i < m_fonts.size(); ++i)
	{
		if (!m_fonts[i].m_used)
			continue;
		const GuLcdUiFontBitmap* bitmap = res.GetFontBitmap(m_fonts[i].m_index);
		if (bitmap == NULL)
		{
			CString msg;
			msg.Format(_T("Шрифт «%s»: растр не найден при записи."), (LPCTSTR)m_fonts[i].m_name);
			Error(msg);
			return FALSE;
		}
		if (!WriteOneFont(*this, m_fonts[i], *bitmap))
			return FALSE;
	}
	return TRUE;
}
