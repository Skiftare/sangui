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
        assert im.size==(144*scale,98*scale)
        assert im.getpixel((0,0))[3]==0
        # Six icons in the hidden fixture, no duplicated four visible entries.
        for slot in range(6):
            x=(8+slot%4*32)*scale;y=(8+slot//4*32)*scale
            tile=im.crop((x,y,x+32*scale,y+32*scale))
            assert len(tile.getcolors(tile.width*tile.height))>1,slot
        out=Path(d)/"actions.png"
        subprocess.run([binary,"--preview-surface","tray",str(scale),out],env=env,check=True)
        actions=Image.open(out).convert("RGBA")
        assert 176*scale<=actions.width<=400*scale and actions.height==176*scale
        assert actions.getpixel((0,0))[3]==0
        out=Path(d)/"panel.png"
        subprocess.run([binary,"--preview-tray-panel",str(scale),out],env=env,check=True)
        assert Image.open(out).size==(1280*scale,40*scale)
print("PASS: fitted hidden-only tray grid, compact panel and rounded corners at 1×/2×")
