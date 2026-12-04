# -*- coding: utf-8 -*-
import os
rc_path = r'd:\Projects\bmp2image\gui_construct\gui_construct\gui_construct.rc'
table = u'''
STRINGTABLE
BEGIN
    IDS_GU_PROP_ELEMENT         "Элемент"
    IDS_GU_PROP_PICK_HINT       "Выберите элемент на холсте"
    IDS_GU_PROP_POSITION        "Позиция"
    IDS_GU_PROP_TEXT            "Текст (UTF-8)"
    IDS_GU_PROP_TEXT_DESC       "Строка addparameter на МК"
    IDS_GU_PROP_TEXT_POSITION   "Положение текста"
    IDS_GU_PROP_FONT            "Шрифт"
    IDS_GU_PROP_BG_PAINT        "Фон (bgpaint)"
    IDS_GU_PROP_ALIGN_H         "Выравнивание (г)"
    IDS_GU_PROP_ALIGN_V         "Выравнивание (в)"
    IDS_GU_PROP_TEXT_COLORS     "Цвета текста (RGB565)"
    IDS_GU_PROP_BACK_COLORS     "Цвета фона (RGB565)"
    IDS_GU_PROP_BMP_GROUP       "BMP (имя файла / ref)"
    IDS_GU_PROP_BMP_FILE_FILTER "Изображения (*.bmp)|*.bmp|Все файлы (*.*)|*.*||"
END

'''
raw = open(rc_path, 'rb').read()
text = raw.decode('cp1251')
if 'IDS_GU_PROP_ELEMENT' in text:
    print('already present')
    raise SystemExit(0)
anchor = '// \u0422\u0430\u0431\u043b\u0438\u0446\u0430 \u0441\u0442\u0440\u043e\u043a'
idx = text.find(anchor)
if idx < 0:
    anchor = '// Таблица строк'
    idx = text.find(anchor)
if idx < 0:
    raise SystemExit('anchor not found')
# вставить после заголовка секции (после пустой строки)
line_start = text.rfind('\n', 0, idx)
insert_at = text.find('\n', idx)
if insert_at < 0:
    insert_at = len(text)
else:
    insert_at += 1
text = text[:insert_at] + table + text[insert_at:]
open(rc_path, 'wb').write(text.encode('cp1251'))
print('ok')