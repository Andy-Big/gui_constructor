# -*- coding: utf-8 -*-
"""Генератор растров панелей инструментов gui_construct (16x15, 4bpp, 16 цветов).

Каждая иконка описана матрицей 15x16 символов:
  '.' — фон (C0C0C0; он же прозрачный в MFC-панели инструментов),
  '#' — чёрный контур (000000),
  'W' — белый (FFFFFF),
  'g' — серый (808080),
  'e' — светло-серый (E4E4E4) — мягкие линии/тени,
  'm' — средне-серый (B0B0B0) — металл/тень,
  'd' — тёмно-серый (404040),
  'Y' — жёлтый (FFFF00),
  'K' — золотисто-оранжевый (FFC000),
  'O' — тёмное золото (C08000),
  'N' — тёмно-синий (000080),
  'B' — синий (0060C0),
  'S' — голубой (60C0FF),
  'G' — зелёный (008040),
  'L' — светло-зелёный (80D060),
  'R' — тёмно-красный (800000).

Первые четыре цвета палитры (C0C0C0, 000000, FFFFFF, 808080) MFC при загрузке
подменяет системными цветами темы (AfxLoadSysColorBitmap); остальные остаются
как есть.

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

# Палитра в порядке индексов для 4bpp BMP (BGRA). Ровно 16 цветов — предел 4bpp
# и одновременно число записей, которые копирует AfxLoadSysColorBitmap.
PALETTE = [
    (0xC0, 0xC0, 0xC0),  # '.' фон / прозрачный (системный COLOR_BTNFACE)
    (0x00, 0x00, 0x00),  # '#' контур (системный COLOR_BTNTEXT)
    (0xFF, 0xFF, 0xFF),  # 'W' белый (системный COLOR_BTNHIGHLIGHT)
    (0x80, 0x80, 0x80),  # 'g' серый (системный COLOR_BTNSHADOW)
    (0xE4, 0xE4, 0xE4),  # 'e' светло-серый — линии/мягкие тени
    (0xB0, 0xB0, 0xB0),  # 'm' средне-серый — металл/тень
    (0x40, 0x40, 0x40),  # 'd' тёмно-серый
    (0xFF, 0xFF, 0x00),  # 'Y' жёлтый
    (0xFF, 0xC0, 0x00),  # 'K' золотисто-оранжевый
    (0xC0, 0x80, 0x00),  # 'O' тёмное золото
    (0x00, 0x00, 0x80),  # 'N' тёмно-синий
    (0x00, 0x60, 0xC0),  # 'B' синий
    (0x60, 0xC0, 0xFF),  # 'S' голубой
    (0x00, 0x80, 0x40),  # 'G' зелёный
    (0x80, 0xD0, 0x60),  # 'L' светло-зелёный
    (0x80, 0x00, 0x00),  # 'R' тёмно-красный
]
CHAR_TO_INDEX = {'.': 0, '#': 1, 'W': 2, 'g': 3, 'e': 4, 'm': 5, 'd': 6,
                 'Y': 7, 'K': 8, 'O': 9, 'N': 10, 'B': 11, 'S': 12,
                 'G': 13, 'L': 14, 'R': 15}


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
        '..#WWWW#e#......',
        '..#WWWW#ee#.....',
        '..#WWWW####.....',
        '..#WWWWWW#......',
        '..#WeeeeW#...G..',
        '..#WeeeeW#..GGG.',
        '..#WWWWWW#...G..',
        '..#WeeeeW#......',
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
        '..#YYYYYYYYYYY#.',
        '..#YYYYYYYYYYY#.',
        '..#YYYYYYYYYYY#.',
        '..#YYYYYYYYYYY#.',
        '..#YYYYYYYYYYY#.',
        '..#KKKKKKKKKKK#.',
        '..#############.',
        '................',
        '................',
    ],
    'save': [
        '................',
        '..############..',
        '..#BBBBBBBBBB#..',
        '..#BmmBBBBBBB#..',
        '..#BmmBBBBBBB#..',
        '..#BmmBBBBBBB#..',
        '..#BmmBBBBBBB#..',
        '..#BBBBBBBBBB#..',
        '..#BBBBBBBBBB#..',
        '..#BB######BB#..',
        '..#BB#WWWW#BB#..',
        '..#BB#WggW#BB#..',
        '..#BB#WWWW#BB#..',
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
        '..#####KK#####..',
        '.#g#g#K##K##g##.',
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
        '..#eeeeeeeeee#..',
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
        '.#SSSSSSSSYYSS#.',
        '.#SSSSSSSSYYSS#.',
        '.#SSSSSSSSSSSS#.',
        '.#SSSSSSSSSSSS#.',
        '.#SSSSSLLSSSSS#.',
        '.#SSSSLLLLSSSS#.',
        '.#SSSLLLLLLSSS#.',
        '.#SSLLLLLLLLSS#.',
        '.#SLLLLLLLLLLS#.',
        '.#LLLLLLLLLLLL#.',
        '.##############.',
        '................',
        '................',
    ],

    # --- Элементы / Фон ---
    'add': [
        '................',
        '.......##.......',
        '......#YY#......',
        '......#YK#......',
        '......#YK#......',
        '..#####YY#####..',
        '..#YYYYYYKKKK#..',
        '..#YYYYYYKKKK#..',
        '..#####YK#####..',
        '......#YK#......',
        '......#YK#......',
        '......#YK#......',
        '......#YK#......',
        '.......##.......',
        '................',
    ],
    'delete': [
        '................',
        '.....######.....',
        '....#gggggg#....',
        '..############..',
        '...#em#mm#mm#...',
        '...#em#mm#mm#...',
        '...#em#mm#mm#...',
        '...#em#mm#mm#...',
        '...#em#mm#mm#...',
        '...#em#mm#mm#...',
        '....########....',
        '................',
        '................',
        '................',
        '................',
    ],
    'copy_style': [
        '................',
        '.........#####..',
        '.........#KKK#..',
        '........#KKK#...',
        '.......#KKK#....',
        '......#KKK#.....',
        '.....#KKK#......',
        '....#KKK#.......',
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
        '.....#KKK#......',
        '....#KKK#.......',
        '...#KKK#........',
        '..#KKK#.........',
        '.#KKK#..........',
        '#KKK#...........',
        '#YYY#.......B...',
        '#YYYY#......B...',
        '#YYYY#....BBBBB.',
        '#YYY#......BBB..',
        '.###........B...',
        '................',
        '................',
    ],
    'duplicate': [
        '................',
        '.########.......',
        '.#eeeeee#.......',
        '.#eeeeee#.......',
        '.#eeeeee#.......',
        '.#eeeeee#.......',
        '.#eeee########..',
        '.#eeee#YYYYYK#..',
        '.######YYYYYK#..',
        '......#YYYYYK#..',
        '......#YYYYYK#..',
        '......#YYYYYK#..',
        '......#YYYYYK#..',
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


def write_indexed_bmp(path, width, height, rows):
    """Записать 4-битный (16-цветный) BMP.

    width/height — размеры, px; rows — height строк сверху вниз, каждая строка —
    список индексов палитры (0..15) длиной width.
    """
    # 4bpp строка: 2 пикселя на байт, выравнивание до 4 байт.
    row_bytes = (width + 1) // 2
    row_stride = (row_bytes + 3) & ~3
    pixel_data = bytearray()
    # BMP хранит строки снизу вверх.
    for y in range(height - 1, -1, -1):
        line = bytearray(row_stride)
        for x, idx in enumerate(rows[y]):
            if x % 2 == 0:
                line[x // 2] |= (idx << 4)
            else:
                line[x // 2] |= idx
        pixel_data.extend(line)

    palette_bytes = bytearray()
    for i in range(16):
        r, g, b = PALETTE[i] if i < len(PALETTE) else (0, 0, 0)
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


def icon_rows(key):
    """Матрица иконки (строки сверху вниз) -> список строк символов."""
    return ICONS[key]


def write_panel_bmp(path, keys):
    """Записать полосу панели: иконки keys слева направо."""
    rows = []
    for y in range(HEIGHT):
        row = []
        for key in keys:
            for ch in ICONS[key][y]:
                row.append(CHAR_TO_INDEX[ch])
        rows.append(row)
    write_indexed_bmp(path, WIDTH * len(keys), HEIGHT, rows)


def write_single_bmps(out_dir):
    """Записать каждую иконку отдельным 16x15 4-битным BMP (для правки в редакторе)."""
    os.makedirs(out_dir, exist_ok=True)
    for key in sorted(ICONS.keys()):
        rows = [[CHAR_TO_INDEX[ch] for ch in line] for line in ICONS[key]]
        path = os.path.join(out_dir, 'icon_%s.bmp' % key)
        write_indexed_bmp(path, WIDTH, HEIGHT, rows)
    print('отдельных иконок: %d -> %s' % (len(ICONS), out_dir))


# ---------------------------------------------------------------------------
# Чтение BMP, отредактированных пользователем (Photoshop и т.п.)
#
# Photoshop может сохранить 16x15 BMP как 4/8/16/24/32-битный, с RLE, с
# альфа-каналом и с другого фона. Поддерживаем несжатый BI_RGB (1/4/8/24/32 bpp)
# и BI_BITFIELDS (16/32 bpp); цвета приводим к ближайшему из палитры PALETTE.
# ---------------------------------------------------------------------------

def _read_paletted_pixels(data, off_bits, width, height, top_down, bpp,
                          palette_entry_size, palette_offset, palette_count):
    """Пиксели 1/4/8-битного BI_RGB -> список строк RGB."""
    palette = []
    for i in range(palette_count):
        pos = palette_offset + i * palette_entry_size
        b, g, r = data[pos], data[pos + 1], data[pos + 2]
        palette.append((r, g, b))
    palette_len = 1 << bpp
    while len(palette) < palette_len:
        palette.append((0, 0, 0))

    row_bytes = ((width * bpp) + 7) // 8
    row_stride = (row_bytes + 3) & ~3
    rows = []
    for y in range(height):
        sy = (height - 1 - y) if not top_down else y
        base = off_bits + sy * row_stride
        line = []
        for x in range(width):
            if bpp == 8:
                idx = data[base + x]
            elif bpp == 4:
                byte = data[base + x // 2]
                idx = (byte >> 4) if (x % 2 == 0) else (byte & 0x0F)
            else:  # 1 bpp
                byte = data[base + x // 8]
                idx = (byte >> (7 - (x % 8))) & 1
            line.append(palette[idx])
        rows.append(line)
    return rows


def _mask_extract(value, mask):
    """Выделить поле по маске и сдвинуть в младшие биты."""
    if mask == 0:
        return 0
    shift = 0
    while (mask & (1 << shift)) == 0:
        shift += 1
    return (value & mask) >> shift


def _mask_scale(value, mask):
    """Значение поля маски -> 0..255 (линейная шкала)."""
    if mask == 0:
        return 0
    bits = bin(mask).count('1')
    max_val = (1 << bits) - 1
    if max_val == 0:
        return 0
    return (value * 255 + max_val // 2) // max_val


def read_bmp_rgb(path):
    """Прочитать BMP и вернуть (width, height, rows) — rows сверху вниз, RGB."""
    with open(path, 'rb') as f:
        data = f.read()
    if len(data) < 54 or data[0:2] != b'BM':
        raise ValueError('%s: не BMP-файл' % path)
    off_bits = struct.unpack_from('<I', data, 10)[0]
    header_size = struct.unpack_from('<I', data, 14)[0]
    width, raw_height = struct.unpack_from('<ii', data, 18)
    bpp = struct.unpack_from('<H', data, 28)[0]
    compression = struct.unpack_from('<I', data, 30)[0]
    colors_used = struct.unpack_from('<I', data, 46)[0] if header_size >= 40 else 0
    if width <= 0 or raw_height == 0:
        raise ValueError('%s: неверные размеры' % path)
    top_down = raw_height < 0
    height = abs(raw_height)

    if compression == 0:
        if bpp in (1, 4, 8):
            palette_count = colors_used if colors_used else (1 << bpp)
            palette_offset = 14 + header_size
            rows = _read_paletted_pixels(data, off_bits, width, height, top_down,
                                         bpp, 4, palette_offset, palette_count)
            return width, height, rows
        if bpp == 24:
            row_bytes = width * 3
            row_stride = (row_bytes + 3) & ~3
            rows = []
            for y in range(height):
                sy = (height - 1 - y) if not top_down else y
                base = off_bits + sy * row_stride
                line = []
                for x in range(width):
                    b = data[base + x * 3]
                    g = data[base + x * 3 + 1]
                    r = data[base + x * 3 + 2]
                    line.append((r, g, b))
                rows.append(line)
            return width, height, rows
        if bpp == 32:
            row_stride = width * 4
            rows = []
            for y in range(height):
                sy = (height - 1 - y) if not top_down else y
                base = off_bits + sy * row_stride
                line = []
                for x in range(width):
                    b = data[base + x * 4]
                    g = data[base + x * 4 + 1]
                    r = data[base + x * 4 + 2]
                    line.append((r, g, b))
                rows.append(line)
            return width, height, rows
        if bpp == 16:
            # BI_RGB 16bpp — обычно X1R5G5B5.
            mask_r, mask_g, mask_b = 0x7C00, 0x03E0, 0x001F
            return _read_masked_rows(data, off_bits, width, height, top_down, 16,
                                     mask_r, mask_g, mask_b)
        raise ValueError('%s: неподдерживаемая глубина BI_RGB %d bpp' % (path, bpp))

    if compression == 3:  # BI_BITFIELDS
        if header_size >= 52:
            mask_r, mask_g, mask_b = struct.unpack_from('<III', data, 14 + 40)
        else:
            mask_r, mask_g, mask_b = struct.unpack_from('<III', data, 54)
        return _read_masked_rows(data, off_bits, width, height, top_down, bpp,
                                 mask_r, mask_g, mask_b)

    raise ValueError('%s: неподдерживаемое сжатие BMP (%d)' % (path, compression))


def _read_masked_rows(data, off_bits, width, height, top_down, bpp, mask_r, mask_g, mask_b):
    """Пиксели 16/32-битного BI_RGB/BI_BITFIELDS по маскам -> строки RGB."""
    bytes_per_px = bpp // 8
    row_bytes = width * bytes_per_px
    row_stride = (row_bytes + 3) & ~3
    rows = []
    for y in range(height):
        sy = (height - 1 - y) if not top_down else y
        base = off_bits + sy * row_stride
        line = []
        for x in range(width):
            pos = base + x * bytes_per_px
            if bytes_per_px == 4:
                value = struct.unpack_from('<I', data, pos)[0]
            else:
                value = struct.unpack_from('<H', data, pos)[0]
            r = _mask_scale(_mask_extract(value, mask_r), mask_r)
            g = _mask_scale(_mask_extract(value, mask_g), mask_g)
            b = _mask_scale(_mask_extract(value, mask_b), mask_b)
            line.append((r, g, b))
        rows.append(line)
    return width, height, rows


# Обратное отображение: индекс палитры -> символ матрицы.
INDEX_TO_CHAR = {v: k for k, v in CHAR_TO_INDEX.items()}


def nearest_palette_index(rgb):
    """Ближайший цвет палитры PALETTE (евклидово расстояние по RGB)."""
    r, g, b = rgb
    best = 0
    best_dist = None
    for i, (pr, pg, pb) in enumerate(PALETTE):
        d = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
        if best_dist is None or d < best_dist:
            best_dist = d
            best = i
    return best


def load_single_icon(path):
    """Прочитать отредактированную иконку и преобразовать в матрицу символов."""
    width, height, rows = read_bmp_rgb(path)
    if width != WIDTH or height != HEIGHT:
        raise ValueError('%s: размер %dx%d, нужно %dx%d'
                         % (path, width, height, WIDTH, HEIGHT))
    out = []
    for row in rows:
        line = ''
        for rgb in row:
            line += INDEX_TO_CHAR[nearest_palette_index(rgb)]
        out.append(line)
    return out


def load_single_dir(in_dir):
    """Загрузить отредактированные иконки из каталога; отсутствующие оставить как есть."""
    loaded = 0
    missing = []
    for key in sorted(ICONS.keys()):
        path = os.path.join(in_dir, 'icon_%s.bmp' % key)
        if not os.path.isfile(path):
            missing.append(key)
            continue
        ICONS[key] = load_single_icon(path)
        loaded += 1
    if loaded == 0:
        raise ValueError('в каталоге %s нет файлов icon_*.bmp' % in_dir)
    print('загружено отредактированных иконок: %d' % loaded)
    if missing:
        print('без изменений (нет файла): %s' % ', '.join(missing))


def main():
    parser = argparse.ArgumentParser(description='Сгенерировать растры кнопок панелей инструментов.')
    parser.add_argument('--bmp-dir',
                        help='Каталог для записи готовых полос панелей *.bmp (gui_construct/res)')
    parser.add_argument('--single-dir',
                        help='Каталог для записи отдельных иконок icon_<имя>.bmp (16x15, 4bpp)')
    parser.add_argument('--from-single-dir',
                        help='Каталог с отредактированными icon_<имя>.bmp: прочитать их и '
                             'собрать полосы панелей в --bmp-dir')
    args = parser.parse_args()
    if not args.bmp_dir and not args.single_dir:
        parser.error('нужен --bmp-dir и/или --single-dir')

    validate_icons()
    if args.from_single_dir:
        load_single_dir(args.from_single_dir)
        validate_icons()
    if args.single_dir:
        write_single_bmps(args.single_dir)
    if args.bmp_dir:
        os.makedirs(args.bmp_dir, exist_ok=True)
        for filename, keys in PANELS:
            path = os.path.join(args.bmp_dir, filename)
            write_panel_bmp(path, keys)
            print('%s: %d иконок (%s)' % (filename, len(keys), ', '.join(keys)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
