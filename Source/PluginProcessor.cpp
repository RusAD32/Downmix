#include "PluginProcessor.h"

#include "ChannelOrders.h"
#include "ParameterIds.h"
#include "PluginEditor.h"

#include <cmath>
#include <utility>

namespace
{
constexpr auto channelOrderMask = std::uint8_t { 0x03 };
constexpr auto boostCenterMask = std::uint8_t { 0x04 };
constexpr auto dropLfeMask = std::uint8_t { 0x08 };
static_assert (std::atomic<std::uint8_t>::is_always_lock_free);

juce::StringArray makeChannelOrderNames()
{
    juce::StringArray names;

    for (const auto& preset : downmix::channelOrderPresets)
        names.add (preset.name);

    return names;
}

std::uint8_t makeProcessingConfig (float channelOrder,
                                   float boostCenter,
                                   float dropLfe) noexcept
{
    const auto maximumIndex = static_cast<int> (
        downmix::channelOrderPresets.size()) - 1;
    const auto preset = static_cast<std::uint8_t> (juce::jlimit (
        0, maximumIndex, juce::roundToInt (channelOrder)));

    return static_cast<std::uint8_t> (
        preset
        | (boostCenter >= 0.5f ? boostCenterMask : 0)
        | (dropLfe >= 0.5f ? dropLfeMask : 0));
}

template <bool boostCenter, bool includeLfe>
void processMatrix (juce::AudioBuffer<float>& buffer,
                    downmix::ChannelOrderPreset::ChannelIndices channels) noexcept
{
    constexpr auto centerGain = boostCenter
                                  ? downmix::boostedCenterGain
                                  : downmix::reducedGain;
    const auto* leftInput = buffer.getReadPointer (static_cast<int> (channels.left));
    const auto* rightInput = buffer.getReadPointer (static_cast<int> (channels.right));
    const auto* centerInput = buffer.getReadPointer (static_cast<int> (channels.centre));
    const auto* leftSurroundInput = buffer.getReadPointer (
        static_cast<int> (channels.leftSurround));
    const auto* rightSurroundInput = buffer.getReadPointer (
        static_cast<int> (channels.rightSurround));
    const auto* lfeInput = [&]() noexcept
    {
        if constexpr (includeLfe)
            return buffer.getReadPointer (static_cast<int> (channels.lfe));
        else
            return static_cast<const float*> (nullptr);
    }();
    auto* leftOutput = buffer.getWritePointer (0);
    auto* rightOutput = buffer.getWritePointer (1);

    for (auto sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        // Capture both physical outputs before either in-place channel is
        // overwritten. This is required by layouts with C/L/R in slots 0..2.
        const auto left = leftInput[sample];
        const auto right = rightInput[sample];
        const auto center = centerInput[sample];
        const auto leftSurround = leftSurroundInput[sample];
        const auto rightSurround = rightSurroundInput[sample];

        auto leftSum = left
                     + center * centerGain
                     + leftSurround * downmix::reducedGain;
        auto rightSum = right
                      + center * centerGain
                      + rightSurround * downmix::reducedGain;

        if constexpr (includeLfe)
        {
            const auto lfe = lfeInput[sample] * downmix::includedLfeGain;
            leftSum += lfe;
            rightSum += lfe;
        }

        leftOutput[sample] = leftSum;
        rightOutput[sample] = rightSum;
    }
}
}

DownmixAudioProcessor::DownmixAudioProcessor (bool useGlobalSettings)
    : DownmixAudioProcessor (useGlobalSettings
                                 ? downmix::GlobalSettingsStore::sharedInstance()
                                 : std::shared_ptr<downmix::GlobalSettingsStore> {})
{
}

DownmixAudioProcessor::DownmixAudioProcessor (
    downmix::GlobalSettingsStore& settingsStore)
    : DownmixAudioProcessor (std::shared_ptr<downmix::GlobalSettingsStore> (
          &settingsStore, [] (downmix::GlobalSettingsStore*) {}))
{
}

DownmixAudioProcessor::DownmixAudioProcessor (
    std::shared_ptr<downmix::GlobalSettingsStore> settingsStore)
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
                          .withInput ("5.1 Input",
                                      juce::AudioChannelSet::create5point1(), true)
                          .withOutput ("Stereo Output",
                                       juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "DownmixState", createParameterLayout (
          settingsStore != nullptr ? settingsStore->load()
                                   : downmix::PersistentValues {})),
      globalSettingsStore (std::move (settingsStore))
#else
    : parameters (*this, nullptr, "DownmixState", createParameterLayout (
          settingsStore != nullptr ? settingsStore->load()
                                   : downmix::PersistentValues {})),
      globalSettingsStore (std::move (settingsStore))
#endif
{
    channelOrderValue = parameters.getRawParameterValue (
        downmix::ParameterIds::channelOrder);
    boostCenterValue = parameters.getRawParameterValue (
        downmix::ParameterIds::boostCenter);
    dropLfeValue = parameters.getRawParameterValue (
        downmix::ParameterIds::dropLfe);

    jassert (channelOrderValue != nullptr);
    jassert (boostCenterValue != nullptr);
    jassert (dropLfeValue != nullptr);

    processingConfig.store (
        makeProcessingConfig (
            channelOrderValue != nullptr ? channelOrderValue->load() : 0.0f,
            boostCenterValue != nullptr ? boostCenterValue->load() : 0.0f,
            dropLfeValue != nullptr ? dropLfeValue->load() : 1.0f),
        std::memory_order_relaxed);

    for (const auto* parameterId : { downmix::ParameterIds::channelOrder,
                                     downmix::ParameterIds::boostCenter,
                                     downmix::ParameterIds::dropLfe })
        parameters.addParameterListener (parameterId, this);

    if (globalSettingsStore != nullptr)
        startTimer (250);
}

DownmixAudioProcessor::~DownmixAudioProcessor()
{
    stopTimer();

    for (const auto* parameterId : { downmix::ParameterIds::channelOrder,
                                     downmix::ParameterIds::boostCenter,
                                     downmix::ParameterIds::dropLfe })
        parameters.removeParameterListener (parameterId, this);

    if (globalSettingsStore != nullptr && globalSettingsDirty.exchange (false))
        persistCurrentValues();
}

const juce::String DownmixAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool DownmixAudioProcessor::acceptsMidi() const
{
    return false;
}

bool DownmixAudioProcessor::producesMidi() const
{
    return false;
}

bool DownmixAudioProcessor::isMidiEffect() const
{
    return false;
}

double DownmixAudioProcessor::getTailLengthSeconds() const
{
    // JUCE's VST3 wrapper translates this to Steinberg::Vst::kNoTail.
    // The fixed matrix has no delayed output after its input stops.
    return 0.0;
}

int DownmixAudioProcessor::getNumPrograms()
{
    return 1;
}

int DownmixAudioProcessor::getCurrentProgram()
{
    return 0;
}

void DownmixAudioProcessor::setCurrentProgram (int)
{
}

const juce::String DownmixAudioProcessor::getProgramName (int index)
{
    return index == 0 ? juce::String ("Default") : juce::String();
}

void DownmixAudioProcessor::changeProgramName (int, const juce::String&)
{
}

void DownmixAudioProcessor::prepareToPlay (double, int)
{
}

void DownmixAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool DownmixAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.inputBuses.size() != 1 || layouts.outputBuses.size() != 1)
        return false;

    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::create5point1()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}
#endif

void DownmixAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 6)
    {
        buffer.clear();
        return;
    }

    const auto config = processingConfig.load (std::memory_order_relaxed);
    const auto presetIndex = static_cast<std::size_t> (config & channelOrderMask);
    const auto channels = downmix::channelOrderPresets[
        presetIndex].channels;
    const auto boostCenter = (config & boostCenterMask) != 0;
    const auto includeLfe = (config & dropLfeMask) == 0;

    if (boostCenter)
    {
        if (includeLfe)
            processMatrix<true, true> (buffer, channels);
        else
            processMatrix<true, false> (buffer, channels);
    }
    else if (includeLfe)
    {
        processMatrix<false, true> (buffer, channels);
    }
    else
    {
        processMatrix<false, false> (buffer, channels);
    }
}

bool DownmixAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* DownmixAudioProcessor::createEditor()
{
    return new DownmixAudioProcessorEditor (*this);
}

void DownmixAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DownmixAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType()))
        return;

    restoringProjectState.store (true, std::memory_order_release);
    parameters.replaceState (juce::ValueTree::fromXml (*xml));
    restoringProjectState.store (false, std::memory_order_release);
}

juce::AudioProcessorValueTreeState::ParameterLayout
DownmixAudioProcessor::createParameterLayout (downmix::PersistentValues defaults)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto maximumIndex = static_cast<int> (downmix::channelOrderPresets.size()) - 1;
    defaults.channelOrderIndex = juce::jlimit (0, maximumIndex,
                                               defaults.channelOrderIndex);

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { downmix::ParameterIds::channelOrder, 1 },
        "Channel order",
        makeChannelOrderNames(),
        defaults.channelOrderIndex));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { downmix::ParameterIds::boostCenter, 1 },
        "Boost center",
        defaults.boostCenter));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { downmix::ParameterIds::dropLfe, 1 },
        "Drop LFE",
        defaults.dropLfe));

    return layout;
}

void DownmixAudioProcessor::parameterChanged (const juce::String& parameterId,
                                               float newValue)
{
    updateProcessingConfig (parameterId, newValue);

    if (globalSettingsStore != nullptr
        && ! restoringProjectState.load (std::memory_order_acquire))
        globalSettingsDirty.store (true, std::memory_order_release);
}

void DownmixAudioProcessor::updateProcessingConfig (
    const juce::String& parameterId, float newValue) noexcept
{
    auto mask = std::uint8_t { 0 };
    auto bits = std::uint8_t { 0 };

    if (parameterId == downmix::ParameterIds::channelOrder)
    {
        mask = channelOrderMask;
        bits = static_cast<std::uint8_t> (juce::jlimit (
            0,
            static_cast<int> (downmix::channelOrderPresets.size()) - 1,
            juce::roundToInt (newValue)));
    }
    else if (parameterId == downmix::ParameterIds::boostCenter)
    {
        mask = boostCenterMask;
        bits = newValue >= 0.5f ? boostCenterMask : 0;
    }
    else if (parameterId == downmix::ParameterIds::dropLfe)
    {
        mask = dropLfeMask;
        bits = newValue >= 0.5f ? dropLfeMask : 0;
    }
    else
    {
        return;
    }

    auto current = processingConfig.load (std::memory_order_relaxed);
    auto updated = static_cast<std::uint8_t> ((current & ~mask) | bits);

    while (! processingConfig.compare_exchange_weak (
        current, updated, std::memory_order_relaxed, std::memory_order_relaxed))
        updated = static_cast<std::uint8_t> ((current & ~mask) | bits);
}

void DownmixAudioProcessor::timerCallback()
{
    if (globalSettingsDirty.exchange (false, std::memory_order_acq_rel))
        persistCurrentValues();
}

void DownmixAudioProcessor::persistCurrentValues()
{
    if (globalSettingsStore == nullptr
        || channelOrderValue == nullptr
        || boostCenterValue == nullptr
        || dropLfeValue == nullptr)
        return;

    globalSettingsStore->store (
        { juce::roundToInt (channelOrderValue->load()),
          boostCenterValue->load() >= 0.5f,
          dropLfeValue->load() >= 0.5f });
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DownmixAudioProcessor();
}
