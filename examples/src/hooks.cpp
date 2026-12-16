// The three hook kinds used by the reference projects, each calling the original function.
//
// The Address Library IDs, the call offset and the prologue bytes below are real for Skyrim AE
// 1.6.1170: EquipLoad verified them against disassembly. They are NOT valid for other runtimes,
// and the hook bodies only illustrate the structure. Verify every target of your own hooks.
//
// Hooks stay thin: translate engine arguments, gather facts, call a pure rule, log, and return.

#include "hooks.h"

#include <RE/Skyrim.h>

#include <SKSE/SKSE.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <styyx-utils.h>

#include "config/settings.h"
#include "logging.h"
#include "threading/main-thread.h"

namespace MyMod::Hooks
{
namespace
{
using Prologue = std::array<std::uint8_t, kPrologueBytes>;

MainThread::PendingFlag g_refreshRequested; // set from any thread, consumed in the player update

// 1. Prologue hook: replaces the start of a function and keeps the original callable.
//    Actor::IsOverEncumbered. Vanilla decides for the player only; the mod's decision applies
//    only when the feature is on, and every other case gets the original.
struct IsOverEncumberedHook
{
    static constexpr REL::ID kID{37453};
    static constexpr Prologue kPrologue{0x40, 0x53, 0x48, 0x83, 0xEC, 0x30}; // push rbx; sub rsp, 0x30

    static bool thunk(RE::Actor* a_this)
    {
        if (!a_this || !a_this->IsPlayerRef() || !Config::Get().player.enabled.GetValue())
        {
            return func(a_this);          // not ours to decide: vanilla
        }
        const bool result = func(a_this); // replace with the mod's rule
        if (IsTraceEnabled())
        {
            logs::trace("[encumbrance] {} | over-encumbered: {}", Describe(a_this), result);
        }
        return result;
    }
    static inline REL::Relocation<decltype(thunk)> func;
};

// 2. Call hook: replaces one call instruction inside a function. Typed with the argument the
//    call really receives (here InventoryChanges::GetInventoryWeight, called at
//    TESObjectREFR::GetWeightInContainer + 0x4E), which the disassembly shows.
struct GetInventoryWeightHook
{
    static float Call(RE::InventoryChanges* a_changes)
    {
        const float weight = func(a_changes);
        auto* player       = RE::PlayerCharacter::GetSingleton();
        if (a_changes && player && a_changes->owner == player)
        {
            g_refreshRequested.Request(); // may run on any thread: defer engine work
        }
        return weight;
    }
    static inline REL::Relocation<decltype(Call)> func;
};

// 3. Virtual-function hook: PlayerCharacter::Update (vtable 0, slot 0xAD) runs every frame on
//    the main thread, which makes it the place to act on requests from other threads.
struct PlayerUpdateHook
{
    static void Call(RE::PlayerCharacter* a_this, float a_deltaTime)
    {
        if (a_this && g_refreshRequested.Consume())
        {
            logs::debug("[refresh] {} | requested since the last update", Describe(a_this));
        }
        func(a_this, a_deltaTime);
    }
    static inline REL::Relocation<decltype(Call)> func;
};

/// Branches the function's entry to T::thunk and makes T::func run the original. Refuses when
/// the entry bytes are not the verified prologue (another runtime, or another mod hooked it).
template <class T>
bool InstallPrologueHook(const char* a_name)
{
    const REL::Relocation<std::uintptr_t> target{T::kID};
    if (std::memcmp(reinterpret_cast<const void*>(target.address()), T::kPrologue.data(), T::kPrologue.size()) != 0)
    {
        logs::error("{}: unexpected instructions at the function entry (another mod may hook it); hook not installed, vanilla applies", a_name);
        return false;
    }
    StyyxUtil::HookUtils::hook_function_prologue<T, kPrologueBytes>(target.address());
    return true;
}
} // namespace

void Install()
{
    using StyyxUtil::HookUtils::WriteCall5;
    using StyyxUtil::HookUtils::WriteVFunc;

    const bool overEncumbered = InstallPrologueHook<IsOverEncumberedHook>("Actor::IsOverEncumbered");
    WriteCall5<GetInventoryWeightHook>(REL::ID(19703), 0x4E);
    WriteVFunc<RE::PlayerCharacter, 0, 0xAD, PlayerUpdateHook>();
    static_assert(kPrologueHookCount == 1 && kCallHookCount == 1, "update the hook counts in hooks.h when adding or removing hooks");

    logs::info("hooks installed: IsOverEncumbered {}, inventory weight yes, player update yes", overEncumbered ? "yes" : "NO");
}
} // namespace MyMod::Hooks
