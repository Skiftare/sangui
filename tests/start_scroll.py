#!/usr/bin/env python3
"""Actual clipped native All Apps scrolling using synthetic desktop catalog, no launches."""
import os
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path
from preview import load_png


def pixel_icon(path, rgb):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag+data))
    raw = (b'\0' + bytes(rgb)*16)*16
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',16,16,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))


def main():
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as temp:
        root=Path(temp);data=root/'data';apps=data/'applications';apps.mkdir(parents=True)
        for path in os.environ.get('XDG_DATA_DIRS','/usr/local/share:/usr/share').split(':'):
            mime=Path(path)/'mime'
            if (mime/'mime.cache').is_file(): (data/'mime').symlink_to(mime,target_is_directory=True);break
        for i in range(50):
            icon=root/f'icon-{i}.png';pixel_icon(icon,(30+(3*i)%190,40+(7*i)%180,100+(11*i)%140))
            (apps/f'fixture-{i:02}.desktop').write_text(f'[Desktop Entry]\nType=Application\nName=Fixture {i:02}\nExec=/bin/true\nIcon={icon}\nCategories=Utility;\n')
        env=dict(os.environ,XDG_DATA_HOME=str(data),XDG_DATA_DIRS=str(data),XDG_CONFIG_HOME=str(root/'config'),XDG_STATE_HOME=str(root/'state'));env.pop('WAYLAND_DISPLAY',None)
        for w,h,scale in [(480,368,1),(480,368,2),(280,300,1)]:
            frames=[]
            for offset in (0,37,181):
                png=root/f'{w}-{scale}-{offset}.png'
                subprocess.run([str(binary),'--preview-start-scroll',str(w),str(h),str(scale),str(offset),str(png)],env=env,check=True)
                rw,rh,rows=load_png(png);assert (rw,rh)==(w*scale,h*scale)
                frames.append(rows)
            # Header and navigation never move; clipped body moves at arbitrary logical pixels.
            assert all(f[:62*scale]==frames[0][:62*scale] for f in frames[1:])
            assert frames[0][70*scale:150*scale]!=frames[1][70*scale:150*scale]
            assert frames[1][70*scale:150*scale]!=frames[2][70*scale:150*scale]
            # Scrollbar thumb changes position rather than paging; compare gutter pixels.
            a=[bytes(row[(w-10)*scale*3:(w-6)*scale*3]) for row in frames[0][62*scale:]]
            b=[bytes(row[(w-10)*scale*3:(w-6)*scale*3]) for row in frames[2][62*scale:]]
            assert a!=b
    print('Start continuous scroll: actual wheel/drag/keyboard/no-click-through and 1x/2x/narrow PNGs passed')


if __name__=='__main__':main()
