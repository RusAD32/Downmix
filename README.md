# Downmix

Downmix is an OnWave JUCE plug-in intended to turn a six-channel 5.1 source
into a two-channel monitoring signal for actors working with video in REAPER.
The UI is deliberately small: choose the incoming channel order, optionally
boost the centre channel, and decide whether to discard LFE.

## Current status

This repository contains the minimal working 5.1-to-stereo plug-in. It defines:

- a strict `5.1 input -> stereo output` main bus;
- automatable `Channel order`, `Boost center`, and `Drop LFE` parameters;
- fixed ITU/SMPTE, REAPER/VLC, Film, and DTS/MPEG-D channel-order presets;
- direct Lo/Ro summing with no trim, limiting, normalisation, or LFE filtering;
- project-state restoration through JUCE APVTS;
- process-wide last-used defaults stored in the user's OnWave settings;
- a minimal editor based on Distance's purple OnWave visual language;
- a preset name plus an explicit, separately displayed channel sequence;
- event-driven UI repainting with no editor timer or animation loop;
- impulse tests for every physical input in every preset;
- processor and dynamically loaded VST3-factory bus-layout tests.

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
per-user `OnWave` application-data directory. Writes are deferred off the audio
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

See `DEVELOPMENT_PLAN.md` for the completed automated checks and remaining
host validation.
