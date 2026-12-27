#!/usr/bin/env python3
"""Exercise real native Home pointer movement, reorder, folder drop, cancellation and config persistence."""
import configparser
import os
import subprocess
import sys
import tempfile
from pathlib import Path
from preview import load_png

binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as td:
    root=Path(td)
    apps=root/'data'/'applications'; apps.mkdir(parents=True)
    config=root/'config'/'sangui'; config.mkdir(parents=True)
    ini=config/'config.ini'
    for name in ('Member','Alpha','Beta','Gamma','Delta'):
        (apps/(name+'.desktop')).write_text(f'[Desktop Entry]\nType=Application\nName={name}\nExec=/bin/true\n')
    env=dict(os.environ,XDG_DATA_HOME=str(apps.parent),XDG_DATA_DIRS=str(apps.parent),XDG_CONFIG_HOME=str(config.parent),XDG_STATE_HOME=str(root/'state'))
    env.pop('WAYLAND_DISPLAY',None); env['SANGUI_START_DRAG_FIXTURE']='1'
    base='[folders]\nWork=Member.desktop;\n[taskbar]\npins=Gamma.desktop;\n[appearance]\nmotion=false\n'
    for w,scale in ((480,1),(480,2),(280,1)):
        for scenario in (0,1,2,3,4,5):
            ini.write_text(base)
            png=root/f'drag-{w}-{scale}-{scenario}.png'
            subprocess.run([binary,'--start-drag-fixture',str(w),str(scale),str(scenario),png],env=env,check=True)
            cp=configparser.ConfigParser(); cp.read(ini)
            assert cp['taskbar']['pins']=='Gamma.desktop;'
            if scenario==0:
                assert cp['start']['app_order'].split(';')[:3]==['f:Work','a:Beta.desktop','a:Alpha.desktop'],cp['start']['app_order']
            elif scenario==1:
                assert cp['folders']['Work']=='Member.desktop;Alpha.desktop;'
                assert 'a:Alpha.desktop' not in cp['start']['app_order']
            elif scenario==3:
                assert cp['folders']['Folder']=='Beta.desktop;Alpha.desktop;'
                assert 'f:Folder' in cp['start']['app_order']
                continue
            else:
                assert ini.read_text()==base
                continue
            assert load_png(png)[:2]==(w*scale,465*scale)
print('Start pointer reorder/move/cancel, persistence, independent taskbar pins, 1×/2×/narrow passed')
