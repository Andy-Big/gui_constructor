import pathlib, re

def skip_ws(s, p):
    while p < len(s) and s[p] in ' \t\r\n':
        p += 1
    return p

def skip_line_comment(s, p):
    if p + 1 < len(s) and s[p:p+2] == '//':
        p += 2
        while p < len(s) and s[p] != '\n':
            p += 1
    return p

def find_substr(hay, needle):
    return hay.find(needle)

def parse_u8_cpp(file_text, marker):
    pos = find_substr(file_text, marker)
    if pos < 0:
        return None, 'no marker'
    o = file_text.find('{', pos)
    if o < 0:
        return None, 'no brace'
    p = o + 1
    vals = []
    while p < len(file_text):
        p = skip_ws(file_text, p)
        if p >= len(file_text):
            break
        if file_text[p] == '}':
            return vals, 'ok' if vals else 'empty'
        p = skip_line_comment(file_text, p)
        p = skip_ws(file_text, p)
        if p < len(file_text) and file_text[p] == '}':
            return vals, 'ok' if vals else 'empty'
        # strtoul simulation
        m = re.match(r'0[xX][0-9A-Fa-f]+|\d+', file_text[p:])
        if not m:
            return vals, 'strtoul_fail at %d: %r' % (p, file_text[p:p+50])
        vals.append(m.group())
        p += len(m.group())
        while p < len(file_text) and file_text[p] in ', \t':
            p += 1
    return vals, 'eof'

path = pathlib.Path(r'd:/Projects/bmp2image/gui_construct/EXAMPLE_PROJECT/fonts/fnt14.cpp')
# as read in C++ binary (with BOM bytes)
raw = path.read_bytes()
text = raw.decode('latin-1')  # byte-preserving
vals, st = parse_u8_cpp(text, 'fnt14_data[]')
print(st, len(vals) if vals else 0)
if st != 'ok' and st != 'empty':
    print(st)