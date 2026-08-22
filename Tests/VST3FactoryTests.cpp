#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivstcomponent.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <pluginterfaces/vst/ivstmessage.h>

#include <filesystem>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
 #include <windows.h>
#elif defined(__APPLE__)
 #include <CoreFoundation/CoreFoundation.h>
#elif defined(__linux__) || defined(__FreeBSD__)
 #include <dlfcn.h>
#endif

namespace
{
using GetPluginFactoryFn = Steinberg::IPluginFactory* (PLUGIN_API*)();

class Vst3Module final
{
public:
    bool open (const std::string& modulePath)
    {
       #if defined(_WIN32)
        handle = LoadLibraryW (std::filesystem::path (modulePath).wstring().c_str());

        if (handle == nullptr)
            return false;

        entry = reinterpret_cast<ModuleEntryFn> (GetProcAddress (handle, "InitDll"));
        exit = reinterpret_cast<ModuleExitFn> (GetProcAddress (handle, "ExitDll"));
        getFactory = reinterpret_cast<GetPluginFactoryFn> (
            GetProcAddress (handle, "GetPluginFactory"));

        if (entry == nullptr || exit == nullptr || getFactory == nullptr || ! entry())
        {
            close();
            return false;
        }
       #elif defined(__APPLE__)
        const auto bundleDirectory = std::filesystem::path (modulePath)
                                         .parent_path().parent_path().parent_path();
        const auto bundlePath = bundleDirectory.string();
        auto* url = CFURLCreateFromFileSystemRepresentation (
            kCFAllocatorDefault,
            reinterpret_cast<const UInt8*> (bundlePath.c_str()),
            static_cast<CFIndex> (bundlePath.size()),
            true);

        if (url != nullptr)
        {
            handle = CFBundleCreate (kCFAllocatorDefault, url);
            CFRelease (url);
        }

        if (handle == nullptr || ! CFBundleLoadExecutable (handle))
        {
            close();
            return false;
        }

        entry = reinterpret_cast<ModuleEntryFn> (
            CFBundleGetFunctionPointerForName (handle, CFSTR ("bundleEntry")));
        exit = reinterpret_cast<ModuleExitFn> (
            CFBundleGetFunctionPointerForName (handle, CFSTR ("bundleExit")));
        getFactory = reinterpret_cast<GetPluginFactoryFn> (
            CFBundleGetFunctionPointerForName (handle, CFSTR ("GetPluginFactory")));

        if (entry == nullptr || exit == nullptr || getFactory == nullptr || ! entry (handle))
        {
            close();
            return false;
        }
       #elif defined(__linux__) || defined(__FreeBSD__)
        handle = dlopen (modulePath.c_str(), RTLD_NOW | RTLD_LOCAL);

        if (handle == nullptr)
            return false;

        entry = reinterpret_cast<ModuleEntryFn> (dlsym (handle, "ModuleEntry"));
        exit = reinterpret_cast<ModuleExitFn> (dlsym (handle, "ModuleExit"));
        getFactory = reinterpret_cast<GetPluginFactoryFn> (
            dlsym (handle, "GetPluginFactory"));

        if (entry == nullptr || exit == nullptr || getFactory == nullptr || ! entry (handle))
        {
            close();
            return false;
        }
       #else
        (void) modulePath;
        return false;
       #endif

        initialised = true;
        return true;
    }

    Steinberg::IPluginFactory* createFactory() const
    {
        return getFactory != nullptr ? getFactory() : nullptr;
    }

    bool close()
    {
        auto ok = true;

        if (initialised && exit != nullptr)
            ok = exit();

        initialised = false;
        entry = nullptr;
        exit = nullptr;
        getFactory = nullptr;

       #if defined(_WIN32)
        if (handle != nullptr)
            FreeLibrary (std::exchange (handle, nullptr));
       #elif defined(__APPLE__)
        if (handle != nullptr)
        {
            CFBundleUnloadExecutable (handle);
            CFRelease (handle);
            handle = nullptr;
        }
       #elif defined(__linux__) || defined(__FreeBSD__)
        if (handle != nullptr)
        {
            dlclose (handle);
            handle = nullptr;
        }
       #endif

        return ok;
    }

    ~Vst3Module()
    {
        close();
    }

private:
   #if defined(_WIN32)
    using ModuleEntryFn = bool (*)();
    using ModuleExitFn = bool (*)();
    HMODULE handle = nullptr;
   #elif defined(__APPLE__)
    using ModuleEntryFn = bool (*) (CFBundleRef);
    using ModuleExitFn = bool (*)();
    CFBundleRef handle = nullptr;
   #elif defined(__linux__) || defined(__FreeBSD__)
    using ModuleEntryFn = bool (*) (void*);
    using ModuleExitFn = bool (*)();
    void* handle = nullptr;
   #endif

    ModuleEntryFn entry = nullptr;
    ModuleExitFn exit = nullptr;
    GetPluginFactoryFn getFactory = nullptr;
    bool initialised = false;
};

bool checkBuses (Steinberg::IPluginFactory& factory,
                 const Steinberg::PClassInfo2& classInfo)
{
    std::cerr << "factory-test: creating component\n";
    void* object = nullptr;

    if (factory.createInstance (classInfo.cid, Steinberg::Vst::IComponent::iid, &object)
            != Steinberg::kResultOk
        || object == nullptr)
        return false;

    auto* component = static_cast<Steinberg::Vst::IComponent*> (object);
    auto ok = true;

    std::cerr << "factory-test: initializing component\n";
    if (component->initialize (nullptr) != Steinberg::kResultOk)
    {
        component->release();
        return false;
    }

    Steinberg::TUID controllerCid {};
    void* controllerObject = nullptr;

    if (component->getControllerClassId (controllerCid) != Steinberg::kResultOk
        || factory.createInstance (controllerCid,
                                   Steinberg::Vst::IEditController::iid,
                                   &controllerObject) != Steinberg::kResultOk
        || controllerObject == nullptr)
    {
        std::cerr << "Downmix does not expose an edit controller\n";
        ok = false;
    }
    else
    {
        auto* controller = static_cast<Steinberg::Vst::IEditController*> (controllerObject);

        std::cerr << "factory-test: initializing controller\n";
        if (controller->initialize (nullptr) != Steinberg::kResultOk)
        {
            std::cerr << "Downmix edit controller could not be initialized\n";
            ok = false;
        }
        else
        {
            void* componentConnectionObject = nullptr;
            void* controllerConnectionObject = nullptr;
            const auto haveConnections = component->queryInterface (
                    Steinberg::Vst::IConnectionPoint::iid,
                    &componentConnectionObject) == Steinberg::kResultOk
                && componentConnectionObject != nullptr
                && controller->queryInterface (
                    Steinberg::Vst::IConnectionPoint::iid,
                    &controllerConnectionObject) == Steinberg::kResultOk
                && controllerConnectionObject != nullptr;
            auto* componentConnection = static_cast<Steinberg::Vst::IConnectionPoint*> (
                componentConnectionObject);
            auto* controllerConnection = static_cast<Steinberg::Vst::IConnectionPoint*> (
                controllerConnectionObject);

            if (! haveConnections
                || componentConnection->connect (controllerConnection) != Steinberg::kResultOk
                || controllerConnection->connect (componentConnection) != Steinberg::kResultOk)
            {
                std::cerr << "Downmix component/controller connection failed\n";
                ok = false;
            }

            if (componentConnection != nullptr && controllerConnection != nullptr)
            {
                controllerConnection->disconnect (componentConnection);
                componentConnection->disconnect (controllerConnection);
            }

            if (controllerConnection != nullptr)
                controllerConnection->release();

            if (componentConnection != nullptr)
                componentConnection->release();

            std::cerr << "factory-test: terminating controller\n";
            controller->terminate();
        }

        std::cerr << "factory-test: releasing controller\n";
        controller->release();
    }

    void* audioProcessorObject = nullptr;
    const auto gotAudioProcessor = component->queryInterface (
        Steinberg::Vst::IAudioProcessor::iid,
        &audioProcessorObject) == Steinberg::kResultOk
                                && audioProcessorObject != nullptr;
    auto* audioProcessor = static_cast<Steinberg::Vst::IAudioProcessor*> (
        audioProcessorObject);
    Steinberg::Vst::BusInfo inputInfo {};
    Steinberg::Vst::BusInfo outputInfo {};
    ok = component->getBusCount (Steinberg::Vst::kAudio,
                                 Steinberg::Vst::kInput) == 1
      && component->getBusCount (Steinberg::Vst::kAudio,
                                 Steinberg::Vst::kOutput) == 1
      && component->getBusInfo (Steinberg::Vst::kAudio,
                                Steinberg::Vst::kInput,
                                0,
                                inputInfo) == Steinberg::kResultOk
      && component->getBusInfo (Steinberg::Vst::kAudio,
                                Steinberg::Vst::kOutput,
                                0,
                                outputInfo) == Steinberg::kResultOk
      && inputInfo.channelCount == 6
      && outputInfo.channelCount == 2
      && gotAudioProcessor
      && ok;

    if (audioProcessor != nullptr)
    {
        Steinberg::Vst::ProcessSetup setup {};
        setup.processMode = Steinberg::Vst::kRealtime;
        setup.symbolicSampleSize = Steinberg::Vst::kSample32;
        setup.maxSamplesPerBlock = 512;
        setup.sampleRate = 48000.0;

        std::cerr << "factory-test: activating processor\n";
        if (audioProcessor->setupProcessing (setup) != Steinberg::kResultOk
            || component->setActive (true) != Steinberg::kResultOk)
        {
            std::cerr << "Downmix could not enter active 48 kHz processing\n";
            ok = false;
        }
        else
        {
            if (audioProcessor->getTailSamples() != Steinberg::Vst::kNoTail)
            {
                std::cerr << "Downmix reports an unexpected processing tail\n";
                ok = false;
            }

            component->setActive (false);
        }

        std::cerr << "factory-test: releasing audio processor\n";
        audioProcessor->release();
    }

    std::cerr << "factory-test: terminating component\n";
    component->terminate();
    std::cerr << "factory-test: releasing component\n";
    component->release();
    std::cerr << "factory-test: component checks complete\n";
    return ok;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc != 2)
    {
        std::cerr << "Expected the VST3 module binary path\n";
        return 1;
    }

    Vst3Module module;

    std::cerr << "factory-test: loading module\n";
    if (! module.open (argv[1]))
    {
        std::cerr << "Could not load the Downmix VST3 module\n";
        return 1;
    }

    std::cerr << "factory-test: obtaining factory\n";
    auto* factory = module.createFactory();
    void* factory2Object = nullptr;
    auto ok = factory != nullptr
           && factory->queryInterface (Steinberg::IPluginFactory2::iid,
                                       &factory2Object) == Steinberg::kResultOk
           && factory2Object != nullptr;
    auto* factory2 = static_cast<Steinberg::IPluginFactory2*> (factory2Object);
    std::vector<Steinberg::PClassInfo2> audioClasses;

    if (factory2 != nullptr)
    {
        for (Steinberg::int32 index = 0; index < factory2->countClasses(); ++index)
        {
            Steinberg::PClassInfo2 info {};

            if (factory2->getClassInfo2 (index, &info) == Steinberg::kResultOk
                && std::string (info.category) == kVstAudioEffectClass)
                audioClasses.push_back (info);
        }
    }

    ok = ok
      && audioClasses.size() == 1
      && std::string (audioClasses.front().name) == "Downmix"
      && std::string (audioClasses.front().vendor) == "RusAD"
      && checkBuses (*factory2, audioClasses.front());

    if (factory2 != nullptr)
        factory2->release();

    if (factory != nullptr)
        factory->release();

    std::cerr << "factory-test: unloading module\n";
    ok = module.close() && ok;

    if (ok)
        std::cout << "Downmix VST3 factory exposes one strict 6-input/2-output component\n";
    else
        std::cerr << "Downmix VST3 factory bus contract failed\n";

    return ok ? 0 : 1;
}
