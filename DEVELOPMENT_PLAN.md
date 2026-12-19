# Downmix 5.1 → Stereo MVP

<img src="docs/steinberg-compatible.png" width="90" alt="VST® Compatible">

## Implemented scope

Downmix performs only fixed summing from six input channels to two output
channels. It intentionally has no trim, limiter, normalisation, LFE filtering,
automatic channel-order detection, or REAPER channel-remapping validation.

The presets, in UI order, are:

| Preset | Physical input sequence |
| --- | --- |
| ITU / SMPTE | `L R C LFE Ls Rs` |
| REAPER / VLC | `L R Ls Rs C LFE` |
| Film | `L C R Ls Rs LFE` |
| DTS / MPEG-D | `C L R Ls Rs LFE` |

After resolving the physical indices, all presets use the same matrix:

```text
Left  = L + C * centerGain + Ls * 0.7071 + LFE * lfeGain
Right = R + C * centerGain + Rs * 0.7071 + LFE * lfeGain
```

- **Boost center** off/on selects `centerGain = 0.7071 / 1.0`.
- **Drop LFE** on/off selects `lfeGain = 0 / 0.5`.
- Defaults are ITU / SMPTE, Boost center off, and Drop LFE on.
- No further operation is applied to either output.

The editor shows the preset name and its physical channel sequence separately.
Both arrow buttons wrap cyclically through all four presets.

## State precedence

Each plug-in instance serialises its parameters into project state. A new
instance starts with the last globally changed settings. Restoring an existing
instance from project state has priority and does not itself overwrite the
global defaults.

Global settings writes are deferred by a timer and occur outside
`processBlock`. The callback only loads cached atomic parameter values, obtains
buffer pointers, and performs the fixed per-sample sums.

## Automated verification

`DownmixTests` covers:

- the strict processor layout `5.1 input → stereo output` and rejection of
  other input/output sets;
- all six physical input impulses in all four presets;
- center, surround, and LFE coefficients in both option states;
- unmodified output above unity, proving there is no hidden trim, limiter, or
  normalisation;
- project-state round trip;
- global-settings disk round trip, new-instance defaults, and project-state
  precedence;
- zero heap allocations during a warmed-up `processBlock` call;
- editor construction and the four preset name/sequence contracts.

`DownmixBenchmark` records the Release processing cost for representative block
sizes, all non-default option paths, and channel orders. It is a diagnostic, not
a machine-dependent pass/fail threshold. The hot path uses one packed atomic
configuration snapshot per block; the default dropped-LFE path does not touch
the LFE sample buffer.

`DownmixVST3FactoryTests` dynamically loads the built VST® 3 plug-in and checks that it
exposes exactly one audio component with one six-channel input bus and one
two-channel output bus. CI also runs the extended Steinberg validator
and pluginval at strictness 10 with GUI tests on macOS, Windows, and Linux.
Each successful build publishes the VST3 bundle and validation logs.

## Manual host verification still required per release

- Load the built VST3 in REAPER on macOS and Windows.
- Confirm the default pin mapping presents six inputs and two outputs.
- Audition labelled six-channel material for each selectable physical order.
- Confirm project save/reload and last-used defaults with multiple instances.
- Exercise bypass, duplicate FX, undo/redo, realtime playback, and offline
  render at representative sample rates and buffer sizes.

These checks validate host integration only. They must not add automatic
channel-order detection or special REAPER/VLC remapping to the MVP.

## Out of scope

7.1, Atmos, HRTF/binaural rendering, Lt/Rt encoding, headroom compensation,
loudness normalisation, a limiter, and a user-editable matrix remain outside
this MVP.

## Distribution

Include [NOTICES.txt](docs/NOTICES.txt) with the plug-in. Link the matching tag archive and the [JUCE source](https://github.com/juce-framework/JUCE/archive/29396c22c93392d6738e021b83196283d6e4d850.tar.gz) alongside the downloads. Review the notices when upgrading JUCE. The compatibility logo belongs to Steinberg and follows its [usage guidelines](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST%2B3%2BLicensing/Usage%2Bguidelines.html).

VST is a registered trademark of Steinberg Media Technologies GmbH.
