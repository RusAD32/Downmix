#include <atomic>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>

#include "ChannelOrders.h"
#include "GlobalSettings.h"
#include "ParameterIds.h"
#include "PluginProcessor.h"

namespace allocationTracking
{
std::atomic<bool> enabled { false };
std::atomic<int> count { 0 };
}

void* operator new (std::size_t size)
{
    if (auto* memory = std::malloc (size))
    {
        if (allocationTracking::enabled.load (std::memory_order_relaxed))
            allocationTracking::count.fetch_add (1, std::memory_order_relaxed);

        return memory;
    }

    throw std::bad_alloc {};
}

void* operator new[] (std::size_t size)
{
    return ::operator new (size);
}

void operator delete (void* memory) noexcept
{
    std::free (memory);
}

void operator delete[] (void* memory) noexcept
{
    ::operator delete (memory);
}

void operator delete (void* memory, std::size_t) noexcept
{
    ::operator delete (memory);
}

void operator delete[] (void* memory, std::size_t) noexcept
{
    ::operator delete (memory);
}

namespace
{
constexpr auto tolerance = 1.0e-6f;
int failures = 0;

void expect (bool condition, const char* message)
{
    if (! condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

void expectNear (float actual, float expected, const char* message)
{
    expect (std::abs (actual - expected) <= tolerance, message);
}

void setParameter (DownmixAudioProcessor& processor,
                   const char* parameterId,
                   float rawValue)
{
    auto* parameter = processor.getParameters().getParameter (parameterId);
    expect (parameter != nullptr, parameterId);

    if (parameter != nullptr)
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (rawValue));
}

void runImpulse (DownmixAudioProcessor& processor,
                 int physicalInput,
                 float& left,
                 float& right)
{
    juce::AudioBuffer<float> buffer (6, 4);
    buffer.clear();
    buffer.setSample (physicalInput, 0, 1.0f);
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    left = buffer.getSample (0, 0);
    right = buffer.getSample (1, 0);
}

void testStrictBusLayout (DownmixAudioProcessor& processor)
{
    expect (processor.getTotalNumInputChannels() == 6,
            "default layout has six input channels");
    expect (processor.getTotalNumOutputChannels() == 2,
            "default layout has two output channels");

    auto supportedLayout = processor.getBusesLayout();
    supportedLayout.inputBuses.set (0, juce::AudioChannelSet::create5point1());
    supportedLayout.outputBuses.set (0, juce::AudioChannelSet::stereo());
    expect (processor.isBusesLayoutSupported (supportedLayout),
            "5.1 to stereo layout is supported");

    // A malformed callback must fail silently rather than read missing channels.
    juce::AudioBuffer<float> shortBuffer (2, 17);
    shortBuffer.clear();
    shortBuffer.setSample (0, 0, 1.0f);
    shortBuffer.setSample (1, 16, -1.0f);
    juce::MidiBuffer midi;
    processor.processBlock (shortBuffer, midi);
    expectNear (shortBuffer.getMagnitude (0, 17), 0.0f, "undersized input is silenced");

    auto stereoLayout = supportedLayout;
    stereoLayout.inputBuses.set (0, juce::AudioChannelSet::stereo());
    expect (! processor.isBusesLayoutSupported (stereoLayout),
            "stereo input is rejected");

    auto monoOutputLayout = supportedLayout;
    monoOutputLayout.outputBuses.set (0, juce::AudioChannelSet::mono());
    expect (! processor.isBusesLayoutSupported (monoOutputLayout),
            "mono output is rejected");

    auto surroundOutputLayout = supportedLayout;
    surroundOutputLayout.outputBuses.set (0, juce::AudioChannelSet::create5point1());
    expect (! processor.isBusesLayoutSupported (surroundOutputLayout),
            "surround output is rejected");
}

void testDefaultsAndPresetContract (DownmixAudioProcessor& processor)
{
    expect (! processor.acceptsMidi() && ! processor.producesMidi() && ! processor.isMidiEffect(),
            "audio effect does not expose MIDI capabilities");
    expect (! processor.isBusesLayoutSupported (juce::AudioProcessor::BusesLayout {}),
            "an empty host layout is rejected");
    expect (processor.getNumPrograms() == 1 && processor.getCurrentProgram() == 0
                && processor.getProgramName (0).trim().isNotEmpty(),
            "the single factory program has a name for VST3 hosts");
    const auto* defaultOrder = processor.getParameters().getRawParameterValue (
        downmix::ParameterIds::channelOrder);
    const auto* defaultBoost = processor.getParameters().getRawParameterValue (
        downmix::ParameterIds::boostCenter);
    const auto* defaultDrop = processor.getParameters().getRawParameterValue (
        downmix::ParameterIds::dropLfe);
    expect (defaultOrder != nullptr && juce::roundToInt (defaultOrder->load()) == 0,
            "default order is ITU / SMPTE");
    expect (defaultBoost != nullptr && defaultBoost->load() < 0.5f,
            "center boost is disabled by default");
    expect (defaultDrop != nullptr && defaultDrop->load() >= 0.5f,
            "LFE is dropped by default");

    expect (downmix::channelOrderPresets.size() == 4,
            "four channel-order presets are available");
    expect (juce::String (downmix::channelOrderPresets[0].name) == "ITU / SMPTE"
                && juce::String (downmix::channelOrderPresets[0].displayedOrder)
                       == "L   R   C   LFE   Ls   Rs",
            "ITU / SMPTE preset contract");
    expect (juce::String (downmix::channelOrderPresets[1].name) == "REAPER / VLC"
                && juce::String (downmix::channelOrderPresets[1].displayedOrder)
                       == "L   R   Ls   Rs   C   LFE",
            "REAPER / VLC preset contract");
    expect (juce::String (downmix::channelOrderPresets[2].name) == "Film"
                && juce::String (downmix::channelOrderPresets[2].displayedOrder)
                       == "L   C   R   Ls   Rs   LFE",
            "Film preset contract");
    expect (juce::String (downmix::channelOrderPresets[3].name) == "DTS / MPEG-D"
                && juce::String (downmix::channelOrderPresets[3].displayedOrder)
                       == "C   L   R   Ls   Rs   LFE",
            "DTS / MPEG-D preset contract");
}

void testEveryInputInEveryPreset (DownmixAudioProcessor& processor)
{
    setParameter (processor, downmix::ParameterIds::boostCenter, 0.0f);
    setParameter (processor, downmix::ParameterIds::dropLfe, 1.0f);

    for (std::size_t presetIndex = 0;
         presetIndex < downmix::channelOrderPresets.size();
         ++presetIndex)
    {
        setParameter (processor, downmix::ParameterIds::channelOrder,
                      static_cast<float> (presetIndex));
        const auto channels = downmix::channelOrderPresets[presetIndex].channels;

        for (auto physicalInput = 0; physicalInput < 6; ++physicalInput)
        {
            auto expectedLeft = 0.0f;
            auto expectedRight = 0.0f;
            const auto input = static_cast<std::size_t> (physicalInput);

            if (input == channels.left)
                expectedLeft = 1.0f;
            else if (input == channels.right)
                expectedRight = 1.0f;
            else if (input == channels.centre)
                expectedLeft = expectedRight = downmix::reducedGain;
            else if (input == channels.leftSurround)
                expectedLeft = downmix::reducedGain;
            else if (input == channels.rightSurround)
                expectedRight = downmix::reducedGain;

            float actualLeft = 0.0f;
            float actualRight = 0.0f;
            runImpulse (processor, physicalInput, actualLeft, actualRight);
            expectNear (actualLeft, expectedLeft,
                        "left impulse coefficient for preset/input");
            expectNear (actualRight, expectedRight,
                        "right impulse coefficient for preset/input");
        }
    }
}

void testOptionCoefficientsAndTransparentSum (DownmixAudioProcessor& processor)
{
    setParameter (processor, downmix::ParameterIds::channelOrder, 0.0f);

    float left = 0.0f;
    float right = 0.0f;
    setParameter (processor, downmix::ParameterIds::boostCenter, 0.0f);
    runImpulse (processor, 2, left, right);
    expectNear (left, downmix::reducedGain, "center is -3 dB on left by default");
    expectNear (right, downmix::reducedGain, "center is -3 dB on right by default");

    setParameter (processor, downmix::ParameterIds::boostCenter, 1.0f);
    runImpulse (processor, 2, left, right);
    expectNear (left, 1.0f, "boosted center is unity on left");
    expectNear (right, 1.0f, "boosted center is unity on right");

    runImpulse (processor, 4, left, right);
    expectNear (left, downmix::reducedGain, "left surround is always -3 dB");
    expectNear (right, 0.0f, "left surround is absent from right");
    runImpulse (processor, 5, left, right);
    expectNear (left, 0.0f, "right surround is absent from left");
    expectNear (right, downmix::reducedGain, "right surround is always -3 dB");

    setParameter (processor, downmix::ParameterIds::dropLfe, 1.0f);
    runImpulse (processor, 3, left, right);
    expectNear (left, 0.0f, "dropped LFE is absent from left");
    expectNear (right, 0.0f, "dropped LFE is absent from right");

    setParameter (processor, downmix::ParameterIds::dropLfe, 0.0f);
    runImpulse (processor, 3, left, right);
    expectNear (left, downmix::includedLfeGain, "included LFE is -6 dB on left");
    expectNear (right, downmix::includedLfeGain, "included LFE is -6 dB on right");

    juce::AudioBuffer<float> fullScale (6, 1);
    fullScale.clear();
    for (auto channel = 0; channel < 6; ++channel)
        fullScale.setSample (channel, 0, 1.0f);

    juce::MidiBuffer midi;
    processor.processBlock (fullScale, midi);
    const auto unmodifiedSum = 1.0f + downmix::boostedCenterGain
                             + downmix::reducedGain + downmix::includedLfeGain;
    expectNear (fullScale.getSample (0, 0), unmodifiedSum,
                "left output has no limiter, trim, or normalisation");
    expectNear (fullScale.getSample (1, 0), unmodifiedSum,
                "right output has no limiter, trim, or normalisation");
}

void testProjectState()
{
    DownmixAudioProcessor source (false);
    setParameter (source, downmix::ParameterIds::channelOrder, 3.0f);
    setParameter (source, downmix::ParameterIds::boostCenter, 1.0f);
    setParameter (source, downmix::ParameterIds::dropLfe, 0.0f);

    juce::MemoryBlock savedState;
    source.getStateInformation (savedState);

    DownmixAudioProcessor restored (false);
    restored.setStateInformation (savedState.getData(),
                                  static_cast<int> (savedState.getSize()));
    expect (juce::roundToInt (restored.getParameters().getRawParameterValue (
                downmix::ParameterIds::channelOrder)->load()) == 3,
            "project state restores channel order");
    expect (restored.getParameters().getRawParameterValue (
                downmix::ParameterIds::boostCenter)->load() >= 0.5f,
            "project state restores center boost");
    expect (restored.getParameters().getRawParameterValue (
                downmix::ParameterIds::dropLfe)->load() < 0.5f,
            "project state restores LFE policy");

    // Bad data must leave both the selected parameters and live matrix intact.
    juce::MemoryBlock wrongState;
    juce::AudioProcessor::copyXmlToBinary (juce::XmlElement ("OtherPlugin"), wrongState);
    restored.setStateInformation (wrongState.getData(), static_cast<int> (wrongState.getSize()));
    restored.setStateInformation (savedState.getData(), static_cast<int> (savedState.getSize() / 2));
    restored.setStateInformation (nullptr, 0);
    expect (juce::roundToInt (restored.getParameters().getRawParameterValue (
                downmix::ParameterIds::channelOrder)->load()) == 3,
            "invalid project data preserves the selected channel order");

    float left = 0.0f;
    float right = 0.0f;
    runImpulse (restored, 0, left, right);
    expectNear (left, downmix::boostedCenterGain,
                "restored packed config applies DTS center to left");
    expectNear (right, downmix::boostedCenterGain,
                "restored packed config applies DTS center to right");
    runImpulse (restored, 5, left, right);
    expectNear (left, downmix::includedLfeGain,
                "restored packed config includes LFE on left");
    expectNear (right, downmix::includedLfeGain,
                "restored packed config includes LFE on right");
}

void testGlobalSettingsAndProjectPrecedence()
{
    juce::TemporaryFile temporarySettings (
        juce::File::getCurrentWorkingDirectory().getChildFile (
            "Downmix-test.settings"));
    const auto settingsFile = temporarySettings.getFile();

    {
        downmix::GlobalSettingsStore writer (settingsFile);
        writer.store ({ 1, true, false });
        expect (writer.flush(), "global settings can be flushed");
    }

    downmix::GlobalSettingsStore settings (settingsFile);
    const auto diskValues = settings.load();
    expect (diskValues.channelOrderIndex == 1
                && diskValues.boostCenter
                && ! diskValues.dropLfe,
            "global settings round trip through a file");

    {
        DownmixAudioProcessor newInstance (settings);
        expect (juce::roundToInt (newInstance.getParameters().getRawParameterValue (
                    downmix::ParameterIds::channelOrder)->load()) == 1,
                "new instance uses last global channel order");
        expect (newInstance.getParameters().getRawParameterValue (
                    downmix::ParameterIds::boostCenter)->load() >= 0.5f,
                "new instance uses last global center option");
        expect (newInstance.getParameters().getRawParameterValue (
                    downmix::ParameterIds::dropLfe)->load() < 0.5f,
                "new instance uses last global LFE option");

        setParameter (newInstance, downmix::ParameterIds::channelOrder, 2.0f);
        setParameter (newInstance, downmix::ParameterIds::boostCenter, 0.0f);
        setParameter (newInstance, downmix::ParameterIds::dropLfe, 1.0f);
    }

    expect (settings.flush(), "changed instance defaults can be flushed");

    DownmixAudioProcessor projectStateSource (false);
    setParameter (projectStateSource, downmix::ParameterIds::channelOrder, 3.0f);
    setParameter (projectStateSource, downmix::ParameterIds::boostCenter, 1.0f);
    setParameter (projectStateSource, downmix::ParameterIds::dropLfe, 0.0f);
    juce::MemoryBlock savedProjectState;
    projectStateSource.getStateInformation (savedProjectState);

    {
        DownmixAudioProcessor existingInstance (settings);
        existingInstance.setStateInformation (
            savedProjectState.getData(),
            static_cast<int> (savedProjectState.getSize()));
        expect (juce::roundToInt (existingInstance.getParameters().getRawParameterValue (
                    downmix::ParameterIds::channelOrder)->load()) == 3,
                "saved project order overrides global default");
        expect (existingInstance.getParameters().getRawParameterValue (
                    downmix::ParameterIds::boostCenter)->load() >= 0.5f,
                "saved project center option overrides global default");
        expect (existingInstance.getParameters().getRawParameterValue (
                    downmix::ParameterIds::dropLfe)->load() < 0.5f,
                "saved project LFE option overrides global default");
    }

    expect (settings.flush(), "settings remain flushable after project restore");
    downmix::GlobalSettingsStore verifier (settingsFile);
    const auto unchangedGlobals = verifier.load();
    expect (unchangedGlobals.channelOrderIndex == 2
                && ! unchangedGlobals.boostCenter
                && unchangedGlobals.dropLfe,
            "loading project state does not replace global defaults");
}

void testRealtimeAllocationContract (DownmixAudioProcessor& processor)
{
    juce::AudioBuffer<float> buffer (6, 64);
    buffer.clear();
    juce::MidiBuffer midi;

    // Warm up any lazy framework state before observing the callback.
    processor.processBlock (buffer, midi);
    allocationTracking::count.store (0, std::memory_order_relaxed);
    allocationTracking::enabled.store (true, std::memory_order_release);
    processor.processBlock (buffer, midi);
    allocationTracking::enabled.store (false, std::memory_order_release);
    expect (allocationTracking::count.load (std::memory_order_relaxed) == 0,
            "processBlock performs no heap allocation");
}

void testEditorContract (DownmixAudioProcessor& processor,
                         const juce::File& snapshotFile)
{
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    expect (editor != nullptr && editor->getWidth() == 480 && editor->getHeight() == 230,
            "minimal editor can be created");

    juce::ComboBox* orderBox = nullptr;
    juce::TextButton* previousButton = nullptr;
    juce::TextButton* nextButton = nullptr;
    auto obsoleteFooterFound = false;

    for (auto childIndex = 0; childIndex < editor->getNumChildComponents(); ++childIndex)
    {
        auto* child = editor->getChildComponent (childIndex);

        if (auto* label = dynamic_cast<juce::Label*> (child))
            obsoleteFooterFound = obsoleteFooterFound
                || label->getText().contains ("INPUTS");

        if (auto* comboBox = dynamic_cast<juce::ComboBox*> (child))
            orderBox = comboBox;
        else if (auto* textButton = dynamic_cast<juce::TextButton*> (child))
        {
            if (textButton->getButtonText() == "<")
                previousButton = textButton;
            else if (textButton->getButtonText() == ">")
                nextButton = textButton;
        }
    }

    expect (orderBox != nullptr && orderBox->getNumItems() == 4,
            "editor dropdown exposes four presets");
    expect (previousButton != nullptr && nextButton != nullptr,
            "editor exposes both preset arrows");
    expect (! obsoleteFooterFound,
            "editor omits the redundant input/output footer");

    const auto headerSnapshot = editor->createComponentSnapshot (
        editor->getLocalBounds(), true);
    const auto logoPixel = headerSnapshot.getPixelAt (30, 45);
    expect (logoPixel.getRed() > 220
                && logoPixel.getGreen() > 220
                && logoPixel.getBlue() > 220,
            "embedded SVG RusAD logo paints in the editor header");

    if (orderBox != nullptr && previousButton != nullptr && nextButton != nullptr)
    {
        for (auto presetIndex = 0; presetIndex < orderBox->getNumItems(); ++presetIndex)
        {
            const auto menuText = orderBox->getItemText (presetIndex);
            const auto& preset = downmix::channelOrderPresets[
                static_cast<std::size_t> (presetIndex)];
            expect (menuText.upToFirstOccurrenceOf ("\n", false, false)
                        == preset.name,
                    "dropdown displays the preset name");
            expect (menuText.fromFirstOccurrenceOf ("\n", false, false)
                        == preset.displayedOrder,
                    "dropdown previews the physical channel sequence");
        }

        // The channel sequence must actually be visible in the custom menu.
        const auto renderItem = [&] (const juce::String& text)
        {
            auto& style = orderBox->getLookAndFeel();
            juce::Image image (juce::Image::ARGB, orderBox->getWidth(), orderBox->getHeight(), true);
            juce::Graphics g (image);
            style.drawPopupMenuBackground (g, image.getWidth(), image.getHeight());
            style.drawPopupMenuItem (g, image.getBounds(), false, true, true, true,
                                     false, text, {}, nullptr, nullptr);
            return image;
        };
        const auto item = orderBox->getItemText (0);
        const auto full = renderItem (item);
        const auto titleOnly = renderItem (item.upToFirstOccurrenceOf ("\n", false, false));
        int previewPixels = 0;
        for (int y = full.getHeight() / 2; y < full.getHeight(); ++y)
            for (int x = 0; x < full.getWidth(); ++x)
                if (full.getPixelAt (x, y) != titleOnly.getPixelAt (x, y))
                    ++previewPixels;
        expect (previewPixels > 20, "preset menu renders its channel sequence below the title");

        orderBox->setSelectedItemIndex (0, juce::sendNotificationSync);
        previousButton->onClick();
        expect (orderBox->getSelectedItemIndex() == 3,
                "previous preset arrow wraps from first to last");
        nextButton->onClick();
        expect (orderBox->getSelectedItemIndex() == 0,
                "next preset arrow wraps from last to first");

        auto duplicatedSequenceFound = false;

        for (auto childIndex = 0; childIndex < editor->getNumChildComponents(); ++childIndex)
            if (auto* label = dynamic_cast<juce::Label*> (
                    editor->getChildComponent (childIndex)))
                duplicatedSequenceFound = duplicatedSequenceFound
                    || label->getText() == downmix::channelOrderPresets[0].displayedOrder;

        expect (! duplicatedSequenceFound,
                "editor does not duplicate the physical channel sequence");
    }

    if (snapshotFile != juce::File())
    {
        const auto snapshot = editor->createComponentSnapshot (
            editor->getLocalBounds(), true);
        snapshotFile.deleteFile();
        auto output = snapshotFile.createOutputStream();
        juce::PNGImageFormat png;
        expect (snapshot.isValid()
                    && output != nullptr
                    && png.writeImageToStream (snapshot, *output),
                "editor snapshot can be rendered");
    }
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI initialiseJuceGui;

    DownmixAudioProcessor processor (false);
    processor.prepareToPlay (48000.0, 64);
    expect (processor.getName() == "Downmix", "plugin name");
    testStrictBusLayout (processor);
    testDefaultsAndPresetContract (processor);
    testEveryInputInEveryPreset (processor);
    testOptionCoefficientsAndTransparentSum (processor);
    testProjectState();
    testGlobalSettingsAndProjectPrecedence();
    testRealtimeAllocationContract (processor);
    setParameter (processor, downmix::ParameterIds::channelOrder, 0.0f);
    setParameter (processor, downmix::ParameterIds::boostCenter, 0.0f);
    setParameter (processor, downmix::ParameterIds::dropLfe, 1.0f);
    testEditorContract (processor,
                        argc == 2 ? juce::File (argv[1]) : juce::File {});

    if (failures == 0)
        std::cout << "All Downmix processor tests passed\n";

    return failures == 0 ? 0 : 1;
}
