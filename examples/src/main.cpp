// Plugin entry point. Order matters: logging -> runtime check -> config -> hooks -> listeners.
// Adapted from EquipLoad and Exhausting Combat (src/main.cpp).

#include <RE/Skyrim.h>

#include <SKSE/SKSE.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <string>
#include <variant>

#include "config/config-store.h"
#include "config/settings.h"
#include "hooks.h"
#include "logging.h"
#include "menu/settings-menu.h"
#include "plugin-info.h"
#include "threading/main-thread.h"

namespace
{
using namespace MyMod;

bool IsSupportedRuntime(const REL::Version& a_runtime)
{
    if (std::ranges::find(Plugin::kSupportedRuntimes, a_runtime) != Plugin::kSupportedRuntimes.end())
    {
        logs::info("runtime {} is supported", a_runtime.string());
        return true;
    }
    if (!Plugin::kEnforceSupportedRuntime)
    {
        logs::warn("runtime {} is not supported, but the runtime check is disabled in this build; hooks may be wrong", a_runtime.string());
        return true;
    }
    std::string supported;
    for (const auto& version : Plugin::kSupportedRuntimes)
    {
        supported += (supported.empty() ? "" : ", ") + version.string();
    }
    logs::critical("runtime {} is not supported (supported: {}); {} will not load", a_runtime.string(), supported, Plugin::kDisplayName);
    return false;
}

void LoadConfig()
{
    auto& settings    = Config::Get();
    const auto report = Config::LoadFromFile(std::filesystem::path(Config::kConfigFilePath), settings);
    SetLogLevel(settings.general.logLevel.GetValue());

    for (const auto& diagnostic : report.diagnostics)
    {
        switch (diagnostic.severity)
        {
            case Config::Severity::Info:
                logs::info("config: {}", diagnostic.message);
                break;
            case Config::Severity::Warning:
                logs::warn("config: {}", diagnostic.message);
                break;
            case Config::Severity::Error:
                logs::error("config: {}", diagnostic.message);
                break;
        }
    }
    // Every effective value, so a user's log answers "what was the mod configured to do?"
    std::string values;
    for (const auto& ref : settings.All())
    {
        std::visit([&](const auto* a_parameter)
                   { values += std::format("{}{} = {}", values.empty() ? "" : ", ", a_parameter->Spec().key, a_parameter->GetValue()); }, ref);
    }
    logs::info("config loaded from {} ({} warnings, {} errors): {}", Config::kConfigFilePath, report.Count(Config::Severity::Warning),
               report.Count(Config::Severity::Error), values);
}

void OnSkseMessage(SKSE::MessagingInterface::Message* a_message)
{
    if (!a_message)
    {
        return;
    }
    switch (a_message->type)
    {
        case SKSE::MessagingInterface::kPostLoad:
            // All SKSE plugins are loaded: detect optional dependencies and register event sinks.
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            // Forms are available: look up forms and register the settings menu.
            Menu::Register();
            break;
        default:
            break;
    }
}
} // namespace

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);
    MainThread::Record(); // SKSE loads plugins on the game's main thread

    if (!IsSupportedRuntime(a_skse->RuntimeVersion()))
    {
        return false;
    }

    LoadConfig(); // before hooks: hooks read settings from the first frame

    SKSE::AllocTrampoline(Hooks::kTrampolineBytes);
    Hooks::Install();

    if (!SKSE::GetMessagingInterface()->RegisterListener(OnSkseMessage))
    {
        logs::error("could not register for SKSE messages; the menu will not initialise");
    }
    logs::info("{} loaded", Plugin::kDisplayName);
    return true;
}
