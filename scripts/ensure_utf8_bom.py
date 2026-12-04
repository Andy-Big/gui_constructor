# -*- coding: utf-8 -*-
"""Добавить UTF-8 BOM (EF BB BF) к .cpp/.h; не трогать .rc."""
import os
import sys

ROOTS = [
    os.path.join(os.path.dirname(__file__), '..', 'gui_construct'),
    os.path.join(os.path.dirname(__file__), '..'),
]
SKIP_NAMES = {'gui_construct.rc', 'gui_construct.rc2'}
# .json/.mdc — текстовые файлы VS Code, тоже держим в UTF-8 (BOM допустим).
EXTS = {'.cpp', '.h', '.hpp', '.c', '.json', '.mdc'}
DOCS = {'.md'}

def decode_bytes(raw):
    if raw.startswith(b'\xef\xbb\xbf'):
        return raw[3:], True
    for enc in ('utf-8', 'cp1251', 'latin-1'):
        try:
            return raw.decode(enc), False
        except UnicodeDecodeError:
            continue
    return None, False

def process_file(path, force_ext):
    raw = open(path, 'rb').read()
    if not raw:
        return 'empty'
    text, had_bom = decode_bytes(raw)
    if text is None:
        return 'binary?'
    if had_bom:
        return 'bom-ok'
    out = text.encode('utf-8')
    open(path, 'wb').write(b'\xef\xbb\xbf' + out)
    return 'bom-added'

def walk(root, extensions):
    changed = []
    for dirpath, _, files in os.walk(root):
        for name in files:
            if name in SKIP_NAMES or name.endswith('.rc'):
                continue
            ext = os.path.splitext(name)[1].lower()
            if ext not in extensions:
                continue
            path = os.path.join(dirpath, name)
            r = process_file(path, ext)
            if r == 'bom-added':
                changed.append(path)
    return changed

def main():
    all_changed = []
    for root in ROOTS:
        root = os.path.normpath(root)
        if not os.path.isdir(root):
            continue
        all_changed.extend(walk(root, EXTS))
        if root.endswith('gui_construct') is False:
            all_changed.extend(walk(root, DOCS))
    for root in [os.path.normpath(os.path.join(os.path.dirname(__file__), '..'))]:
        for name in ('AGENTS.md',):
            p = os.path.join(root, name)
            if os.path.isfile(p):
                if process_file(p, '.md') == 'bom-added':
                    all_changed.append(p)
    print('BOM added:', len(all_changed))
    for p in sorted(all_changed):
        print(' ', os.path.relpath(p, os.path.join(os.path.dirname(__file__), '..')))

if __name__ == '__main__':
    main()