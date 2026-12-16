# C++ conventions

Language-level conventions from both projects (C++23, MSVC, CommonLibSSE). They serve
correctness and readability. If a repository has its own conventions, follow those.

## Contents

- Formatting and includes
- Types and values
- Memory and pointer safety
- Defensive programming
- Concurrency
- Abstractions
- Comments
- Third-party headers

## Formatting and includes

- **clang-format** with the repository's `.clang-format` (the reference projects share one;
  `examples/build/.clang-format`). Format every changed file before committing. Don't reformat
  untouched files in the same commit: a formatting-only change gets its own commit.
- **Include what you use.** Each header includes the standard and project headers it needs;
  nothing relies on the precompiled header for correctness. `pch.h` holds only heavy, stable
  third-party headers (`RE/Skyrim.h`, `SKSE/SKSE.h`) to speed up builds.
- Order: in a `.cpp` the file's own header first, then library headers (`<...>`), then project
  headers (`"..."`). Within that, follow whatever the repository's clang-format produces.
  EquipLoad puts `RE/Skyrim.h` and `SKSE/SKSE.h` before the standard headers; Exhausting Combat
  puts the standard headers first. Either is fine; consistency within a repository is what
  matters.
- An include needed only for an ordering quirk gets a comment
  (`#include <SimpleIni.h> // FUCK_API.h uses CSimpleIniA without including it`).

## Types and values

- `[[nodiscard]]` on functions whose result must be used (decisions, lookups, `Get()`).
- `constexpr` for pure rules and constants; `noexcept` where a function can't throw (rules,
  getters).
- `enum class` with an explicit small underlying type (`: std::uint8_t`) for decisions and
  groups, plus a `ToString` for logging.
- Facts and options as **plain structs with designated initialisers**:
  `EncumbranceFacts{.isPlayer = true, .equippedWeight = 50.0f, .carryWeight = 300.0f}`. The call
  site names every value, and adding a field doesn't silently shift arguments.
- **Named constants** for every number with a meaning:
  `kLightestVanillaWeaponWeight = 2.0f`, `kFullEncumbranceCostShare = 0.5f`, with a comment on
  where the number comes from. Engine constants (IDs, offsets, vtable slots) are named too, or
  sit next to a comment citing their evidence.
- Floating point: decide NaN behaviour on purpose and test it (`ClampCost` maps NaN to 0, so a
  broken perk or setting can't heal; comparisons with NaN are false, so "NaN never encumbers").
  Clamp in `double` before narrowing to `float` when the input can be huge (the TOML loader).
- `std::string_view` for read-only string parameters; `std::format` for building strings.
- Fixed-width integers (`std::int32_t`, `std::uint32_t`) where size matters (settings,
  FormIDs, keys).

## Memory and pointer safety

- No owning raw pointers and no manual `new`/`delete`. Engine objects are owned by the engine:
  hold them by pointer or reference only for the duration of a call.
- Check every pointer from the engine before use (`hooks-and-runtime.md`, "Pointer safety").
  After the check, pass references.
- `ParameterRef` (`std::variant` of non-owning pointers) is a deliberate non-owning handle into
  a static table. Say so where such handles are declared.
- No `const_cast` to get around a const engine API, and no `reinterpret_cast` between engine
  types (`As<T>()`, `skyrim_cast`). `reinterpret_cast` stays only at the raw-memory boundary
  (reading prologue bytes from an address).
- Statics with non-trivial construction are function-local (`Settings& Get()`), not
  namespace-scope globals that depend on initialisation order.

## Defensive programming

- Validate at the boundaries (config file, engine pointers, other plugins' results), then trust
  values inside. `Parameter` values are always in range, so gameplay code doesn't re-check them.
- Never throw across the SKSE boundary. The config loader catches the TOML library's exceptions
  and returns diagnostics. Hook code doesn't throw.
- On anything unexpected, prefer vanilla behaviour over invented values: skip the hook, return
  the original's result, log once at the right level.
- Make "impossible" branches visible: a `switch` over an `enum class` without a `default`, so the
  compiler warns when a value is added, plus a fallback return after it.

## Concurrency

- Shared values that change are `std::atomic` (settings, flags). Say why the chosen memory order
  is enough.
- State touched by one thread only stays plain, with a comment saying which thread.
- Work that must happen on the main thread is deferred to it through a flag, never done from a
  worker or render thread (`hooks-and-runtime.md`, "Threads").
- Multi-field shared state gets a mutex, held briefly and never across engine calls.

## Abstractions

Both refactors removed more abstraction than they added. Unused utility folders, a `globals.h`,
commented-out code and unused API headers were deleted. Guidelines:

- Add an abstraction when a second real use exists or a test needs the seam, not in advance.
  Exhausting Combat's profile builder exists because there are two profiles. EquipLoad has one
  profile and no builder.
- A template earns its place when the alternative is several copies of the same code
  (`Parameter<T>`, `InstallPrologueHook<T>`). A class hierarchy for hooks or settings doesn't.
- Keep code that is unused but deliberately reserved only with a comment saying why (Exhausting
  Combat keeps `InterruptAttack` and two PEPE categories "for planned features ... so the
  category names stay stable"). Everything else that's unused is deleted. Git keeps it.

## Comments

- Comments explain **why** and **where from**: the evidence (`ghidra/can_run.md`), the
  constraint ("Atomic: IsOverEncumbered is also a Papyrus native and can run on script
  threads"), the trade-off, the assumption ("NPC update hooks receive a delta of 0, as far as
  tested").
- Doc comments (`///`) on every declaration in a header that another file uses.
- Mark assumptions and untested paths as such ("NPC jumps may use a different path
  (untested)"), so a reader knows what was verified.
- No commented-out code, no history in comments ("changed in v2"). Git has the history.

## Third-party headers

Code under `extern/`, `lib/` and other mods' API headers (`src/API/`) is never edited, even to
fix a warning. Instead:

```cpp
// Third-party header we may not modify; silence its warnings here so --werror builds work.
#pragma warning(push, 0)
#include "API/PerkEntryPointExtenderAPI.h"
#pragma warning(pop)
```

in exactly one `.cpp` (the adapter), and `/external:anglebrackets /external:W0` for headers
included with `<...>`. If a dependency has a real bug, report it upstream or pin another
commit. Don't patch it in place.
