# Working on DistMirror

DistMirror is a C++20 JUCE effect for VST3, AU on macOS, and a custom standalone.
Read README.md for signal flow, controls, and build commands.

- `src/MirrorEngine.h` is JUCE-independent and implements one symmetric reflection.
  Do not add repeated folding, normalization, or output clipping.
- `src/PluginProcessor.*` owns the five parameters, 10 ms smoothing, mono/stereo
  routing, and state. Keep parameter IDs and state compatibility stable.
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
