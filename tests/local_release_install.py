import hashlib
import io
import json
import os
import pathlib
import subprocess
import sys
import tarfile
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
HELPER = ROOT / 'scripts/local-release-install.py'
FILES = {
    'usr/bin/sangui', 'usr/bin/sangui-lock', 'usr/lib/sangui/sangui-update-apply',
    'usr/share/applications/sangui.settings.desktop', 'usr/share/applications/sangui.agent-hub.desktop',
    'usr/share/icons/hicolor/scalable/apps/sangui.svg', 'usr/share/icons/hicolor/scalable/apps/sangui-settings.svg',
    'usr/share/icons/hicolor/scalable/apps/sangui-agent-hub.svg',
    'usr/share/sangui/wallpapers/pulse.jpg', 'usr/share/sangui/wallpapers/pulse-angular.jpg',
    'usr/share/licenses/sangui/LICENSE', 'usr/share/licenses/sangui/THIRD_PARTY_NOTICES.md',
    'usr/share/licenses/sangui/blood/LICENSE', 'usr/share/licenses/sangui/blood/THIRD-PARTY-NOTICES.md',
    'usr/share/licenses/sangui/blood/UNICODE-LICENSE.txt', 'README.md', 'RELEASE-NOTES.md', 'RELEASE-METADATA.txt',
}
COMMIT = 'a' * 40

class Installer(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = pathlib.Path(self.tmp.name)
        self.home = self.root / 'home'
        self.home.mkdir()
        self.env = dict(os.environ, HOME=str(self.home), XDG_DATA_HOME=str(self.home / '.local/share'))
        self.exe = self.home / '.local/bin/sangui'
        self.receipt = self.home / '.local/share/sangui/install-receipt.json'

    def archive(self, tag, anomaly=None):
        stem = f'sangui-{tag}-linux-x86_64'
        path = self.root / f'{stem}.tar.gz'
        with tarfile.open(path, 'w:gz', format=tarfile.USTAR_FORMAT) as tar:
            directories = {str(parent) for name in FILES for parent in pathlib.PurePosixPath(stem, name).parents if str(parent) != '.'}
            for directory in sorted(directories):
                member = tarfile.TarInfo(directory)
                member.type = tarfile.DIRTYPE
                tar.addfile(member)
            for name in sorted(FILES):
                content = tag.encode() + b' inert test payload\n'
                if name == 'RELEASE-METADATA.txt':
                    content = f'artifact_tag={tag}\nversion={tag}\ncommit={COMMIT}\norigin=official-release\nofficial=1\n'.encode()
                    if anomaly == 'metadata': content = content.replace(b'official=1', b'official=0')
                if name == 'usr/lib/sangui/sangui-update-apply' and HELPER.exists():
                    content = HELPER.read_bytes()
                member = tarfile.TarInfo(f'{stem}/{name}')
                member.size = len(content)
                tar.addfile(member, io.BytesIO(content))
            if anomaly == 'traversal':
                member = tarfile.TarInfo(f'{stem}/../escape')
                tar.addfile(member, io.BytesIO())
            if anomaly == 'duplicate':
                member = tarfile.TarInfo(f'{stem}/usr/bin/sangui')
                tar.addfile(member, io.BytesIO())
            if anomaly == 'link':
                member = tarfile.TarInfo(f'{stem}/link')
                member.type = tarfile.SYMTYPE
                member.linkname = 'usr/bin/sangui'
                tar.addfile(member)
        return path, hashlib.sha256(path.read_bytes()).hexdigest()

    def invoke(self, operation, tag, archive=None, current=None, success=True):
        args = [sys.executable, '-I', str(HELPER), operation, '--tag', tag]
        if archive:
            args += ['--archive', str(archive[0]), '--sha256', archive[1], '--commit', COMMIT]
        if current: args += ['--current-tag', current]
        process = subprocess.run(args, env=self.env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertEqual(process.returncode == 0, success, process.stderr.decode())

    def test_install_update_and_refuse_downgrade(self):
        self.invoke('install', 'v0.0.1', self.archive('v0.0.1'))
        self.invoke('check', 'v0.0.1')
        self.assertEqual(self.exe.read_bytes(), b'v0.0.1 inert test payload\n')
        self.assertFalse((self.home / '.local/bin/sangui-lock').exists())
        self.invoke('apply', 'v0.0.2', self.archive('v0.0.2'), 'v0.0.1')
        self.invoke('check', 'v0.0.2')
        self.assertEqual(self.exe.read_bytes(), b'v0.0.2 inert test payload\n')
        self.invoke('apply', 'v0.0.1', self.archive('v0.0.1'), 'v0.0.2', False)
        self.assertEqual(self.exe.read_bytes(), b'v0.0.2 inert test payload\n')

    def test_reject_bad_archives(self):
        for anomaly in ('metadata','traversal','duplicate','link'):
            with self.subTest(anomaly=anomaly):
                self.invoke('install', 'v0.0.1', self.archive('v0.0.1', anomaly), success=False)
                self.assertFalse(self.exe.exists())
                self.assertFalse(self.receipt.exists())
        path, digest = self.archive('v0.0.1')
        self.invoke('install', 'v0.0.1', (path, '0' * 64), success=False)
        self.assertFalse(self.exe.exists())

    def test_refuse_unknown_and_modified_install(self):
        self.exe.parent.mkdir(parents=True)
        self.exe.write_bytes(b'developer build')
        self.invoke('install', 'v0.0.1', self.archive('v0.0.1'), success=False)
        self.assertEqual(self.exe.read_bytes(), b'developer build')
        self.exe.unlink()
        self.invoke('install', 'v0.0.1', self.archive('v0.0.1'))
        self.exe.write_bytes(b'modified')
        self.invoke('check', 'v0.0.1', success=False)
        self.invoke('apply', 'v0.0.2', self.archive('v0.0.2'), 'v0.0.1', False)
        self.assertEqual(self.exe.read_bytes(), b'modified')

    def test_rollback_on_rename_failure(self):
        self.invoke('install', 'v0.0.1', self.archive('v0.0.1'))
        saved = self.receipt.read_bytes()
        path, digest = self.archive('v0.0.2')
        # Execute the existing trusted test fixture through runpy, inject a
        # single real publication failure after earlier files were replaced.
        code = """
import os, runpy, sys
replace = os.replace
calls = 0
def injected(*args, **kwargs):
    global calls
    calls += 1
    if calls == 4:
        raise OSError('fixture publication failure')
    return replace(*args, **kwargs)
os.replace = injected
sys.argv = sys.argv[1:]
runpy.run_path(sys.argv[0], run_name='__main__')
"""
        args = [sys.executable, '-I', '-c', code, str(HELPER), 'apply', '--tag', 'v0.0.2',
                '--current-tag', 'v0.0.1', '--archive', str(path), '--sha256', digest, '--commit', COMMIT]
        process = subprocess.run(args, env=self.env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertNotEqual(process.returncode, 0)
        self.assertIn(b'fixture publication failure', process.stderr)
        self.assertEqual(self.receipt.read_bytes(), saved)
        self.invoke('check', 'v0.0.1')
        self.assertFalse(any(self.home.rglob('.sangui-backup-*')))
        self.assertFalse(any(self.home.rglob('.sangui-install-*')))

    def test_changed_data_path_and_linked_file(self):
        self.invoke('install', 'v0.0.1', self.archive('v0.0.1'))
        previous = self.env['XDG_DATA_HOME']
        self.env['XDG_DATA_HOME'] = str(self.home / 'elsewhere')
        self.invoke('check', 'v0.0.1', success=False)
        self.env['XDG_DATA_HOME'] = previous
        os.link(self.exe, self.root / 'linked')
        self.invoke('check', 'v0.0.1', success=False)
        self.invoke('apply', 'v0.0.2', self.archive('v0.0.2'), 'v0.0.1', False)
        self.assertEqual((self.root / 'linked').read_bytes(), b'v0.0.1 inert test payload\n')

    def test_refuse_symlink_ancestor(self):
        outside = self.root / 'outside'
        outside.mkdir()
        (self.home / '.local').symlink_to(outside, target_is_directory=True)
        self.invoke('install', 'v0.0.1', self.archive('v0.0.1'), success=False)
        self.assertEqual(list(outside.iterdir()), [])

if __name__ == '__main__': unittest.main()
