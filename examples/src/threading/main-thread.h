#pragma once

// Knowing which thread you are on. From EquipLoad (src/weight/player-weight.cpp).
//
// Engine events and hooked functions are not all called on the main thread: hotkey equips
// dispatch TESEquipEvent on worker threads, Papyrus natives run on script threads, and the
// in-game menu runs on the render thread. Engine code that vanilla only drives from the main
// thread (actor-value notifications, movement updates, HUD messages) should only be called
// there. Code running elsewhere records what happened in an atomic and lets the next main-thread
// update (for example the player's Update hook) act on it.

#include <atomic>
#include <thread>

namespace MyMod::MainThread
{
/// Records the calling thread as the game's main thread. Call once from SKSEPluginLoad, which
/// SKSE runs on the main thread.
void Record();

[[nodiscard]] bool IsCurrent();

/// A request made from any thread and consumed once on the main thread.
class PendingFlag
{
  public:
    void Request() noexcept { m_pending.store(true, std::memory_order_release); }

    /// True once per batch of requests. Call from the main thread.
    [[nodiscard]] bool Consume() noexcept { return m_pending.exchange(false, std::memory_order_acq_rel); }

  private:
    std::atomic_bool m_pending{false};
};
} // namespace MyMod::MainThread
