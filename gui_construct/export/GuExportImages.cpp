// GuExportImages.cpp : кодирование изображений проекта в cimg и выгрузка images/* (E6).
//
// В generated попадают только используемые изображения таблицы IMAGE: фон экрана,
// 4 фона элементов и примитивы фона «Изображение». Для каждого ресурса растр
// декодируется GDI+ в RGB565 (как на холсте) и кодируется встроенным портом
// bmp2cimg (export/cimg/GuCimgEncoder.cpp). На диск пишутся:
//   images/<name>.h    — extern-объявление const-массива байтов cimg;
//   images/<name>.cpp  — сам const-массив (его компилирует прошивка вместе с generated);
//                        const нужен, чтобы массив попал во FLASH, а не в RAM;
//   images/<name>.cimg — исходный бинарный cimg (для проверки/ручного использования);
//   images/gui_images.h — собирательный заголовок с #include всех <name>.h.

#include "stdafx.h"
#include "GuExportInternal.h"
#include "../model/GuElementBgBmp.h"
#include "cimg/GuCimgEncoder.h"

#include <vector>

// Добавить индекс IMAGE в список используемых без повторов.
void GuExportContext::MarkImageUsed(size_t index)
{
	for (size_t i = 0; i < m_usedImageIndices.size(); ++i)
	{
		if (m_usedImageIndices[i] == index)
			return;
	}
	m_usedImageIndices.push_back(index);
}

// Символ массива cimg по модельному индексу IMAGE. Пустая строка — индекса нет
// в экспортируемом наборе (kGuImageNone или неизвестный/неиспользуемый ресурс).
CString GuExportContext::ImageSymbol(UINT16 index) const
{
	if (index == kGuImageNone)
		return CString();
	for (size_t i = 0; i < m_images.size(); ++i)
	{
		if (m_images[i].m_index == (size_t)index)
			return m_images[i].m_name;
	}
	return CString();
}

// Декодировать используемые IMAGE и закодировать их в cimg.
// Ошибки (недопустимое имя, битый/слишком большой растр, превышение предела
// потока прошивки, коллизия имён) добавляются в отчёт и останавливают экспорт.
BOOL GuExportContext::BuildImages()
{
	m_images.clear();
	m_report.m_imageCount = 0;

	const GuProjectResources& res = m_project.GetResources();
	std::vector<GuExportImageInfo> built;

	for (size_t u = 0; u < m_usedImageIndices.size(); ++u)
	{
		const size_t index = m_usedImageIndices[u];
		const GuImageResource* image = res.GetImage(index);
		if (image == NULL)
		{
			CString msg;
			msg.Format(_T("Изображение index %u отсутствует в таблице IMAGE."), (unsigned)index);
			Error(msg);
			continue;
		}

		GuExportImageInfo info;
		info.m_index = index;
		info.m_name = image->m_name;

		if (!GuExportIsCIdentifier(info.m_name))
		{
			CString msg;
			msg.Format(_T("Имя изображения «%s» не является идентификатором C — generated не соберётся."),
				(LPCTSTR)info.m_name);
			Error(msg);
			continue;
		}

		// Имена массивов/файлов не должны совпадать без учёта регистра
		// (Windows-ФС, символы extern в общем tgui_generated.h).
		BOOL duplicate = FALSE;
		for (size_t b = 0; b < built.size(); ++b)
		{
			if (built[b].m_name.CompareNoCase(info.m_name) == 0)
			{
				CString msg;
				msg.Format(_T("Изображения «%s» (index %u) и «%s» (index %u) дают одинаковый символ/файл."),
					(LPCTSTR)built[b].m_name, (unsigned)built[b].m_index,
					(LPCTSTR)info.m_name, (unsigned)info.m_index);
				Error(msg);
				duplicate = TRUE;
				break;
			}
		}
		if (duplicate)
			continue;

		// Декодирование: тот же путь, что и на холсте (BMP/PNG/JPEG → RGB565).
		GuElementBgBmp bmp;
		if (!bmp.LoadFromBytes(image->m_bytes))
		{
			CString msg;
			msg.Format(_T("Изображение «%s»: не удалось декодировать растр (BMP/PNG/JPEG)."),
				(LPCTSTR)info.m_name);
			Error(msg);
			continue;
		}

		info.m_width = bmp.GetWidth();
		info.m_height = bmp.GetHeight();

		CString encodeError;
		if (!GuCimgEncodeRgb565(bmp.GetPixels(), info.m_width, info.m_height,
			info.m_cimg, encodeError))
		{
			CString msg;
			msg.Format(_T("Изображение «%s»: %s."), (LPCTSTR)info.m_name, (LPCTSTR)encodeError);
			Error(msg);
			continue;
		}

		built.push_back(info);
	}

	// Детерминированный порядок файлов/манифеста — сортировка по имени.
	for (size_t i = 0; i + 1 < built.size(); ++i)
	{
		for (size_t j = i + 1; j < built.size(); ++j)
		{
			if (built[j].m_name.Compare(built[i].m_name) < 0)
			{
				GuExportImageInfo tmp = built[i];
				built[i] = built[j];
				built[j] = tmp;
			}
		}
	}

	m_images.swap(built);
	m_report.m_imageCount = (int)m_images.size();
	return !m_report.HasErrors();
}

// Записать images/<name>.h/.cpp и бинарный images/<name>.cimg для каждого
// используемого изображения, а также собирательный заголовок images/gui_images.h
// с include'ами всех сгенерированных <name>.h (единая точка подключения в
// прошивке, по образцу src/gui/images/gui_images.h).
// FALSE — ошибка записи (добавлена в отчёт).
BOOL GuExportContext::WriteImages()
{
	for (size_t i = 0; i < m_images.size(); ++i)
	{
		const GuExportImageInfo& info = m_images[i];
		const size_t byteCount = info.m_cimg.size();

		CString line;
		CString guard(_T("GUI_GENERATED_IMAGE_"));
		guard += GuExportUpper(info.m_name);
		guard += _T("_H");

		// 1) Заголовок с extern-объявлением массива.
		GuExportWriter header;
		header.Line(_T("/* Сгенерировано gui_construct (E6). Ручная правка будет перезаписана. */"));
		line.Format(_T("/* Изображение «%s»: массив байтов cimg (%ux%u, %u байт). */"),
			(LPCTSTR)info.m_name, (unsigned)info.m_width, (unsigned)info.m_height,
			(unsigned)byteCount);
		header.Line(line);
		line.Format(_T("#ifndef %s"), (LPCTSTR)guard);
		header.Line(line);
		line.Format(_T("#define %s"), (LPCTSTR)guard);
		header.Line(line);
		header.Blank();
		// extern "C" — определение в .cpp даёт символ с C-линковкой (как в
		// прошивке и в extern-объявлениях tgui_generated.h), поэтому объявление
		// обязано совпадать по линковке при включении из C++ и C.
		// const — массив только читается отрисовкой cimg и должен размещаться
		// во FLASH (без const компилятор кладёт его в .data, т.е. в RAM).
		header.Line(_T("#ifdef __cplusplus"));
		header.Line(_T("extern \"C\" {"));
		header.Line(_T("#endif"));
		line.Format(_T("extern const unsigned char\t%s[%u];"), (LPCTSTR)info.m_name, (unsigned)byteCount);
		header.Line(line);
		header.Line(_T("#ifdef __cplusplus"));
		header.Line(_T("}"));
		header.Line(_T("#endif"));
		header.Blank();
		line.Format(_T("#endif /* %s */"), (LPCTSTR)guard);
		header.Line(line);

		CString headerRel;
		headerRel.Format(_T("images/%s.h"), (LPCTSTR)info.m_name);
		if (!GuExportWriteGeneratedFile(*this, headerRel, header))
			return FALSE;

		// 2) Исходник .cpp с определением массива. extern "C" повторяет линковку
		//    объявления из заголовка: символ совпадает с extern-объявлением в
		//    tgui_generated.h и не зависит от того, включает ли .cpp свой .h.
		//    const — массив только читается отрисовкой cimg и размещается во
		//    FLASH; предварительное extern-объявление из .h с include выше даёт
		//    const-символу внешнюю линковку.
		GuExportWriter cpp;
		cpp.Line(_T("// Сгенерировано gui_construct (E6). Ручная правка будет перезаписана."));
		line.Format(_T("// Изображение «%s»: cimg (%ux%u, %u байт) — заголовок 4 байта + RLE-поток."),
			(LPCTSTR)info.m_name, (unsigned)info.m_width, (unsigned)info.m_height,
			(unsigned)byteCount);
		cpp.Line(line);
		line.Format(_T("#include \"%s.h\""), (LPCTSTR)info.m_name);
		cpp.Line(line);
		cpp.Blank();
		line.Format(_T("extern \"C\" const unsigned char\t%s[%u] ="), (LPCTSTR)info.m_name, (unsigned)byteCount);
		cpp.Line(line);
		cpp.Line(_T("{"));
		line.Empty();
		for (size_t b = 0; b < byteCount; ++b)
		{
			if ((b % 16) == 0)
				line = _T("\t");
			CString value;
			value.Format(_T("0x%02X"), (unsigned)info.m_cimg[b]);
			line += value;
			if (b + 1 < byteCount)
				line += _T(", ");
			if ((b % 16) == 15 || b + 1 == byteCount)
			{
				cpp.Line(line);
				line.Empty();
			}
		}
		cpp.Line(_T("};"));

		CString cppRel;
		cppRel.Format(_T("images/%s.cpp"), (LPCTSTR)info.m_name);
		if (!GuExportWriteGeneratedFile(*this, cppRel, cpp))
			return FALSE;

		// 3) Бинарный .cimg (по плану E6 — рядом с массивом; для проверки/ручного
		//    использования, прошивка ссылается на массив).
		CString cimgRel;
		cimgRel.Format(_T("images/%s.cimg"), (LPCTSTR)info.m_name);
		if (!GuExportWriteGeneratedBinaryFile(*this, cimgRel, info.m_cimg))
			return FALSE;
	}

	// 4) Собирательный заголовок images/gui_images.h: include всех сгенерированных
	//    <name>.h (порядок — как в m_images, т.е. по имени ресурса). Файл пишется
	//    всегда: при отсутствии используемых изображений он остаётся пустым
	//    (только include guard), чтобы прошивка могла включать его безусловно.
	{
		GuExportWriter all;
		all.Line(_T("// Сгенерировано gui_construct (E6). Ручная правка будет перезаписана."));
		all.Line(_T("// Собирательный заголовок cimg-изображений проекта: включает все <name>.h."));
		all.Line(_T("#ifndef GUI_GENERATED_IMAGES_H"));
		all.Line(_T("#define GUI_GENERATED_IMAGES_H"));
		all.Blank();
		if (m_images.empty())
		{
			all.Line(_T("// В проекте нет используемых изображений."));
		}
		else
		{
			CString line;
			for (size_t i = 0; i < m_images.size(); ++i)
			{
				line.Format(_T("#include \"%s.h\""), (LPCTSTR)m_images[i].m_name);
				all.Line(line);
			}
		}
		all.Blank();
		all.Line(_T("#endif // GUI_GENERATED_IMAGES_H"));
		if (!GuExportWriteGeneratedFile(*this, _T("images/gui_images.h"), all))
			return FALSE;
	}
	return !m_report.HasErrors();
}
