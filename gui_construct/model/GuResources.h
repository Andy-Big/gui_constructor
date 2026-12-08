// GuResources.h : встроенные ресурсы проекта .guip v17 (шрифты, изображения, подложки).
//
// Все ресурсы живут ВНУТРИ документа: внешних путей нет (§7.1 plan.md). Модель и файл
// ссылаются на них ИНДЕКСАМИ своего домена:
//   - шрифт        — UINT8  (0xFF   — шрифт не задан);
//   - изображение  — UINT16 (0xFFFF — картинки нет);
//   - подложка     — UINT16 (0xFFFF — подложки нет), отдельный домен индексов.
// Таблицы ПЛОТНЫЕ: при удалении записи все последующие индексы сдвигаются, а ссылки
// в экранах и элементах переносит GuProject (см. DeleteFont/DeleteImage/DeleteUnderlay).

#pragma once

#include <vector>
#include "GuLcdUiFont.h"
#include "GuTypes.h"

// Формат исходного файла изображения (сохранён «как есть», без перекодирования).
// Значение пишется в .guip, поэтому добавлять можно только в конец.
enum GuImageFormat
{
	GuImageFormat_Unknown = 0,	// не распознан (файл не открывается)
	GuImageFormat_Bmp = 1,		// Windows BMP
	GuImageFormat_Png = 2,		// PNG
	GuImageFormat_Jpeg = 3		// JPEG
};

// Шрифт проекта: имя-идентификатор + распакованный растр lcd_ui.
//
// m_name — имя структуры `LCDUI_FONT font_<name>` В НИЖНЕМ РЕГИСТРЕ (`font_fnt14`);
// это единственный хранимый идентификатор шрифта. Производные имена (файл `<name>.cpp`,
// массивы `<name>_width[]`/`<name>_data[]`, макрос `GUIFNT_`+upper) вычисляются
// при экспорте (E5) и в модели не хранятся.
struct GuFontResource
{
	CString				m_name;		// имя ресурса, например "font_fnt14"
	GuLcdUiFontBitmap	m_bitmap;	// width[]/data[]/height/symCount растра

	// Объём данных глифов в байтах (для информации в панели ресурсов).
	size_t GetDataBytes() const { return m_bitmap.GetData().size(); }
	// Высота глифа в пикселях (0 — растр не загружен).
	UINT8 GetHeight() const { return m_bitmap.GetHeight(); }
	// Число символов в таблице ширин.
	UINT16 GetSymCount() const { return m_bitmap.GetSymCount(); }
};

// Изображение (фон элемента) или подложка экрана: имя + байты исходного файла.
//
// Байты хранятся РОВНО КАК В ФАЙЛЕ (PNG/BMP/JPG), без разворота в RGB565: декодирование
// делает GDI+ на кадре из памяти (кэши), поэтому исходный формат не теряется и
// перекодирование при импорте не нужно.
struct GuImageResource
{
	CString				m_name;		// имя-идентификатор: стем файла через GuIdentifierSanitize
	UINT8				m_format;	// GuImageFormat (подсказка для диагностики)
	std::vector<BYTE>	m_bytes;	// содержимое файла «как есть»

	GuImageResource() : m_format(GuImageFormat_Unknown) {}
};

// Таблица изображений одного домена (IMAGE или UNDERLAY): структуры одинаковые,
// но индексы независимы, поэтому домены не пересекаются.
class GuImageTable
{
public:
	void Clear();
	size_t GetCount() const { return m_items.size(); }
	// Запись по индексу; NULL — индекс вне диапазона.
	const GuImageResource* Get(size_t index) const;
	GuImageResource* Get(size_t index);
	// Индекс записи с именем name (без учёта регистра); -1 — не найдена.
	int IndexOf(const CString& name) const;
	// Добавить запись в конец; возвращает её индекс.
	size_t Add(const GuImageResource& item);
	// Заменить содержимое записи (имя и байты), индекс не меняется.
	void Replace(size_t index, const GuImageResource& item);
	// Удалить запись; FALSE — индекса нет (последующие индексы сдвигаются!).
	BOOL Remove(size_t index);

private:
	std::vector<GuImageResource> m_items;	// записи в порядке индексов
};

// Таблицы ресурсов проекта с общей ревизией содержимого.
//
// Ревизия (GuProjectResources::GetRevision) — глобально уникальный номер версии таблиц:
// кэши растров (фон элемента, подложка, миниатюры панели ресурсов) ключуются
// «индекс + ревизия», поэтому импорт/замена/удаление/загрузка документа автоматически
// сбрасывают устаревшие растры без обхода кэшей.
class GuProjectResources
{
public:
	GuProjectResources();

	// Удалить все ресурсы (новый документ/загрузка).
	void Clear();

	// Версия содержимого таблиц; меняется при каждом изменении.
	UINT32 GetRevision() const { return m_revision; }

	// --- Шрифты (индекс — UINT8-ссылка модели) ---

	size_t GetFontCount() const { return m_fonts.size(); }
	static const size_t kMaxFontCount = 255;	// 0xFF зарезервирован под «не задан»
	// Шрифт по индексу; NULL — индекс вне диапазона.
	const GuFontResource* GetFont(size_t index) const;
	// Растр шрифта по индексу; NULL — индекса нет или растр не загружен.
	const GuLcdUiFontBitmap* GetFontBitmap(size_t index) const;
	// Индекс шрифта с именем name (без учёта регистра); -1 — не найден.
	int IndexOfFont(const CString& name) const;
	// Добавить шрифт в конец (имя должно быть уникально — проверяет вызывающий).
	size_t AddFont(const GuFontResource& font);
	// Заменить растр существующего шрифта (имя сохраняется), версия растра новая.
	void ReplaceFont(size_t index, const GuLcdUiFontBitmap& bitmap);
	// Удалить шрифт; FALSE — индекса нет (последующие индексы сдвигаются!).
	BOOL RemoveFont(size_t index);

	// --- Изображения (фон элемента; отдельный домен UINT16) ---

	size_t GetImageCount() const { return m_images.GetCount(); }
	const GuImageResource* GetImage(size_t index) const { return m_images.Get(index); }
	int IndexOfImage(const CString& name) const { return m_images.IndexOf(name); }
	size_t AddImage(const GuImageResource& image);
	void ReplaceImage(size_t index, const GuImageResource& image);
	BOOL RemoveImage(size_t index);

	// --- Подложки «Дизайн» (отдельный домен UINT16) ---

	size_t GetUnderlayCount() const { return m_underlays.GetCount(); }
	const GuImageResource* GetUnderlay(size_t index) const { return m_underlays.Get(index); }
	int IndexOfUnderlay(const CString& name) const { return m_underlays.IndexOf(name); }
	size_t AddUnderlay(const GuImageResource& underlay);
	void ReplaceUnderlay(size_t index, const GuImageResource& underlay);
	BOOL RemoveUnderlay(size_t index);

	// Всего записей (шрифты + изображения + подложки) — для заголовка .guip.
	size_t GetTotalCount() const
	{
		return m_fonts.size() + m_images.GetCount() + m_underlays.GetCount();
	}

private:
	// Новая версия содержимого (глобальный счётчик: значение не повторяется даже
	// после загрузки другого документа и не совпадёт с ревизией прошлой таблицы).
	void BumpRevision();

	std::vector<GuFontResource> m_fonts;	// шрифты проекта (индекс = UINT8-ссылка)
	GuImageTable m_images;					// изображения фонов элементов
	GuImageTable m_underlays;				// подложки «Дизайн» экранов
	UINT32 m_revision;						// версия содержимого таблиц
};
