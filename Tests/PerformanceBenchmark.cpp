#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string_view>
#include <vector>

#include "ParameterIds.h"
#include "PluginProcessor.h"

namespace
{
constexpr auto sampleRate = 48000.0;
constexpr auto ringBlocks = 64;
constexpr auto warmupBlocks = 256;
constexpr auto measurementRounds = 7;
constexpr auto minimumRoundSeconds = 0.08;

struct Scenario
{
    std::string_view name;
    int blockSize;
    int channelOrder;
    bool boostCenter;
    bool dropLfe;
};

void setParameter (DownmixAudioProcessor& processor,
                   const char* id,
                   float rawValue)
{
    if (auto* parameter = processor.getParameters().getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (rawValue));
}

void fillInput (juce::AudioBuffer<float>& buffer, int blockOffset)
{
    for (auto channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        for (auto sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto absoluteSample = blockOffset * buffer.getNumSamples() + sample;
            const auto phase = juce::MathConstants<double>::twoPi
                             * (173.0 + 37.0 * static_cast<double> (channel))
                             * static_cast<double> (absoluteSample)
                             / sampleRate;
            buffer.setSample (channel, sample,
                              0.1f * static_cast<float> (std::sin (phase)));
        }
    }
}

void runScenario (const Scenario& scenario)
{
    DownmixAudioProcessor processor (false);
    processor.prepareToPlay (sampleRate, scenario.blockSize);
    setParameter (processor, downmix::ParameterIds::channelOrder,
                  static_cast<float> (scenario.channelOrder));
    setParameter (processor, downmix::ParameterIds::boostCenter,
                  scenario.boostCenter ? 1.0f : 0.0f);
    setParameter (processor, downmix::ParameterIds::dropLfe,
                  scenario.dropLfe ? 1.0f : 0.0f);

    std::vector<juce::AudioBuffer<float>> sourceBuffers;
    std::vector<juce::AudioBuffer<float>> workBuffers;
    sourceBuffers.reserve (ringBlocks);
    workBuffers.reserve (ringBlocks);

    for (auto block = 0; block < ringBlocks; ++block)
    {
        sourceBuffers.emplace_back (6, scenario.blockSize);
        fillInput (sourceBuffers.back(), block);
        workBuffers.emplace_back (6, scenario.blockSize);
        workBuffers.back().makeCopyOf (sourceBuffers.back());
    }

    juce::MidiBuffer midi;

    for (auto block = 0; block < warmupBlocks; ++block)
    {
        const auto index = static_cast<std::size_t> (block % ringBlocks);
        workBuffers[index].makeCopyOf (sourceBuffers[index]);
        processor.processBlock (workBuffers[index], midi);
    }

    std::array<double, measurementRounds> rounds {};
    double checksum = 0.0;

    for (auto round = 0; round < measurementRounds; ++round)
    {
        std::chrono::steady_clock::duration elapsed {};
        std::uint64_t processedFrames = 0;

        do
        {
            for (auto block = 0; block < ringBlocks; ++block)
                workBuffers[static_cast<std::size_t> (block)].makeCopyOf (
                    sourceBuffers[static_cast<std::size_t> (block)]);

            const auto started = std::chrono::steady_clock::now();

            for (auto block = 0; block < ringBlocks; ++block)
            {
                auto& buffer = workBuffers[static_cast<std::size_t> (block)];
                processor.processBlock (buffer, midi);
                checksum += buffer.getSample (0, scenario.blockSize - 1);
            }

            elapsed += std::chrono::steady_clock::now() - started;
            processedFrames += static_cast<std::uint64_t> (ringBlocks)
                             * static_cast<std::uint64_t> (scenario.blockSize);
        }
        while (std::chrono::duration<double> (elapsed).count()
                   < minimumRoundSeconds);

        rounds[static_cast<std::size_t> (round)] =
            std::chrono::duration<double> (elapsed).count() * 1.0e9
                / static_cast<double> (processedFrames);
    }

    std::sort (rounds.begin(), rounds.end());
    const auto nanosecondsPerFrame = rounds[measurementRounds / 2];
    const auto realtimeFactor = 1.0e9 / (nanosecondsPerFrame * sampleRate);
    const auto spreadPercent = 100.0 * (rounds.back() - rounds.front())
                             / nanosecondsPerFrame;

    std::cout << scenario.name
              << '\t' << scenario.blockSize << " samples"
              << '\t' << std::fixed << std::setprecision (2)
              << realtimeFactor << "x realtime"
              << '\t' << nanosecondsPerFrame << " ns/frame"
              << '\t' << spreadPercent << "% spread"
              << '\t' << "checksum=" << checksum << '\n';
}
} // namespace

int main()
{
    const std::array scenarios
    {
        Scenario { "default-itu", 32, 0, false, true },
        Scenario { "default-itu", 128, 0, false, true },
        Scenario { "default-itu", 512, 0, false, true },
        Scenario { "include-lfe", 512, 0, false, false },
        Scenario { "boost-centre", 512, 0, true, true },
        Scenario { "film", 512, 2, false, true },
        Scenario { "dts-include-lfe", 512, 3, true, false }
    };

    for (const auto& scenario : scenarios)
        runScenario (scenario);

    return 0;
}
