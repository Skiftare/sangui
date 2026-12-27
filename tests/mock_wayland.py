#!/usr/bin/env python3
"""Protocol-level integration test: real libwayland-client + Cairo, no compositor/GPU.

This does not replace smoke tests against Niri or Hyprland. The deliberately
small server accepts only the subset of Wayland requests used by this panel.
"""
import argparse
import array
import collections
import mmap
import os
import socket
import struct
import subprocess
import tempfile
import threading
import time
from pathlib import Path


U32 = struct.Struct("=I")
HEADER = struct.Struct("=II")


def words(*args):
    return struct.pack("=" + "I" * len(args), *args)


def string(value):
    data = value.encode() + b"\0"
    return words(len(data)) + data + b"\0" * (-len(data) % 4)


def read_string(data, offset):
    length = U32.unpack_from(data, offset)[0]
    start = offset + 4
    return data[start:start + length - 1].decode(), start + ((length + 3) & ~3)


class Server:
    def __init__(self, conn):
        self.conn = conn
        self.conn.settimeout(8)
        self.incoming = bytearray()
        self.fds = collections.deque()
        self.objects = {1: "display"}
        self.globals = [
            (1, "wl_compositor", 4), (2, "wl_shm", 1),
            (3, "zwlr_layer_shell_v1", 1), (4, "wl_seat", 1),
            (5, "wl_output", 2),
        ]
        self.surface = self.layer = self.pointer = self.output = None
        self.layer_props = {}
        self.pools = {}
        self.buffers = {}
        self.mappings = []
        self.pending_buffer = None
        self.frames = []
        self.damage = []
        self.serial = 10
        self.scale = 1

    def send(self, oid, opcode, payload=b""):
        self.conn.sendall(HEADER.pack(oid, ((len(payload) + 8) << 16) | opcode) + payload)

    def delete(self, oid):
        self.objects.pop(oid, None)
        self.send(1, 1, words(oid))

    def configure(self, width):
        self.serial += 1
        self.send(self.layer, 0, words(self.serial, width, 40))

    def request(self, oid, opcode, p):
        kind = self.objects[oid]
        vals = struct.unpack("=" + "I" * (len(p) // 4), p)
        if kind == "display" and opcode == 1:
            new, = vals
            self.objects[new] = "registry"
            for name, iface, version in self.globals:
                self.send(new, 0, words(name) + string(iface) + words(version))
        elif kind == "display" and opcode == 0:
            self.send(vals[0], 0, words(0)); self.delete(vals[0])
        elif kind == "registry" and opcode == 0:
            iface, after = read_string(p, 4)
            version, new = struct.unpack_from("=II", p, after)
            assert (vals[0], iface) in [(x, y) for x, y, _ in self.globals]
            self.objects[new] = iface
            if iface == "wl_seat": self.send(new, 0, words(1))
            if iface == "wl_output":
                self.output = new
                self.send(new, 3, words(self.scale)); self.send(new, 2)
        elif kind == "wl_compositor" and opcode == 0:
            self.surface = vals[0]; self.objects[self.surface] = "wl_surface"
        elif kind == "wl_compositor" and opcode == 1:
            self.objects[vals[0]]="region"
        elif kind == "region" and opcode == 0:
            self.delete(oid)
        elif kind == "region" and opcode in (1,2):
            pass
        elif kind == "wl_surface" and opcode in (4,5):
            pass
        elif kind == "wl_seat" and opcode == 0:
            self.pointer = vals[0]; self.objects[self.pointer] = "wl_pointer"
        elif kind == "zwlr_layer_shell_v1" and opcode == 0:
            self.layer, surface, output, layer = vals[:4]
            namespace, _ = read_string(p, 16)
            assert surface == self.surface and output == self.output and layer == 2 and namespace == "sangui"
            self.objects[self.layer] = "layer"
        elif kind == "layer" and opcode <= 4:
            self.layer_props[opcode] = vals
        elif kind == "layer" and opcode == 6:
            assert vals == (self.serial,)
        elif kind == "wl_surface" and opcode == 6:
            if self.pending_buffer:
                ident = self.pending_buffer
                m, offset, w, h, stride = self.buffers[ident]
                pixels = bytes(m[offset:offset + stride * h])
                self.frames.append((ident, w, h, stride, pixels, self.scale))
                self.pending_buffer = None
            elif not self.frames:
                assert self.layer_props[0] == (0, 40)
                assert self.layer_props[1] == (14,)
                assert self.layer_props[2] == (40,)
                assert self.layer_props[4] == (0,)
                if self.output: self.send(self.surface, 0, words(self.output))
                self.configure(1920)
        elif kind == "wl_surface" and opcode == 1:
            assert vals[0], "mapped panel must never attach a null buffer"
            self.pending_buffer = vals[0]
        elif kind == "wl_surface" and opcode == 8:
            assert vals == (self.scale,)
        elif kind == "wl_surface" and opcode in (2, 9):
            self.damage.append(vals)
        elif kind == "wl_shm" and opcode == 0:
            ident, size = vals
            fd = self.fds.popleft()
            try:
                m = mmap.mmap(fd, size, access=mmap.ACCESS_READ)
            finally:
                os.close(fd)
            self.mappings.append(m); self.pools[ident] = m; self.objects[ident] = "pool"
        elif kind == "pool" and opcode == 0:
            ident, offset, w, h, stride, fmt = vals
            assert fmt in (0,1) and stride >= w * 4 and len(self.pools[oid]) >= offset + stride*h
            self.buffers[ident] = (self.pools[oid], offset, w, h, stride)
            self.objects[ident] = "buffer"
        elif kind == "pool" and opcode == 1:
            self.delete(oid); del self.pools[oid]
        elif kind == "buffer" and opcode == 0:
            self.delete(oid); del self.buffers[oid]
        elif (kind, opcode) in (("layer", 7), ("wl_surface", 0)):
            self.delete(oid)
        else:
            raise AssertionError(f"unexpected request {kind}[{oid}] opcode={opcode}")

    def pump(self, deadline):
        while len(self.incoming) < 8:
            self.receive(deadline)
        oid, op_size = HEADER.unpack_from(self.incoming)
        size = op_size >> 16
        assert size >= 8 and size % 4 == 0
        while len(self.incoming) < size:
            self.receive(deadline)
        payload = bytes(self.incoming[8:size]); del self.incoming[:size]
        self.request(oid, op_size & 0xFFFF, payload)

    def receive(self, deadline):
        self.conn.settimeout(max(0.001, deadline - time.monotonic()))
        data, ancillary, flags, _ = self.conn.recvmsg(65536, socket.CMSG_SPACE(64))
        assert data, "client disconnected unexpectedly"
        assert not flags & socket.MSG_CTRUNC
        self.incoming.extend(data)
        for level, kind, value in ancillary:
            if level == socket.SOL_SOCKET and kind == socket.SCM_RIGHTS:
                fds = array.array("i"); fds.frombytes(value[:len(value) // fds.itemsize * fds.itemsize]); self.fds.extend(fds)

    def until_frames(self, count):
        deadline = time.monotonic() + 8
        while len(self.frames) < count:
            self.pump(deadline)
        return self.frames[count-1]

    def click_quit(self, width):
        assert self.pointer
        # wl_fixed coordinates are signed 24.8 fixed point.
        self.send(self.pointer, 0, words(25, self.surface, (width - 34) * 256, 18 * 256))
        self.send(self.pointer, 3, words(26, 0, 0x110, 0))

    def close(self):
        for fd in self.fds: os.close(fd)
        for mapping in self.mappings: mapping.close()


def validate(frame, logical_width):
    ident, w, h, stride, pixels, scale = frame
    assert (w, h) == (logical_width * scale, 40 * scale)
    bg = bytes(round(v*0.96) for v in (0x1b,0x13,0x11))  # BGRA on little-endian Linux, ignore X byte
    accent = bytes((0xa4,0x8f,0xf4))
    quitbg = bytes((0x2d, 0x25, 0x29))
    def sample(x, y):
        off = (y*scale)*stride + x*scale*4
        return pixels[off:off+3]
    assert sample(0, 0)==bytes((0x52,0x40,0x3c)) and all(abs(a-b)<=1 for a,b in zip(sample(logical_width//4,18),bg))
    assert any(pixels[i:i+3]==accent for i in range(0,stride*h,4)), "Start/settings accent not painted"
    assert sum(sample(x,y)!=bg for y in range(8,28) for x in range(logical_width-130,logical_width-5))>15
    return ident


def memory(pid):
    metrics = {}
    for line in Path(f"/proc/{pid}/smaps_rollup").read_text().splitlines():
        if line.startswith(("Rss:", "Pss:", "Pss_Anon:", "Pss_File:", "Pss_Shmem:")):
            key, value = line.split(":", 1); metrics[key] = int(value.split()[0])
    return metrics


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument("--capture", type=Path, help="optional raw PPM of the first real rendered frame")
    args = parser.parse_args()
    binary = args.binary.resolve()
    with tempfile.TemporaryDirectory(prefix="sangui-mock-") as runtime:
        path = str(Path(runtime) / "wayland-test")
        with socket.socket(socket.AF_UNIX) as listener:
            listener.bind(path); listener.listen(4); listener.settimeout(8)
            env = dict(os.environ, XDG_RUNTIME_DIR=runtime, XDG_CONFIG_HOME=runtime, WAYLAND_DISPLAY="wayland-test", NIRI_SOCKET="mock")
            env.pop("HYPRLAND_INSTANCE_SIGNATURE", None)
            env.pop("DBUS_SESSION_BUS_ADDRESS", None)
            proc = subprocess.Popen([str(binary)], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            server = probe = probe_conn = probe_thread = None
            probe_errors=[]
            try:
                probe_conn,_=listener.accept()
                probe=Server(probe_conn)
                def serve_probe():
                    try:
                        while True:
                            probe.pump(time.monotonic()+30)
                            assert probe.surface is None and probe.pointer is None
                    except (ConnectionResetError,BrokenPipeError):pass
                    except AssertionError as e:
                        if str(e)!="client disconnected unexpectedly":probe_errors.append(repr(e))
                    except OSError as e:probe_errors.append(repr(e))
                probe_thread=threading.Thread(target=serve_probe,daemon=True);probe_thread.start()
                conn, _ = listener.accept()
                with conn:
                    server = Server(conn)
                    initial = server.until_frames(1)
                    first = validate(initial, 1920)
                    print("PASS: native layer-shell configure + real shm/Cairo pixels")
                    # No redraw is needed while idle. Keep buffer busy for resize test.
                    time.sleep(0.2)
                    print("Idle process memory (KiB):", memory(proc.pid))
                    if args.capture:
                        _, w, h, stride, pixels, _ = initial
                        rgb = bytearray()
                        for y in range(h):
                            for x in range(w):
                                off = y*stride+x*4; b, g, r = pixels[off:off+3]; rgb.extend((r,g,b))
                        args.capture.write_bytes(f"P6\n{w} {h}\n255\n".encode() + rgb)
                    server.configure(1280)
                    resized = server.until_frames(2)
                    second = validate(resized, 1280)
                    assert first != second
                    # Both buffers are compositor-owned. Reconfigure again, release only one.
                    before = bytes(server.buffers[first][0])
                    server.configure(1600)
                    server.send(first, 0)  # wl_buffer.release
                    last = server.until_frames(3)
                    validate(last, 1600)
                    assert before == initial[4]
                    print("PASS: resize with outstanding buffers, no overwrite before release")
                    # Free both buffers, scale the entered output to 2x and expect new pixels.
                    server.send(second, 0)
                    server.send(last[0], 0)
                    server.scale = 2
                    server.send(server.output, 3, words(2)); server.send(server.output, 2)
                    scaled = server.until_frames(4)
                    validate(scaled, 1600)
                    print("PASS: output scale 2, actual 3200x80 buffer")
                    # Reload on the same mapped panel and keep its exclusive zone.
                    surface,layer,props=server.surface,server.layer,dict(server.layer_props)
                    server.send(scaled[0],0)
                    config=Path(runtime)/"sangui"/"config.ini"
                    config.parent.mkdir(exist_ok=True)
                    config.write_text("[appearance]\ntheme=Paper\n")
                    subprocess.run([str(binary),"reload"],env=env,check=True)
                    revised=server.until_frames(5)
                    assert revised[1:4]==scaled[1:4] and revised[4]!=scaled[4]
                    assert server.surface==surface and server.layer==layer and server.layer_props==props
                    print("PASS: config reload updates pixels on the same mapped layer/exclusive zone")
                    subprocess.run([str(binary),"stop"],env=env,check=True)
                    out, err = proc.communicate(timeout=5)
                    assert proc.returncode == 0, (out, err, proc.returncode)
                    probe_thread.join(timeout=3)
                    assert not probe_errors,probe_errors
                    print("PASS: control socket stop exits the actual Blood entry point")
            finally:
                if proc.poll() is None: proc.kill(); proc.wait()
                if server: server.close()
                if probe_conn:probe_conn.close()
                if probe_thread:probe_thread.join(timeout=1)
                if probe:probe.close()


if __name__ == "__main__":
    main()
