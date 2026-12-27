#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_CONFIG_HOME=d)
    root=Path(d)/"sangui";root.mkdir()
    def render(preset, surface, extra=""):
        (root/"config.ini").write_text("[effects]\npreset="+preset+"\n"+extra)
        out=Path(d)/"out.png"
        args=["--preview-panel","1280","1"] if surface=="panel" else ["--preview-surface",surface,"1"]
        subprocess.run([binary,*args,out],env=env,check=True)
        return Image.open(out).convert("RGBA")
    default=render("Soft","panel")
    assert default.getpixel((300,25))[3] in (244,245)
    assert default.getpixel((0,0))[3]==255
    opaque=render("Opaque","panel");assert opaque.getchannel("A").getextrema()==(255,255)
    legacy=render("Glass","panel");assert legacy.getpixel((300,25))[3] in (244,245)
    assert render("Glass","panel","panel=80\n").getpixel((300,25))[3] in (203,204,205)
    custom=render("Soft","start","start=73\n");assert custom.getpixel((5,500))[3] in (185,186,187)
    runner=render("Soft","runner","runner=100\n");assert runner.getpixel((0,0))[3]==0 and runner.getpixel((5,30))[3]==255
    for preset,interior in (("Soft",245),("Opaque",255)):
        (root/"config.ini").write_text(f"[effects]\npreset={preset}\n")
        for scale in (1,2):
            out=Path(d)/"scaled.png";subprocess.run([binary,"--preview-surface","start",str(scale),out],env=env,check=True)
            im=Image.open(out).convert("RGBA");assert im.getpixel((0,0))[3]==0
            # Radius 10: sample the antialiased arc rather than an arbitrary icon/content pixel.
            assert 0<im.getpixel((3*scale,3*scale))[3]<interior
            assert im.getpixel((5*scale,5*scale))[3]==interior
            assert im.getpixel((10*scale,10*scale))[3]==interior
print("PASS: real per-surface alpha, opaque preset, legacy preset migration, rounded alpha and overrides")
