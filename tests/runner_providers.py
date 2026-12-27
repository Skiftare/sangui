#!/usr/bin/env python3
from pathlib import Path
import json,os,subprocess,sys,tempfile,time
binary=Path(sys.argv[1]).resolve();adapter=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
with tempfile.TemporaryDirectory() as work:
    root=Path(work);bin_dir=root/'bin';bin_dir.mkdir();config=root/'config'/'sangui';config.mkdir(parents=True);empty=root/'empty';empty.mkdir()
    log=root/'open.json';clip=root/'clip.txt'
    def script(name,source):
        path=bin_dir/name;path.write_text('#!'+sys.executable+'\n'+source);path.chmod(0o700);return path
    script('xdg-open','import json,os,sys\np=os.environ["OPEN_LOG"]; tmp=p+str(os.getpid())\nwith open(tmp,"w") as f: json.dump(sys.argv[1:],f)\nos.replace(tmp,p)\n')
    copier=script('wl-copy','import os,sys\nassert sys.argv[1:]==["--type","text/plain;charset=utf-8"]\nwith open(os.environ["CLIP_LOG"],"wb") as f: f.write(sys.stdin.buffer.read())\n')
    env=dict(os.environ,PATH=str(bin_dir),XDG_DATA_HOME=str(empty),XDG_DATA_DIRS=str(empty),XDG_CONFIG_HOME=str(root/'config'),OPEN_LOG=str(log),CLIP_LOG=str(clip))
    def cli(*args):return subprocess.run([binary,*args],env=env,capture_output=True,text=True,timeout=8)
    def read_log():
        for _ in range(100):
            if log.exists():
                try:return json.loads(log.read_text())
                except json.JSONDecodeError:pass
            time.sleep(.01)
        raise AssertionError('mock browser did not run')
    assert cli('--search-fixture','g a b&x').stdout==''
    assert cli('--provider-action-fixture','g a b&x').returncode==2 and not log.exists()
    (config/'config.ini').write_text('[runner-providers]\ngoogle=true\nchatgpt=true\n')
    assert cli('--search-fixture','g a b&x').stdout.strip()=='provider:google'
    assert cli('--search-fixture','gpt Привет & hello').stdout.strip()=='provider:chatgpt'
    assert cli('--search-fixture','g').stdout=='' and cli('--search-fixture','gpt ').stdout==''
    assert not log.exists() and not clip.exists()
    for query in ('g a b&x','gpt Привет & hello'):
        out=root/'preview.png';assert cli('--preview-runner',query,str(out)).returncode==0
        assert out.read_bytes()[:8]==b'\x89PNG\r\n\x1a\n' and not log.exists() and not clip.exists()
    assert cli('--provider-action-fixture','g a b&x').returncode==0
    assert read_log()==['https://www.google.com/search?q=a%20b%26x'] and not clip.exists();log.unlink()
    assert cli('--provider-action-fixture','gpt Привет & hello').returncode==0
    assert read_log()==['https://chatgpt.com/'];assert clip.read_text()=='Привет & hello';log.unlink();clip.unlink()
    copier.unlink();assert cli('--provider-action-fixture','gpt no clipboard').returncode==2 and not log.exists()
    (config/'runner-providers.tsv').write_text('custom\tfind\tSearch local docs\turl\thttps://example.org/search?q=\n')
    assert cli('--search-fixture','find sample').stdout==''
    (config/'config.ini').write_text('[runner-providers]\ncustom=true\n')
    assert cli('--search-fixture','find sample').stdout.strip()=='provider:custom'
    assert not log.exists()
    assert cli('--provider-action-fixture','find sample').returncode==0;assert read_log()==['https://example.org/search?q=sample'];log.unlink()
    if adapter:
        script('wl-copy','import os,sys\nwith open(os.environ["CLIP_LOG"],"wb") as f: f.write(sys.stdin.buffer.read())\n')
        subprocess.run([adapter],env=env,check=True,timeout=8)
        assert read_log() in (['https://chatgpt.com/'],['https://www.google.com/search?q=a%20b%26x']) and clip.read_text()=='Привет & hello'
print('PASS: disabled defaults, actual runner provider selection, inert previews, exact encoded argv, explicit prompt copy, missing clipboard, custom opt-in; fake processes only')
