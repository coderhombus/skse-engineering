#pragma once

// Gameplay decisions as pure functions. Engine-independent (no RE/SKSE): engine code gathers
// the facts from game objects, these functions decide, and tests/rules-tests.cpp pins them.
//
// The shape is the point of this example, not the rule itself: a facts struct filled by engine
// code, a decision with a reason that can be logged, and constants named after what they mean.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace MyMod::Rules
{
/// What the decision depends on, gathered from the actor by engine code.
struct ChargeFacts
{
    bool isPlayer  = false;
    bool godMode   = false; // tgm
    bool enabled   = false; // the actor type's profile is enabled
    float baseCost = 0.0f;
    float costMult = 1.0f;
};

/// Whether a cost applies at all, and if not, why. The reason ends up in the log line, so a
/// skipped event is never silent.
enum class Gate : std::uint8_t
{
    Charge,
    Disabled,
    GodMode,
};

[[nodiscard]] constexpr Gate EvaluateGate(const ChargeFacts& a_facts) noexcept
{
    if (!a_facts.enabled)
    {
        return Gate::Disabled;
    }
    if (a_facts.isPlayer && a_facts.godMode)
    {
        return Gate::GodMode;
    }
    return Gate::Charge;
}

[[nodiscard]] constexpr std::string_view ToString(Gate a_gate) noexcept
{
    switch (a_gate)
    {
        case Gate::Charge:
            return "charge";
        case Gate::Disabled:
            return "disabled for this actor type";
        case Gate::GodMode:
            return "god mode";
    }
    return "unknown";
}

/// Clamps a final cost to >= 0. NaN becomes 0, so a broken perk or config value can never
/// turn a cost into a gain.
[[nodiscard]] inline float ClampCost(float a_cost) noexcept
{
    if (std::isnan(a_cost))
    {
        return 0.0f;
    }
    return std::max(0.0f, a_cost);
}

[[nodiscard]] inline float Cost(const ChargeFacts& a_facts) noexcept
{
    return EvaluateGate(a_facts) == Gate::Charge ? ClampCost(a_facts.baseCost * a_facts.costMult) : 0.0f;
}
} // namespace MyMod::Rules
