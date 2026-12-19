# Downmix

[Русский](README_RU.md) · English

> **AI disclosure** — AI tools were used during the development of Downmix.

Downmix by RusAD folds a 5.1 soundtrack into stereo so you can follow the dialogue on headphones or two speakers. Use it on a reference track while dubbing a scene, or to check a surround mix in stereo.

## Main features

- Choose from four channel orders and see which signal belongs on each input.
- Bring the center channel forward when the dialogue gets buried.
- Leave out the dedicated low-frequency effects channel (LFE) or blend it into both speakers.

## Download and install

<img src="docs/steinberg-compatible.png" width="90" alt="VST® Compatible">

Download the **VST® 3** archive for your system and the [license notices](docs/NOTICES.txt) from [Releases](https://github.com/RusAD32/Downmix/releases/latest).

Unpack the download, including any archive inside it. Copy the entire **Downmix.vst3** bundle into your VST3 folder.

| System | VST3 folder |
| --- | --- |
| Windows x64 | `C:\Program Files\Common Files\VST3` |
| macOS 11+ (Apple Silicon, Intel) | `~/Library/Audio/Plug-Ins/VST3` |
| Linux x64 | `~/.vst3` |

Restart your DAW or rescan its plug-ins. You need a host that can send six channels into the plug-in and receive two back.

## Quick start

1. Insert **Downmix** on the track carrying the 5.1 recording. In REAPER, set the track to six channels and check the plug-in pin connector. Route inputs 1–6 in order and send the stereo output to channels 1 and 2.
2. Play a scene with dialogue. Choose the **Channel order** that matches the six signals reaching the plug-in. Check the sequence even if a preset has your player's name.
3. Turn on **Boost center** to raise the center channel by 3 dB. Leave **Drop LFE** on to exclude the effects channel. Bass in the other five channels still comes through.
4. Check the loudest part of the scene. The channels add together and can exceed 0 dBFS. Lower the input gain if you need more headroom.

## Which channel order?

| Channel order | 1 | 2 | 3 | 4 | 5 | 6 |
| --- | --- | --- | --- | --- | --- | --- |
| ITU / SMPTE | L | R | C | LFE | Ls | Rs |
| REAPER / VLC | L | R | Ls | Rs | C | LFE |
| Film | L | C | R | Ls | Rs | LFE |
| DTS / MPEG-D | C | L | R | Ls | Rs | LFE |

**L/R** are the front left and right channels, **C** is center, and **Ls/Rs** are the surrounds. If dialogue disappears when you enable **Drop LFE**, check which input carries the center channel.

New instances remember your last settings. Reopening a project restores the settings saved with each instance.

## Help and technical details

Report problems through [GitHub Issues](https://github.com/RusAD32/Downmix/issues). Include your OS, DAW, plug-in version and channel routing.

See the [developer guide](docs/developer-guide.md) for the mixing formula, build instructions and tests.

## License

The original Downmix source code, including version 1.0.0, is available under the [MIT License](LICENSE). You can use, modify and distribute it commercially. Keep the copyright and license notice with copies or substantial portions of the code.

The complete plug-in, including [JUCE 8.0.12](https://github.com/juce-framework/JUCE/blob/8.0.12/LICENSE.md), is distributed under **GNU AGPLv3**. Each [release](https://github.com/RusAD32/Downmix/releases) links to the corresponding source. See [license texts and third-party notices](docs/NOTICES.txt) before redistributing a build.

VST is a registered trademark of Steinberg Media Technologies GmbH.
