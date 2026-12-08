// GuResourcePane.h : панель ресурсов проекта под деревом
// (вкладки «Изображения» / «Шрифты» / «Подложки»).
//
// Источник данных — ТОЛЬКО модель (§7.4 plan.md): таблицы ресурсов внутри `.guip`.
// Панель не читает файловую систему: импорт и удаление — команды модели, которые
// вызывает главное окно (CMainFrame::ImportImageFiles / ImportFontFiles / ...).
//
// Раскладка: [вкладки][поиск + «+»/«−»][список]. Строка списка рисуется owner-draw
// в две строки: имя ресурса и метаданные (размер/формат/объём/число ссылок),
// у изображений — миниатюра 24×24.

#pragma once

#include <map>
#include <vector>
#include "../model/GuResources.h"

class GuProject;
class CGuResourcePane;

// Список ресурсов: LVS_OWNERDRAWFIXED, рисование делегируется панели.
class CGuResourceListCtrl : public CListCtrl
{
public:
	CGuResourceListCtrl();

	CGuResourcePane* m_owner;	// панель-владелец (рисует строки и знает активную вкладку)

protected:
	// Высота строки: две строки текста + миниатюра 24×24 с отступами.
	afx_msg void MeasureItem(LPMEASUREITEMSTRUCT lpMIS);
	// Рисование одной строки списка (фон, миниатюра, имя, метаданные).
	afx_msg void DrawItem(LPDRAWITEMSTRUCT lpDIS);
	DECLARE_MESSAGE_MAP()
};

// Панель ресурсов (левая колонка, под деревом проекта).
class CGuResourcePane : public CWnd
{
	friend class CGuResourceListCtrl;

public:
	CGuResourcePane();

	// Создать окно-обёртку; дочерние элементы (вкладки, поиск, список) — в OnCreate.
	BOOL Create(DWORD dwStyle, const RECT& rect, CWnd* pParentWnd, UINT nID);
	// Перечитать таблицы ресурсов проекта и заполнить список активной вкладки.
	void RefreshFromProject();
	// Выделить ресурс изображений/подложек (после импорта); FALSE — строки нет.
	// При необходимости переключает активную вкладку на домен ресурса.
	BOOL SelectImageResource(size_t index, BOOL underlay);
	// Домены/индексы выделенных ресурсов (для удаления); пусто — ничего не выбрано.
	void GetSelectedResources(std::vector<BOOL>& underlays, std::vector<size_t>& indices) const;

	// Стартовые папки диалогов импорта (профиль приложения, не .guip).
	static CString GetLastImportDir(BOOL fontImport);
	static void SetLastImportDir(BOOL fontImport, const CString& dir);

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnSetFocus(CWnd* pOldWnd);
	// Смена активной вкладки — перечитать список.
	afx_msg void OnTabSelChange(NMHDR* pNMHDR, LRESULT* pResult);
	// Изменение строки поиска — перечитать список с фильтром.
	afx_msg void OnSearchChanged();
	afx_msg void OnImportButton();
	afx_msg void OnDeleteButton();
	// Контекстное меню списка: импорт/удаление.
	afx_msg void OnListRClick(NMHDR* pNMHDR, LRESULT* pResult);
	DECLARE_MESSAGE_MAP()

	virtual BOOL PreTranslateMessage(MSG* pMsg);

private:
	// Строка списка: домен ресурса и его индекс в таблице проекта.
	struct Row
	{
		BOOL	underlay;	// TRUE — запись таблицы UNDERLAY (вкладка «Подложки»), FALSE — IMAGE
		size_t	index;		// индекс в своей таблице
	};

	// Миниатюра и размеры декодированного изображения (кэш на ревизию таблиц).
	// Определение — в .cpp: структура хранит объект GDI+, а заголовок панели
	// включён в общий заголовок главного окна и не должен тянуть <gdiplus.h>.
	struct ImageInfo;

	// Разложить дочерние окна (вкладки, поиск, кнопки, список).
	void LayoutChildren();
	// Растянуть единственную колонку списка на всю ширину клиента (строки owner-draw).
	void SyncColumnWidth();
	// Сделать вкладку активной программно: SetCurSel без TCN_SELCHANGE + запись профиля
	// + перезаполнение списка (нужно при выделении ресурса из другой вкладки).
	void ActivateTab(int tab);
	// Заполнить список строками активной вкладки с учётом строки поиска.
	void FillList();
	// Отфильтровать имя по подстроке (регистронезависимо).
	BOOL NameMatchesFilter(const CString& name) const;
	// Метаданные строки таблицы изображений/подложек.
	CString MakeImageMetaText(const GuImageResource& image, BOOL underlay, size_t index);
	// Метаданные строки таблицы шрифтов.
	CString MakeFontMetaText(const GuFontResource& font, size_t index);
	// Миниатюра и размеры изображения из кэша (при необходимости декодирует байты).
	BOOL GetImageInfo(const GuImageResource& image, BOOL underlay, size_t index, ImageInfo& outInfo);
	// Освободить кэш миниатюр (смена ревизии таблиц/закрытие панели).
	void ClearImageInfoCache();
	// Удалить выделенные ресурсы (с подтверждением и обнулением ссылок).
	void DeleteSelectedResources();
	// Найти строку ресурса в текущем списке, выделить и прокрутить к ней.
	BOOL SelectRow(size_t index, BOOL underlay);
	// Строка списка по номеру (NULL — нет такой строки).
	const Row* GetRow(int listIndex) const;
	// Текущая ревизия таблиц ресурсов — ключ кэша миниатюр.
	UINT32 CurrentRevision() const;

	CTabCtrl				m_wndTabs;		// вкладки «Изображения» / «Шрифты» / «Подложки»
	CEdit					m_wndSearch;	// поиск по подстроке имени
	CButton					m_wndImportBtn;	// «+»: импорт файлов активной вкладки
	CButton					m_wndDeleteBtn;	// «−»: удалить выделенные ресурсы
	CToolTipCtrl			m_wndToolTip;	// подсказки кнопок «+»/«−» (без подписей в узкой панели)
	CGuResourceListCtrl		m_wndList;		// список ресурсов (owner-draw, две строки)
	CFont					m_fontNormal;	// шрифт первой строки (имя ресурса)
	CFont					m_fontSmall;	// шрифт второй строки (метаданные)
	BOOL					m_refreshing;	// TRUE — идёт перезаполнение списка

	std::vector<Row>		m_rows;			// строки списка (только видимые после фильтра)
	std::map<UINT, ImageInfo*>	m_imageInfo;	// кэш миниатюр: ключ (домен+индекс) → ImageInfo
	UINT32					m_imageInfoRevision;	// ревизия таблиц, для которой собран кэш

	// Номер активной вкладки: 0 — «Изображения», 1 — «Шрифты», 2 — «Подложки»
	// (список и контекстное меню его спрашивают).
	int GetTabIndex() const;
};
