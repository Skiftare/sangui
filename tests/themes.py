#!/usr/bin/env python3
"""Native theme/palette/export comparison; optional locker build shares config."""
from pathlib import Path
from PIL import Image
import os,re,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve();locker=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
palettes={
    "Sangui":("181a24","11131b","242735","f48fa4"),
    "Tundra":("17232b","101a21","253741","90d9c0"),
    "Paper":("f5f1eb","e9e3da","e6ded4","a64157"),
    "Fixture":("101e2a","0c1620","253345","fc8b5a"),
}
def rgb(hex):return tuple(bytes.fromhex(hex))
def close(a,b):return all(abs(x-y)<=2 for x,y in zip(a,b))
def luminance(c):
    def linear(v):
        v=v/255;return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
    return sum(k*linear(v) for k,v in zip((.2126,.7152,.0722),c))
def contrast(a,b):
    x,y=sorted((luminance(a),luminance(b)));return (y+.05)/(x+.05)
with tempfile.TemporaryDirectory() as d:
    root=Path(d)/"sangui";root.mkdir();(root/"themes").mkdir()
    (root/"themes"/"Fixture.ini").write_text("[colors]\nbackground=#101e2a\npanel=#0c1620\ncard=#253345\naccent=#fc8b5a\ntext=#eff4ff\nmuted=#b9cddd\nline=#42566a\n")
    env=dict(os.environ,XDG_CONFIG_HOME=d);out=Path(d)/"surface.png";conf=root/"config.ini"
    def config(theme,auto=False,selected="Pulse",extra=""):
        conf.write_text(f"[appearance]\ntheme={theme}\n[wallpaper]\nselected={selected}\nauto_palette={str(auto).lower()}\n[lockscreen]\nbackground=solid\n"+extra)
    def render(args,point):
        subprocess.run([binary,*args,out],env=env,check=True)
        im=Image.open(out).convert("RGBA");return im.getpixel(point)[:3]
    def export():
        before=conf.read_bytes();subprocess.run([binary,"theme","export"],env=env,check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        assert before==conf.read_bytes()
        a=re.findall(r"rgba\(([0-9a-f]{8})\)",(root/"generated"/"hyprland-theme.conf").read_text())
        b=re.findall(r"rgba\(([0-9a-f]{8})\)",(root/"generated"/"hyprland-theme.lua").read_text())
        assert a==b and len(a)==4
        return a[0][:6]
    for name,(bg,panel,card,accent) in palettes.items():
        config(name)
        for scale in (1,2):
            assert close(render(["--preview-panel","1280",str(scale)],(640*scale,2*scale)),rgb(panel)),name
            for mode,point in (("start",(10,300)),("runner",(290,3)),("settings",(590,120)),("tray",(88,2))):
                assert close(render(["--preview-surface",mode,str(scale)],tuple(v*scale for v in point)),rgb(bg)),(name,mode,scale)
            if locker:
                subprocess.run([locker,"--preview","480","720",str(scale),"idle",out],env=env,check=True)
                assert close(Image.open(out).convert("RGB").getpixel((2,2)),rgb(bg))
        focus=export()
        assert focus!=accent and contrast(rgb(focus),rgb(bg))>=2.95 and contrast(rgb(focus),rgb(card))>=2.95,(name,focus)
        print(f"{name}: accent #{accent}, muted focus border #{focus}")
    config("Paper",True);auto=render(["--preview-surface","start","1"],(10,300));assert not close(auto,rgb(palettes["Paper"][0]))
    auto_focus=export()
    config("Paper",True,"Pulse Angular");angular=render(["--preview-surface","start","1"],(10,300));assert not close(angular,rgb(palettes["Paper"][0]))
    assert export()!=palettes["Paper"][3]
    broken=Path(d)/"bad.png";broken.write_bytes(b"bad")
    config("Paper",True,str(broken));assert close(render(["--preview-surface","start","1"],(10,300)),rgb(palettes["Paper"][0]))
    config("Paper",False,extra="[theme_export]\nactive_border=#667788\n")
    assert export()=="667788"
    config("Paper",False,extra="[theme_export]\nactive_border=invalid;exec;\n")
    assert export() not in ("667788",palettes["Paper"][3])
print("PASS: fixed & custom themes, actual wallpaper source, corruption fallback, contrast-checked export and local override")
