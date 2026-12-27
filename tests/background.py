#!/usr/bin/env python3
from pathlib import Path
from PIL import Image,ImageChops
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    root=Path(d);cfg=root/"config"/"sangui";cfg.mkdir(parents=True)
    data=root/"data";data.mkdir()
    env=dict(os.environ,XDG_CONFIG_HOME=str(cfg.parent),XDG_DATA_HOME=str(data),XDG_DATA_DIRS=os.environ.get("XDG_DATA_DIRS","/usr/local/share:/usr/share"))
    wallpaper=root/"local.png";Image.new("RGB",(640,360),(255,35,10)).save(wallpaper)
    broken=root/"broken.png";broken.write_bytes(b"not an image")
    for scale in (1,2):
        def draw(choice,theme="Sangui"):
            (cfg/"config.ini").write_text(f"[appearance]\ntheme={theme}\nbackground={choice}\n[wallpaper]\nselected={wallpaper}\n[effects]\nstart=80\n")
            out=root/"start.png"
            subprocess.run([binary,"--preview-surface","start",str(scale),out],env=env,check=True)
            return Image.open(out).convert("RGBA")
        for theme in ("Sangui","Tundra","Paper"):
            plain=draw("",theme);follow=draw("Wallpaper",theme);local=draw(str(wallpaper),theme)
            assert plain.size==follow.size==local.size==(620*scale,620*scale)
            assert ImageChops.difference(plain.convert("RGB"),follow.convert("RGB")).getbbox()
            assert ImageChops.difference(follow.convert("RGB"),local.convert("RGB")).getbbox() is None
            assert ImageChops.difference(plain.getchannel("A"),follow.getchannel("A")).getbbox() is None
            assert ImageChops.difference(plain,draw(str(broken),theme)).getbbox() is None
        a=draw("Pulse");b=draw("Pulse Angular")
        assert ImageChops.difference(a.convert("RGB"),b.convert("RGB")).getbbox()
print("PASS: actual Start background presets/custom/follow, corrupt fallback, retained material alpha at 1×/2×")
