# -*- coding: utf-8 -*-
import os
base = r'd:\Projects\bmp2image\gui_construct\gui_construct'
files = ['MainFrm.cpp', 'GuGridSizeDlg.cpp', 'gui_construct.rc', 'view/GuPropertyUiStrings.h']
word_cp1251 = 'Размер'.encode('cp1251')
word_utf8 = 'Размер'.encode('utf-8')
word_poz_utf8 = 'Позиция'.encode('utf-8')
word_poz_cp1251 = 'Позиция'.encode('cp1251')
for f in files:
    raw = open(os.path.join(base, f), 'rb').read()
    print(f, 'BOM', raw[:3].hex(),
          'cp1251_Размер', word_cp1251 in raw,
          'utf8_Размер', word_utf8 in raw,
          'utf8_Позиция', word_poz_utf8 in raw,
          'cp1251_Позиция', word_poz_cp1251 in raw)