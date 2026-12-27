#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_CONFIG_HOME=d)
    for scale in (1,2):
        out=Path(d)/"hidden.png"
        subprocess.run([binary,"--preview-surface","tray-overflow",str(scale),out],env=env,check=True)
        im=Image.open(out).convert("RGBA")
        assert im.size==(144*scale,80*scale)
        assert im.getpixel((0,0))[3]==0
        # Six icons in the hidden fixture, no duplicated four visible entries.
        for slot in range(6):
            x=(8+slot%4*32)*scale;y=(8+slot//4*32)*scale
            tile=im.crop((x,y,x+32*scale,y+32*scale))
            assert len(tile.getcolors(tile.width*tile.height))>1,slot
        for n,w,h in ((1,48,48),(2,80,48),(7,144,80)):
            out=Path(d)/f"hidden-{n}.png"
            subprocess.run([binary,"--preview-tray-overflow",str(n),str(scale),out],env=env,check=True)
            assert Image.open(out).size==(w*scale,h*scale)
        out=Path(d)/"tooltip.png"
        subprocess.run([binary,"--preview-tray-tooltip",str(scale),out],env=env,check=True)
        im=Image.open(out).convert("RGBA");assert 80*scale<=im.width<180*scale and im.height==42*scale
        out=Path(d)/"actions.png"
        subprocess.run([binary,"--preview-surface","tray",str(scale),out],env=env,check=True)
        actions=Image.open(out).convert("RGBA")
        assert 176*scale<=actions.width<=400*scale and actions.height==176*scale
        assert actions.getpixel((0,0))[3]==0
        out=Path(d)/"panel.png"
        subprocess.run([binary,"--preview-tray-panel",str(scale),out],env=env,check=True)
        assert Image.open(out).size==(1280*scale,40*scale)
print("PASS: fitted hidden-only tray grid, compact panel and rounded corners at 1×/2×")
