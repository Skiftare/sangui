# Optional verified user-local installation

The release installer is a separate optional Python 3 standard-library tool, not a component of the Sangui runtime. Source builds using `install.sh`, package-manager installations, development builds, older archives without official release metadata and existing unmanaged files remain manual. The installer cannot adopt an existing installation. No root privileges, networking, package installation, compositor config, PAM, lockscreen installation or automatic restart are involved.

Use the installer only after independently obtaining the expected SHA-256 from the exact official GitHub release and confirming the full commit SHA for its tag. A local checksum or metadata file supplied together with an untrusted archive does not prove authenticity. To bootstrap, obtain the trusted installer from the matching reviewed repository revision and run:

```sh
python3 -I scripts/local-release-install.py install --archive /path/to/sangui-vX.Y.Z-linux-x86_64.tar.gz --sha256 EXPECTED_SHA256 --tag vX.Y.Z --commit EXPECTED_COMMIT_SHA
```

This publishes the shell, desktop entries, icons, wallpapers, distribution licenses and installer into user-local paths under HOME. Existing files are refused; XDG_DATA_HOME must be within HOME and symlink-free. The optional locker is not installed or enabled. The receipt is `~/.local/share/sangui/install-receipt.json` (mode 0600), which records the exact managed files, their hashes, installed version, archive digest and paths. It is local provenance bookkeeping, not a cryptographic signature.

The GUI may only offer application when the official installed executable and the separately pinned installer hash match, and the helper's `check --tag CURRENT_VERSION` operation confirms the receipt and all managed files. The explicit `apply --archive ... --sha256 ... --tag TARGET_VERSION --commit EXPECTED_COMMIT_SHA --current-tag CURRENT_VERSION` operation repeats verification and refuses downgrades. Restart is a separate user action. The helper does not execute any archive member.

Files are staged beside their destinations, the shell executable is published last among payload files, then the receipt is committed. A caught publication failure or interruption rolls back prior changes. This is not a globally atomic filesystem transaction across separate directories or filesystems. Power loss, SIGKILL, disk failure during rollback, or unrelated concurrent writes may leave a partially installed tree or retained `.sangui-backup-*` files. A mismatched receipt disables further automated updates; recover manually from the last trusted release. Run neither the installer nor a source install concurrently. A compromised local user account, official release signing infrastructure, or expected checksum source is outside the trust model.
