# DistMirror

JUCE mirror distortion for VST3, Audio Unit (macOS), and standalone. Uses the
same slate, cyan, and green editor design as DistInterleave, with one main input
bus and no sidechain.

![DistMirror editor](docs/preview.png)

## Controls

| Control | Range | Default |
| --- | --- | --- |
| Input Gain | 0-8x | 2x |
| Threshold | -60 to 0 dBFS | -6 dBFS (about 0.501 amplitude) |
| Mirror Strength | 0-2x | 1x |
| Output Gain | 0-8x | 1x |
| Mix | 0-100% wet | 100% |
| Mode | Single / Repeat | Single |

Threshold applies after Input Gain. For driven sample `x`, linear threshold `T`,
and mirror strength `m`, the transform is:

```text
x >  T:  y =  T - m * (x - T)
x < -T:  y = -T - m * (x + T)
otherwise: y = x
```

Strength 0 is a hard clipper. Strength 1 reflects excursions at the threshold;
strength 2 doubles the reflected excursion. For example, with `T = 0.5`, an input
of `0.75` becomes `0.25` at strength 1, while `1.5` becomes `-0.5`. Negative inputs
produce the opposite output.

**Single** preserves the original behavior: one reflection, with large excursions
allowed to remain outside the threshold. **Repeat** applies the selected strength
on the first reflection, then uses 1x reflections until the wet sample is within
`[-T, T]`. Subsequent reflections use 1x because repeatedly applying a strength
above 1x can diverge. A triangle-wave remainder computes those reflections
without an audio-thread loop.

For example, with `T = 0.5` and strength 1, `2.25` first becomes `-1.25`, then
`0.25` in Repeat mode. An input of `1.25` needs only one reflection to become
`-0.25`: at strength 1 a second reflection is needed only beyond `3*T`.

The Repeat bound applies before Mix and Output Gain. There is no final limiter or
normalization; the final output can exceed +/-1 in either mode. Processing runs
at the host sample rate without oversampling.

Signal flow:

```text
input -> Input Gain -> mirror transform -> wet
input ----------------------------------> dry
output = Output Gain * ((1 - Mix/100) * dry + (Mix/100) * wet)
```

Input Gain affects only the wet path. Output Gain applies after the blend.
Stereo channels are processed independently. Mono-to-stereo duplicates the mono
result; stereo-to-mono averages the two processed channels. Mono-to-mono and
stereo-to-stereo are also supported. The effect has zero latency and no tail.

All six parameters are automatable and saved in plugin state. Existing states
without Mode restore Single. The five continuous controls ramp over 10 ms, with
threshold smoothed in linear amplitude. Mode changes take effect at the next
processing block, without a crossfade. Processing uses bounded work
per sample with no audio-thread allocation, locks, or I/O. The editor supports
resizing, typed values, double-click reset, shift-drag fine adjustment, and
contextual footer help. Hover `?` for sample rate, block size, version, and build
information (plus the audio device in standalone).

## Build

Requires CMake 3.22+, C++20, and a JUCE-supported toolchain. JUCE is pinned to
commit `501c07674e1ad693085a7e7c398f205c2677f5da` (8.0.12) and fetched by CMake:

```sh
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 6
ctest --test-dir build -C Release --output-on-failure
```

To reuse a local JUCE checkout, add `-DJUCE_SOURCE_DIR=/path/to/JUCE` at configure
time. For a universal macOS build, also add
`'-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'`. Windows builds produce VST3 and standalone;
macOS also produces AU. Build products are not automatically installed:

- `build/DistMirror_artefacts/Release/VST3/DistMirror.vst3`
- `build/DistMirror_artefacts/Release/AU/DistMirror.component`
- `build/DistMirror_Standalone_artefacts/Release/DistMirror.app`

macOS bundles are ad-hoc signed for local use, without Developer ID notarization.
To install the AU for the current user and validate host discovery, quit your DAW
and run `./install-au.sh`; `--system` installs for all users using sudo.

The standalone processes live hardware inputs. Its toolbar selects mono/stereo
input and output, and **Audio settings** selects the device and enabled channels.
Unavailable input channels are silent. It has no file player.

## Verify

Engine tests cover threshold boundaries, clipping, single/repeated reflection,
symmetry, large excursions, and equivalence to iterative folding. Processor tests cover defaults, mixing, bus layouts, automation,
block-size independence, and saved state. The macOS AU smoke test loads the actual
bundle and renders both modes in all four supported layouts without installing it. It needs
access to macOS audio-component services.

```sh
clang++ -std=c++20 -Wall -Wextra -Werror -fsanitize=address,undefined -g \
  -Isrc tests/EngineTests.cpp -o /tmp/DistMirrorEngineTests
/tmp/DistMirrorEngineTests
cmake --build build --target DistMirrorShot --parallel 6
./build/DistMirrorShot docs/preview.png
./build/DistMirrorShot /tmp/DistMirror-mono.png mono
./build/DistMirrorShot /tmp/DistMirror-repeat.png repeat
./build/DistMirror_Standalone_artefacts/Release/DistMirror.app/Contents/MacOS/DistMirror --smoke-test
```

The GitHub Actions workflow builds/tests macOS universal and Windows x64 binaries.
Tags matching the CMake project version (e.g. `v0.1.0`) publish a release with
separate AU, VST3, and standalone ZIPs after successful checks.

## License

MIT; see [LICENSE.txt](LICENSE.txt). The LookAndFeel and project scaffolding are
adapted from DistInterleave, whose LookAndFeel originated in VarispeedDelay under
its MIT option. JUCE and its bundled dependencies retain their own licenses.

## Reproducing the checks

Initialize [PluginKit](https://github.com/silvansky/PluginKit) and any other
submodules with `git submodule update --init --recursive` before configuring.
After a Release build with `BUILD_TESTING=ON`, run these commands from the root.

```sh
ctest --test-dir build -C Release --output-on-failure --no-tests=error
cmake --build build --config Release --target DistMirrorShot
build/DistMirrorShot --list
build/DistMirrorShot --out build/editor.png --scale 1 --param mode=1 --hover 756,315
```

With a multi-config generator look in `build/Release/` for the renderer.
See the [Shot options](https://github.com/silvansky/PluginKit#integration)
for WAV input, bus layouts, parameter overrides and hover coordinates.
On macOS CTest loads the built AU directly. To install it separately, run
`./install-au.sh` for the current user or `./install-au.sh --system` for all users.
The script backs up an existing component and runs `auval`.

The workflow checks Release builds and archives on pull requests, main and
manual runs. A matching version tag enables publication after the workflow
verifies the draft release assets. macOS signing is ad hoc without notarization.
