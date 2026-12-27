# Optional local lock profile

- Read `[profile] display_name`, `avatar_path`, and `lock_greeting` from the existing XDG config. The greeting switch defaults off and gates both fields, before reading any image. Name is presentation only, never PAM account or username; validate UTF-8 ≤128 bytes/64 codepoints, no control/format characters. No automatic account lookup or avatar discovery.
- Optional compact centered row above password: `Welcome, <nickname>!` and a small circular image. Empty/invalid name is blank; invalid explicitly chosen avatar uses a neutral icon. No row if opt-out or both fields empty. Responsive row yields space to the password field; safe ellipsis at narrow widths.
- Only explicit absolute regular local PNG/JPEG, no symlink, URI, nonregular file, or desktop capture. Bound file bytes ≤8MiB, dimensions ≤2048 each before decode; decode a small cached static surface and drop it on config close. No image/config writes or network.
- Test opt-out and name validation, native PNG/JPEG and corrupt/oversize/symlink fallback, exact config unchanged, 1×/2×/narrow previews. Preserve existing layout when disabled, XKB/PAM/protocol behavior, no actual lock or real credentials.
