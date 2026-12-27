#!/usr/bin/env python3
import argparse
import json
import os
import platform
import statistics
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path


def png(path, seed):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
    width = height = 48
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            rows.extend(((seed * 31 + x * 2) % 256, (seed * 53 + y * 3) % 256, 150))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def fixture(root):
    data = root / "data"
    apps = data / "applications"
    apps.mkdir(parents=True)
    for i in range(24):
        name = f"Fixture App {i:02}"
        icon = data / f"icon{i}.png"
        png(icon, i)
        (apps / f"fixture-{i:02}.desktop").write_text(f"[Desktop Entry]\nType=Application\nName={name}\nExec=/bin/true\nIcon={icon}\n")
    env = dict(os.environ, XDG_DATA_HOME=str(data), XDG_DATA_DIRS=str(data), XDG_CONFIG_HOME=str(root / "config"))
    for name in ("WAYLAND_DISPLAY", "NIRI_SOCKET", "HYPRLAND_INSTANCE_SIGNATURE", "DBUS_SESSION_BUS_ADDRESS"):
        env.pop(name, None)
    return env


def run_child(binary, argv, env, target, helper):
    result = subprocess.run([str(helper), str(binary), *argv, str(target)], env=env, capture_output=True, text=True, check=True)
    data = json.loads(result.stdout)
    data["png_bytes"] = target.stat().st_size
    return data


def summarize(samples):
    return {k: {"median": round(statistics.median(s[k] for s in samples), 3),
                "min": round(min(s[k] for s in samples), 3),
                "max": round(max(s[k] for s in samples), 3)}
            for k in samples[0]}


def collect(binary, env, root, repeats, extended, helper):
    scenarios = {
        "panel": ["--preview"],
        "start": ["--preview-menu"],
        "start_search": ["--preview-menu-search", "fixture app 1"],
        "runner": ["--preview-runner", ">echo preview only"],
        "settings": ["--preview-settings"],
        "screenshot_popup": ["--preview-screenshot"]
    }
    if extended:
        scenarios.update({
            "panel_compact": ["--preview-panel", "1280", "1"],
            "panel_2x": ["--preview-panel", "1920", "2"],
            "panel_4k": ["--preview-panel", "3840", "1"],
            "start_2x": ["--preview-surface", "start", "2"],
            "runner_2x": ["--preview-surface", "runner", "2"],
            "settings_2x": ["--preview-surface", "settings", "2"],
            "tray": ["--preview-surface", "tray", "1"],
            "tray_2x": ["--preview-surface", "tray", "2"],
            "tray_overflow": ["--preview-surface", "tray-overflow", "1"],
            "screenshot_2x": ["--preview-surface", "screenshot", "2"],
        })
    output = root / "frame.png"
    results = {}
    for name, argv in scenarios.items():
        run_child(binary, argv, env, output, helper)  # warm filesystem/font caches
        samples = [run_child(binary, argv, env, output, helper) for _ in range(repeats)]
        results[name] = summarize(samples)
    return results


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument("--repeat", type=int, default=7)
    parser.add_argument("--legacy", action="store_true", help="Only common 1x scenarios for the 6104fe1 baseline")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"))
    args = parser.parse_args()
    if not 3 <= args.repeat <= 30:
        parser.error("--repeat must be 3..30")
    binary = args.binary.resolve()
    with tempfile.TemporaryDirectory(prefix="sangui-bench-") as directory:
        root = Path(directory)
        env = fixture(root)
        helper = root / "measure"
        subprocess.run([args.cc, "-O2", str(Path(__file__).with_name("measure.c")), "-o", str(helper)], check=True)
        result = {
            "machine": platform.machine(), "kernel": platform.release(),
            "binary_bytes": binary.stat().st_size,
            "ldd": [line.strip().split(" (0x")[0] for line in subprocess.check_output(["ldd", str(binary)], text=True).splitlines()],
            "repeats": args.repeat, "fixture_apps": 24,
            "method": "fresh subprocess via tiny C wait4 helper, one warmup, offscreen PNG on local temp filesystem; peak RSS, CPU time, wall time",
            "results": collect(binary, env, root, args.repeat, not args.legacy, helper),
        }
    text = json.dumps(result, indent=2)
    if args.output:
        args.output.write_text(text + "\n")
    else:
        print(text)


if __name__ == "__main__":
    main()
