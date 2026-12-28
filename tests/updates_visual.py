#!/usr/bin/env python3
from pathlib import Path
from PIL import Image,ImageChops
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_CONFIG_HOME=d)
    for scale in (1,2):
        images=[]
        for state in (0,1,2,3,4,5,6,7,8,9,10,11):
            p=Path(d)/f"{scale}-{state}.png"
            subprocess.run([binary,"--preview-settings-tab","19",str(state),str(scale),p],env=env,check=True)
            im=Image.open(p).convert("RGB")
            assert im.size==(900*scale,680*scale)
            images.append(im)
        for i in range(1,len(images)):
            assert ImageChops.difference(images[0],images[i]).getbbox()
print("PASS: native Updates states at 1×/2×")
