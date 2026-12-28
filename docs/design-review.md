# Native design review

Sangui uses a restrained neutral surface hierarchy, a single accent, compact vector controls, consistent logical sizes and independently configurable motion. The design is evaluated against the shipped interface, not a mockup.

## Findings and corrections

| Priority | Observed issue | Correction and evidence |
| --- | --- | --- |
| P0 | A moving popup could lose focus or change layer geometry; notification center could close while moving from the panel | Stable surface/input geometry for Runner and Start, explicit outside dismissal, pointer transfer into notification center. Native Wayland wire and pointer fixtures. |
| P0 | Capture selection and annotation needed original monitor pixels | Frozen capture before overlays, mixed-scale logical mapping, viewport and source-pixel export; explicit Save As refuses overwrites and symlinks. Native crop and export fixtures. |
| P1 | Controls could show a hand without an actionable target or accept a release on a different target | Registered rectangles, exact press/release and revision guards, disabled/passive gaps, cancellation on departure. UI, media, control, clipboard, notification and editor fixtures. |
| P1 | Inconsistent motion and drag feedback | Independent timing preferences, interruptible hover/press and drag displacement, folder and Runner transitions, one-shot hints, reduced motion. Compositor frame callbacks while transitioning; temporal fixture coverage. |
| P1 | Search/launcher and Settings geometry was hard to use at narrow widths | Search is distinct from Start Home; continuous All Apps scrolling, keyboard focus follows rows, grouped Settings search, local profile, individual panel-instance options. Native 1×/2×/narrow fixtures. |
| P2 | Heavy labels, square cards and oversaturated active affordances | Neutral square taskbar focus, compact hidden-only tray, rounded preview cards and clipped thumbnails, icon-centered Home and folder grid, vector action affordances and quiet notification cards. Individual semantic icon overrides preserve external app icons. |
| P2 | Disabled services looked active | Explicit unavailable/off states and no automatic execution for unapproved plugins, no history input/clear affordance when clipboard history is disabled. Native synthetic off/denied fixtures. |

## Regression baseline

The pre-migration native renderer is frozen in the design checkpoint. `tests/visual_baseline.py` creates a deterministic, private synthetic XDG catalog, profile, theme and frozen screenshot; it renders 193 actual PNG cases including the optional native file dialog, 1×/2×, narrow sizes, Sangui/Paper/Tundra, motions, and state fixtures. All 193 repeated renders have identical RGBA pixels; 70 same-scenario integer-scale pairs have exactly doubled dimensions. The recorded baseline manifest SHA-256 is `26d1032c6793cc17f199383b73fe767b8c638cb8b488efac4ed58c0db065959d`.

Use the same fixture root, build configuration, test driver and scenarios for the post-migration comparison. A pixel difference is not automatically acceptable; identify and explain any intentional difference. Preserve pointer, keyboard, configuration, protocol and privacy assertions independently of image comparisons. The baseline uses native software rendering, not compositor screenshots or production account data.

## Post-migration result

The final renderer source tree `a8818cb8c316f3615213d6f4466f681269a72c9c` was compared with the frozen design source tree `33724f99026e097bd9b29940ee76696c885bc9bf`, using identical data, themes, dimensions and scale. All **193 of 193 PNGs are byte-identical**; every decoded RGBA pixel matches (132,904,812 pixels / 531,619,248 bytes, zero changed pixels or alpha channels, maximum channel delta 0). All 70 integer-scale pairs retain exactly doubled dimensions, and all eight generated contact sheets match. No visual drift was observed. This is native software-renderer evidence, not a live interaction claim.

The [machine-readable comparison](regression/comparison.json) preserves the two source-tree IDs, original manifest SHA-256 digests, executable and fixture identities, per-case configuration and PNG/RGBA hashes, and exact difference counts. The following untouched native PNGs are representative examples from that comparison; the identical appearance is intentional.

| Before | After |
| --- | --- |
| ![Start Home before](regression/start-before.png) | ![Start Home after](regression/start-after.png) |
| ![Panel designer before](regression/settings-before.png) | ![Panel designer after](regression/settings-after.png) |
| ![Quick Run before](regression/runner-before.png) | ![Quick Run after](regression/runner-after.png) |
| ![Panel before](regression/panel-before.png) | ![Panel after](regression/panel-after.png) |

Reproduce the matrix with `python3 tests/visual_baseline.py --help` and the same release builds, lock preview binary, native chooser fixture, fixture assets and revision labels. The comparison command reports changed pixels and produces a triptych for any difference.

## Follow-up migration result

The second migration from `8470912` to `2529e47` moves additional settings and shortcut drawing, native picker painting/editing, configuration, shared widget constructor rules, service transport policies and lockscreen rendering policy into Blood. The same 193 native fixture images were rendered again with the same bundled assets and configuration; **all 193 are byte-identical** (132,904,812 pixels, zero changed RGBA channels). Additional independent Start (27) and Settings (51) cases also match. All 203 workspace Blood tests were executed without cached verdicts, including shell/config/lockscreen tests. The subsequent taskbar drag/preview fix (`1d4f2df`) independently passed the real native Wayland mock and preserved all 193 images. This demonstrates renderer parity, not a live compositor test.

[Machine-readable comparison](regression/followup-comparison.json) records exact fixture and binary identities for both checkpoints.

## Final native policy pass

The final runtime source `fba3613` and test-only correction `883af40` retain all **193/193 byte-identical native PNGs**, with zero changed pixels over 132,904,812 pixels, against the same `8470912` baseline. The [machine-readable comparison](regression/final-policy-comparison.json) includes exact source, binary and PNG identities. Additional worker-side native dynamic designer, Places, clipboard and icon Settings frames also matched. All **220 uncached workspace Blood tests** passed, plus native configuration, service, clipboard, Settings pointer, taskbar protocol, screenshot editor 1×/2× and mock lock lifecycle regressions. The editor now previews live text and annotation drafts and uses contextual Pan feedback; the native protocol fixture checks exact draft/commit pixels, cancellation, Unicode input, undo/redo and source-resolution export. The final Escape test sends the key-down only because the editor immediately closes.

## Limits

The isolated environment cannot certify live compositor behavior, login PAM, session-bus ownership, hardware display scaling/capture or real video playback. Those require target-session smoke tests. Unknown capabilities are shown as unavailable. Plugins require a locally successful sandbox probe and explicit per-capability approval; Quick Run plugin dispatch and per-plugin editable settings remain separate integration work. Clipboard history remains bounded and RAM-only. The missing registration issue for some tray applications remains a deferred target-session diagnostic. Headless measurements are not live idle CPU, PSS or input latency.
