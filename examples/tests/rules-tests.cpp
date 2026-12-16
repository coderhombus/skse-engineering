// Characterisation tests for the pure rules. Changing an expected value here is a gameplay
// change and needs a deliberate decision, not a test update.

#include <chrono>
#include <doctest/doctest.h>
#include <limits>

#include "rules/event-deduplicator.h"
#include "rules/rules.h"

using namespace MyMod::Rules;

namespace
{
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();

ChargeFacts Player(float a_base, float a_mult)
{
    return ChargeFacts{.isPlayer = true, .godMode = false, .enabled = true, .baseCost = a_base, .costMult = a_mult};
}
} // namespace

TEST_CASE("EvaluateGate reports why a cost is skipped")
{
    CHECK(EvaluateGate(Player(10.0f, 1.0f)) == Gate::Charge);

    auto disabled    = Player(10.0f, 1.0f);
    disabled.enabled = false;
    CHECK(EvaluateGate(disabled) == Gate::Disabled);

    auto god    = Player(10.0f, 1.0f);
    god.godMode = true;
    CHECK(EvaluateGate(god) == Gate::GodMode);

    auto npcWithGodFlag     = god;
    npcWithGodFlag.isPlayer = false; // tgm only affects the player
    CHECK(EvaluateGate(npcWithGodFlag) == Gate::Charge);

    CHECK(ToString(Gate::GodMode) == "god mode");
}

TEST_CASE("Cost is never negative or NaN")
{
    CHECK(Cost(Player(10.0f, 1.5f)) == doctest::Approx(15.0f));
    CHECK(Cost(Player(10.0f, 0.0f)) == 0.0f);
    CHECK(Cost(Player(-10.0f, 1.0f)) == 0.0f);
    CHECK(Cost(Player(kNaN, 1.0f)) == 0.0f);
    CHECK(Cost(Player(10.0f, kNaN)) == 0.0f);

    auto god    = Player(10.0f, 1.0f);
    god.godMode = true;
    CHECK(Cost(god) == 0.0f);
}

TEST_CASE("EventDeduplicator merges repeats of one action per key")
{
    using namespace std::chrono_literals;
    EventDeduplicator dedup(300ms);
    const auto t0 = EventDeduplicator::TimePoint{} + 10s;

    CHECK(dedup.TryAccept(1, t0));
    CHECK_FALSE(dedup.TryAccept(1, t0 + 100ms)); // same action reported twice
    CHECK(dedup.TryAccept(2, t0 + 100ms));       // other key is independent
    CHECK(dedup.TryAccept(1, t0 + 400ms));       // window over: a new action
}
