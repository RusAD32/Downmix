#include "GlobalSettings.h"

#include "ChannelOrders.h"

namespace
{
constexpr auto channelOrderKey = "channelOrder";
constexpr auto boostCenterKey = "boostCenter";
constexpr auto dropLfeKey = "dropLfe";
}

namespace downmix
{
GlobalSettingsStore& GlobalSettingsStore::instance()
{
    static GlobalSettingsStore store;
    return store;
}

GlobalSettingsStore::GlobalSettingsStore()
    : properties (createOptions())
{
}

GlobalSettingsStore::GlobalSettingsStore (const juce::File& settingsFile)
    : properties (settingsFile, createOptions())
{
}

PersistentValues GlobalSettingsStore::load()
{
    const std::scoped_lock lock (mutex);
    const auto maximumIndex = static_cast<int> (channelOrderPresets.size()) - 1;

    return
    {
        juce::jlimit (0, maximumIndex,
                      properties.getIntValue (channelOrderKey,
                                              static_cast<int> (defaultChannelOrderIndex))),
        properties.getBoolValue (boostCenterKey, false),
        properties.getBoolValue (dropLfeKey, true)
    };
}

void GlobalSettingsStore::store (PersistentValues values)
{
    const std::scoped_lock lock (mutex);
    const auto maximumIndex = static_cast<int> (channelOrderPresets.size()) - 1;

    properties.setValue (channelOrderKey,
                         juce::jlimit (0, maximumIndex, values.channelOrderIndex));
    properties.setValue (boostCenterKey, values.boostCenter);
    properties.setValue (dropLfeKey, values.dropLfe);
}

bool GlobalSettingsStore::flush()
{
    const std::scoped_lock lock (mutex);
    return properties.saveIfNeeded();
}

juce::PropertiesFile::Options GlobalSettingsStore::createOptions()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "Downmix";
    options.filenameSuffix = "settings";
    options.folderName = "OnWave";
    options.osxLibrarySubFolder = "Application Support";
    options.commonToAllUsers = false;
    options.ignoreCaseOfKeyNames = false;
    options.millisecondsBeforeSaving = 500;
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    return options;
}
}
