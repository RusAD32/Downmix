# Downmix developer guide

<img src="steinberg-compatible.png" width="90" alt="VST® Compatible">

[Back to Downmix](../README.md)

## Signal path and implementation

Downmix implements the following features.

- a strict `5.1 input -> stereo output` main bus;
- automatable `Channel order`, `Boost center`, and `Drop LFE` parameters;
- fixed ITU/SMPTE, REAPER/VLC, Film, and DTS/MPEG-D channel-order presets;
- direct Lo/Ro summing with no trim, limiting, normalisation, or LFE filtering;
- project-state restoration through JUCE APVTS;
- process-wide last-used defaults stored in the user's RusAD settings;
- a minimal editor based on Distance's purple RusAD visual language;
- a preset name plus an explicit, separately displayed channel sequence;
- event-driven UI repainting with no editor timer or animation loop;
- one packed parameter snapshot per audio block and specialised matrix paths
  that do not read the LFE channel while **Drop LFE** is enabled;
- impulse tests for every physical input in every preset;
- processor and dynamically loaded VST® 3 factory bus-layout tests;
- cross-platform CI builds, validation logs, and downloadable VST3 bundles.

The fixed matrix is:

```text
Left  = L + C * centerGain + Ls * 0.7071 + LFE * lfeGain
Right = R + C * centerGain + Rs * 0.7071 + LFE * lfeGain
```

`centerGain` is `0.7071` normally and `1.0` with **Boost center** enabled.
`lfeGain` is `0` with **Drop LFE** enabled and `0.5` otherwise. No operation is
applied after these sums, so correlated full-scale inputs can exceed 0 dBFS.
The matrix has no delayed output, so JUCE reports VST3 `kNoTail` to the host.

## Settings precedence

An existing instance restores the state saved inside its REAPER project. A new
instance starts from the last values changed during normal use, even in a new
project. Loading an old project state does not overwrite those global defaults
unless a parameter is subsequently changed.

The global settings file is stored through JUCE `PropertiesFile` under the
per-user `RusAD` application-data directory. Writes are deferred off the audio
callback.

## Requirements and build

The project uses CMake 3.22 or newer and JUCE 8.0.12. It follows the same JUCE
resolution order and macOS presets as Distance.

```sh
cmake --preset macos-debug-arm64
cmake --build --preset macos-debug-arm64 --target Downmix_All DownmixTests DownmixVST3FactoryTests
ctest --preset macos-debug-arm64
```

Universal macOS release:

```sh
cmake --preset macos-release-universal
cmake --build --preset macos-release-universal --target Downmix_All DownmixTests DownmixVST3FactoryTests
ctest --preset macos-release-universal
```

Linux x64 release:

```sh
cmake --preset linux-release-x64
cmake --build --preset linux-release-x64 --target Downmix_VST3 DownmixTests DownmixBenchmark DownmixVST3FactoryTests
ctest --preset linux-release-x64
```

## GitHub release builds

The **Release VST3 binaries** workflow runs on creation of a tag (any name)
and on publication of a GitHub release, including a prerelease. Branch pushes,
pull requests, tag updates and deletions do not build binaries. Tag creation
and release publication are separate events, so doing both can produce two runs.
The workflow uses GitHub-hosted runners and keeps the packaged plug-ins and
validation logs under **Actions → Release VST3 binaries → Artifacts** for 30 days.
It does not create releases or change release assets.

Each successful run produces a Windows x64 ZIP, a Linux x64 tar.gz and a
universal macOS ZIP (Apple Silicon and Intel). Extract the complete VST3 bundle.
The macOS build uses an ad-hoc signature.

## VST3 validation

CI gates the macOS, Windows and Linux release bundles on four CTest checks.
The processor and factory tests cover plug-in-specific behaviour. The Steinberg
VST3 SDK validator runs its extended suite (`-e`), and pluginval 1.0.4 runs at
strictness 10 with GUI tests and a reproducible random seed. Both tools load the
built VST3 bundle. The workflow retains the CTest log and pluginval report for
30 days, including on failure.

For the same checks locally, install [pluginval](https://github.com/Tracktion/pluginval/releases/tag/v1.0.4),
then use a native build with CMake 3.25 or newer and Git. On Linux, install
Xvfb and xauth for headless editor testing.

```sh
cmake --preset linux-release-x64 \
  -DDOWNMIX_BUILD_VALIDATOR=ON \
  -DDOWNMIX_PLUGINVAL_EXECUTABLE=/absolute/path/to/pluginval
cmake --build --preset linux-release-x64 --parallel 4 \
  --target Downmix_VST3 DownmixTests DownmixVST3FactoryTests
xvfb-run -a ctest --preset linux-release-x64 --no-tests=error --output-on-failure
```

The first build fetches Steinberg SDK 3.8.1 build 84 and builds just the validator
and its dependencies. To use an existing validator, configure with
`-DDOWNMIX_BUILD_VALIDATOR=OFF -DDOWNMIX_VST3_VALIDATOR=/absolute/path/to/validator`.
Both external checks are optional in a normal local build. With both configured,
run just those checks with `ctest --preset linux-release-x64 -L external` under
a display, or build the individual `DownmixSteinberg` and `DownmixPluginval` targets.

CI also publishes the non-gating `DownmixBenchmark` diagnostic. See
[DEVELOPMENT_PLAN.md](../DEVELOPMENT_PLAN.md) for the remaining manual host checks.

## Distribution

Include [NOTICES.txt](NOTICES.txt) with the plug-in. Link the matching tag archive and the [JUCE source](https://github.com/juce-framework/JUCE/archive/29396c22c93392d6738e021b83196283d6e4d850.tar.gz) alongside the downloads. Review the notices when upgrading JUCE. The compatibility logo belongs to Steinberg and follows its [usage guidelines](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST%2B3%2BLicensing/Usage%2Bguidelines.html).

VST is a registered trademark of Steinberg Media Technologies GmbH.
