# Sangui Pulse

Visual review of the actual 6104fe1 renderer versus the native Pulse implementation. The review uses [Unslop](https://github.com/heydamir/unslop), by Damir Sokolovsky (CC BY 4.0), as a design rubric, not copied UI assets or executed third-party scripts.

## Direction

- Product: an everyday, keyboard-friendly Wayland shell whose panel and local launcher can be arranged by the owner.
- Character: quiet, tactile, precise.
- World: ink-dark desktop instruments, restrained warm coral.
- Moment: installed application icons supply color; focus is neutral and the accent stays with the brand and meaningful selection.
- Signature: the three-tile Sangui drop identifies the launcher; its negative space remains legible at panel size. The project SVG uses coral, while native shell marks follow the selected theme accent.

## Findings and changes

| Before | Pulse |
| --- | --- |
| Monospace and all-caps across the entire shell | System sans for UI, mono reserved for command input and order numbers |
| Rectangular Windows-like Start mark; text-heavy panel | Independent Sangui glyph, icon-only Start/Run/tasks, short keyboard indicator, no default settings button or screenshot module |
| Workspace numerals optically off-center | Measured text centering in consistent 32px pills |
| Start positioned centrally but tasks extending to the right | Left/center/right zones; current dock's natural summed width is centered and clamped between adjacent groups |
| Tall grid with clipped first-line names, left-aligned text below centered icons | Measured two-line labels, no single-letter orphan, centered icons and labels; normal tiles remain quiet, selection has an explicit outline |
| Weak pointer affordance | Hover actually selects the grid item; click/Enter launches; right-click pins; stable hit-region movement doesn't repaint |
| Constructor order printed separately from visual order | Actual ordered list, graphical three-zone preview, drag grip to reorder or move to a zone, switches and keyboard actions |
| Same language block both shows and changes format | Compact passive EN/RU default; explicit format only in Language settings |
| Tray actions had unsupported glyphs | Vector separators, check indicators, and one compact tray with a fitted hidden-icon grid and persistent arrangement |
| Hardcoded command/placeholder colors break Paper theme | Theme roles for all text and surfaces, derived selection/hover/on-accent colors |
| 1x icon cache scaled by Cairo at 2x | Decode at physical scale; cache path lookup and bitmap size, bounded cache |
| Static surface states | Short eased hover/selection transitions; fixed header accent; no continuous frame requests at idle; reduced-motion switch |

## Tokens

Logical grid uses 4px spacing with optically centered details, 40px bar, 32px workspace chips, 13–15px UI text, 22px surface title, 44px app icons. A single accent per theme. Direct Cairo paths, no blur, gradients or GPU effects. Built-in Sangui, Tundra and Paper all use primary, muted, neutral panel/card/background, accent, line and derived hover/selected/on-accent roles. Custom palette contrast is the user's responsibility.

## Limits

Preview is actual renderer output at 1x/2x, not a live compositor screenshot. Tray preview is explicit fixture data, real tray items need a live D-Bus session. Keyboard, hover, drag and timing logic have native fixtures, but actual Wayland focus, frame pacing, fractional scale, AT-SPI/accessibility integration and real tray drag behavior remain to be tested on Hyprland. The panel constructor persists immediately rather than pretending to offer an unapplied draft. Task overflow is compact but currently indicates the count rather than offering an entire window picker.

## Surface material

The user chose ordinary transparency instead of a decorative material. Soft uses a 96% opaque background with modest 10px popup corners, clear foreground contrast and no gloss or specular gradients. The panel remains flat by default. Opaque is an option, and explicit opacity overrides are available per surface. Alpha corners are respected by Wayland input and opaque regions. The rounded path is cached at its logical dimensions; no desktop content is captured for transparency.


## Tray and dock refinements

The dock uses equally spaced icon slots and a quiet, square neutral focus tile without a competing bright outline; only the real attention state adds a warm-colored mark. The tray uses the small-chevron convention documented in the [Plasma handbook](https://docs.kde.org/stable_kf6/en/plasma-desktop/plasma-desktop/panel.html), not copied implementation: 18px icons, 26px visible slots, and a 32px-cell overflow grid containing hidden apps only. Stable item tokens survive changes to the SNI snapshot during a drag.
