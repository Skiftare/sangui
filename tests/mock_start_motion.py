#!/usr/bin/env python3
from mock_wayland import Server,words,read_string
from pathlib import Path
import os,socket,subprocess,sys,tempfile,time,struct
class Start(Server):
    def __init__(self,conn,scale):
        super().__init__(conn);self.scale=scale;self.regions={};self.input=[];self.input_tops=[];self.callbacks=0
    def request(self,oid,op,p):
        kind=self.objects[oid];vals=struct.unpack('='+'I'*(len(p)//4),p)
        if kind=='zwlr_layer_shell_v1' and op==0:
            self.layer,surface,output,layer=vals[:4];assert surface==self.surface and output==self.output and layer==2
            self.objects[self.layer]='layer';return
        if kind=='layer' and op<=4:assert not self.frames
        if kind=='wl_compositor' and op==1:self.regions[vals[0]]=[]
        elif kind=='region' and op==1:self.regions[oid].append(vals);return
        elif kind=='wl_surface' and op==5:self.input=list(self.regions.get(vals[0],[]));return
        elif kind=='wl_surface' and op==3:
            self.callbacks+=1;self.objects[vals[0]]='frame';self.send(vals[0],0,words(0));self.delete(vals[0]);return
        elif kind=='wl_surface' and op==6 and not self.frames and not self.pending_buffer:
            assert self.layer_props[0]==(480,380) and self.layer_props[1]==(6,) and self.layer_props[2]==(0,)
            self.send(self.surface,0,words(self.output));self.serial+=1;self.send(self.layer,0,words(self.serial,480,380));return
        elif kind=='wl_surface' and op==6 and self.pending_buffer:
            super().request(oid,op,p);ident,w,h,stride,pixels,scale=self.frames[-1]
            assert (w,h)==(480*scale,380*scale);assert self.input
            self.input_tops.append(min(r[1] for r in self.input));self.send(ident,0);return
        super().request(oid,op,p)
binary=Path(sys.argv[1]).resolve()
for scale in (1,2):
    with tempfile.TemporaryDirectory() as d:
        a,b=socket.socketpair();env=dict(os.environ,XDG_CONFIG_HOME=d,WAYLAND_SOCKET=str(a.fileno()));env.pop('WAYLAND_DISPLAY',None)
        proc=subprocess.Popen([binary,'protocol'],env=env,pass_fds=(a.fileno(),),stderr=subprocess.PIPE);a.close();server=Start(b,scale)
        try:
            server.until_frames(3)
            while proc.poll() is None:
                try:server.pump(time.monotonic()+2)
                except (AssertionError,ConnectionError,TimeoutError):break
            assert proc.wait(timeout=3)==0,proc.stderr.read()
            assert server.input_tops==[10,1,0],server.input_tops
            assert server.callbacks==2,server.callbacks
        finally:
            if proc.poll() is None:proc.kill();proc.wait()
            server.close();b.close()
print('PASS: Start animation preserves actual Wayland layer geometry, shifts native input region with pixels and stops frame callbacks at 1×/2×')
