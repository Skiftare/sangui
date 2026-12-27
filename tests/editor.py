#!/usr/bin/env python3
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image

def main():
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as d:
        path = Path(d)
        source = path / "source.png"
        out = path / "out.png"
        preview = path / "preview.png"
        for size in [(1920,1080),(3840,2160)]:
            Image.new("RGB",size,(57,66,79)).save(source)
            subprocess.run([binary,"--editor-fixture",source,out],check=True)
            result=Image.open(out).convert("RGB")
            assert result.size==size
            assert result.getpixel((275,155))==(0,0,0)
            assert result.getpixel((190,20))==(255,209,102)
            assert result.getpixel((500,500))==(57,66,79)
            assert result.getpixel((70,50))==(255,98,110)
            subprocess.run([binary,"--preview-editor",source,preview],check=True)
            assert Image.open(preview).size==(960,720)
        test=Image.new("RGB",(200,160),(20,30,40));test.putpixel((21,31),(200,30,70));test.save(source)
        subprocess.run([binary,"--editor-crop-fixture",source,out],check=True)
        cropped=Image.open(out).convert("RGB");assert cropped.size==(100,80) and cropped.getpixel((1,1))==(200,30,70)
        source.write_bytes(b"not PNG")
        assert subprocess.run([binary,"--editor-fixture",source,out]).returncode==2
        # Reject oversized image before allocating/decompressing pixels.
        header=b"\x89PNG\r\n\x1a\n"+struct.pack(">I",13)+b"IHDR"+struct.pack(">II",65535,65535)
        source.write_bytes(header)
        assert subprocess.run([binary,"--editor-fixture",source,out]).returncode==2
    print("PASS: native original-resolution 1080p/4K annotation and redaction, same render preview, invalid/oversized PNG refusal")

if __name__=="__main__":
    main()
