// GuScreenListBox.h : список экранов проекта (левая колонка главного окна).
//
// Список связан с моделью: выбор строки делает экран активным,
// а обновление списка синхронизирует выделение с активным экраном.

#pragma once

// Список экранов проекта (слева от холста).
class GuScreenListBox : public CListBox
{
public:
	GuScreenListBox();

	// Перечитать имена экранов из проекта, сохранив текущий выбор при возможности.
	void RefreshFromProject();
	// Выделить в списке строку активного экрана (без генерации уведомления).
	void SyncActiveSelection();

protected:
	// Пользователь выбрал другой экран — переключить активный экран проекта.
	afx_msg void OnLbnSelchange();
	DECLARE_MESSAGE_MAP()

private:
	BOOL m_syncingSelection;	// TRUE — выделение меняется программно, событие игнорируется
};
