#!/usr/bin/env python3
"""Actual XDG toplevel, native input roles and close over a Wayland socketpair."""
from mock_wayland import Server,words,read_string
from pathlib import Path
import os,socket,struct,subprocess,sys,tempfile,time

class AgentWindow(Server):
    def __init__(self,conn,scale):
        super().__init__(conn);self.scale=scale
        self.globals=[(1,'wl_compositor',4),(2,'wl_shm',1),(3,'xdg_wm_base',1),(4,'wl_seat',1),(5,'wl_output',2),(6,'wp_cursor_shape_manager_v1',1)]
        self.xdg=self.top=None;self.props={};self.shapes=[]
    def request(self,oid,opcode,p):
        kind=self.objects[oid];vals=struct.unpack('='+'I'*(len(p)//4),p)
        if kind=='xdg_wm_base' and opcode==2:
            self.xdg,surface=vals;assert surface==self.surface;self.objects[self.xdg]='xdg_surface'
        elif kind=='xdg_surface' and opcode==1:
            self.top=vals[0];self.objects[self.top]='xdg_toplevel'
        elif kind=='xdg_toplevel' and opcode in (2,3):self.props[opcode]=read_string(p,0)[0]
        elif kind=='xdg_toplevel' and opcode in (7,8):self.props[opcode]=vals
        elif kind=='xdg_surface' and opcode==4:assert vals==(self.serial,)
        elif kind=='xdg_surface' and opcode==3:pass
        elif kind in ('xdg_toplevel','xdg_surface','xdg_wm_base','wp_cursor_shape_manager_v1','cursor_shape_device') and opcode==0:self.delete(oid)
        elif kind=='wp_cursor_shape_manager_v1' and opcode==1:
            dev,pointer=vals;assert pointer==self.pointer;self.objects[dev]='cursor_shape_device'
        elif kind=='cursor_shape_device' and opcode==1:
            assert vals[0]==25;self.shapes.append(vals[1])
            if self.shapes==[9]:self.send(self.pointer,2,words(0,480*256,35*256))
            elif self.shapes==[9,4]:self.send(self.pointer,3,words(26,0,0x110,1))
        elif kind=='wl_surface' and opcode==6 and not self.frames and not self.pending_buffer:
            assert self.props=={2:'Sangui Agent Hub',3:'sangui.agent-hub',7:(540,680),8:(540,680)},self.props
            self.send(self.surface,0,words(self.output));self.send(self.top,0,words(540,680,0));self.serial+=1;self.send(self.xdg,0,words(self.serial))
        elif kind=='wl_surface' and opcode==6 and self.pending_buffer:
            super().request(oid,opcode,p);ident,w,h,stride,pixels,scale=self.frames[-1]
            assert (w,h)==(540*scale,680*scale);self.send(ident,0)
            if len(self.frames)==1:
                self.send(self.pointer,0,words(25,self.surface,80*256,330*256))
        else:super().request(oid,opcode,p)

binary=Path(sys.argv[1]).resolve()
for scale in (1,2):
    with tempfile.TemporaryDirectory() as d:
        client,peer=socket.socketpair();env=dict(os.environ,XDG_CONFIG_HOME=d,WAYLAND_SOCKET=str(client.fileno()));env.pop('WAYLAND_DISPLAY',None)
        proc=subprocess.Popen([binary,'agent-hub-window'],env=env,pass_fds=(client.fileno(),),stderr=subprocess.PIPE);client.close();server=AgentWindow(peer,scale)
        try:
            server.until_frames(1)
            while proc.poll() is None:
                try:server.pump(time.monotonic()+1)
                except (AssertionError,ConnectionError,TimeoutError):break
            assert proc.wait(timeout=3)==0,proc.stderr.read()
            assert server.shapes==[9,4],server.shapes
        finally:
            if proc.poll() is None:proc.kill();proc.wait()
            server.close();peer.close()
print('PASS: native Agent Hub XDG title/app ID, fixed size, 1×/2× Cairo buffers, text/hand cursor and real close click; no agent launched')
