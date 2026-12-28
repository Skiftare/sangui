# Feature gallery

All seven images use Sangui's production native Blood/Cairo renderers with
isolated demo data, captured headlessly from the revision
`b4dcd99d89285a9d324d18a45f010c69373e4658`. They are not photographs or
live compositor captures. The clipboard examples use the actual history model,
pinning, native thumbnail decode, selection and search. The sample thumbnail
is the bundled Pulse wallpaper; no real clipboard or user data is read.
Start and Quick Run use inert synthetic desktop entries; the editor fixture
annotates a composite of the native Start surface and bundled wallpaper.
The Quick Run image crops only the unused transparent backing area.

To regenerate locally (Blood 0.0.25, native development dependencies from the
main README, and Python Pillow), run from the repository root:

```sh
blood build --release --frozen -o ./sangui
work=$(mktemp -d)
sh tests/build_blood_test_abi.sh "$work/clipboard.a" --clipboard
cc -std=c17 -O2 docs/screenshots/clipboard-demo.c \
  clipboard/native/history.c clipboard/native/wayland.c \
  clipboard/native/thumbnail.c clipboard/native/ext-data-control-v1-protocol.c \
  "$work/clipboard.a" $(pkg-config --cflags --libs glib-2.0 wayland-client cairo) \
  -lm -pthread -ldl -o "$work/clipboard-demo"
python3 docs/screenshots/render.py ./sangui "$work/clipboard-demo"
rm -rf "$work"
```

The preview command does not prove a feature works in a live Wayland session.
