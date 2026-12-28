#!/usr/bin/env python3
"""Real Wayland transport with a mock Hyprland focus-grab global."""
from mock_wayland import Server, words
from pathlib import Path
import os, socket, struct, subprocess, sys, tempfile, time

class Preview(Server):
    def __init__(self, conn):
        super().__init__(conn)
        self.globals.append((6, "hyprland_focus_grab_manager_v1", 1))
        self.grabs = 0

    def request(self, oid, op, payload):
        kind = self.objects[oid]
        vals = struct.unpack("="+"I"*(len(payload)//4), payload)
        if kind == "zwlr_layer_shell_v1" and op == 0:
            self.layer, surface, output, layer = vals[:4]
            assert surface == self.surface and output == 0 and layer == 2
            self.objects[self.layer] = "layer"
            return
        if kind == "wl_surface" and op == 6 and not self.frames and not self.pending_buffer:
            assert self.layer_props[0] == (332, 132) and self.layer_props[2] == (0,)
            self.serial += 1
            self.send(self.layer, 0, words(self.serial, 332, 132))
            return
        if kind == "hyprland_focus_grab_manager_v1" and op == 0:
            self.grabs += 1
            self.objects[vals[0]] = "focus-grab"
            return
        if kind == "focus-grab" and op in (0, 1, 2):
            return
        if (kind, op) in (("focus-grab", 3), ("hyprland_focus_grab_manager_v1", 1)):
            self.delete(oid)
            return
        super().request(oid, op, payload)

with tempfile.TemporaryDirectory() as d:
    a, b = socket.socketpair()
    env = dict(os.environ, XDG_CONFIG_HOME=d, WAYLAND_SOCKET=str(a.fileno()))
    env.pop("WAYLAND_DISPLAY", None)
    proc = subprocess.Popen([Path(sys.argv[1]).resolve()], env=env, pass_fds=(a.fileno(),), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    a.close()
    server = Preview(b)
    try:
        try:
            while True:
                server.pump(time.monotonic()+8)
        except (BrokenPipeError, ConnectionResetError):
            pass
        except AssertionError as e:
            if str(e) != "client disconnected unexpectedly":
                raise
        out, err = proc.communicate(timeout=3)
        assert proc.returncode == 0, (out, err, server.grabs)
        assert len(server.frames) == 1 and server.grabs == 0
        print(out.decode().strip())
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
        server.close()
        b.close()
