#pragma once

#include <JuceHeader.h>

#include <cstdint>
#include <memory>

#include "GlobalSettings.h"

class DownmixAudioProcessor final : public juce::AudioProcessor,
                                    private juce::AudioProcessorValueTreeState::Listener,
                                    private juce::Timer
{
public:
    explicit DownmixAudioProcessor (bool useGlobalSettings = true);
    explicit DownmixAudioProcessor (downmix::GlobalSettingsStore& settingsStore);
    ~DownmixAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }
    const juce::AudioProcessorValueTreeState& getParameters() const noexcept
    {
        return parameters;
    }

private:
    explicit DownmixAudioProcessor (
        std::shared_ptr<downmix::GlobalSettingsStore> settingsStore);

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout (
        downmix::PersistentValues defaults);

    void parameterChanged (const juce::String& parameterId, float newValue) override;
    void timerCallback() override;
    void persistCurrentValues();
    void updateProcessingConfig (const juce::String& parameterId, float newValue) noexcept;

    juce::AudioProcessorValueTreeState parameters;
    const std::shared_ptr<downmix::GlobalSettingsStore> globalSettingsStore;
    std::atomic<float>* channelOrderValue = nullptr;
    std::atomic<float>* boostCenterValue = nullptr;
    std::atomic<float>* dropLfeValue = nullptr;
    std::atomic<std::uint8_t> processingConfig { 0 };
    std::atomic<bool> restoringProjectState { false };
    std::atomic<bool> globalSettingsDirty { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DownmixAudioProcessor)
};
