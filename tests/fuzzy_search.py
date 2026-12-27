#!/usr/bin/env python3
from pathlib import Path
import os,subprocess,sys,tempfile
binary=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as work:
    root=Path(work);apps=root/'data'/'applications';apps.mkdir(parents=True)
    config=root/'config'/'sangui';config.mkdir(parents=True);empty=root/'empty';empty.mkdir()
    env=dict(os.environ,XDG_CONFIG_HOME=str(root/'config'),XDG_DATA_HOME=str(root/'data'),XDG_DATA_DIRS=str(empty))
    def app(id,name):
        (apps/id).write_text(f'[Desktop Entry]\nType=Application\nName={name}\nExec=/bin/true\n')
    app('org.telegram.desktop','Telegram');app('org.example.Other.desktop','Messenger');app('terminal.desktop','Terminal')
    (config/'config.ini').write_text('[shortcut:org.telegram.desktop]\naliases=телега;тг;telegram chat;\n[shortcut:org.example.Other.desktop]\naliases=пачка;телеграм;\n')
    def search(query):
        return subprocess.check_output([binary,'--search-fixture',query],env=env,text=True,timeout=12).splitlines()
    for query in ('telegram','telgram','telegarm','телграм','телега','telega','ntktuf','тг'):
        hits=search(query);assert hits and hits[0]=='org.telegram.desktop',(query,hits)
    assert search('пачка')==['org.example.Other.desktop']
    assert search('пч')==[]
    assert 'terminal.desktop' not in search('telegarm')
    assert search('zzzzzz')==[]
    for scale in (1,2):
        output=root/f'aliases-{scale}.png'
        subprocess.run([binary,'--preview-runner-aliases',str(scale),'telegram',output],env=env,check=True)
        assert output.read_bytes()[:8]==b"\x89PNG\r\n\x1a\n"
    for n in range(297):app(f'utility-{n}.desktop',f'Utility tool {n}')
    assert search('telegarm')[0]=='org.telegram.desktop'
    for n in range(297,997):app(f'utility-{n}.desktop',f'Utility tool {n}')
    assert search('telgram')[0]=='org.telegram.desktop'
print('PASS: actual XDG app catalog exact/translit/keyboard/aliases/typo order at 3, 300 and 1000 entries')
