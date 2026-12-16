#pragma once

// From Exhausting Combat (src/stamina/rules.h). Engine-independent and unit-tested.

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace MyMod::Rules
{
/// Accepts the first event per key and rejects repeats for the same key within a time window.
/// Use it where one action can reach the plugin through more than one engine event (a jump
/// reported for both rider and horse, an attack seen by two hooks). Thread-safe, because engine
/// events arrive on more than one thread; keeps at most kCapacity keys (oldest evicted).
class EventDeduplicator
{
  public:
    using Clock     = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    using Duration  = Clock::duration;

    static constexpr std::size_t kCapacity = 16;

    explicit constexpr EventDeduplicator(Duration a_window) noexcept
        : m_window(a_window)
    {
    }

    /// True for a new event; false if the same key was accepted less than one window ago.
    /// The time is a parameter so tests can drive it.
    [[nodiscard]] bool TryAccept(std::uint32_t a_key, TimePoint a_now)
    {
        std::scoped_lock lock(m_mutex);
        Entry* oldest = &m_entries[0];
        for (auto& entry : m_entries)
        {
            if (entry.used && entry.key == a_key)
            {
                if (a_now - entry.acceptedAt < m_window)
                {
                    return false;
                }
                entry.acceptedAt = a_now;
                return true;
            }
            if (!entry.used || (oldest->used && entry.acceptedAt < oldest->acceptedAt))
            {
                oldest = &entry;
            }
        }
        *oldest = Entry{a_key, a_now, true};
        return true;
    }

  private:
    struct Entry
    {
        std::uint32_t key    = 0;
        TimePoint acceptedAt = {};
        bool used            = false;
    };

    Duration m_window;
    std::array<Entry, kCapacity> m_entries{};
    std::mutex m_mutex;
};
} // namespace MyMod::Rules
