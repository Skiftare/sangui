#!/usr/bin/env python3
"""Exercise the Blood entry point and verify that the Cairo preview contains text.
Only Python's standard library is needed; no X11, Wayland session or GPU.
"""
import collections
import os
import resource
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path


def load_png(path):
    data = path.read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    offset = 8; compressed = bytearray()
    while offset < len(data):
        n, kind = struct.unpack_from('>I4s', data, offset)
        content = data[offset+8:offset+8+n]
        if kind == b'IHDR':
            w, h, depth, typ, c, f, interlace = struct.unpack('>IIBBBBB', content)
            assert (depth, typ, c, f, interlace) == (8, 2, 0, 0, 0)
        if kind == b'IDAT': compressed.extend(content)
        offset += n+12
    stream = zlib.decompress(compressed)
    stride = w*3; prev = bytearray(stride); rows = []
    for y in range(h):
        start = y*(stride+1); mode = stream[start]
        row = bytearray(stream[start+1:start+1+stride])
        for x in range(stride):
            a = row[x-3] if x >= 3 else 0; b = prev[x]; c = prev[x-3] if x >= 3 else 0
            if mode == 0: diff = 0
            elif mode == 1: diff = a
            elif mode == 2: diff = b
            elif mode == 3: diff = (a+b)//2
            elif mode == 4:
                p = a+b-c; pa,pb,pc = abs(p-a),abs(p-b),abs(p-c)
                diff = a if pa <= pb and pa <= pc else b if pb <= pc else c
            else: raise AssertionError(f'unknown PNG filter {mode}')
            row[x] = (row[x]+diff)&255
        rows.append(row); prev = row
    return w, h, rows


def main():
    binary = Path(sys.argv[1]).resolve()
    env = dict(os.environ); env.pop('WAYLAND_DISPLAY', None)
    # A missing Wayland session must not silently launch an ordinary window.
    fail = subprocess.run([str(binary)], env=env, capture_output=True)
    assert fail.returncode == 2 and b'Wayland session is required' in fail.stderr
    with tempfile.TemporaryDirectory() as temp:
        png = Path(temp)/'preview.png'
        subprocess.run([str(binary), '--preview', str(png)], env=env, check=True)
        peak = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
        w,h,rows = load_png(png)
        assert (w,h) == (1920,36)
        bg = (24,20,27); accent = (237,98,122); quitbg = (55,48,59)
        def pixel(x,y): return tuple(rows[y][3*x:3*x+3])
        assert pixel(0,0) == bg and pixel(960,18) == bg
        assert pixel(1866,7) == quitbg
        assert accent in collections.Counter(pixel(x,y) for y in range(h) for x in range(10,65))
        for start,end,color in [(10,67,bg),(68,135,bg),(1800,1860,bg),(1870,1905,quitbg)]:
            assert sum(pixel(x,y) != color for y in range(10,26) for x in range(start,end)) > 15
        print(f'PASS: 1920×36 actual CPU render (brand, compositor, clock, Quit); child max RSS: {peak} KiB')


if __name__ == '__main__': main()
