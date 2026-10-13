# Working on DistMirror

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
- No allocation, locks, I/O, or logging on the audio thread. Advance smoothing once
  per sample, shared across channels, and preserve block-size independence.
- `src/PluginEditor.*` and `src/LookAndFeel.*` preserve the slate/cyan/green design,
  fixed design coordinates with resizing, typed values, double-click reset,
  shift-drag adjustment, and contextual footer help. Use ASCII in UI literals.
- `src/Standalone.cpp` provides hardware audio settings and mono/stereo routing.
- Run engine and processor regression tests for DSP changes; build affected plugin
  formats for wrapper changes. Render and inspect editor previews for UI changes.
- JUCE is pinned in CMake; use JUCE_SOURCE_DIR for local checkouts without storing
  machine-specific paths. Keep generated builds and binaries out of source control.
- Preserve LICENSE.txt when reusing the DistInterleave/VarispeedDelay appearance.
