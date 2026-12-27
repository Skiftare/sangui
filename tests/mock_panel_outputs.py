#!/usr/bin/env python3
"""Exercise the actual native multi-display transport with four independent socketpairs."""
from mock_wayland import Server,words,string,read_string
from pathlib import Path
import os,socket,subprocess,sys,tempfile,time,threading,struct

class Display(Server):
    def __init__(self,conn,target,popup=False):
        super().__init__(conn)
        self.target=target;self.popup=popup;self.scale=1 if target in (None,5) else 2
        self.globals[-1]=(5,"wl_output",4);self.globals.append((6,"wl_output",4))
        self.outputs={};self.registry=None;self.syncs=0
    def request(self,oid,opcode,p):
        kind=self.objects[oid];vals=struct.unpack("="+"I"*(len(p)//4),p)
        if kind=="display" and opcode==1:self.registry=vals[0]
        if kind=="display" and opcode==0 and self.target is None:
            self.syncs+=1
            if self.syncs==4:self.send(self.registry,1,words(6))
            elif self.syncs==5:
                self.globals.append((7,"wl_output",4));self.send(self.registry,0,words(7)+string("wl_output")+words(4))
            elif self.syncs==7:self.send(self.outputs[7],4,string("DP-3"))
        if kind=="registry" and opcode==0:
            iface,after=read_string(p,4);version,new=struct.unpack_from("=II",p,after)
            if iface=="wl_output":
                assert version==4;name=vals[0];self.outputs[name]=new;self.objects[new]=iface
                scale=1 if name==5 else 2
                self.send(new,1,words(1,1920 if scale==1 else 2560,1080 if scale==1 else 1440,60000))
                self.send(new,3,words(scale));self.send(new,4,string("eDP-1" if name==5 else "DP-2"));self.send(new,2);return
        if self.target is None:
            assert kind not in ("wl_pointer","wl_keyboard","wl_surface","layer")
            assert not (kind=="wl_seat" and opcode in (0,1))
        if kind=="zwlr_layer_shell_v1" and opcode==0:
            self.layer,surface,output,layer=vals[:4]
            assert surface==self.surface and output==self.outputs[self.target] and layer==2
            self.output=output;self.objects[self.layer]="layer";return
        if kind=="wl_surface" and opcode==3:
            self.objects[vals[0]]="frame";self.send(vals[0],0,words(0));self.delete(vals[0]);return
        if kind=="wl_surface" and opcode==6 and not self.frames and not self.pending_buffer:
            assert self.layer_props[0]==((160,60) if self.popup else (0,40))
            assert self.layer_props[1]==((6,) if self.popup else (14,))
            assert self.layer_props[2]==((0,) if self.popup else (40,)) and self.layer_props[4]==(0,)
            if self.popup:assert self.layer_props[3]==(0,0,6,120)
            self.send(self.surface,0,words(self.output));self.serial+=1
            self.send(self.layer,0,words(self.serial,160 if self.popup else 1920 if self.target==5 else 1280,60 if self.popup else 40));return
        if kind=="wl_surface" and opcode==6 and self.pending_buffer:
            super().request(oid,opcode,p);ident,w,h,stride,pixels,scale=self.frames[-1]
            assert (w,h)==((160 if self.popup else 1920 if self.target==5 else 1280)*scale,(60 if self.popup else 40)*scale)
            assert pixels and any(pixels);self.send(ident,0);return
        super().request(oid,opcode,p)

binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as d:
    pairs=[socket.socketpair() for _ in range(4)]
    env=dict(os.environ,XDG_CONFIG_HOME=d);env.pop("WAYLAND_SOCKET",None)
    client_fds=tuple(a.fileno() for a,b in pairs)
    proc=subprocess.Popen([binary,*map(str,client_fds)],env=env,pass_fds=client_fds,stderr=subprocess.PIPE,stdout=subprocess.PIPE)
    servers=[Display(pairs[0][1],None),Display(pairs[1][1],5),Display(pairs[2][1],6),Display(pairs[3][1],6,True)]
    for a,b in pairs:a.close()
    errors=[]
    def serve(s):
        try:
            while True:s.pump(time.monotonic()+15)
        except (BrokenPipeError,ConnectionResetError):pass
        except AssertionError as e:
            if str(e)!="client disconnected unexpectedly":errors.append(repr(e))
        except Exception as e:errors.append(repr(e))
    workers=[threading.Thread(target=serve,args=(s,),daemon=True) for s in servers]
    for t in workers:t.start()
    try:
        try:out,err=proc.communicate(timeout=12)
        except subprocess.TimeoutExpired:
            proc.kill();out,err=proc.communicate();raise AssertionError((out,err,errors,[(s.target,s.syncs,s.objects,s.layer_props,len(s.frames)) for s in servers]))
        assert proc.returncode==0,(out,err,errors)
        for t in workers:t.join(timeout=1)
        assert not errors,errors
        assert not servers[0].frames and all(len(s.frames)==1 for s in servers[1:])
        print(out.decode().strip())
    finally:
        if proc.poll() is None:proc.kill();proc.wait()
        for s in servers:s.close();s.conn.close()
