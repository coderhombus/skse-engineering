#pragma once

#include <cstddef>

namespace MyMod::Hooks
{
/// Trampoline space Install() needs, computed from what is installed instead of a guessed
/// constant (a guess either wastes memory or fails at runtime when a hook is added).
///  - call hook: one 14-byte absolute jump (jmp [rip] + address)
///  - prologue hook: the same jump into our function, plus a stub that runs the overwritten
///    prologue bytes and jumps back into the original (prologue bytes + 14)
///  - virtual-function hooks patch the vtable and need no trampoline space
inline constexpr std::size_t kAbsoluteJumpBytes = 14;
inline constexpr std::size_t kPrologueBytes     = 6; // the hooked prologue: push rbx; sub rsp, 0x30
inline constexpr std::size_t kCallHookCount     = 1;
inline constexpr std::size_t kPrologueHookCount = 1;
inline constexpr std::size_t kTrampolineBytes =
    kCallHookCount * kAbsoluteJumpBytes + kPrologueHookCount * (kAbsoluteJumpBytes + kPrologueBytes + kAbsoluteJumpBytes);

/// Installs every hook. Requires SKSE::AllocTrampoline(kTrampolineBytes) first.
void Install();
} // namespace MyMod::Hooks
