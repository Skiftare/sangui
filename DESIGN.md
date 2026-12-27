# Sangui Pulse

Visual review of the actual 6104fe1 renderer versus the native Pulse implementation. The review uses [Unslop](https://github.com/heydamir/unslop), by Damir Sokolovsky (CC BY 4.0), as a design rubric, not copied UI assets or executed third-party scripts.

## Direction

- Product: an everyday, keyboard-friendly Wayland shell whose panel and local launcher can be arranged by the owner.
- Character: quiet, tactile, precise.
- World: ink-dark desktop instruments, restrained warm coral.
- Moment: installed application icons supply color; active/selected state carries the accent.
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
| Tray actions had unsupported glyphs | Vector separators, check indicators, and separate visible/hidden icon groups with persistent arrangement |
| Hardcoded command/placeholder colors break Paper theme | Theme roles for all text and surfaces, derived selection/hover/on-accent colors |
| 1x icon cache scaled by Cairo at 2x | Decode at physical scale; cache path lookup and bitmap size, bounded cache |
| Static surface states | Short eased hover/selection transitions; fixed header accent; no continuous frame requests at idle; reduced-motion switch |

## Tokens

Logical grid uses 4px spacing with optically centered details, 40px bar, 32px workspace chips, 13–15px UI text, 22px surface title, 44px app icons. A single accent per theme. Direct Cairo paths, no blur, gradients or GPU effects. Built-in Sangui, Tundra and Paper all use primary, muted, neutral panel/card/background, accent, line and derived hover/selected/on-accent roles. Custom palette contrast is the user's responsibility.

## Limits

Preview is actual renderer output at 1x/2x, not a live compositor screenshot. Tray preview is explicit fixture data, real tray items need a live D-Bus session. Keyboard, hover, drag and timing logic have native fixtures, but actual Wayland focus, frame pacing, fractional scale, AT-SPI/accessibility integration and real tray drag behavior remain to be tested on Hyprland. The panel constructor persists immediately rather than pretending to offer an unapplied draft. Task overflow is compact but currently indicates the count rather than offering an entire window picker.

## Glass material revision

The first optional Glass preset was an alpha-reduced rectangular background with an unrelated horizontal line. It made the material look flat. The updated shape follows the geometry of the surface: 24 px popup radius, compact 16 px panel radius, a transparent outer margin, a restrained top-to-bottom light gradient, and a specular rim following the rounded path. Soft keeps modest 10 px popup rounding; the panel remains flat by default. The rounded input region and omitted full opaque region preserve actual alpha corners. The geometry and gradient objects are cached per surface size/preset, not whole frames. Text and app icons remain opaque. Opaque is an alternative for anyone who prefers less transparency.

Reference principles: Apple's [Materials HIG](https://developer.apple.com/design/human-interface-guidelines/materials), [Meet Liquid Glass](https://developer.apple.com/videos/play/wwdc2025/219/) and [macOS Control Center reference](https://www.apple.com/newsroom/images/2025/06/macos-tahoe-26-makes-the-mac-more-capable-productive-and-intelligent-than-ever/article/Apple-WWDC25-macOS-Tahoe-26-Control-Center-250609_big.jpg.large.jpg). The reference has rounded, optically defined shapes and selective material application rather than a flat rectangle. Sangui adopts material hierarchy and rounded silhouette, not Apple assets, layout, refraction or animation. Compositor blur can complement the material, but native preview composites do not simulate it.
