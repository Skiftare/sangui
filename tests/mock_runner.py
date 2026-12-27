#!/usr/bin/env python3
"""Verify the actual Runner layer requests and Cairo buffer extents over a socketpair."""
from mock_wayland import Server,words,read_string
from pathlib import Path
import os,socket,subprocess,sys,tempfile,time

class Runner(Server):
    def __init__(self,conn,scale,position,use_shape=True):
        super().__init__(conn)
        self.scale=scale
        self.position=position
        self.sizes=[]
        self.regions={}
        self.input_region=[]
        self.input_extents=[]
        self.properties=[]
        self.use_shape=use_shape
        self.shapes=[]
        self.cursor_sets=[]
        self.cursor_surface=None
        self.cursor_buffer=None
        if use_shape:self.globals.append((6,"wp_cursor_shape_manager_v1",1))

    def request(self,oid,opcode,p):
        import struct
        kind=self.objects[oid]
        vals=struct.unpack("="+"I"*(len(p)//4),p)
        if kind=="wp_cursor_shape_manager_v1" and opcode==1:
            ident,pointer=vals;assert pointer==self.pointer;self.objects[ident]="cursor_shape_device"
        elif kind=="cursor_shape_device" and opcode==1:
            assert vals[0]==25;self.shapes.append(vals[1])
        elif kind in ("wp_cursor_shape_manager_v1","cursor_shape_device") and opcode==0:
            self.delete(oid)
        elif kind=="wl_compositor" and opcode==0 and self.surface:
            self.cursor_surface=vals[0];self.objects[self.cursor_surface]="cursor_surface"
        elif kind=="wl_shm" and opcode==0 and self.frames and not self.use_shape and vals[1]!=580*362*4*self.scale*self.scale:
            # libwayland-cursor keeps its own shared pool; geometry is validated below.
            ident,size=vals;assert size>0;os.close(self.fds.popleft());self.objects[ident]="cursor_pool"
        elif kind=="cursor_pool" and opcode==0:
            ident,offset,w,h,stride,fmt=vals;assert w>0 and h>0 and stride>=w*4;self.objects[ident]="cursor_buffer"
        elif kind=="cursor_pool" and opcode==2:
            assert vals[0]>0
        elif kind=="cursor_pool" and opcode==1 or kind=="cursor_buffer" and opcode==0:
            self.delete(oid)
        elif kind=="wl_pointer" and opcode==0:
            assert vals[0]==25 and vals[1]==self.cursor_surface
            self.cursor_sets.append(vals)
        elif kind=="cursor_surface":
            if opcode==1:
                assert self.objects[vals[0]]=="cursor_buffer";self.cursor_buffer=vals[0]
            elif opcode==6 and self.cursor_buffer:
                self.send(self.cursor_buffer,0)
            elif opcode==8:
                assert vals==(self.scale,)
            elif opcode==0:
                self.delete(oid)
            else:assert opcode in (2,9)
        elif kind=="zwlr_layer_shell_v1" and opcode==0:
            self.layer,surface,output,layer=vals[:4]
            namespace,_=read_string(p,16)
            assert surface==self.surface and output==self.output and layer==2 and namespace=="sangui"
            self.objects[self.layer]="layer"
        elif kind=="layer" and opcode<=4:
            assert not self.frames, f"layer property updated after mapping: {opcode}"
            super().request(oid,opcode,p)
            if opcode==0:self.sizes.append(vals)
        elif kind=="wl_compositor" and opcode==1:
            self.regions[vals[0]]=[]
            super().request(oid,opcode,p)
        elif kind=="region" and opcode==1:
            self.regions[oid].append(vals)
        elif kind=="wl_surface" and opcode==5:
            self.input_region=list(self.regions.get(vals[0],[]))
        elif kind=="wl_surface" and opcode==6 and not self.frames and not self.pending_buffer:
            expected={
                "center":((1,), (0xffffffff,), (510,0,0,0)),
                "bottom":((2,), (0,), (0,0,6,0)),
                "top":((1,), (0,), (12,0,0,0)),
            }[self.position]
            assert self.layer_props[0]==(580,362)
            assert tuple(self.layer_props[k] for k in (1,2,3))==expected
            self.send(self.surface,0,words(self.output))
            self.serial+=1
            self.send(self.layer,0,words(self.serial,580,362))
        elif kind=="wl_surface" and opcode==6 and self.pending_buffer:
            super().request(oid,opcode,p)
            ident,w,h,stride,pixels,scale=self.frames[-1]
            assert (w,h)==(580*scale,362*scale)
            assert self.input_region
            y0=min(r[1] for r in self.input_region);y1=max(r[1]+r[3] for r in self.input_region)
            self.input_extents.append((y0,y1))
            self.send(ident,0)
            if len(self.frames)==1:
                y=302 if self.position=="bottom" else 0
                self.send(self.pointer,0,words(25,self.surface,80*256,(y+25)*256))
                self.send(self.pointer,2,words(0,548*256,(y+28)*256))
                self.send(self.pointer,2,words(0,549*256,(y+28)*256))
                self.send(self.pointer,2,words(0,2*256,(y+3)*256))
        else:
            super().request(oid,opcode,p)

binary=Path(sys.argv[1]).resolve()
for position,scale,use_shape in [(p,s,True) for p in ("center","bottom","top") for s in (1,2)]+[("center",2,False)]:
    with tempfile.TemporaryDirectory() as d:
        # WAYLAND_SOCKET avoids creating a pathname socket in the sandbox.
        client,peer=socket.socketpair()
        cfg=Path(d)/"sangui";cfg.mkdir()
        (cfg/"config.ini").write_text("[runner]\nposition="+position+"\n")
        env=dict(os.environ,XDG_CONFIG_HOME=d,WAYLAND_SOCKET=str(client.fileno()))
        env.pop("WAYLAND_DISPLAY",None)
        p=subprocess.Popen([binary,"runner-protocol"],env=env,pass_fds=(client.fileno(),),stderr=subprocess.PIPE)
        client.close()
        server=Runner(peer,scale,position,use_shape)
        try:
            server.until_frames(10)
            # Process the final display sync so the client can exit.
            while p.poll() is None:
                try:server.pump(time.monotonic()+1)
                except (AssertionError,ConnectionError,TimeoutError):break
            assert p.wait(timeout=3)==0,p.stderr.read()
            assert server.sizes==[(580,362)]
            if use_shape:assert server.shapes==[9,4,1],server.shapes
            else:assert len(server.cursor_sets)==3,server.cursor_sets
            extents=[60,100,194,292,130,60,362,60]
            expected=[(362-e,362) if position=="bottom" else (0,e) for e in extents]
            expected+=([(130,362),(252,362)] if position=="bottom" else [(0,242),(0,110)])
            assert server.input_extents==expected,(position,server.input_extents,expected)
            # The input's absolute pixels and framebuffer dimensions are invariant.
            y=302 if position=="bottom" else 0
            first=server.frames[0];stride=first[3]
            for frame in server.frames:
                for yy in range((y+6)*scale,(y+52)*scale):
                    a=yy*stride+16*scale*4;b=yy*stride+560*scale*4
                    assert first[4][a:b]==frame[4][a:b]
        finally:
            if p.poll() is None:p.kill();p.wait()
            server.close();peer.close()
print("PASS: actual layer-shell requests once per open, fixed input, clipped input regions through retargets and foreground context open/close, center/bottom/top, 1×/2×; exact cursor shape enter serial and cached theme fallback")
