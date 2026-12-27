#!/usr/bin/env python3
from PIL import Image
from pathlib import Path
import os,re,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    env=dict(os.environ,XDG_CONFIG_HOME=d)
    root=Path(d)/"sangui";root.mkdir()
    config=root/"config.ini";out=Path(d)/"wallpaper.png"
    def render(name,auto=False):
        config.write_text("[wallpaper]\nselected="+name+"\nmanaged=false\nauto_palette="+str(auto).lower()+"\n")
        subprocess.run([binary,"--preview-wallpaper",out],env=env,check=True)
        im=Image.open(out).convert("RGB");assert im.size==(1920,1080)
        return im.getpixel((1500,500))
    a=render("Pulse");b=render("Pulse Angular");assert a!=b
    assert not (root/"generated").exists()
    render("Pulse",True)
    subprocess.run([binary,"--preview-wallpaper-settings",out],env=env,check=True)
    assert Image.open(out).size==(900,680)
    assert not (root/"generated").exists()
    before=config.read_bytes();subprocess.run([binary,"theme","export"],env=env,check=True)
    assert before==config.read_bytes()
    legacy=(root/"generated/hyprland-theme.conf").read_text();lua=(root/"generated/hyprland-theme.lua").read_text()
    assert len(re.findall(r"rgba\([0-9a-f]{8}\)",legacy))==4
    assert re.findall(r"rgba\([0-9a-f]{8}\)",legacy)==re.findall(r"rgba\([0-9a-f]{8}\)",lua)
    assert "hl.config" in lua and "exec" not in lua
    invalid=Path(d)/"broken.jpg";invalid.write_text("invalid image");render(str(invalid),True)
    subprocess.run([binary,"--preview-panel","1280","1",out],env=env,check=True)
print("PASS: approved wallpaper presets, adaptive palette preview, corrupt-file fallback and isolated Hyprland export")
