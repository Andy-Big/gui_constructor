# -*- coding: utf-8 -*-
import struct
from pathlib import Path

p = Path(r"D:\Projects\bmp2image\gui_construct\EXAMPLE_PROJECT\t5.guip")
data = p.read_bytes()
idx = data.find(b"fonts")
print("index", idx)
if idx >= 0:
    chunk = data[max(0, idx - 16) : idx + 16]
    print("hex:", chunk.hex(" "))
    print("repr:", repr(chunk.decode("utf-8", errors="replace")))