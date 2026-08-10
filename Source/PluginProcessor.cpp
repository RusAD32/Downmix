#include "PluginProcessor.h"

#include "ChannelOrders.h"
#include "ParameterIds.h"
#include "PluginEditor.h"

#include <cmath>

namespace
{
juce::StringArray makeChannelOrderNames()
{
    juce::StringArray names;

    for (const auto& preset : downmix::channelOrderPresets)
        names.add (preset.name);

    return names;
}
}

DownmixAudioProcessor::DownmixAudioProcessor (bool useGlobalSettings)
    : DownmixAudioProcessor (useGlobalSettings
                                 ? &downmix::GlobalSettingsStore::instance()
                                 : nullptr)
{
}

DownmixAudioProcessor::DownmixAudioProcessor (
    downmix::GlobalSettingsStore& settingsStore)
    : DownmixAudioProcessor (&settingsStore)
{
}

DownmixAudioProcessor::DownmixAudioProcessor (
    downmix::GlobalSettingsStore* settingsStore)
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
                          .withInput ("5.1 Input",
                                      juce::AudioChannelSet::create5point1(), true)
                          .withOutput ("Stereo Output",
                                       juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "DownmixState", createParameterLayout (
          settingsStore != nullptr ? settingsStore->load()
                                   : downmix::PersistentValues {})),
      globalSettingsStore (settingsStore)
#else
    : parameters (*this, nullptr, "DownmixState", createParameterLayout (
          settingsStore != nullptr ? settingsStore->load()
                                   : downmix::PersistentValues {})),
      globalSettingsStore (settingsStore)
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

const juce::String DownmixAudioProcessor::getProgramName (int)
{
    return {};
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

    if (buffer.getNumChannels() < 6
        || channelOrderValue == nullptr
        || boostCenterValue == nullptr
        || dropLfeValue == nullptr)
    {
        buffer.clear();
        return;
    }

    const auto presetIndex = juce::jlimit (
        0,
        static_cast<int> (downmix::channelOrderPresets.size()) - 1,
        juce::roundToInt (channelOrderValue->load (std::memory_order_relaxed)));
    const auto channels = downmix::channelOrderPresets[
        static_cast<std::size_t> (presetIndex)].channels;
    const auto centerGain = boostCenterValue->load (std::memory_order_relaxed) >= 0.5f
                                ? downmix::boostedCenterGain
                                : downmix::reducedGain;
    const auto lfeGain = dropLfeValue->load (std::memory_order_relaxed) >= 0.5f
                             ? 0.0f
                             : downmix::includedLfeGain;

    const auto* leftInput = buffer.getReadPointer (static_cast<int> (channels.left));
    const auto* rightInput = buffer.getReadPointer (static_cast<int> (channels.right));
    const auto* centerInput = buffer.getReadPointer (static_cast<int> (channels.centre));
    const auto* lfeInput = buffer.getReadPointer (static_cast<int> (channels.lfe));
    const auto* leftSurroundInput = buffer.getReadPointer (
        static_cast<int> (channels.leftSurround));
    const auto* rightSurroundInput = buffer.getReadPointer (
        static_cast<int> (channels.rightSurround));
    auto* leftOutput = buffer.getWritePointer (0);
    auto* rightOutput = buffer.getWritePointer (1);

    for (auto sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        // All inputs are captured before either in-place output is written.
        // This keeps layouts with C/L/R in physical channels 0..2 correct.
        const auto left = leftInput[sample];
        const auto right = rightInput[sample];
        const auto center = centerInput[sample];
        const auto lfe = lfeInput[sample];
        const auto leftSurround = leftSurroundInput[sample];
        const auto rightSurround = rightSurroundInput[sample];

        leftOutput[sample] = left
                           + center * centerGain
                           + leftSurround * downmix::reducedGain
                           + lfe * lfeGain;
        rightOutput[sample] = right
                            + center * centerGain
                            + rightSurround * downmix::reducedGain
                            + lfe * lfeGain;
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

void DownmixAudioProcessor::parameterChanged (const juce::String&, float)
{
    if (globalSettingsStore != nullptr
        && ! restoringProjectState.load (std::memory_order_acquire))
        globalSettingsDirty.store (true, std::memory_order_release);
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
