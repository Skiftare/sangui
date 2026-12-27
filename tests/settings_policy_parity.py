#!/usr/bin/env python3
"""Compare native Settings frames across the fixed policy ABI migration."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image, ImageChops

before,after=(Path(v).resolve() for v in sys.argv[1:3])
with tempfile.TemporaryDirectory() as td:
    root=Path(td);cfg=root/'config'/'sangui';cfg.mkdir(parents=True)
    env=dict(os.environ,XDG_CONFIG_HOME=str(cfg.parent),XDG_DATA_HOME=str(root/'data'),XDG_STATE_HOME=str(root/'state'))
    env.pop('WAYLAND_DISPLAY',None)
    cases=[(1,27,''),(2,0,''),(2,4,''),(6,9,''),(8,18,''),(8,19,''),
           (8,32,''),(8,999,''),(9,29,''),(11,60,''),
           (12,130,''),(13,4,''),(13,999,''),
           (14,5,''),(14,74,'[start]\ngrid_rows=4\n'),
           (15,78,''),(15,78,'[file-picker]\nprovider=sangui\n')]
    total=0
    for width,scale in ((600,1),(900,1),(900,2)):
        for tab,drop,ini in cases:
            (cfg/'config.ini').write_text('[appearance]\nmotion=false\n'+ini)
            a,b=root/'before.png',root/'after.png'
            args=['--preview-settings-tab',str(tab),str(drop),str(scale),str(width)]
            subprocess.run([before,*args,a],env=env,check=True)
            subprocess.run([after,*args,b],env=env,check=True)
            with Image.open(a) as old,Image.open(b) as new:
                assert old.size==new.size
                assert not any(band.getbbox() for band in ImageChops.difference(old.convert('RGBA'),new.convert('RGBA')).split()), (width,scale,tab,drop,ini)
            total+=1
    print(f'{total}/{total} native Settings frames pixel-identical (fixed/dropdown/dynamic/advanced/provider; narrow/1×/2×)')
