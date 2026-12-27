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
        bg = (18,16,20); accent = (237,98,122)
        def pixel(x,y): return tuple(rows[y][3*x:3*x+3])
        assert pixel(0,0) == (64,56,66) and pixel(600,18) == bg
        assert pixel(36+6,5) == (228,216,218)
        assert accent in collections.Counter(pixel(x,y) for y in range(h) for x in range(920,1000))
        for start,end in [(6,110),(920,1000),(1750,1860),(1850,1919)]:
            assert sum(pixel(x,y)!=bg for y in range(8,28) for x in range(start,end))>15
        # A controlled XDG application directory: the actual GIO catalog, not production user data.
        data=Path(temp)/"data"; apps=data/"applications"; apps.mkdir(parents=True)
        for name,extra in [("Telegram",""),("Blender",""),("Hidden App","NoDisplay=true\n")]:
            (apps/(name+".desktop")).write_text("[Desktop Entry]\nType=Application\nName="+name+"\nExec=/bin/true\n"+extra)
        env.update(XDG_DATA_HOME=str(data),XDG_DATA_DIRS=str(data))
        def render(args, name):
            target=Path(temp)/name
            subprocess.run([str(binary),*args,str(target)],env=env,check=True)
            w,h,rows=load_png(target);assert (w,h)==(440,500)
            return rows
        all_apps=render(["--preview-menu"],"all.png")
        latin=render(["--preview-menu-search","tel"],"latin.png")
        russian=render(["--preview-menu-search","еуд"],"russian.png")
        none=render(["--preview-menu-search","impossible-match"],"none.png")
        # Layout-independent physical key mapping must produce the identical result row.
        assert latin[134:168]==russian[134:168]
        assert latin[134:168]!=none[134:168]
        # The visible list contains two, not three, applications (NoDisplay honored).
        assert all_apps[170:204]!=latin[170:204]
        assert all_apps[206:240]==latin[206:240]
        # Explicit command preview must never execute commands.
        marker=Path(temp)/"executed"
        render(["--preview-runner",">touch "+str(marker)],"runner.png")
        assert not marker.exists()
        print(f"PASS: actual CPU panel, XDG search, Russian-layout fallback and NoDisplay filtering; bar preview max RSS {peak} KiB")



if __name__ == '__main__': main()
