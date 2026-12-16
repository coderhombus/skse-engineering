#include "config/settings.h"

#include <string>
#include <string_view>
#include <utility>

namespace MyMod::Config
{
namespace
{
// ---------------------------------------------------------------------------------------------
// To change a default, change it here: the shipped TOML (release/my-mod.toml) is generated from
// this table and a unit test fails if the two drift apart.
// ---------------------------------------------------------------------------------------------
struct ProfileDefaults
{
    bool enabled   = true;
    float costMult = 1.0f;
};

/// Player values are canonical; NPCs start with identical copies.
inline constexpr ProfileDefaults kProfileDefaults{};

inline constexpr float kMinMult = 0.0f;
inline constexpr float kMaxMult = 20.0f;

/// What differs between the player's and the NPCs' copy of a profile.
struct ProfileNames
{
    std::string_view who;         // key infix: "Player" / "NPC"
    std::string_view section;     // TOML table
    std::string_view labelSuffix; // ImGui id suffix, keeps identical labels unique
    Group group;
};

inline constexpr ProfileNames kPlayerNames{"Player", "Costs.Player", "##player", Group::Player};
inline constexpr ProfileNames kNpcNames{"NPC", "Costs.NPC", "##npc", Group::NPC};

std::string Join(std::string_view a_first, std::string_view a_second, std::string_view a_third = {})
{
    std::string out;
    out.reserve(a_first.size() + a_second.size() + a_third.size());
    out.append(a_first).append(a_second).append(a_third);
    return out;
}

ActorProfile MakeProfile(const ProfileNames& a_names)
{
    return ActorProfile{
        .enabled  = BoolParameter{{.section      = std::string(a_names.section),
                                   .key          = Join("b", a_names.who, "Enabled"),
                                   .label        = Join("Enabled", a_names.labelSuffix),
                                   .description  = "On: the mod changes this actor type's costs.\nOff: vanilla behaviour. Takes effect immediately.",
                                   .defaultValue = kProfileDefaults.enabled,
                                   .minValue     = false,
                                   .maxValue     = true,
                                   .group        = a_names.group}},
        .costMult = FloatParameter{{.section      = std::string(a_names.section),
                                    .key          = Join("f", a_names.who, "CostMult"),
                                    .label        = Join("Cost multiplier", a_names.labelSuffix),
                                    .description  = "Multiplies every cost. 1.0 keeps the base cost, 0 makes everything free.",
                                    .defaultValue = kProfileDefaults.costMult,
                                    .minValue     = kMinMult,
                                    .maxValue     = kMaxMult,
                                    .group        = a_names.group}},
    };
}
} // namespace

Settings::Settings()
    : general{.logLevel =
                  IntParameter{{.section      = "General",
                                .key          = "iLogLevel",
                                .label        = "Log Level##general",
                                .description  = "Log detail: 0 trace, 1 debug, 2 info, 3 warnings, 4 errors, 5 critical, 6 off.\n"
                                                "1 logs every event with its inputs; 0 also logs every per-frame check. 0 and 1 write large logs.",
                                .defaultValue = kLogLevelInfo,
                                .minValue     = kLogLevelTrace,
                                .maxValue     = kLogLevelOff,
                                .group        = Group::General}}},
      player(MakeProfile(kPlayerNames)),
      npc(MakeProfile(kNpcNames))
{
}

std::vector<ParameterRef> Settings::All()
{
    return {&general.logLevel, &player.enabled, &player.costMult, &npc.enabled, &npc.costMult};
}

void Settings::ResetToDefaults()
{
    for (const auto& ref : All())
    {
        std::visit([](auto* a_parameter) { a_parameter->ResetToDefault(); }, ref);
    }
}

Settings& Get()
{
    static Settings settings;
    return settings;
}
} // namespace MyMod::Config
