#!/usr/bin/env python3
"""Regenerate the native feature gallery from a release build and clipboard demo executable."""
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image, ImageOps

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
from visual_baseline import prepare

binary, clip = [Path(p).resolve() for p in sys.argv[1:3]]
output = Path(sys.argv[3]).resolve() if len(sys.argv) > 3 else Path(__file__).parent
output.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix="sangui-gallery-") as tmp:
    tmp = Path(tmp)
    env, config, _, _, _ = prepare(tmp)
    names = {"blender": "Blender", "chromium": "Chromium", "firefox": "Firefox",
             "gimp": "Image Editor", "editor": "Code Editor", "terminal": "Terminal",
             "files": "Files", "audio": "Audio", "calendar": "Calendar", "notes": "Notes",
             "camera": "Camera", "viewer": "Image Viewer", "chat": "Messenger", "ide": "IDE",
             "calculator": "Calculator", "archive": "Archive", "monitor": "Monitor",
             "writer": "Writer", "player": "Music", "tools": "Developer Tools"}
    for ident, label in names.items():
        path = tmp / "data/applications" / f"{ident}.desktop"
        path.write_text(re.sub(r"(?m)^Name=.*$", f"Name={label}", path.read_text()))
    (tmp / "config/sangui/config.ini").write_text(config.format(theme="Sangui", material="Soft").replace("Fixture User", "Alex"))
    def render(name, *args):
        path = output / f"{name}.png"
        subprocess.run([binary, *map(str, args), path], env=env, cwd=ROOT, check=True)
        return path
    render("start", "--preview-start-design", "home", 620, 480, 2)
    render("start-folder", "--preview-start-design", "folder", 620, 480, 2)
    quick = render("quick-run", "--preview-runner-frame", 2, 1000, "edit")
    # The runner fixture has a transparent animation backing area.
    with Image.open(quick) as image:
        cropped = image.crop(image.getbbox())
    cropped.save(quick, optimize=True)
    render("settings", "--preview-settings-tab", 0, 0, 2, 900)
    thumbnail = tmp / "wallpaper.png"
    with Image.open(ROOT / "assets/pulse.jpg") as image:
        ImageOps.fit(image.convert("RGB"), (400, 240)).save(thumbnail)
    subprocess.run([clip, thumbnail, output / "clipboard.png", output / "clipboard-search.png"], check=True, env=env)
    source = tmp / "editor-input.png"
    # Actual native Start surface on bundled wallpaper, to serve as editor input.
    with Image.open(ROOT / "assets/pulse.jpg") as wallpaper:
        frame = ImageOps.fit(wallpaper.convert("RGB"), (960, 600)).convert("RGBA")
    with Image.open(output / "start.png") as screen:
        panel = screen.convert("RGBA")
        panel.thumbnail((480, 430))
        frame.alpha_composite(panel, (12, 12))
    frame.save(source)
    render("editor", "--preview-editor", source)
