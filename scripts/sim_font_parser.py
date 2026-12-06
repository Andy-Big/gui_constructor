import re, pathlib, sys
path = pathlib.Path(sys.argv[1])
text = path.read_bytes().decode('utf-8')
stem = path.stem
wm = f'{stem}_width[]'
dm = f'{stem}_data[]'

def parse_array(text, marker, base):
    pos = text.find(marker)
    if pos < 0:
        return None, 'no marker ' + marker
    o = text.find('{', pos)
    if o < 0:
        return None, 'no brace'
    p = o + 1
    vals = []
    while p < len(text):
        while p < len(text) and text[p] in ' \t\r\n':
            p += 1
        if p >= len(text):
            break
        if text[p] == '}':
            return vals, 'ok' if vals else 'empty'
        if text[p:p+2] == '//':
            while p < len(text) and text[p] != '\n':
                p += 1
            continue
        m = re.match(r'0[xX][0-9A-Fa-f]+|\d+', text[p:])
        if not m:
            return vals, 'bad token %r' % text[p:p+40]
        vals.append(int(m.group(), base if base == 16 else 0))
        p += len(m.group())
        while p < len(text) and text[p] in ', \t':
            p += 1
    return vals, 'eof'

w, rw = parse_array(text, wm, 0)
d, rd = parse_array(text, dm, 0)
print('width', rw, len(w) if w else None)
print('data', rd, len(d) if d else None)