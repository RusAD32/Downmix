#include "PluginEditor.h"

#include "BinaryData.h"
#include "ChannelOrders.h"
#include "ParameterIds.h"

#include <array>

namespace
{
const auto backgroundColour = juce::Colour::fromRGB (27, 15, 45);
const auto backgroundSoftColour = juce::Colour::fromRGB (36, 16, 58);
const auto primaryColour = juce::Colour::fromRGB (138, 43, 226);
const auto primarySoftColour = juce::Colour::fromRGB (168, 90, 255);
const auto textColour = juce::Colours::white;
const auto secondaryTextColour = juce::Colour::fromRGB (215, 199, 233);
const auto mutedTextColour = juce::Colour::fromRGB (184, 166, 204);
const auto borderColour = juce::Colours::white.withAlpha (0.10f);
const auto cardColour = juce::Colours::white.withAlpha (0.045f);

juce::String makePresetMenuText (const downmix::ChannelOrderPreset& preset)
{
    return juce::String (preset.name) + "\n" + preset.displayedOrder;
}

void drawRusADLogo (juce::Graphics& graphics,
                    const juce::Drawable* RusADLogo,
                    juce::Rectangle<float> bounds)
{
    if (RusADLogo != nullptr)
    {
        graphics.saveState();
        graphics.setOpacity (1.0f);
        RusADLogo->drawWithin (graphics, bounds,
                              juce::RectanglePlacement::centred,
                              1.0f);
        graphics.restoreState();
    }
}
}

struct DownmixAudioProcessorEditor::RusADLookAndFeel final : juce::LookAndFeel_V4
{
    RusADLookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, backgroundSoftColour);
        setColour (juce::PopupMenu::textColourId, textColour);
        setColour (juce::PopupMenu::highlightedBackgroundColourId,
                   primaryColour.withAlpha (0.36f));
        setColour (juce::PopupMenu::highlightedTextColourId, textColour);
        setColour (juce::Label::textColourId, secondaryTextColour);
    }

    juce::Font getPopupMenuFont() override
    {
        return juce::Font (juce::FontOptions { 13.0f });
    }

    void drawPopupMenuItem (juce::Graphics& graphics,
                            const juce::Rectangle<int>& area,
                            bool isSeparator,
                            bool isActive,
                            bool isHighlighted,
                            bool isTicked,
                            bool hasSubMenu,
                            const juce::String& itemText,
                            const juce::String& shortcutKeyText,
                            const juce::Drawable* icon,
                            const juce::Colour* textColourToUse) override
    {
        if (isSeparator || hasSubMenu || icon != nullptr
            || shortcutKeyText.isNotEmpty())
        {
            juce::LookAndFeel_V4::drawPopupMenuItem (
                graphics, area, isSeparator, isActive, isHighlighted, isTicked,
                hasSubMenu, itemText, shortcutKeyText, icon, textColourToUse);
            return;
        }

        auto bounds = area.reduced (1);

        if (isHighlighted && isActive)
        {
            graphics.setColour (findColour (
                juce::PopupMenu::highlightedBackgroundColourId));
            graphics.fillRect (bounds);
        }

        auto textArea = bounds.reduced (12, 4);

        if (isTicked)
        {
            graphics.setColour (primarySoftColour);
            graphics.fillEllipse (textArea.removeFromLeft (8).toFloat()
                                      .withSizeKeepingCentre (5.0f, 5.0f));
            textArea.removeFromLeft (6);
        }

        const auto title = itemText.upToFirstOccurrenceOf ("\n", false, false);
        const auto preview = itemText.fromFirstOccurrenceOf ("\n", false, false);
        const auto baseColour = isHighlighted && isActive
                                    ? findColour (
                                          juce::PopupMenu::highlightedTextColourId)
                                    : (textColourToUse != nullptr
                                           ? *textColourToUse
                                           : findColour (
                                                 juce::PopupMenu::textColourId));
        auto titleArea = textArea.removeFromTop (20);
        graphics.setColour (baseColour.withMultipliedAlpha (isActive ? 1.0f : 0.5f));
        graphics.setFont (juce::FontOptions { 12.5f, juce::Font::bold });
        graphics.drawFittedText (title, titleArea,
                                 juce::Justification::centredLeft, 1);
        graphics.setColour (mutedTextColour.withMultipliedAlpha (
            isActive ? 1.0f : 0.5f));
        graphics.setFont (juce::FontOptions { 9.5f });
        graphics.drawFittedText (preview, textArea,
                                 juce::Justification::centredLeft, 1);
    }

    void drawPopupMenuBackground (juce::Graphics& graphics,
                                  int width,
                                  int height) override
    {
        graphics.fillAll (backgroundSoftColour);
        graphics.setColour (borderColour);
        graphics.drawRect (juce::Rectangle<int> (0, 0, width, height), 1);
    }

    void drawComboBox (juce::Graphics& graphics,
                       int width,
                       int height,
                       bool,
                       int,
                       int,
                       int,
                       int,
                       juce::ComboBox&) override
    {
        const auto bounds = juce::Rectangle<float> (
            0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height))
                                .reduced (0.5f);
        graphics.setColour (juce::Colours::white.withAlpha (0.055f));
        graphics.fillRoundedRectangle (bounds, 7.0f);
        graphics.setColour (borderColour);
        graphics.drawRoundedRectangle (bounds, 7.0f, 1.0f);

        juce::Path arrow;
        const auto centreY = bounds.getCentreY();
        arrow.startNewSubPath (bounds.getRight() - 19.0f, centreY - 2.0f);
        arrow.lineTo (bounds.getRight() - 14.0f, centreY + 3.0f);
        arrow.lineTo (bounds.getRight() - 9.0f, centreY - 2.0f);
        graphics.setColour (secondaryTextColour);
        graphics.strokePath (arrow, juce::PathStrokeType (1.5f));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (box.getLocalBounds().reduced (10, 3).withTrimmedRight (20));
        label.setColour (juce::Label::textColourId, textColour);
        label.setJustificationType (juce::Justification::centred);
    }

    void drawLabel (juce::Graphics& graphics, juce::Label& label) override
    {
        if (dynamic_cast<juce::ComboBox*> (label.getParentComponent()) == nullptr)
        {
            juce::LookAndFeel_V4::drawLabel (graphics, label);
            return;
        }

        const auto title = label.getText().upToFirstOccurrenceOf ("\n", false, false);
        const auto preview = label.getText().fromFirstOccurrenceOf ("\n", false, false);
        auto textArea = label.getLocalBounds();
        auto titleArea = textArea.removeFromTop (24);
        graphics.setColour (textColour);
        graphics.setFont (juce::FontOptions { 13.0f, juce::Font::bold });
        graphics.drawFittedText (title, titleArea,
                                 juce::Justification::centred, 1);
        graphics.setColour (mutedTextColour);
        graphics.setFont (juce::FontOptions { 9.5f });
        graphics.drawFittedText (preview, textArea,
                                 juce::Justification::centredTop, 1);
    }

    void drawButtonBackground (juce::Graphics& graphics,
                               juce::Button& button,
                               const juce::Colour&,
                               bool isMouseOverButton,
                               bool isButtonDown) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
        auto fill = juce::Colours::white.withAlpha (0.035f);

        if (isButtonDown)
            fill = primaryColour.withAlpha (0.55f);
        else if (isMouseOverButton)
            fill = primaryColour.withAlpha (0.22f);

        graphics.setColour (fill);
        graphics.fillRoundedRectangle (bounds, 7.0f);
        graphics.setColour (isMouseOverButton ? primarySoftColour.withAlpha (0.70f)
                                              : borderColour);
        graphics.drawRoundedRectangle (bounds, 7.0f, 1.0f);
    }

    void drawButtonText (juce::Graphics& graphics,
                         juce::TextButton& button,
                         bool,
                         bool) override
    {
        graphics.setColour (textColour);
        graphics.setFont (juce::FontOptions { 22.0f, juce::Font::bold });
        graphics.drawFittedText (button.getButtonText(),
                                 button.getLocalBounds().reduced (3),
                                 juce::Justification::centred, 1);
    }

    void drawToggleButton (juce::Graphics& graphics,
                           juce::ToggleButton& button,
                           bool isMouseOverButton,
                           bool) override
    {
        const auto visuallyOn = button.getToggleState();
        const auto checkboxSize = 13.0f;
        const auto spacing = 8.0f;
        const auto font = juce::Font (juce::FontOptions {
            12.0f, juce::Font::bold });
        const auto textWidth = juce::GlyphArrangement::getStringWidth (
            font, button.getButtonText());
        const auto contentWidth = checkboxSize + spacing + textWidth;
        auto content = juce::Rectangle<float> (
            0.0f, 0.0f, contentWidth, static_cast<float> (button.getHeight()))
                           .withCentre (button.getLocalBounds().toFloat().getCentre());
        const auto indicatorArea = content.removeFromLeft (checkboxSize)
                                          .withSizeKeepingCentre (checkboxSize,
                                                                  checkboxSize);
        content.removeFromLeft (spacing);

        if (visuallyOn)
        {
            graphics.setColour (primarySoftColour);
            graphics.fillRoundedRectangle (indicatorArea, 2.5f);

            juce::Path tick;
            tick.startNewSubPath (indicatorArea.getX() + 3.0f,
                                  indicatorArea.getCentreY());
            tick.lineTo (indicatorArea.getX() + 5.4f,
                         indicatorArea.getBottom() - 3.2f);
            tick.lineTo (indicatorArea.getRight() - 2.6f,
                         indicatorArea.getY() + 3.1f);
            graphics.setColour (backgroundColour);
            graphics.strokePath (tick, juce::PathStrokeType (
                1.7f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        }
        else
        {
            graphics.setColour ((isMouseOverButton ? secondaryTextColour
                                                    : mutedTextColour)
                                    .withAlpha (0.72f));
            graphics.drawRoundedRectangle (indicatorArea.reduced (0.65f),
                                            2.5f,
                                            1.3f);
        }

        graphics.setColour (isMouseOverButton ? textColour : secondaryTextColour);
        graphics.setFont (font);
        graphics.drawFittedText (button.getButtonText(),
                                 content.toNearestInt(),
                                 juce::Justification::centredLeft, 1);
    }
};

DownmixAudioProcessorEditor::DownmixAudioProcessorEditor (DownmixAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      rusadLookAndFeel (std::make_unique<RusADLookAndFeel>())
{
    setLookAndFeel (rusadLookAndFeel.get());
    setOpaque (true);
    RusADLogo = juce::Drawable::createFromImageData (
        BinaryData::RusADLogo_svg,
        BinaryData::RusADLogo_svgSize);
    jassert (RusADLogo != nullptr);

    titleLabel.setText ("DOWNMIX", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions { 24.0f, juce::Font::bold });
    titleLabel.setColour (juce::Label::textColourId, textColour);
    titleLabel.setJustificationType (juce::Justification::centredLeft);

    // Same 24-unit icon as the Downmix entry on rusad.org.
    const auto routes = juce::Drawable::parseSVGPath (
        "M2 3h4l7 6h9M2 9h20M2 15h20M2 21h4l7-6h9");
    juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)
        .createStrokedPath (downmixMark, routes);

    formatLabel.setText ("5.1  >  2.0", juce::dontSendNotification);
    formatLabel.setFont (juce::FontOptions { 13.0f, juce::Font::bold });
    formatLabel.setColour (juce::Label::textColourId, secondaryTextColour);
    formatLabel.setJustificationType (juce::Justification::centred);
    formatLabel.setColour (juce::Label::backgroundColourId, cardColour);
    formatLabel.setColour (juce::Label::outlineColourId, borderColour);

    selectorLabel.setText ("INPUT CHANNEL ORDER", juce::dontSendNotification);
    selectorLabel.setFont (juce::FontOptions { 11.0f, juce::Font::bold });
    selectorLabel.setColour (juce::Label::textColourId, mutedTextColour);
    selectorLabel.setJustificationType (juce::Justification::centred);

    for (const auto& preset : downmix::channelOrderPresets)
        channelOrderBox.addItem (makePresetMenuText (preset),
                                 channelOrderBox.getNumItems() + 1);

    previousButton.onClick = [this] { selectAdjacentPreset (-1); };
    nextButton.onClick = [this] { selectAdjacentPreset (1); };

    const std::array<juce::Component*, 8> components
    {{
        &titleLabel, &formatLabel, &selectorLabel,
        &previousButton, &channelOrderBox, &nextButton,
        &boostCenterToggle, &dropLfeToggle
    }};

    for (auto* component : components)
        addAndMakeVisible (*component);

    auto& state = audioProcessor.getParameters();
    channelOrderAttachment = std::make_unique<ComboBoxAttachment> (
        state, downmix::ParameterIds::channelOrder, channelOrderBox);
    boostCenterAttachment = std::make_unique<ButtonAttachment> (
        state, downmix::ParameterIds::boostCenter, boostCenterToggle);
    dropLfeAttachment = std::make_unique<ButtonAttachment> (
        state, downmix::ParameterIds::dropLfe, dropLfeToggle);

    setResizable (false, false);
    setSize (480, 230);
}

DownmixAudioProcessorEditor::~DownmixAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void DownmixAudioProcessorEditor::paint (juce::Graphics& graphics)
{
    juce::ColourGradient gradient (backgroundSoftColour,
                                    0.0f, 0.0f,
                                    backgroundColour,
                                    0.0f, static_cast<float> (getHeight()),
                                    false);
    graphics.setGradientFill (gradient);
    graphics.fillAll();

    const auto panel = getLocalBounds().reduced (14).toFloat();
    graphics.setColour (juce::Colours::black.withAlpha (0.16f));
    graphics.fillRoundedRectangle (panel, 10.0f);
    graphics.setColour (borderColour);
    graphics.drawRoundedRectangle (panel.reduced (0.5f), 10.0f, 1.0f);
    drawRusADLogo (graphics, RusADLogo.get(), RusADLogoBounds.toFloat());

    graphics.setColour (primarySoftColour);
    graphics.fillPath (downmixMark, juce::AffineTransform::scale (1.25f)
                                         .translated (downmixMarkPosition));
}

void DownmixAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (28, 22);

    auto header = area.removeFromTop (42);
    RusADLogoBounds = header.removeFromLeft (32);
    header.removeFromLeft (8);
    titleLabel.setBounds (header.removeFromLeft (192));
    formatLabel.setBounds (header.removeFromRight (108).reduced (0, 5));

    const auto titleWidth = juce::GlyphArrangement::getStringWidth (
        titleLabel.getFont(), titleLabel.getText());
    const auto markX = titleLabel.getX() + titleLabel.getBorderSize().getLeft()
                       + juce::roundToInt (titleWidth) + 10;
    downmixMarkPosition = juce::Point<int> (markX, titleLabel.getBounds().getCentreY() - 15).toFloat();

    area.removeFromTop (8);
    selectorLabel.setBounds (area.removeFromTop (18));

    auto selector = area.removeFromTop (50);
    previousButton.setBounds (selector.removeFromLeft (44).reduced (2));
    nextButton.setBounds (selector.removeFromRight (44).reduced (2));
    channelOrderBox.setBounds (selector.reduced (6, 2));

    area.removeFromTop (22);
    auto toggles = area.removeFromTop (34).withSizeKeepingCentre (300, 34);
    const auto gap = 24;
    const auto toggleWidth = (toggles.getWidth() - gap) / 2;
    boostCenterToggle.setBounds (toggles.removeFromLeft (toggleWidth));
    toggles.removeFromLeft (gap);
    dropLfeToggle.setBounds (toggles);

}

void DownmixAudioProcessorEditor::selectAdjacentPreset (int direction)
{
    const auto count = channelOrderBox.getNumItems();

    if (count <= 0)
        return;

    auto index = channelOrderBox.getSelectedItemIndex();

    if (index < 0)
        index = 0;

    index = (index + direction + count) % count;
    channelOrderBox.setSelectedItemIndex (index, juce::sendNotificationSync);
}
