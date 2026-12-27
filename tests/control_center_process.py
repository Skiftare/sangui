"""Run process mock using only a temporary executable directory and state."""
import os
import pathlib
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as temp:
    root = pathlib.Path(temp)
    state = root / "state"
    state.write_text("0.58 0\n")
    wp = root / "wpctl"
    wp.write_text("""#!/bin/sh
read vol mute < "$CC_STATE"
case "$1" in
  get-volume)
    if [ "$mute" = 1 ]; then printf 'Volume: %s [MUTED]\\n' "$vol"
    else printf 'Volume: %s\\n' "$vol"; fi ;;
  set-volume)
    case "$3" in
      37%) printf '0.37 %s\\n' "$mute" > "$CC_STATE" ;;
      *) exit 1 ;;
    esac ;;
  set-mute) printf '%s %s\\n' "$vol" "$3" > "$CC_STATE" ;;
  *) exit 1 ;;
esac
""")
    wp.chmod(0o755)
    pactl = root / "pactl"
    pactl.write_text("#!/bin/sh\nexit 0\n")
    pactl.chmod(0o755)
    subprocess.run([sys.argv[1]], check=True, env={
        **os.environ, "PATH": temp, "CC_STATE": str(state),
        "DBUS_SYSTEM_BUS_ADDRESS": "unix:path=/nonexistent-sangui-test",
    })
