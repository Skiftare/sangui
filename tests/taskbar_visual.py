#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_CONFIG_HOME=d)
    for scale in (1,2):
        out=Path(d)/"panel.png";subprocess.run([binary,"--preview-taskbar",str(scale),out],env=env,check=True)
        im=Image.open(out).convert("RGB")
        assert im.size==(1280*scale,40*scale)
        # 40+2+40+2+3*40+2*2, centered as one group. Focused tile is 32 square.
        x=(1280-208)//2+84
        pixel=lambda dx,y: im.getpixel(((x+dx)*scale,y*scale))
        active=pixel(5,20);assert max(active)-min(active)<30,active
        panel=pixel(5,2);assert all(8<=a-b<=24 for a,b in zip(active,panel)),(active,panel)
        assert pixel(20,37)==(245,242,247)
        assert pixel(62,37)==(180,184,203)
        # Only the explicitly urgent fixture carries the red badge.
        urgent=[pixel(i,y) for i in range(84,124) for y in range(0,12)]
        assert (231,101,93) in urgent
        assert not any(pixel(i,y)==(231,101,93) for i in range(0,84) for y in range(0,5))
print("PASS: square neutral focus, centered running marks and explicit urgent badge at 1×/2×")
