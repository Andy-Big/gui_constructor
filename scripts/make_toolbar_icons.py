# -*- coding: utf-8 -*-
"""Генератор растров панелей инструментов gui_construct (16x15, 4bpp, 5 цветов).

Каждая иконка описана матрицей 15x16 символов:
  '.' — фон (C0C0C0; он же прозрачный в MFC-панели инструментов),
  '#' — чёрный контур (000000),
  'W' — белый (FFFFFF),
  'Y' — жёлтый акцент (FFFF00),
  'g' — серый (808080).

Запуск:
  py scripts/make_toolbar_icons.py --bmp-dir gui_construct/res
Скрипт создаёт отдельные 4-битные BMP для каждой панели:
  ToolbarFile.bmp, ToolbarEdit.bmp, ToolbarTools.bmp,
  ToolbarElements.bmp, ToolbarBackground.bmp.
"""

import argparse
import os
import struct
import sys

WIDTH = 16
HEIGHT = 15

# Палитра в порядке индексов для 4bpp BMP (BGRA).
PALETTE = [
    (0xC0, 0xC0, 0xC0),  # '.' фон / прозрачный
    (0x00, 0x00, 0x00),  # '#' контур
    (0xFF, 0xFF, 0xFF),  # 'W' белый
    (0xFF, 0xFF, 0x00),  # 'Y' жёлтый
    (0x80, 0x80, 0x80),  # 'g' серый
]
CHAR_TO_INDEX = {'.': 0, '#': 1, 'W': 2, 'Y': 3, 'g': 4}


def grid_to_rows(grid):
    """Сетка символов 15x16 -> список из 15 строк."""
    return [''.join(row) for row in grid]


def order_icon(highlight, arrow):
    """Иконка порядка отрисовки: три слоя-полосы слева + стрелка справа.

    highlight — индекс подсвеченной полосы (0 верхняя, 1 средняя, 2 нижняя).
    arrow — 'up', 'down', 'top', 'bottom' (стрелка к верхнему/нижнему краю).
    """
    grid = [['.'] * WIDTH for _ in range(HEIGHT)]

    def put(x, y, ch):
        grid[y][x] = ch

    # Три полосы-«слоя» 7x3 в колонках 2..8.
    bars = [(2, 2), (2, 6), (2, 10)]
    for i, (x0, y0) in enumerate(bars):
        fill = 'Y' if i == highlight else 'W'
        for x in range(x0, x0 + 7):
            put(x, y0, '#')
            put(x, y0 + 2, '#')
        for y in (y0 + 1,):
            put(x0, y, '#')
            put(x0 + 6, y, '#')
            for x in range(x0 + 1, x0 + 6):
                put(x, y, fill)

    # Стрелка 5x5/5x6 в колонках 10..14.
    up5 = [
        '..#..',
        '.###.',
        '#####',
        '..#..',
        '..#..',
    ]
    down5 = [
        '..#..',
        '..#..',
        '#####',
        '.###.',
        '..#..',
    ]
    top6 = [
        '#####',
        '..#..',
        '.###.',
        '#####',
        '..#..',
        '..#..',
    ]
    bottom6 = [
        '..#..',
        '..#..',
        '#####',
        '.###.',
        '..#..',
        '#####',
    ]
    if arrow == 'up':
        pattern, y0 = up5, 5
    elif arrow == 'down':
        pattern, y0 = down5, 5
    elif arrow == 'top':
        pattern, y0 = top6, 4
    else:
        pattern, y0 = bottom6, 4
    for dy, line in enumerate(pattern):
        for dx, ch in enumerate(line):
            if ch != '.':
                put(10 + dx, y0 + dy, ch)
    return grid_to_rows(grid)


# --- Иконки ---
# Имена: new, open, save, cut, copy, paste, select, rect, circle, line, text, image,
# add, delete, copy_style, paste_style, duplicate + 4 иконки порядка.

ICONS = {
    # --- Файл ---
    'new': [
        '................',
        '..######........',
        '..#WWWW##.......',
        '..#WWWW#W#......',
        '..#WWWW#WW#.....',
        '..#WWWW####.....',
        '..#WWWWWW#......',
        '..#WWWWWW#...Y..',
        '..#WWWWWW#..YYY.',
        '..#WWWWWW#...Y..',
        '..#WWWWWW#......',
        '..#WWWWWW#......',
        '..########......',
        '................',
        '................',
    ],
    'open': [
        '................',
        '................',
        '..####..........',
        '..#YYY##........',
        '..#YYYYY#######.',
        '..#YYYYYYYYYYY#.',
        '..#############.',
        '..#YYYYYYYYYYY#.',
        '..#YYYYYYYYYYY#.',
        '..#YYYYYYYYYYY#.',
        '..#YYYYYYYYYYY#.',
        '..#YYYYYYYYYYY#.',
        '..#############.',
        '................',
        '................',
    ],
    'save': [
        '................',
        '..############..',
        '..#WWWWWWWWWW#..',
        '..#WW##WWWWWW#..',
        '..#WW##WWWWWW#..',
        '..#WW##WWWWWW#..',
        '..#WW##WWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WW######WW#..',
        '..#WW#YYYY#WW#..',
        '..#WW#Y##Y#WW#..',
        '..#WW#YYYY#WW#..',
        '..############..',
        '................',
    ],

    # --- Правка (пиксели перенесены из исходного res/Toolbar.bmp) ---
    'cut': [
        '......#...#.....',
        '......#...#.....',
        '......#...#.....',
        '......##.##.....',
        '.......#.#......',
        '.......###......',
        '........#.......',
        '.......###......',
        '.......#.###....',
        '.....###.#..#...',
        '....#..#.#..#...',
        '....#..#.#..#...',
        '....#..#..##....',
        '.....##.........',
        '................',
    ],
    'copy': [
        '.######.........',
        '.#WWWW##........',
        '.#WWWW#W#.......',
        '.#W##W#######...',
        '.#WWWWW#WWWW##..',
        '.#W#####WWWW#W#.',
        '.#WWWWW#W##W####',
        '.#W#####WWWWWWW#',
        '.#WWWWW#W#####W#',
        '.#######WWWWWWW#',
        '.......#W#####W#',
        '.......#WWWWWWW#',
        '.......#########',
        '................',
        '................',
    ],
    'paste': [
        '......####......',
        '..#####YY#####..',
        '.#g#g#Y##Y##g##.',
        '.##g#......##g#.',
        '.#g#########g##.',
        '.##g#g#g#g#g#g#.',
        '.#g#g#g########.',
        '.##g#g##WWWWW##.',
        '.#g#g#g#WWWWW#W#',
        '.##g#g##W###W###',
        '.#g#g#g#WWWWWWW#',
        '.##g#g##W#####W#',
        '..######WWWWWWW#',
        '.......#########',
        '................',
    ],

    # --- Инструменты ---
    'select': [
        '................',
        '...##...........',
        '...#W#..........',
        '...#WW#.........',
        '...#WWW#........',
        '...#WWWW#.......',
        '...#WWWWW#......',
        '...#WWWWWW#.....',
        '...#WWWWWWW#....',
        '...#WWWWW####...',
        '...#WW#WW#......',
        '...#W#.#WW#.....',
        '...#.#..#WW#....',
        '...##...####....',
        '................',
    ],
    'rect': [
        '................',
        '................',
        '..############..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..############..',
        '................',
        '................',
    ],
    'circle': [
        '................',
        '................',
        '......####......',
        '....##WWWW##....',
        '...#WWWWWWWW#...',
        '...#WWWWWWWW#...',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '..#WWWWWWWWWW#..',
        '...#WWWWWWWW#...',
        '...#WWWWWWWW#...',
        '....##WWWW##....',
        '......####......',
        '................',
    ],
    'line': [
        '................',
        '..............##',
        '.............##.',
        '............##..',
        '...........##...',
        '..........##....',
        '.........##.....',
        '........##......',
        '.......##.......',
        '......##........',
        '.....##.........',
        '....##..........',
        '...##...........',
        '..##............',
        '................',
    ],
    'text': [
        '................',
        '..############..',
        '..#WWWWWWWWWW#..',
        '..############..',
        '.....##WW##.....',
        '......#WW#......',
        '......#WW#......',
        '......#WW#......',
        '......#WW#......',
        '......#WW#......',
        '......#WW#......',
        '......#WW#......',
        '......#WW#......',
        '......####......',
        '................',
    ],
    'image': [
        '................',
        '.##############.',
        '.#WWWWWWWWYYWW#.',
        '.#WWWWWWWWYYWW#.',
        '.#WWWWWWWWWWWW#.',
        '.#WWWWWWWWWWWW#.',
        '.#WWWWWggWWWWW#.',
        '.#WWWWggggWWWW#.',
        '.#WWWggggggWWW#.',
        '.#WWggggggggWW#.',
        '.#WggggggggggW#.',
        '.#gggggggggggg#.',
        '.##############.',
        '................',
        '................',
    ],

    # --- Элементы / Фон ---
    'add': [
        '................',
        '.......##.......',
        '......#YY#......',
        '......#YY#......',
        '......#YY#......',
        '..#####YY#####..',
        '..#YYYYYYYYYY#..',
        '..#YYYYYYYYYY#..',
        '..#####YY#####..',
        '......#YY#......',
        '......#YY#......',
        '......#YY#......',
        '......#YY#......',
        '.......##.......',
        '................',
    ],
    'delete': [
        '................',
        '.....######.....',
        '....########....',
        '..############..',
        '...#WW#WW#WW#...',
        '...#WW#WW#WW#...',
        '...#WW#WW#WW#...',
        '...#WW#WW#WW#...',
        '...#WW#WW#WW#...',
        '...#WW#WW#WW#...',
        '....########....',
        '................',
        '................',
        '................',
        '................',
    ],
    'copy_style': [
        '................',
        '.........#####..',
        '.........#WWW#..',
        '........#WWW#...',
        '.......#WWW#....',
        '......#WWW#.....',
        '.....#WWW#......',
        '....#WWW#.......',
        '...#YYY#........',
        '..#YYYY#........',
        '..#YYYY#........',
        '.#YYYY#.........',
        '.#YYY#..........',
        '..##............',
        '................',
    ],
    'paste_style': [
        '................',
        '......#####.....',
        '.....#WWW#......',
        '....#WWW#.......',
        '...#WWW#........',
        '..#WWW#.........',
        '.#WWW#..........',
        '#WWW#...........',
        '#YYY#.......#...',
        '#YYYY#......#...',
        '#YYYY#....#####.',
        '#YYY#......###..',
        '.###........#...',
        '................',
        '................',
    ],
    'duplicate': [
        '................',
        '.########.......',
        '.#WWWWWW#.......',
        '.#WWWWWW#.......',
        '.#WWWWWW#.......',
        '.#WWWWWW#.......',
        '.#WWWW########..',
        '.#WWWW#YYYYYY#..',
        '.######YYYYYY#..',
        '......#YYYYYY#..',
        '......#YYYYYY#..',
        '......#YYYYYY#..',
        '......#YYYYYY#..',
        '......########..',
        '................',
    ],
}

# Четыре команды порядка: на шаг назад/вперёд и на задний/передний план.
ICONS['order_back'] = order_icon(1, 'down')
ICONS['order_fwd'] = order_icon(1, 'up')
ICONS['order_toback'] = order_icon(2, 'bottom')
ICONS['order_tofront'] = order_icon(0, 'top')


# Панели: имя файла BMP -> список ключей иконок слева направо.
PANELS = [
    ('ToolbarFile.bmp', ['new', 'open', 'save']),
    ('ToolbarEdit.bmp', ['cut', 'copy', 'paste']),
    ('ToolbarTools.bmp', ['select', 'rect', 'circle', 'line', 'text', 'image']),
    ('ToolbarElements.bmp', [
        'add', 'delete', 'copy_style', 'paste_style',
        'order_back', 'order_fwd', 'order_toback', 'order_tofront',
    ]),
    ('ToolbarBackground.bmp', [
        'duplicate', 'delete', 'copy_style', 'paste_style',
        'order_back', 'order_fwd', 'order_toback', 'order_tofront',
    ]),
]


def validate_icons():
    """Проверить размеры всех матриц; при ошибке завершить работу."""
    for name, rows in ICONS.items():
        if len(rows) != HEIGHT:
            raise ValueError('%s: строк %d, нужно %d' % (name, len(rows), HEIGHT))
        for i, row in enumerate(rows):
            if len(row) != WIDTH:
                raise ValueError('%s: строка %d имеет длину %d, нужно %d: %r'
                                 % (name, i, len(row), WIDTH, row))
            for ch in row:
                if ch not in CHAR_TO_INDEX:
                    raise ValueError('%s: неизвестный символ %r' % (name, ch))


def write_bmp(path, keys):
    """Записать 4-битный BMP: keys — иконки слева направо."""
    width = WIDTH * len(keys)
    height = HEIGHT
    # 4bpp строка: 2 пикселя на байт, выравнивание до 4 байт.
    row_bytes = (width + 1) // 2
    row_stride = (row_bytes + 3) & ~3
    pixel_data = bytearray()
    # BMP хранит строки снизу вверх.
    for y in range(height - 1, -1, -1):
        line = bytearray(row_stride)
        for icon_index, key in enumerate(keys):
            row = ICONS[key][y]
            for x, ch in enumerate(row):
                idx = CHAR_TO_INDEX[ch]
                px = icon_index * WIDTH + x
                if px % 2 == 0:
                    line[px // 2] |= (idx << 4)
                else:
                    line[px // 2] |= idx
        pixel_data.extend(line)

    palette_bytes = bytearray()
    for i in range(16):
        if i < len(PALETTE):
            r, g, b = PALETTE[i]
        else:
            r, g, b = 0, 0, 0
        palette_bytes.extend(struct.pack('<BBBB', b, g, r, 0))

    header_size = 14 + 40
    offset = header_size + len(palette_bytes)
    file_size = offset + len(pixel_data)
    file_header = struct.pack('<2sIHHI', b'BM', file_size, 0, 0, offset)
    info_header = struct.pack('<IiiHHIIiiII',
                              40, width, height, 1, 4, 0,
                              len(pixel_data), 0, 0, 0, 0)
    with open(path, 'wb') as f:
        f.write(file_header)
        f.write(info_header)
        f.write(palette_bytes)
        f.write(pixel_data)


def main():
    parser = argparse.ArgumentParser(description='Сгенерировать растры кнопок панелей инструментов.')
    parser.add_argument('--bmp-dir', required=True,
                        help='Каталог для записи *.bmp (например, gui_construct/res)')
    args = parser.parse_args()

    validate_icons()
    os.makedirs(args.bmp_dir, exist_ok=True)
    for filename, keys in PANELS:
        path = os.path.join(args.bmp_dir, filename)
        write_bmp(path, keys)
        print('%s: %d иконок (%s)' % (filename, len(keys), ', '.join(keys)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
