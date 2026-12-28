#!/usr/bin/env python3
"""Real verified C helper bridge + inert release payloads in isolated HOME."""
import hashlib
import importlib.util
import io
import os
from pathlib import Path, PurePosixPath
import subprocess
import sys
import tarfile
import tempfile

binary=Path(sys.argv[1]).resolve()
helper=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else Path(__file__).resolve().parents[1]/"scripts/local-release-install.py"
spec=importlib.util.spec_from_file_location("local_release",helper)
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
commit="a"*40
with tempfile.TemporaryDirectory() as d:
    root=Path(d);home=root/"home";home.mkdir()
    env=dict(os.environ,HOME=str(home),XDG_DATA_HOME=str(home/".local/share"))
    subprocess.run([binary],env=env,check=True)
    def archive(tag,shell):
        stem=f"sangui-{tag}-linux-x86_64";path=root/(stem+".tar.gz")
        with tarfile.open(path,"w:gz",format=tarfile.USTAR_FORMAT) as tar:
            dirs={str(parent) for name in module.ALLOWED for parent in PurePosixPath(stem,name).parents if str(parent)!="."}
            for directory in sorted(dirs):
                item=tarfile.TarInfo(directory);item.type=tarfile.DIRTYPE;tar.addfile(item)
            for name in sorted(module.ALLOWED):
                content=b"inert fixture only"
                if name==module.HELPER_FILE:content=helper.read_bytes()
                if name==module.SHELL:content=shell
                if name==module.METADATA:content=f"artifact_tag={tag}\nversion={tag}\ncommit={commit}\norigin=official-release\nofficial=1\n".encode()
                item=tarfile.TarInfo(f"{stem}/{name}");item.size=len(content);tar.addfile(item,io.BytesIO(content))
        return path,hashlib.sha256(path.read_bytes()).hexdigest()
    old,digest=archive("v0.0.1",binary.read_bytes())
    subprocess.run([sys.executable,"-I",helper,"install","--tag","v0.0.1","--archive",old,"--sha256",digest,"--commit",commit],env=env,check=True)
    new,new_digest=archive("v0.0.2",b"inert replacement only")
    installed=home/".local/bin/sangui"
    subprocess.run([installed,new,new_digest,commit],env=env,check=True,timeout=20)
    assert installed.read_bytes()==b"inert replacement only"
    subprocess.run([sys.executable,"-I",helper,"check","--tag","v0.0.2"],env=env,check=True)
print("PASS: real C-to-verified-helper receipt transaction in isolated fixture HOME; no real install")
