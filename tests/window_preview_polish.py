#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import os, subprocess, sys, tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_CONFIG_HOME=d)
    env.pop("HYPRLAND_INSTANCE_SIGNATURE",None);env.pop("NIRI_SOCKET",None)
    for scale in (1,2):
        cards=Path(d)/f"cards-{scale}.png"
        subprocess.run([binary,"--preview-window-group","cards",str(scale),cards],env=env,check=True)
        im=Image.open(cards).convert("RGB")
        assert im.size==(628*scale,166*scale),im.size
        px=lambda x,y:im.getpixel((x*scale,y*scale))
        # Card corner blends into popup instead of hard-edged rectangle.
        assert px(6,6)==px(4,8),(px(6,6),px(4,8))
        assert px(14,9)!=px(4,8)
        # Native fake image is real Cairo image data, not a placeholder.
        # The source has green corner pixels; its scaled 188x108 image is clipped.
        assert px(12,42)!=px(22,52),(px(12,42),px(22,52))
        assert px(22,52)[1]>px(22,52)[0]+25,px(22,52)
        # Adjoining cards retain a neutral background/close affordance.
        hot=px(215+172,6+8);assert max(hot)-min(hot)<45,hot
        tip=Path(d)/f"tip-{scale}.png"
        subprocess.run([binary,"--preview-window-group","tip",str(scale),tip],env=env,check=True)
        tim=Image.open(tip).convert("RGB")
        assert tim.size==im.size
        assert tim.getpixel((40*scale,50*scale))!=px(40,50), "full-title overlay missing"
        narrow=Path(d)/f"list-{scale}.png"
        subprocess.run([binary,"--preview-window-group","list",str(scale),narrow],env=env,check=True)
        nim=Image.open(narrow)
        assert nim.size==(308*scale,132*scale),nim.size
print("PASS: rounded card/thumbnail clip, native synthetic images, neutral close and narrow layout at 1×/2×")
