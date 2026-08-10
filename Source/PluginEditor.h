#pragma once

#include <JuceHeader.h>

#include "PluginProcessor.h"

class DownmixAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit DownmixAudioProcessorEditor (DownmixAudioProcessor&);
    ~DownmixAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct OnWaveLookAndFeel;

    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void selectAdjacentPreset (int direction);

    DownmixAudioProcessor& audioProcessor;
    std::unique_ptr<OnWaveLookAndFeel> onWaveLookAndFeel;

    juce::Label titleLabel;
    juce::Label formatLabel;
    juce::Label selectorLabel;

    juce::TextButton previousButton { "<" };
    juce::TextButton nextButton { ">" };
    juce::ComboBox channelOrderBox;
    juce::ToggleButton boostCenterToggle { "Boost center" };
    juce::ToggleButton dropLfeToggle { "Drop LFE" };

    std::unique_ptr<ComboBoxAttachment> channelOrderAttachment;
    std::unique_ptr<ButtonAttachment> boostCenterAttachment;
    std::unique_ptr<ButtonAttachment> dropLfeAttachment;

    juce::Image onWaveLogo;
    juce::Rectangle<int> onWaveLogoBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DownmixAudioProcessorEditor)
};
