# Testing and validation

What can be tested without the game is unit-tested. What can't is turned into a checklist that
names the log line proving each behaviour. Code: `examples/tests/`, `examples/build/xmake.lua`
(test target), `examples/docs/in-game-testing.md`.

## Contents

- What to test where
- The test target
- Characterisation tests
- Test-driven changes
- Configuration tests
- Validating the plugin build
- Checking changes without Windows
- In-game checklists
- Before every delivery

## What to test where

| Behaviour | How |
| --- | --- |
| Gameplay decisions and formulas | Unit tests on the pure rules (`rules.h`, `formulas.h`) |
| Configuration: table, loading, validation, generated file | Unit tests (`config-tests.cpp`) |
| Engine code compiles, types and IDs used correctly | Plugin build, or the syntax check below |
| Hooks fire, engine behaves as the notes say, threads, UI | In-game checklist with expected log lines |
| Performance on hot paths | Reasoning plus trace-level logs (lines per frame), not micro-benchmarks |

Moving logic into pure functions grows the first two rows and shrinks the last one, which is
expensive and depends on the owner's time.

## The test target

- **doctest**, one `tests/main.cpp` with `DOCTEST_CONFIG_IMPLEMENT` and a custom `main` (for the
  `--write-default-config` option; see `configuration-and-menus.md`).
- The target compiles `tests/*.cpp` plus `src/config/*.cpp`, and includes rule headers. It
  **doesn't link CommonLib**, so it builds with any C++23 compiler on any OS. During its
  refactor, EquipLoad's test target was built with g++ 13 and clang 18 on Linux with `-Wall
  -Wextra -Wpedantic -Wshadow -Wconversion -Werror`.
- `set_default(false)` in xmake, so a plain `xmake` builds only the plugin. CI builds and runs
  it explicitly.
- `tests/README.md` says how to run all tests or one (`-tc="*Encumbered*"`) and what pinning
  means.

## Characterisation tests

Before refactoring code that makes gameplay decisions, pull the decisions out *unchanged* into
pure functions and pin what they do now, including odd cases:

```cpp
// Characterisation tests: these pin the encumbrance decisions as the mod made them before the
// refactor. Changing an expected value here is a gameplay change and needs a deliberate decision.
TEST_CASE("IsOverEncumbered: equipped weight against carry weight")
{
    CHECK(IsOverEncumbered(Player(301.0f, 300.0f)));
    CHECK_FALSE(IsOverEncumbered(Player(300.0f, 300.0f)));  // equal is not over
    CHECK(IsOverEncumbered(Player(0.0f, -5.0f)));           // negative carry weight (debuffs)
    CHECK_FALSE(IsOverEncumbered(Player(kNaN, 300.0f)));    // NaN never encumbers
}
```

Cover boundaries (equal values), zero, negative, NaN, max float, and every early return (NPC,
god mode, mounted). Exhausting Combat did the same for its cost formulas ("a direct
transcription of the formulas the plugin used before the refactor"). Once the formulas were
pinned, the refactor could move everything else freely.

If a pinned behaviour is a bug, fix it in its own commit: change the expectation, say so in
the commit message, and list it under "Behaviour changes" in the report.

## Test-driven changes

For a new rule or a behaviour change, write the test first from the intended behaviour, see it
fail, then implement. Where the behaviour comes from an in-game observation, the test uses the
logged values. EquipLoad tested its notification rule against "the round-4 log sequence" of
weights.

Name test cases after the behaviour, not the function: "Player defaults are canonical and NPC
defaults are identical copies", "EventDeduplicator merges repeats of one action per key".

Time-dependent logic takes the time as a parameter (`TryAccept(key, now)`), so tests don't
sleep.

## Configuration tests

`examples/tests/config-tests.cpp` covers what both projects test:

- **Table consistency**: every key, section, label and description is non-empty; keys and ImGui
  labels are unique; no `%` in descriptions; no empty comment lines; min ≤ default ≤ max; the
  value starts at the default. It also checks the **exact set of keys**, so adding or renaming a
  setting is a deliberate test change.
- **Defaults** that matter for gameplay, checked explicitly.
- **Clamping** in `SetValue`; **Reset** restores defaults.
- **Round trip**: `Serialize -> Load` with no diagnostics and identical re-serialisation.
- **Documentation**: the serialised file has `# Default: X | Valid: A to B` before each key, and
  every line is a comment, section, blank or assignment.
- **Loading**: missing keys, wrong types, integers for floats, out of range, NaN, typos, an
  unparsable file, the pre-refactor file.
- **Files**: save then load the same file; overwriting leaves no `.tmp`.
- **Drift**: the shipped release file equals `Serialize(defaults)`.

## Validating the plugin build

- Build `releasedbg` in CI on Windows for every pull request and version tag
  (`build-and-ci.md`).
- `--werror` (opt-in xmake option) treats warnings in the project's own sources as errors, with
  dependency headers compiled as external. Turn it on in CI once the code is warning-free.
- Read the build output for new warnings, even without `--werror`.

## Checking changes without Windows

SKSE plugins build with MSVC on Windows. If the work happens elsewhere (a Linux container, a
review machine), still compile every changed engine source before delivering. A syntax-only
check against the real headers catches wrong names, types, overloads, missing includes and log
format errors:

```
clang++ --target=x86_64-w64-mingw32 -std=c++23 -fsyntax-only -fms-extensions -fdeclspec \
  -Wall -Wextra -DSKYRIM_SUPPORT_AE=1 -DSPDLOG_USE_STD_FORMAT ... \
  -isystem <commonlib>/include -isystem <deps> -include shim.h -include src/pch.h src/hooks.cpp
```

What made it work for EquipLoad (powerof3 CommonLibSSE, clang 18, libstdc++ 13):

- a **shadow copy of CommonLib's headers** with its `sizeof`/`offsetof` static_asserts removed:
  the MinGW (Itanium) ABI lays classes out differently from MSVC, so the asserts fail even
  though the code is right. Everything else is checked for real.
- a **shim header** for the few MSVC standard-library names CommonLib uses that libstdc++
  doesn't put in `std::` (`std::sqrtf` and similar).
- **matching MSVC's `__cpp_lib_format`**: libstdc++ 13 reports `202106` although it provides
  `std::format_string`, so spdlog skips its compile-time format checks. The shim redefines it to
  `202207L` after including `<format>`. Without that, a log call with the wrong number of
  arguments passes the check and only fails on the Windows build. EquipLoad found this when a
  wrong format string passed the check.

Confirm a check catches errors by planting one (a wrong argument count, an unknown name) and
seeing it fail. Report it as "syntax-checked", never as "built".

## In-game checklists

`docs/in-game-testing.md` (template: `examples/docs/in-game-testing.md`) is the contract between
the code and whoever runs the game:

- **Each item is "do X, expect log line Y"**, with the line quoted closely enough to grep.
  "Check that running works" isn't an item.
- **Say which log level** the round needs, and why when it matters.
- **★ marks items that decide a hypothesis.** The item says which result confirms and which
  refutes it, and what to send back if it's refuted ("send the lines from `[equip]` to it").
- **Rounds**: a new section per round at the top, naming the commit it tests. Older rounds move
  down and are closed when done.
- **Results stay**, pasted as quotes under their item (with the log excerpt), so later rounds
  can compare and the history of decisions can be checked.
- **Standing checks** for every release: loading line with all values, every hook installed,
  the runtime refusal, the menu, behaviour without optional dependencies.
- Include **spot checks of unchanged behaviour** next to the new items. Refactors break things
  nobody was looking at.

## Before every delivery

1. Unit tests pass with warnings as errors (give the case and assertion counts).
2. Every changed engine source built or syntax-checked (say which).
3. `git diff <base>..HEAD --stat -- extern lib src/API <lock file>` is empty, unless changing
   them was the task.
4. The shipped config file is regenerated if defaults changed (the drift test enforces it).
5. The in-game checklist covers every behaviour change and every hypothesis.
6. The report lists what was and wasn't verified (`workflow-and-reporting.md`).
