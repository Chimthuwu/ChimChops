# Editor snapshots

Before/after captures from `FlayrChopSnapshot`, built with `-DFLAYR_CHOP_BUILD_TOOLS=ON`.
They are rendered off-screen under Xvfb at three host window sizes, plus a mixed-value
multi-selection:

| File | Size | State |
|---|---|---|
| `before.png` / `after.png` | 1180 × 780 | Track loaded, auto-chopped, pad A3 selected |
| `before-compact.png` / `after-compact.png` | 1000 × 700 | Compact window: global panel hidden, secondary pad controls collapsed |
| `before-expanded.png` / `after-expanded.png` | 1600 × 1000 | Expanded window: taller waveform, larger pads, global panel visible |
| `before-multi.png` / `after-multi.png` | 1180 × 780 | Pads A3 and A6 selected with different level, pan and mode |

## Regenerating

From a Linux desktop session (or under `xvfb-run`):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DFLAYR_CHOP_BUILD_TOOLS=ON
cmake --build build --parallel --target FlayrChopSnapshot
xvfb-run -a build/FlayrChopSnapshot_artefacts/Release/FlayrChopSnapshot \
    docs/ui/after.png track.wav 0 0 "" sizes
```

The `sizes` argument writes `-compact`, `-expanded` and `-multi` as well. The snapshot tool also
plays every populated pad into a WAV and runs the cue/state workflow checks.
