# Editor snapshots

Before/after captures from `FlayrChopSnapshot`, built with `-DFLAYR_CHOP_BUILD_TOOLS=ON`.
They are rendered off-screen at three host window sizes, plus the contextual workspaces, the
multi-selection and the appearance popover.

| File | Size | State |
|---|---|---|
| `after-empty.png` | 1240 × 860 | Nothing loaded: drop affordance, empty pads, PAD workspace |
| `before.png` / `after.png` | 1180 × 780 / 1240 × 860 | Track loaded, auto-chopped, pad A3 selected |
| `before-compact.png` / `after-compact.png` | 1000 × 700 | Minimum supported window: compact header, every workspace section still reachable |
| `before-expanded.png` / `after-expanded.png` | 1600 × 1000 | Expanded window: taller waveform, larger pads |
| `before-multi.png` / `after-multi.png` | 1180 × 780 / 1240 × 860 | Pads A3 and A6 selected with different level, pan and mode |
| `after-pad.png` | 1240 × 860 | PAD workspace: identity, sound controls, playback, stem masks |
| `after-global.png` | 1240 × 860 | GLOBAL workspace: level/filter/velocity, mono/keys/follow, quantise, auto-chop |
| `after-stems-tab.png` | 1240 × 860 | STEMS workspace: the channel rack inside the contextual panel |
| `after-stems.png` | 1240 × 860 | STEMS waveform view: one lane per separated stem, last stem muted |
| `after-appearance.png` | 1240 × 860 | Appearance popover over the default palette |
| `after-ultraviolet.png` | 1240 × 860 | The Ultraviolet palette applied to the whole interface |

The `before-*` captures are the pre-overhaul editor and were taken at 1180 × 780; the default window
grew to 1240 × 860 so the contextual workspace fits without scrolling at the default size.

The waveform gradient, the stem lanes, the pad thumbnails and the channel previews share one display
gain derived from the track's peak, so quiet material still reads as audio; the amplitude shape
itself is unchanged.

## Regenerating

With a desktop session (on Linux, under `xvfb-run`), and `stems` as the fifth argument so the
stem lanes and the mixer have real separated audio:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DFLAYR_CHOP_BUILD_TOOLS=ON
cmake --build build --parallel --target FlayrChopSnapshot
xvfb-run -a build/FlayrChopSnapshot_artefacts/Release/FlayrChopSnapshot \
    docs/ui/after.png track.wav 0 0 stems sizes
```

On Windows the same tool is built with the Visual Studio generator and runs directly:

```sh
cmake --build build-windows --config Release --target FlayrChopSnapshot
build-windows/FlayrChopSnapshot_artefacts/Release/FlayrChopSnapshot.exe \
    docs/ui/after.png "C:/path/track.wav" 0 0 stems sizes
```

The `sizes` argument writes `-empty`, `-compact`, `-expanded`, `-multi`, `-stems`, `-pad`,
`-global`, `-stems-tab`, `-appearance` and `-ultraviolet` as well. The snapshot tool also plays
every populated pad into a WAV and runs the cue/state workflow checks.
