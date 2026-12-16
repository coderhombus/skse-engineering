#pragma once

// The single source of truth for every configurable value: TOML section/key, default, range,
// menu label, tooltip/TOML comment and menu visibility all live in settings.cpp.
// Engine-independent; gameplay code reaches it through Config::Get().

#include <cstdint>
#include <vector>

#include "config/parameter.h"

namespace MyMod::Config
{
/// spdlog level numbers: 0 trace, 1 debug, 2 info, 3 warn, 4 error, 5 critical, 6 off.
inline constexpr std::int32_t kLogLevelTrace = 0;
inline constexpr std::int32_t kLogLevelInfo  = 2;
inline constexpr std::int32_t kLogLevelOff   = 6;

struct GeneralSettings
{
    IntParameter logLevel;
};

/// Settings that exist once per actor type. The player's and the NPCs' are built from the same
/// defaults (settings.cpp), so the two can never disagree about keys, ranges or descriptions.
struct ActorProfile
{
    BoolParameter enabled;
    FloatParameter costMult;
};

struct Settings
{
    Settings();

    GeneralSettings general;
    ActorProfile player;
    ActorProfile npc;

    [[nodiscard]] const ActorProfile& Profile(bool a_isPlayer) const noexcept { return a_isPlayer ? player : npc; }

    /// Every parameter, in file and menu order.
    [[nodiscard]] std::vector<ParameterRef> All();

    void ResetToDefaults();
};

/// Process-wide settings instance (constructed on first use, so no static-init-order issues).
[[nodiscard]] Settings& Get();
} // namespace MyMod::Config
