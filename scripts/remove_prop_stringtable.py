# -*- coding: utf-8 -*-
import os
rc_path = os.path.normpath(os.path.join(os.path.dirname(__file__), '..', 'gui_construct', 'gui_construct.rc'))
text = open(rc_path, 'rb').read().decode('cp1251')
start = text.find('STRINGTABLE\r\nBEGIN\r\n    IDS_GU_PROP_ELEMENT')
if start < 0:
    start = text.find('STRINGTABLE\nBEGIN\n    IDS_GU_PROP_ELEMENT')
if start < 0:
    print('not found')
    raise SystemExit(0)
end = text.find('END', start)
end = text.find('\n', end) + 1
# убрать лишний пустой комментарий "//\n\n" если есть
text = text[:start] + text[end:]
text = text.replace('// \u0422\u0430\u0431\u043b\u0438\u0446\u0430 \u0441\u0442\u0440\u043e\u043a\n\nSTRINGTABLE', '// \u0422\u0430\u0431\u043b\u0438\u0446\u0430 \u0441\u0442\u0440\u043e\u043a\n//\n\nSTRINGTABLE')
anchor = '// \u0422\u0430\u0431\u043b\u0438\u0446\u0430 \u0441\u0442\u0440\u043e\u043a\n\nSTRINGTABLE'
if anchor in text and '//\n\nSTRINGTABLE' not in text[text.find('// \u0422\u0430\u0431\u043b\u0438\u0446\u0430'):text.find('// \u0422\u0430\u0431\u043b\u0438\u0446\u0430')+80]:
    text = text.replace('// \u0422\u0430\u0431\u043b\u0438\u0446\u0430 \u0441\u0442\u0440\u043e\u043a\n\nSTRINGTABLE',
                        '// \u0422\u0430\u0431\u043b\u0438\u0446\u0430 \u0441\u0442\u0440\u043e\u043a\n//\n\nSTRINGTABLE', 1)
open(rc_path, 'wb').write(text.encode('cp1251'))
print('removed IDS_GU_PROP from rc')