#!/usr/bin/env python3
"""Deterministic actual Blood/Cairo motion frames; no compositor claim."""
from pathlib import Path
from PIL import Image,ImageChops
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    root=Path(d);cfg=root/'sangui';cfg.mkdir();env=dict(os.environ,XDG_CONFIG_HOME=d,XDG_DATA_HOME=d,XDG_DATA_DIRS=d)
    def draw(age,scale,style='slide',motion=True):
        (cfg/'config.ini').write_text(f'[appearance]\nmotion={str(motion).lower()}\n[animations]\nstart-style={style}\nstart-duration=110\n')
        out=root/'motion.png';subprocess.run([binary,'--preview-start-motion',str(age),str(scale),out],env=env,check=True)
        return Image.open(out).convert('RGBA')
    for scale in (1,2):
        first=draw(0,scale);mid=draw(55,scale);final=draw(110,scale)
        x=240*scale
        assert first.getpixel((x,4*scale))[3]==0
        assert mid.getpixel((x,4*scale))[3]>0 and final.getpixel((x,4*scale))[3]>0
        assert first.getpixel((x,12*scale))[3]>0
        assert ImageChops.difference(first,final).getbbox()
        off=draw(0,scale,motion=False)
        assert off.tobytes()==final.tobytes()
        fade=draw(0,scale,'fade');assert fade.getchannel('A').getextrema()[1]<100
        assert draw(110,scale,'fade').tobytes()==final.tobytes()
        out=root/'settings.png';subprocess.run([binary,'--preview-settings-tab','12','130',str(scale),'900',out],env=env,check=True)
        assert Image.open(out).size==(900*scale,680*scale)
print('PASS: actual Start slide/fade/settled/reduced motion and Settings animation dropdown at 1×/2×')
