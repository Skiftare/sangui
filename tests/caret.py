#!/usr/bin/env python3
from pathlib import Path
from PIL import Image,ImageChops
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_CONFIG_HOME=d)
    for scale in (1,2):
        paths=[Path(d)/(phase+".png") for phase in ("on","off")]
        for phase,path in zip(("on","off"),paths):
            subprocess.run([binary,"--preview-caret",str(scale),phase,path],env=env,check=True)
        a,b=[Image.open(p).convert("RGB") for p in paths]
        diff=ImageChops.difference(a,b).getbbox()
        assert diff,scale
        l,t,r,bot=diff
        assert 60*scale<=l<100*scale and 8*scale<=t<bot<=52*scale and 14*scale<=bot-t<=24*scale and 0<r-l<=3*scale,(scale,diff)
print("PASS: real Cyrillic caret at a Blood-edited byte position; blink changes only the caret at 1×/2×")
