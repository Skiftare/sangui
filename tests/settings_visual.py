#!/usr/bin/env python3
from pathlib import Path
from PIL import Image,ImageChops
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    root=Path(d);cfg=root/"sangui";cfg.mkdir();env=dict(os.environ,XDG_CONFIG_HOME=d)
    def draw(tab,drop,scale,width=900,ini=""):
        (cfg/"config.ini").write_text(ini)
        out=root/"settings.png"
        subprocess.run([binary,"--preview-settings-tab",str(tab),str(drop),str(scale),str(width),out],env=env,check=True)
        im=Image.open(out).convert("RGB")
        assert im.size==(width*scale,(620 if width<780 else 680)*scale)
        return im
    for scale in (1,2):
        for width in (600,900):
            base=draw(2,0,scale,width);drop=draw(2,1,scale,width)
            assert ImageChops.difference(base,drop).getbbox()
            lo=draw(6,0,scale,width,"[effects]\npanel=65\n");hi=draw(6,0,scale,width,"[effects]\npanel=100\n")
            assert ImageChops.difference(lo,hi).getbbox()
            displays=draw(11,0,scale,width);all_displays=draw(11,60,scale,width,"[panel]\nprimary-output=DP-2\nall-outputs=true\n")
            assert ImageChops.difference(displays,all_displays).getbbox()
            off=draw(9,0,scale,width);on=draw(9,0,scale,width,"[screenshot]\ninclude_cursor=true\n")
            assert ImageChops.difference(off,on).getbbox()
            fixed=draw(1,0,scale,width,"[appearance]\ntheme=Paper\n");auto=draw(1,0,scale,width,"[appearance]\ntheme=Paper\n[wallpaper]\nauto_palette=true\n")
            assert ImageChops.difference(fixed,auto).getbbox()
print("PASS: actual Settings dropdown, draggable slider values, screenshot cursor and color source at 1×/2× and narrow width")
