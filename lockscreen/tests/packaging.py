import pathlib, subprocess, tempfile, os, stat, hashlib
p=pathlib.Path(__file__).resolve().parents[1]
pack=p/'packaging/arch'
assert (pack/'PKGBUILD').is_file(), 'Arch package recipe missing'
with tempfile.TemporaryDirectory() as d:
 root=pathlib.Path(d)
 # Only invoke the pure package() function with a temporary pkgdir.
 subprocess.run(['bash','-eu','-c','source "$1"; pkgdir="$2"; srcdir="$3"; package','fixture',pack/'PKGBUILD',root/'stage',pack],check=True)
 policy=root/'stage/etc/pam.d/sangui-lock'
 assert policy.read_text().splitlines()==['#%PAM-1.0','auth include login','account include login']
 assert stat.S_IMODE(policy.stat().st_mode)==0o644
 assert (root/'stage/usr/share/licenses/sangui-lock-pam/LICENSE').read_bytes()==(p.parent/'LICENSE').read_bytes()
 assert {x.relative_to(root/'stage').as_posix() for x in (root/'stage').rglob('*') if x.is_file()}=={'etc/pam.d/sangui-lock','usr/share/licenses/sangui-lock-pam/LICENSE'}
 for filename in ['sangui-lock.pam','LICENSE']:assert hashlib.sha256((pack/filename).read_bytes()).hexdigest() in (pack/'PKGBUILD').read_text()
 # No real install. Source the guard library and test fake roots with mocked normal/privileged UID.
 def guard(name,os_id='arch',kind=None,uid=1000,login_kind=None):
  base=root/name; (base/'etc/pam.d').mkdir(parents=True);(base/'etc/os-release').write_text(f'ID={os_id}\\n'.replace('\\n','\n'))
  login=base/'etc/pam.d/login';login.write_text('fixture system policy');login.chmod(0o644)
  if login_kind=='missing':login.unlink()
  if login_kind=='writable':login.chmod(0o666)
  if login_kind=='symlink':login.unlink();login.symlink_to('/nonexistent')
  existing=base/'etc/pam.d/sangui-lock'
  if kind=='file':existing.write_text('custom policy')
  if kind=='link':existing.symlink_to('/nonexistent')
  result=subprocess.run(['bash','-c','source "$1"; sangui_pam_guard "$2" "$3" "$4"','fixture',p/'install-pam-arch.sh',base,str(uid),str(os.getuid())],capture_output=True,text=True)
  if kind=='file':assert existing.read_text()=='custom policy'
  if kind=='link':assert existing.is_symlink()
  return result
 assert guard('arch').returncode==0
 assert guard('cachy','cachyos').returncode==0
 assert guard('other','debian').returncode!=0
 assert guard('root',uid=0).returncode!=0
 assert guard('existing',kind='file').returncode!=0
 assert guard('dangling',kind='link').returncode!=0
 assert guard('missing-login',login_kind='missing').returncode!=0
 assert guard('writable-login',login_kind='writable').returncode!=0
 assert guard('symlink-login',login_kind='symlink').returncode!=0
print('Arch package: exact normal login/account policy, 0644 staging, existing file/symlink and unsupported OS/root refused')
