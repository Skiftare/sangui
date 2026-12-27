#!/usr/bin/env python3
"""Compare frozen Start native frames before/after policy migration."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path
from start_scroll import pixel_icon
from preview import load_png

before,after=(Path(v).resolve() for v in sys.argv[1:3])
with tempfile.TemporaryDirectory() as td:
    root=Path(td);data=root/'data';apps=data/'applications';apps.mkdir(parents=True)
    for path in os.environ.get('XDG_DATA_DIRS','/usr/local/share:/usr/share').split(':'):
        mime=Path(path)/'mime'
        if (mime/'mime.cache').is_file():
            (data/'mime').symlink_to(mime,target_is_directory=True);break
    for i in range(50):
        icon=root/f'icon-{i}.png';pixel_icon(icon,(30+(3*i)%190,40+(7*i)%180,100+(11*i)%140))
        (apps/f'fixture-{i:02}.desktop').write_text(f'[Desktop Entry]\nType=Application\nName=Fixture {i:02} with a longer label\nExec=/bin/true\nIcon={icon}\nCategories=Utility;\n')
    cfg=root/'config'/'sangui';cfg.mkdir(parents=True)
    (cfg/'config.ini').write_text('[appearance]\nmotion=false\n[folders]\nWork=fixture-00.desktop;fixture-03.desktop;\n[shortcut:fixture-05.desktop]\nname=Edited local name\naliases=Launchable;\n[shortcut:fixture-06.desktop]\nhidden=true\n')
    env=dict(os.environ,XDG_DATA_HOME=str(data),XDG_DATA_DIRS=str(data),XDG_CONFIG_HOME=str(cfg.parent),XDG_STATE_HOME=str(root/'state'))
    env.pop('WAYLAND_DISPLAY',None)
    cases=[]
    for w,h,scale in ((480,368,1),(480,368,2),(280,300,1)):
        cases.extend([['--preview-start-design',mode,str(w),str(h),str(scale)] for mode in ('home','folder','all','fixture','launchable','zzzzzz')])
        cases.extend([['--preview-start-scroll',str(w),str(h),str(scale),str(offset)] for offset in (0,37,181)])
    for i,args in enumerate(cases):
        a,b=root/f'before-{i}.png',root/f'after-{i}.png'
        subprocess.run([before,*args,a],env=env,check=True)
        subprocess.run([after,*args,b],env=env,check=True)
        assert load_png(a)==load_png(b),f'Native pixel mismatch: {args}'
    print(f'{len(cases)}/{len(cases)} Start native frames pixel-identical (Home, folder, All Apps, search, alias, empty, scrolled; 1×/2×/narrow)')
