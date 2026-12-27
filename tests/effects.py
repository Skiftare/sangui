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
    glass=render("Glass","panel");assert glass.getpixel((300,25))[3] in (208,209,210)
    assert glass.getpixel((300,2))[3]>glass.getpixel((300,25))[3]
    custom=render("Soft","start","start=73\n");assert custom.getpixel((5,500))[3] in (185,186,187)
    assert render("Soft","runner","runner=100\n").getchannel("A").getextrema()==(255,255)
print("PASS: real per-surface alpha, opaque preset, Glass highlight and override")
