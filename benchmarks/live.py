#!/usr/bin/env python3
"""Opt-in live Wayland benchmark; never captures windows or screenshots."""
import argparse
import json
import os
import statistics
import subprocess
import time
from pathlib import Path


def sample(pid):
    fields = {}
    for line in Path(f"/proc/{pid}/status").read_text().splitlines():
        if line.startswith(("VmRSS:", "VmHWM:")):
            key, value = line.split(":", 1)
            fields[key + "_kib"] = int(value.split()[0])
    try:
        for line in Path(f"/proc/{pid}/smaps_rollup").read_text().splitlines():
            if line.startswith("Pss:"):
                fields["Pss_kib"] = int(line.split()[1])
    except (OSError, PermissionError):
        pass
    stat = Path(f"/proc/{pid}/stat").read_text().rsplit(")", 1)[1].split()
    fields["cpu_ticks"] = int(stat[11]) + int(stat[12])
    return fields


def main():
    parser = argparse.ArgumentParser(description="Measure a new Sangui process in your test Wayland session. Stop any previous Sangui instance yourself first.")
    parser.add_argument("binary", type=Path)
    parser.add_argument("--seconds", type=int, default=5)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if not os.environ.get("WAYLAND_DISPLAY"):
        parser.error("real Wayland session required; use benchmarks/run.py for headless preview")
    if not 3 <= args.seconds <= 60:
        parser.error("--seconds must be 3..60")
    binary = args.binary.resolve()
    proc = subprocess.Popen([str(binary)], stdout=subprocess.DEVNULL)
    results = {}
    try:
        time.sleep(1.5)
        if proc.poll() is not None:
            raise RuntimeError("Could not start own Sangui process (is another instance running?)")
        for state, command in [("idle", None), ("start", "toggle"), ("runner", "runner"),
                               ("settings", "settings"), ("tray", "tray")]:
            if command:
                subprocess.run([str(binary), command], check=True)
            time.sleep(0.75)
            first = sample(proc.pid)
            start = time.monotonic()
            samples = [first]
            for _ in range(args.seconds * 4):
                time.sleep(0.25)
                samples.append(sample(proc.pid))
            elapsed = time.monotonic() - start
            out = {}
            for key in ("VmRSS_kib", "VmHWM_kib", "Pss_kib"):
                vals = [s[key] for s in samples if key in s]
                if vals:
                    out[key] = {"median": statistics.median(vals), "min": min(vals), "max": max(vals)}
            out["cpu_percent_one_core"] = round((samples[-1]["cpu_ticks"] - first["cpu_ticks"]) /
                                                os.sysconf("SC_CLK_TCK") / elapsed * 100, 4)
            results[state] = out
            if command:
                subprocess.run([str(binary), command], check=True)
                time.sleep(0.5)
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
    data = {"method": "own live process, requested states (manually verify they map), 250ms samples; actual PSS if /proc permits; HWM cumulative",
            "seconds_per_state": args.seconds, "results": results}
    text = json.dumps(data, indent=2)
    if args.output:
        args.output.write_text(text + "\n")
    else:
        print(text)


if __name__ == "__main__":
    main()
