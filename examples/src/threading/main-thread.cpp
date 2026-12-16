#include "threading/main-thread.h"

namespace MyMod::MainThread
{
namespace
{
std::atomic<std::thread::id> g_mainThread{};
} // namespace

void Record()
{
    g_mainThread.store(std::this_thread::get_id(), std::memory_order_relaxed);
}

bool IsCurrent()
{
    return std::this_thread::get_id() == g_mainThread.load(std::memory_order_relaxed);
}
} // namespace MyMod::MainThread
