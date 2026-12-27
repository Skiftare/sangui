#!/usr/bin/env python3
from pathlib import Path
from PIL import Image, ImageChops
import os, subprocess, sys, tempfile

binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as work:
    env=dict(os.environ,XDG_CONFIG_HOME=work)
    def render(scale,stage):
        path=Path(work)/f'{scale}-{stage}.png'
        subprocess.run([binary,'--preview-task-drag',str(scale),stage,path],env=env,check=True)
        return Image.open(path).convert('RGB')
    for scale in (1,2):
        frames={k:render(scale,k) for k in ('rest','lift','shift','retarget','settled','drop','cancel')}
        assert frames['rest'].size==(1280*scale,40*scale)
        assert not ImageChops.difference(frames['rest'],frames['cancel']).getbbox()
        for key in ('lift','shift','retarget','settled','drop'):
            diff=ImageChops.difference(frames['rest'],frames[key]).getbbox()
            assert diff and diff[0]>=620*scale and diff[2]<=745*scale,(key,diff)
        for a,b in (('lift','shift'),('shift','settled'),('shift','retarget')):
            assert ImageChops.difference(frames[a],frames[b]).getbbox(),(a,b)
        assert frames['rest'].getpixel((640*scale,37*scale))==(245,242,247)
        assert frames['drop'].getpixel((724*scale,37*scale))==(245,242,247)
        assert frames['drop'].getpixel((640*scale,37*scale))==(180,184,203)
    config=Path(work)/'sangui'/'config.ini';config.parent.mkdir(exist_ok=True)
    config.write_text('[appearance]\nmotion=false\n')
    assert not ImageChops.difference(render(1,'lift'),render(1,'settled')).getbbox()
    assert not ImageChops.difference(render(1,'rest'),render(1,'cancel')).getbbox()
print('PASS: native ghost, temporal displacement, retarget, exact group bounds, drop/cancel and reduced motion at integer scales')
