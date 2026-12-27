"""Opt-in real isolation test. Failure is a failing exit, never treated as proof."""
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import host

with tempfile.TemporaryDirectory(prefix="sangui-sdk-probe-") as work:
    root = Path(work)
    sentinel = root / "sentinel"
    sentinel.write_text("synthetic secret")
    probe = root / "probe"
    subprocess.run(["cc", "-Wall", "-Wextra", "-Werror",
                    str(Path(__file__).with_name("sandbox_probe.c")), "-o", str(probe)], check=True)
    env = {"HOME":"fixture", "DBUS_SESSION_BUS_ADDRESS":"fixture",
           "WAYLAND_DISPLAY":"fixture", "DISPLAY":"fixture",
           "SSH_AUTH_SOCK":"fixture", "SANGUI_FIXTURE_TOKEN":"fixture"}
    os.environ.update(env)
    result = host.run_sandbox(probe, str(sentinel).encode()+b"\n",
                              hashlib.sha256(probe.read_bytes()).hexdigest())
    if result != b"PASS\n":
        raise RuntimeError("Sandbox isolation NOT verified")
    print("Real sandbox isolation probe passed")
