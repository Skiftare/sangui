"""Private PTY test: fixture credentials only, never real PAM or Wayland."""
import errno, os, pathlib, pty, select, signal, subprocess, sys, tempfile, time, termios
from mock_protocol import fixture


def one_attempt(exe,answer,expected,interrupted=False):
 pid,fd=pty.fork()
 if pid==0:
  # A non-existent compositor proves the test does not need a Wayland connection.
  os.environ['WAYLAND_DISPLAY']='no-such-fixture-compositor'
  os.environ.pop('WAYLAND_SOCKET',None)
  os.execv(exe,[str(exe),'--test-auth'])
 out=bytearray();sent=False;deadline=time.monotonic()+8
 try:
  while time.monotonic()<deadline:
   readable,_,_=select.select([fd],[],[],0.1)
   if readable:
    try:data=os.read(fd,4096)
    except OSError as err:
     if err.errno==errno.EIO:break
     raise
    if not data:break
    out.extend(data)
    if not sent and b'Password (hidden, one attempt): ' in out:
     if interrupted:os.kill(pid,signal.SIGINT)
     else:os.write(fd,answer+b'\n')
     sent=True
  assert time.monotonic()<deadline,'fixture probe timed out'
  _,status=os.waitpid(pid,0)
  assert termios.tcgetattr(fd)[3]&termios.ECHO,'terminal echo was not restored'
  assert sent,bytes(out)
  assert os.waitstatus_to_exitcode(status)==expected,bytes(out)
  if answer:assert answer not in out,bytes(out)
  assert out.count(b'Password (hidden, one attempt): ')==1,bytes(out)
 finally:
  try:
   os.kill(pid,signal.SIGKILL)
   os.waitpid(pid,0)
  except (ProcessLookupError,ChildProcessError):pass
  os.close(fd)

if __name__=='__main__':
 with tempfile.TemporaryDirectory() as d:
  root=pathlib.Path(d);exe=fixture(root,pathlib.Path(sys.argv[1]).resolve())
  # The fixture's only accepted credential is "test". Real credentials never appear.
  one_attempt(exe,b'test',0)
  one_attempt(exe,b'wrong',1)
  one_attempt(exe,b'dead',2)
  one_attempt(exe,b'',2,True)
  p=subprocess.run([exe,'--test-auth'],stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.PIPE,start_new_session=True,timeout=4)
  assert p.returncode==2 and b'foreground terminal' in p.stderr,p.stderr
  p=subprocess.run([exe,'--test-auth','test'],capture_output=True,timeout=4)
  assert p.returncode==2 and b'Password (hidden' not in p.stderr
 print('auth probe: private PTY correct/incorrect/cancel, hidden input, one prompt, non-TTY refused, no password argv')
