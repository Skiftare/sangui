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
        env["XDG_CONFIG_HOME"]=str(Path(temp)/"config")
        png = Path(temp)/"preview.png"
        subprocess.run([str(binary), "--preview", str(png)], env=env, check=True)
        peak = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
        w,h,rows = load_png(png)
        assert (w,h) == (1920,36)
        bg=(18,16,20); accent=(237,98,122)
        def pixel(x,y): return tuple(rows[y][3*x:3*x+3])
        assert pixel(0,0)==(64,56,66)
        assert pixel(40,5)==accent
        assert sum(pixel(x,y)!=bg for y in range(8,28) for x in range(1800,1919))>20
        # A controlled XDG application directory: real GIO catalog, not production user data.
        data=Path(temp)/"data"; apps=data/"applications"; apps.mkdir(parents=True)
        for name,extra in [("Telegram",""),("Blender",""),("Hidden App","NoDisplay=true\n")]:
            (apps/(name+".desktop")).write_text("[Desktop Entry]\nType=Application\nName="+name+"\nExec=/bin/true\n"+extra)
        env.update(XDG_DATA_HOME=str(data),XDG_DATA_DIRS=str(data))
        def render(args,name,size):
            target=Path(temp)/name
            subprocess.run([str(binary),*args,str(target)],env=env,check=True)
            w,h,rows=load_png(target);assert (w,h)==size
            return rows
        all_apps=render(["--preview-menu"],"all.png",(620,620))
        latin=render(["--preview-menu-search","tel"],"latin.png",(620,620))
        russian=render(["--preview-menu-search","еуд"],"russian.png",(620,620))
        none=render(["--preview-menu-search","impossible-match"],"none.png",(620,620))
        assert latin[146:242]==russian[146:242]
        assert latin[146:242]!=none[146:242]
        assert all_apps[146:242]!=latin[146:242]
        # Controlled config must affect actual native rendering.
        root=Path(env["XDG_CONFIG_HOME"])/"sangui";root.mkdir(parents=True)
        (root/"config.ini").write_text("[appearance]\ntheme=Paper\n[panel]\nmodules=start;clock;settings;\n[folders]\nWork=Telegram.desktop;\n")
        configured=render(["--preview-menu"],"configured.png",(620,620))
        assert configured[150]!=all_apps[150], "theme and folders must affect real pixels"
        render(["--preview-settings"],"settings.png",(600,620))
        marker=Path(temp)/"executed"
        render(["--preview-runner",">touch "+str(marker)],"runner.png",(440,500))
        assert not marker.exists()
        print(f"PASS: actual CPU panel, XDG search/grid, Russian-layout fallback, theme/folder configuration, constructor and safe runner preview; bar peak RSS {peak} KiB")



if __name__ == '__main__': main()
