#pragma once

#include <JuceHeader.h>

#include <mutex>

namespace downmix
{
struct PersistentValues
{
    int channelOrderIndex = 0;
    bool boostCenter = false;
    bool dropLfe = true;
};

class GlobalSettingsStore final
{
public:
    static GlobalSettingsStore& instance();

    // The explicit-file overload keeps persistence testable without touching
    // the user's real settings.
    explicit GlobalSettingsStore (const juce::File& settingsFile);

    PersistentValues load();
    void store (PersistentValues values);
    bool flush();

private:
    GlobalSettingsStore();

    static juce::PropertiesFile::Options createOptions();

    std::mutex mutex;
    juce::PropertiesFile properties;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlobalSettingsStore)
};
}
