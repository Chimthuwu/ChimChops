# Editor snapshots

Before/after captures from `FlayrChopSnapshot`, built with `-DFLAYR_CHOP_BUILD_TOOLS=ON`.
They are rendered off-screen at three host window sizes, plus the multi-selection, the STEMS
waveform view and the appearance popover:

| File | Size | State |
|---|---|---|
| `before.png` / `after.png` | 1180 × 780 | Track loaded, auto-chopped, pad A3 selected |
| `before-compact.png` / `after-compact.png` | 1000 × 700 | Compact window: global panel hidden, secondary pad controls collapsed |
| `before-expanded.png` / `after-expanded.png` | 1600 × 1000 | Expanded window: taller waveform, larger pads, global panel visible |
| `before-multi.png` / `after-multi.png` | 1180 × 780 | Pads A3 and A6 selected with different level, pan and mode |
| `after-stems.png` | 1180 × 780 | STEMS view: one lane per separated stem, last stem muted |
| `after-appearance.png` | 1180 × 780 | Appearance popover over the default palette |
| `after-ultraviolet.png` | 1180 × 780 | The Ultraviolet palette applied to the whole interface |

The waveform gradient, the stem lanes and the channel previews share one display gain derived from
the track's peak, so quiet material still reads as audio; the amplitude shape itself is unchanged.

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

The `sizes` argument writes `-compact`, `-expanded`, `-multi`, `-stems`, `-appearance` and
`-ultraviolet` as well. The snapshot tool also plays every populated pad into a WAV and runs the
cue/state workflow checks.
