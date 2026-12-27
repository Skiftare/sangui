#!/usr/bin/env python3
"""Exercise the actual CLI with fake grim/slurp/clipboard executables; no display accessed."""
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path


def main():
    binary=Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as temp:
        t=Path(temp); bin=t/"bin"; bin.mkdir(); config=t/"config"; config.mkdir(); pics=t/"My Pictures"; pics.mkdir()
        (config/"user-dirs.dirs").write_text(f'XDG_PICTURES_DIR="{pics}"\n')
        log=t/"args"; copied=t/"copied"
        env=dict(os.environ,PATH=str(bin),HOME=str(t),XDG_CONFIG_HOME=str(config),SANGUI_FIXTURE_LOG=str(log),SANGUI_FIXTURE_COPY=str(copied))
        env.pop("WAYLAND_DISPLAY",None)
        def script(name,source):
            p=bin/name;p.write_text("#!/bin/sh\n"+source);p.chmod(0o700)
        def call(*args,code=0):
            r=subprocess.run([str(binary),"screenshot",*args],env=env,capture_output=True,text=True)
            assert r.returncode==code,(r.returncode,r.stdout,r.stderr)
            return r.stdout.strip()
        call("region",code=2)  # missing optional dependency
        script("grim",'''printf '%s\\n' "$@" > "$SANGUI_FIXTURE_LOG"
for path do :; done
printf '\\211PNG\\015\\012\\032\\012' > "$path"''')
        script("slurp",'''printf -- '-20,35 640x480\\n' ''')
        first=Path(call("region"));assert first.parent==pics/"Screenshots"
        assert first.read_bytes()==b"\x89PNG\r\n\x1a\n"
        assert log.read_text().splitlines()==["-t","png","-g","-20,35 640x480",str(first)]
        assert not copied.exists()
        second=Path(call("screen"));assert first!=second and second.is_file()
        assert log.read_text().splitlines()==["-t","png",str(second)]
        custom=t/"custom save"
        sangui=config/"sangui";sangui.mkdir(exist_ok=True)
        (sangui/"config.ini").write_text(f"[screenshot]\ninclude_cursor=true\ndirectory={custom}\nbehavior=direct\n")
        alternate=Path(call("screen"));assert alternate.parent==custom
        assert log.read_text().splitlines()==["-t","png","-c",str(alternate)]
        r=subprocess.run([binary,"capture","screen"],env=env,capture_output=True,text=True);assert r.returncode==0
        assert Path(r.stdout.strip()).parent==custom
        (sangui/"config.ini").unlink()
        script("slurp","exit 1")
        before=set(first.parent.iterdir());assert call("region")=="" and set(first.parent.iterdir())==before
        script("slurp","printf '1,2 0x4\n'");call("region",code=2)
        assert set(first.parent.iterdir())==before
        script("slurp","printf '1,2 300x400;bad\n'");call("region",code=2)
        assert set(first.parent.iterdir())==before
        call("screen","--copy",code=2)  # no wl-copy -> no capture
        script("wl-copy",'''[ "$1" = "--type" ] && [ "$2" = "image/png" ] || exit 3
/bin/cat > "$SANGUI_FIXTURE_COPY"''')
        third=Path(call("screen","--copy"));assert copied.read_bytes()==third.read_bytes()
        script("grim","exit 1");before=set(first.parent.iterdir());call("screen",code=2);assert set(first.parent.iterdir())==before
        script("grim","exec /bin/sleep 8");start=time.monotonic();call("screen",code=2)
        assert time.monotonic()-start<5 and set(first.parent.iterdir())==before
        call("window",code=2)
        print("PASS: missing dependencies, exact region/screen argv, unique XDG path, cancel, malformed geometry, optional copy, failure cleanup, unsupported window mode")


if __name__=="__main__":main()
