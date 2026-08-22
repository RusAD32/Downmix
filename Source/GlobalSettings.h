#pragma once

#include <JuceHeader.h>

#include <memory>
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
    // The shared store must be destroyed with the last plug-in instance, while
    // JUCE's event system is still alive. A function-local store would instead
    // be destroyed from DllMain during FreeLibrary on Windows.
    static std::shared_ptr<GlobalSettingsStore> sharedInstance();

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
