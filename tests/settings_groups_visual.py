#!/usr/bin/env python3
"""Actual Settings renderer at logical/physical sizes and grouped pages."""
from pathlib import Path
from PIL import Image,ImageChops
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    root=Path(d);cfg=root/"sangui";cfg.mkdir();env=dict(os.environ,XDG_CONFIG_HOME=d)
    avatar=root/"avatar.png"
    Image.new("RGB",(48,48),(227,97,89)).save(avatar)
    (cfg/"config.ini").write_text(f"[profile]\ndisplay_name=Local fixture\navatar_path={avatar}\nlock_greeting=true\n")
    def draw(page,scale,width,mode=0):
        out=root/"settings.png"
        subprocess.run([binary,"--preview-settings-tab",str(page),str(mode),str(scale),str(width),out],env=env,check=True)
        im=Image.open(out).convert("RGB")
        assert im.size==(width*scale,(620 if width<780 else 680)*scale)
        return im
    def search(query,scale,width):
        out=root/"search.png"
        subprocess.run([binary,"--preview-settings-search",query,str(scale),str(width),out],env=env,check=True)
        im=Image.open(out).convert("RGB")
        assert im.size==(width*scale,(620 if width<780 else 680)*scale)
        return im
    for scale in (1,2):
        for width in (600,900):
            assert ImageChops.difference(draw(10,scale,width),draw(12,scale,width)).getbbox()
            assert ImageChops.difference(draw(13,scale,width),draw(13,scale,width,999)).getbbox()
            assert ImageChops.difference(draw(14,scale,width),draw(14,scale,width,74)).getbbox()
            assert ImageChops.difference(draw(8,scale,width),draw(8,scale,width,999)).getbbox()
            assert ImageChops.difference(search("clipboard",scale,width),search("nothing matches",scale,width)).getbbox()
print("PASS: native Profile, grouped sections, collapsible Advanced and search at 1×/2× and narrow width")
