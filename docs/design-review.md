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

## Limits

The isolated environment cannot certify live compositor behavior, login PAM, session-bus ownership, hardware display scaling/capture or real video playback. Those require target-session smoke tests. Unknown capabilities are shown as unavailable. Plugins require a locally successful sandbox probe and explicit per-capability approval; Quick Run plugin dispatch and per-plugin editable settings remain separate integration work. Clipboard history remains bounded and RAM-only. The missing registration issue for some tray applications remains a deferred target-session diagnostic. Headless measurements are not live idle CPU, PSS or input latency.
