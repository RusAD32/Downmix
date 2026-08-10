#pragma once

#include <array>
#include <cstddef>

namespace downmix
{
struct ChannelOrderPreset
{
    const char* name;
    const char* displayedOrder;

    struct ChannelIndices
    {
        std::size_t left;
        std::size_t right;
        std::size_t centre;
        std::size_t lfe;
        std::size_t leftSurround;
        std::size_t rightSurround;
    } channels;
};

// Names, displayed sequences, and DSP indices live in one table so they cannot
// silently drift apart. Indices refer to the six physical input channels.
inline constexpr std::array<ChannelOrderPreset, 4> channelOrderPresets
{{
    { "ITU / SMPTE",  "L   R   C   LFE   Ls   Rs", { 0, 1, 2, 3, 4, 5 } },
    { "REAPER / VLC", "L   R   Ls   Rs   C   LFE", { 0, 1, 4, 5, 2, 3 } },
    { "Film",         "L   C   R   Ls   Rs   LFE", { 0, 2, 1, 5, 3, 4 } },
    { "DTS / MPEG-D", "C   L   R   Ls   Rs   LFE", { 1, 2, 0, 5, 3, 4 } }
}};

inline constexpr auto defaultChannelOrderIndex = std::size_t { 0 };

inline constexpr auto reducedGain = 0.7071f;
inline constexpr auto boostedCenterGain = 1.0f;
inline constexpr auto includedLfeGain = 0.5f;
}
