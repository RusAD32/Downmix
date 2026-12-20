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
    struct RusADLookAndFeel;

    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void selectAdjacentPreset (int direction);

    DownmixAudioProcessor& audioProcessor;
    std::unique_ptr<RusADLookAndFeel> rusadLookAndFeel;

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

    std::unique_ptr<juce::Drawable> RusADLogo;
    juce::Rectangle<int> RusADLogoBounds;
    juce::Path downmixMark;
    juce::Point<float> downmixMarkPosition;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DownmixAudioProcessorEditor)
};
