# DistMirror

VarispeedDelay sets the development, design and UX standards. When the sibling
checkout is available, consult `../VarispeedDelay/AGENTS.md` for engineering
conventions and `../VarispeedDelay/STYLE.md` before changing controls.

## Architecture and behaviour

DistMirror is a C++20 JUCE effect for VST3, AU on macOS, and a custom standalone.
Read README.md for signal flow, controls, and build commands.

- `src/MirrorEngine.h` is JUCE-independent. Single performs one reflection; Repeat
  applies strength once, then unity reflections until within +/-threshold using
  a bounded triangle-wave remainder. Do not repeatedly apply strength above 1x.
  No normalization or final output clipping.
- `src/PluginProcessor.*` owns six parameters, 10 ms continuous-control smoothing, mono/stereo
  routing, and state. Keep parameter IDs and state compatibility stable. Mode is
  discrete, defaults to Single, and uses version hint 2. Old states restore Single.
- Input gain drives only the wet path. Dry is original input; output gain follows
  the linear blend. Stereo channels are independent; mono output averages the
  processed channels. There is no sidechain, latency, or tail.
- Advance smoothing once per sample across channels. Keep results independent
  of block size. Preserve the `DistMirrorState` root and IDs `inputGain`,
  `threshold`, `mirrorStrength`, `outputGain`, `mix` and `mode`.
- `src/Standalone.cpp` owns device settings and mono/stereo routing.

## UI and interaction

Keep the 780x330 design coordinates in `src/PluginEditor.cpp`. Scale the surface
and painting together at a fixed aspect ratio. Reuse `src/LookAndFeel.*`,
the 270-degree knobs and the 15 Hz status timer.

- Use flat surfaces, thin dividers, cyan section headings, green values and active
  states, and red signal warnings. Keep colours in the local palette and publish
  control state from the editor. Use `uiFont` / `monoFont` with `withPointHeight`.
- Click a value to type it, Shift-drag for fine adjustment and double-click to
  restore the parameter default. Test that the displayed text round-trips with
  its unit. Keep the requested value distinct from any effective DSP readout.
- Give each control hover help in the single-line footer. Show the standing hint
  when idle and technical details over `?`. Update live readouts on the message
  thread and repaint only when the displayed state changes.

## Build and verification

CMake 3.22+ fetches pinned JUCE. To reuse a local checkout, pass
`-DJUCE_SOURCE_DIR=/path/to/JUCE` at configure time. Keep local paths out of Git.

```sh
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --config Release --parallel 6
ctest --test-dir build -C Release --output-on-failure
```

Extend the engine and processor tests for DSP or routing changes. Build affected
formats for wrapper changes. On macOS `au_load_and_render` uses `tools/AUSmoke.cpp`
without installing the AU and needs access to audio component services.
For an explicit AU install, `./install-au.sh` defaults to user scope and runs `auval`.

Check Single and Repeat with strength above unity, threshold extremes,
stereo-to-mono averaging and a state saved before Mode was added.

### Screenshots

Build the optional `tools/Screenshot.cpp` target. Inspect the 2x PNGs for
layout, disabled states and footer clipping. These commands use a single-config
build and leave the checked-in previews untouched.

```sh
cmake --build build --config Release --target DistMirrorShot
./build/DistMirrorShot build/stereo.png
./build/DistMirrorShot build/mono.png mono
./build/DistMirrorShot build/repeat.png repeat
./build/DistMirrorShot build/help.png stereo 756 315
```

For the macOS standalone, open and close the window without starting hardware audio.

```sh
./build/DistMirror_Standalone_artefacts/Release/DistMirror.app/Contents/MacOS/DistMirror --smoke-test
```

## Development

- Keep diffs focused. Use descriptive names and explain only non-obvious constraints.
  Use short imperative commit subjects without a trailing period. Push only on request.
- Prepare storage up front. Keep audio work bounded, with no allocation, locks,
  file I/O, logging or UI calls in the callback. Publish snapshots or atomics to the UI.
- Preserve host parameter IDs, version hints, defaults and state loading. Check old
  sessions and normalised automation separately. Appending a choice preserves indices
  but can move existing values on the host's 0-1 scale.
- Use `juce::FontOptions` and ASCII string literals for JUCE text. Keep generated
  builds and local dependencies out of Git.
- Verify code in Release with zero warnings. For documentation alone, check commands,
  paths and references.

Update `README.md` when controls, routing, targets or build commands change.

Preserve `LICENSE.txt` and the DistInterleave/VarispeedDelay attribution.

## PluginKit verification

Read [PluginKit instructions](libs/PluginKit/AGENTS.md) before changing the shared
helpers. Update the gitlink only after publishing and verifying a shared revision.
Review `tests/parameters.txt` against the previous host contract before changing it.
Running `ContractTests` without arguments prints the current schema. Keep positional Shot arguments and the device-free Standalone smoke test.

Run from the root with a single-config Release build. The Python check runs CTest,
checks the required test names and exercises valid and invalid Shot commands.

```sh
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --config Release --parallel 4
cmake --build build --config Release --target DistMirrorShot
python3 libs/PluginKit/scripts/check.py DistMirror contract engine processor standalone --size 780 330 --scenario "repeat --param mode=1 --hover 756,315" --scenario "limits --param threshold=-60 --param mirrorStrength=2" --scenario "mono --layout mono"
```

Review `build/shots/` and report skipped AU checks (exit 77). The contract
test checks ordinary and aligned C++ new/delete on the processing thread.
On macOS it also checks malloc, calloc, realloc and free via a test-only library.
Check locks, I/O and long copies separately. Shot supports standalone
`--check-timers` on macOS and Windows. The check script verifies timer delivery. Debug tracing uses
a bounded audio queue drained by the message thread. Release omits the trace.
