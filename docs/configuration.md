# Configuration

Settings enum controls open dropdowns; click numeric values to edit (Enter applies, Esc cancels), or use the step buttons. Surface opacity sliders apply while dragged and persist once on release. The Themes and Wallpaper pages expose the actual Color source (Theme or Wallpaper); choosing a theme explicitly switches source to Theme. Automatic Hyprland export is independent and uses whichever palette is active.

Screenshot Settings defaults to `[screenshot] include_cursor=false`, PNG, `behavior=editor`, `copy=false` and the standard Pictures/Screenshots folder (optional absolute `directory`). To use the configured capture behavior in manual compositor bindings, use `sangui capture region` and `sangui capture screen`; explicit `sangui screenshot edit ...` or `sangui screenshot region/screen --copy` continue to override the default behavior. The configured cursor and save directory apply to all Sangui captures. No screen data is copied automatically unless you enable direct-copy and explicitly invoke capture.


Appearance → Style → Menu background can select None, Follow wallpaper, Pulse, Pulse Angular or local images in the Sangui backgrounds directory. The background is cropped to Start, preserves the configured surface alpha, and does not change your desktop wallpaper.

The constructor persists changes to `$XDG_CONFIG_HOME/sangui/config.ini` (defaults to `~/.config/sangui/config.ini`). New layouts use [stable widget instances](widget-instances.md); the following module and zone example illustrates the legacy migration format, not a way to overwrite an existing `instances-v1` payload. The order is literal within each zone; the center zone is centered by its actual measured total width and clamped between the left/right zones. Narrow displays clip available task slots and show a count when space allows. Hiding every widget is recoverable via `sangui settings` or editing the file and reloading.

```ini
[panel]
modules=workspaces;start;runner;tasks;wm-layout;language;tray;clock;
language=1
labels=false
padding=4
gap=2

[zones]
workspaces=0
start=1
runner=1
tasks=1
wm-layout=2
language=2
tray=2
clock=2

[appearance]
motion=true
theme=Sangui
icons=breeze
background=

[runner]
# center, bottom, top (legacy bottom boolean is still read)
position=center

[wallpaper]
selected=Pulse
managed=false
auto_palette=false

[theme_export]
hyprland=false

[effects]
preset=Soft
panel=96
start=96
runner=96
settings=96
tray=96

[taskbar]
preview_delay=350
pins=org.telegram.desktop.desktop;firefox.desktop;

[folders]
Development=code.desktop;org.gnome.Builder.desktop;
Media=org.videolan.VLC.desktop;org.gimp.GIMP.desktop;
```

Desktop IDs must match installed .desktop filenames (examples may not exist on your machine). Pins belong to the panel, not the Start sort order. Existing `[start] pins` are read as taskbar pins until saved in the new `[taskbar]` section. Right-click a grid item to open, pin/unpin in the panel, remove from its current folder, hide it from Start, or edit the local shortcut. Hidden apps remain searchable in Quick Run, where their context menu can restore them to Start. Name, icon and command overrides stay in Sangui’s config and never modify or uninstall system applications. Empty override restores the desktop default. Search and launch use the edited name and command; folders are configured locally and their names appear as grid cards. Home uses a configurable three- or four-row grid. All Apps and search scroll continuously; keyboard selection follows the visible rows. Language 0=full, 1=two letters (default), 2=flag when known; otherwise two-letter or neutral fallback. Flags indicate keyboard-layout conventions, not nationality. Change format in the Language settings; clicking the indicator does not change it. Labels are off by default. Zones 0/1/2 mean left/center/right. Move a widget using the visual designer or its Zone control. Drag one whole zone onto another to swap their contents; Panel & Displays → Panel behavior can move Start, Run, and tasks together. Panel padding and gap are logical pixels. Settings changes apply and persist immediately. Animations can be disabled in Appearance; transitions are frame-callback driven and do not continuously redraw while idle.

## Themes and menu backgrounds

Built-in **Sangui**, **Tundra**, **Paper**. Create a file under `~/.config/sangui/themes/Graphite.ini`:

```ini
[colors]
background=#15181d
panel=#101317
card=#242932
accent=#89b4fa
text=#e4e6eb
muted=#a4a9b5
line=#343943
```

Select it in Settings → Appearance → Themes, or set `theme=Graphite` and reload. Theme files are data, not executable scripts. Place PNG/JPG/WebP files in `~/.config/sangui/backgrounds/`; Settings → Appearance → Style selects them and previews them directly in the menu surface. This controls **Sangui menu** backgrounds, not the compositor desktop wallpaper or system-wide GTK/terminal theme. Images are size-bounded, translucent behind the UI.

## Plugins

Legacy `plugins/*.ini` command entries are inert and their commands never execute. Use only a reviewed local Blood build through the optional [Plugin SDK](../plugin-sdk/README.md) and [native Settings integration](../plugin-sdk/runtime/SETTINGS.md). Build/install a trusted companion alongside `sangui`; explicit permission grants and an actual successful sandbox probe are mandatory. Direct Quick Run plugin dispatch and per-plugin editable settings remain unimplemented.
