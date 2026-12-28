# Sangui benchmarks

## Headless baseline vs Pulse

Linux x86_64, Blood 0.0.25, Clang 19.1.7. Baseline 6104fe1 versus Pulse 2c30ccb. Seven fresh processes per scenario, one warmup, identical temporary XDG catalog (24 deterministic app entries with local 48×48 PNG icons), actual rendering and PNG write to local temp storage. The C helper uses fork/exec/wait4 to avoid attributing Python's inherited memory to the child. Values are median (min–max). RSS includes executable, libraries, font/icon caches, pixels and PNG export; not idle/live memory or PSS.

Release ELF: 275,776 → 320,544 bytes (16.2% increase). Shared libraries excluded; complete normalized ldd output in JSON; no Qt/GTK/wgpu/Vulkan.

| Scenario | Baseline peak RSS KiB | Pulse peak RSS KiB | Pulse wall ms | Pulse CPU ms |
|---|---:|---:|---:|---:|
| panel | 8104.0 (8048.0–8168.0) | 8312.0 (8056.0–8348.0) | 32.2 (24.2–160.8) | 30.7 (24.1–149.5) |
| start | 9460.0 (9408.0–9492.0) | 10140.0 (9964.0–10196.0) | 50.9 (40.4–72.3) | 50.2 (40.4–68.4) |
| start_search | 9476.0 (9460.0–9524.0) | 10104.0 (10048.0–10252.0) | 41.8 (38.0–82.8) | 41.8 (38.0–70.6) |
| runner | 8068.0 (8040.0–8104.0) | 8752.0 (8636.0–8804.0) | 34.7 (28.1–43.5) | 34.5 (27.8–43.2) |
| settings | 8668.0 (8644.0–8720.0) | 9304.0 (9204.0–9348.0) | 46.3 (41.6–68.5) | 45.9 (41.4–68.2) |
| screenshot_popup | 7492.0 (7476.0–7548.0) | 8008.0 (7964.0–8144.0) | 28.4 (25.8–32.1) | 28.2 (25.3–31.8) |
| panel_compact | — | 8248.0 (8196.0–8280.0) | 25.0 (19.2–34.7) | 24.5 (19.3–34.9) |
| panel_2x | — | 9192.0 (9176.0–9224.0) | 44.1 (28.8–52.1) | 38.7 (28.7–51.4) |
| panel_4k | — | 8568.0 (8532.0–8648.0) | 36.0 (26.4–89.7) | 36.2 (26.3–89.8) |
| start_2x | — | 14652.0 (14552.0–14720.0) | 101.4 (95.5–180.8) | 104.4 (96.7–163.2) |
| runner_2x | — | 11956.0 (11856.0–12012.0) | 70.7 (60.8–173.0) | 65.4 (60.8–175.5) |
| settings_2x | — | 13752.0 (13640.0–13812.0) | 109.2 (83.4–134.3) | 108.7 (83.1–126.3) |
| tray | — | 8276.0 (8252.0–8380.0) | 27.6 (23.3–30.0) | 27.5 (23.2–29.9) |
| tray_2x | — | 10184.0 (10128.0–10228.0) | 45.5 (42.4–65.3) | 45.2 (41.6–64.4) |
| tray_overflow | — | 8740.0 (8644.0–8772.0) | 50.3 (39.1–58.3) | 50.1 (38.5–58.0) |
| screenshot_2x | — | 9060.0 (8976.0–9100.0) | 53.1 (43.0–83.9) | 52.8 (42.4–83.6) |

Common 1x workloads compare actual old/new renderer, not identical pixel counts (panel height changed 36→40). At 2x the fourfold pixel storage and larger icon raster cache explain the higher RSS and PNG encoding time. A 1920×40 panel has 307,200 bytes per pixel buffer; a 620×620 Start has 1,537,600 bytes per buffer at 1x, 6,150,400 at 2x. Live can own two buffers per surface; headless preview normally paints one. Fixtures do not model vendor SVGs, compositor memory, tray D-Bus peers or real user workloads. The 2x/tray/compact scenarios are new and have no baseline.

## Reproduce

Build the same release with your toolchain. Run the scripts from the checkout (requires Python 3 and a C compiler):

```sh
blood build --release -o ./sangui
python3 benchmarks/run.py ./sangui --repeat 7 --output results.json
```

Use --legacy for the six scenarios available in the older binary. The raw measured summary and ldd are in benchmarks/baseline-6104fe1.json and benchmarks/pulse.json. Wall/CPU include startup, font/catalog load, render, PNG compression and write; they do not represent compositor presentation latency.

## Live Wayland metrics

No live Hyprland metrics or live comparative measurements against another shell have been collected in the development environment. Native protocol fixtures use synthetic local sockets; they do not measure compositor presentation. Do not interpret headless peak RSS as live idle or PSS. To run on a real test Hyprland/Niri session (stop any existing Sangui instance yourself first):

```sh
python3 benchmarks/live.py ./sangui --seconds 10 --output live.json
```

This starts only its own shell process, requests idle/Start/Runner/Settings/tray states via the control socket, samples /proc every 250ms, and terminates its own process. PSS is included if /proc/smaps_rollup is readable; CPU is percent of a single core, HWM cumulative. Verify the requested popup actually maps in your session. No screenshots, window capture, app launch, compositor configuration or user records are collected. A running previous Sangui instance causes a clean error rather than being stopped.

## Blood search migration

A 300-app isolated XDG fixture with mixed Cyrillic/Latin names, query `телеграм`, one warmup and seven cold-process renders per binary. The existing wait4 helper measures CPU and peak RSS including startup, catalog load and PNG generation, not interactive keystroke latency.

| Ranker | CPU median (range), ms | Peak RSS median (range), KiB |
| --- | ---: | ---: |
| Previous C, first pass | 71.63 (60.66–84.50) | 10888 (10848–10956) |
| Blood, first pass | 80.56 (59.86–105.52) | 10948 (10892–10980) |
| Previous C, interleaved repeat | 111.05 (68.12–197.76) | 10896 (10828–11004) |
| Blood, ASCII fast path, interleaved repeat | 81.52 (54.83–94.25) | 10960 (10904–11024) |

CPU measurements fluctuate substantially in the shared environment, so these do not establish a speedup. Median peak RSS changed by approximately 60–64 KiB. The ranker migration preserves actual search pixels and eliminates duplicate C ranking/transliteration logic; GLib remains the Unicode normalization boundary. A real long-lived search interaction benchmark is still needed.


## Post-design C → Blood migration

This measures the implementation change after the feature and visual design baseline was frozen. It is not a comparison with another desktop shell. The pre-migration source tree was `33724f99026e097bd9b29940ee76696c885bc9bf`, and the final renderer source tree was `a8818cb8c316f3615213d6f4466f681269a72c9c`.

| Handwritten runtime source | Before | After |
| --- | ---: | ---: |
| Blood lines | 8,573 | 9,698 |
| C / headers / include lines | 12,156 | 11,987 |
| Blood share of handwritten runtime lines | 41.36% | 44.72% |
| Main shell release ELF, bytes | 1,668,320 | 1,716,848 |

Source line counts exclude generated protocol/icon tables, tests, benchmark code and development helpers. Generated C/H remains 14,184 lines and is accounted for separately. These are physical source lines, not a measure of code complexity; the product still has substantial C implementation, including its platform event loop and remaining UI. The release executable grew 2.91%; shared libraries are not included.

The [native visual comparison](design-review.md#post-migration-result) has 193/193 byte-identical PNGs and no changed RGBA pixels over 132,904,812 pixels. The isolated fixture includes varied states, 1×/2×/narrow dimensions and three themes; it does not certify live behavior.

**Performance:** Linux x86_64, same pinned Blood/Clang toolchain, 30 matched native cases at 1×/2×. One warmup per binary per case, then 15 alternated fresh subprocesses per binary (900 measured renders), using `wait4`, identical fixtures, and PNG output. These measurements include startup, font/catalog load, native rendering and PNG encoding, not interactive latency or live idle memory.

| Representative 1× case | CPU median before → after, ms | Peak RSS median before → after, KiB |
| --- | ---: | ---: |
| Panel | 20.697 → 21.544 | 10,496 → 10,576 |
| Start Home | 43.511 → 44.913 | 12,256 → 12,408 |
| Quick Run results | 28.717 → 28.377 | 10,872 → 10,968 |
| Settings search | 49.271 → 47.867 | 11,696 → 11,808 |

Across all 30 cases, the median of per-case median ratios is **−0.08% CPU time, −0.37% wall time, +0.93% peak RSS**. Individual CPU ratios range from −9.37% to +6.68%; RSS ratios from −0.46% to +2.44%, with at most +200 KiB absolute increase. An earlier seven-repeat run gave +1.15% CPU and +0.88% RSS. The overlapping timing ranges and repeat variability do not establish a meaningful speedup or slowdown. Native dynamic library dependencies (normalized `ldd`) are identical.

[Raw samples and per-case min/median/max](../benchmarks/final-refactor.json) include both runs, binary digests and the aggregate ratios. Generated machine-local executable/fixture paths have been omitted; measurement values are unchanged. Reproduce using the same two release binaries and fixture generator, from a current checkout:

```sh
python3 benchmarks/refactor_compare.py /path/to/before/sangui /path/to/after/sangui \
    --fixtures "$(mktemp -d)" --suite representative --repeat 15 --output comparison.json
```

The [live process-tree sampler](../benchmarks/live-compare/README.md) is supplied for future real-session measurements with matched workloads. No real comparative desktop-shell benchmark, actual compositor frame pacing, or live idle PSS has been measured here.

## Follow-up native policy migration

Verified on the same cloud test environment (Blood 0.0.25, Clang 19.1.7), from `8470912` to `2529e47`. Generated protocol/icon masks, tests and development helpers are excluded from handwritten runtime counts. The new shared config package is counted once.

| Handwritten runtime | Before | After |
| --- | ---: | ---: |
| Blood physical lines | 9,698 | 11,505 |
| C / headers / include lines | 11,987 | 11,662 |
| Blood share | 44.72% | 49.66% |
| Release ELF bytes | 1,716,848 | 1,800,544 |

Across 30 native cases × 15 alternated new processes per binary (900 measured renders), median per-case CPU ratio **−1.30%**, wall **−0.07%**, peak RSS **+0.73%**. CPU ratios range from −13.84% to +11.10%; RSS ratios +0.18% to +1.96%, with at most +132 KiB in individual case medians. These timings include startup, font/catalog load, native rendering and PNG encoding; noisy shared-environment measurements do not establish an interactive speedup. The ELF grew 4.87%, and normalized dynamic library sets are identical.

| Representative 1× case | CPU median before → after, ms | Peak RSS median before → after, KiB |
| --- | ---: | ---: |
| Panel | 25.424 → 23.592 | 10,588 → 10,624 |
| Start Home | 47.048 → 50.641 | 12,372 → 12,444 |
| Quick Run results | 34.764 → 35.948 | 10,960 → 11,000 |
| Settings search | 54.153 → 50.643 | 11,684 → 11,792 |

[Raw interleaved samples](../benchmarks/followup-refactor.json) and [exact native comparison](regression/followup-comparison.json) record the source and executable identities. Large generic GdkPixbuf pixel premultiplication remains in its optimized C primitive after a synthetic Blood implementation measured slower; no unused duplicate is shipped. No live compositor FPS, frame pacing, or actual idle PSS is claimed.

## Final native policy pass

The verified final runtime (`fba3613`, with test-only harness correction in `883af40`) includes dynamic Settings and designer composition, clipboard and semantic icon UI, configuration ordering and preference policy, and the taskbar/editor fixes. Compared to `8470912`, handwritten runtime source is now **51.61% Blood**. The C boundary continues to own native transport, privileged authentication, Cairo primitives, optimized bulk pixels and GLib storage. Generated tables and development/test code remain excluded.

| Handwritten runtime | Before | After |
| --- | ---: | ---: |
| Blood physical lines | 9,698 | 12,298 |
| C / headers / include lines | 11,987 | 11,530 |
| Blood share | 44.72% | 51.61% |
| Release ELF bytes | 1,716,848 | 1,831,136 |

The 900 representative matched renders show median per-case CPU **+2.44%**, wall **+0.89%**, peak RSS **+0.84%** (maximum +184 KiB). Individual CPU median ratios range from −15.02% to +16.04%. A separate 168-render Settings/designer run gives CPU +0.61%, wall +0.54%, RSS +0.65%. Against the immediately preceding editor-fix release `f7e7d30`, a 420-render isolated final-wave comparison gives CPU +0.58%, wall −0.15%, RSS −0.09% (maximum +64 KiB). Normalized dynamic dependency sets match. The measurements include startup and native PNG encoding; noisy differences do not establish actual desktop FPS, idle PSS or input latency.

Raw samples: [representative](../benchmarks/final-policy-representative.json), [Settings/designer](../benchmarks/final-policy-settings.json), [incremental wave](../benchmarks/final-policy-increment.json).
