# Architecture

How the reference projects are organised, and why. The layout fits small and medium SKSE
plugins (a few thousand lines). Adapt names and folders to the mod. The separation of
responsibilities is the part worth keeping.

## Contents

- Layers
- Layout
- Namespaces and naming
- Single sources of truth
- Global state
- When not to use this

## Layers

```
SKSEPluginLoad / messaging (main.cpp)
        │
hooks.cpp, event sinks ──► engine layer (feature/*.cpp): reads RE:: objects, gathers facts,
        │                   applies results, logs
        ▼
pure rules (feature/rules.h, formulas.h): no RE/SKSE includes, unit-tested
        ▲
configuration (config/): parameter table, TOML store, no RE/SKSE includes, unit-tested
```

- **Hooks are thin.** A hook translates engine arguments, checks whether it applies
  (feature enabled, right actor), calls into the engine layer and returns. With no decision
  logic in `hooks.cpp`, reading it shows every place the mod touches the game.
- **The engine layer** turns engine objects into plain facts (`struct ChargeFacts { bool
  isPlayer; float cost; ... }`), calls a rule, applies the result and logs it with its inputs.
- **Rules are pure.** Functions of plain values (`constexpr` where possible), no `RE::`
  types, no logging, no globals. They hold the gameplay decisions, so they are what tests pin.
  Example: `examples/src/rules/rules.h`.
- **Configuration is engine-independent** too, so loading, validation and the generated file
  are tested on any machine (`configuration-and-menus.md`).

The test target compiles only `config/*.cpp` and the rule headers. If a rule needs an `RE::`
type, the split is in the wrong place: pass the value the rule needs instead.

## Layout

```
src/
  main.cpp              SKSEPluginLoad, runtime check, config load, hook install, messaging
  plugin-info.h         plugin name, display name, supported runtimes
  pch.h                 heavy third-party headers only
  logging.h             level conventions, SetLogLevel, IsTraceEnabled, Describe()
  hooks.h / hooks.cpp   every hook, trampoline size
  config/               parameter.h, settings.h/.cpp, config-store.h/.cpp
  menu/                 settings-menu.h/.cpp (generated from the parameter table)
  <feature>/            rules.h (pure), <feature>.h/.cpp (engine layer)
  integrations/         adapters around optional third-party plugin APIs
  API/                  third-party API headers, read-only
tests/                  doctest: main.cpp, config-tests.cpp, rules-tests.cpp
release/                the shipped config file, generated from the parameter table
docs/                   in-game-testing.md, engine-notes.md
```

Exhausting Combat split its former `stamina-manager` into `actor-context` (who acts, who pays,
which item) and `costs` (one function per action). EquipLoad split its inline hook code into
`hooks.cpp` and `weight/player-weight.*`. A file should hold one responsibility, named after
what it does, not after a pattern ("manager", "utility", "helpers").

**Header/source split.** Declarations and short inline functions in the header, everything else
in the `.cpp`. A `.cpp` is never `#include`d. EquipLoad had a `.cpp` both included into
`main.cpp` and compiled on its own. Each header includes what it uses and doesn't rely on the
precompiled header.

## Namespaces and naming

- One top-level namespace per mod (`EquipLoad`, `ExhaustingCombat`), one nested namespace per
  folder (`EquipLoad::Config`, `ExhaustingCombat::Stamina`). File-local helpers go in an
  anonymous namespace.
- File names in `kebab-case`; types and functions in `PascalCase`; locals in `camelCase`;
  parameters prefixed `a_` (as in CommonLibSSE, so mod code reads like the library it calls);
  members `m_`; globals `g_`; constants `k`. If the repository already has a convention,
  follow it.
- Name things after what they mean in the game: `GetTotalCarryWeight`, `ChargeJump`,
  `IsExemptForLowMaxStamina`. Avoid `Handle`, `Process`, `Manager`.
- Engine function names come from the disassembly or CommonLib. If one was misnamed in notes,
  correct the name everywhere at once (EquipLoad renamed `WornArmorChange` to
  `WornArmorChanged` in code and docs together).

## Single sources of truth

Each fact is defined once, and everything else is derived from it or tested against it:

| Fact | Defined in | Derived or checked |
| --- | --- | --- |
| Every setting: key, section, default, range, label, tooltip, menu group | `config/settings.cpp` | TOML loader, generated release file (test fails on drift), menu widgets, Reset Defaults |
| Plugin name | `xmake.lua` `mod_name` | `plugin-info.h` `kName` (comment ties them; the FUCK menu uses it) |
| Supported runtimes | `plugin-info.h` | Runtime check at load, critical log line listing them |
| Trampoline size | `hooks.h` named constants | `static_assert` on hook counts in `Install()` |
| Gameplay decisions | `rules.h` | Unit tests |
| Engine facts the mod relies on | `docs/engine-notes.md` with evidence | Code comments point there instead of repeating it |

Where two copies can't be avoided (a DLL name in `xmake.lua` and in code), a comment at both
places names the other, or a test compares them.

## Global state

- Settings: one process-wide `Settings& Get()` returning a function-local static (constructed
  on first use, so there are no static-initialisation-order problems).
- Mutable state that is shared between threads is `std::atomic`, or lives on one thread only
  and is documented as such (`hooks-and-runtime.md`, "Threads").
- No `globals.h` collecting unrelated variables. Each global sits in the anonymous namespace of
  the one file that owns it, behind functions.

## When not to use this

- A tiny plugin (one hook, no settings) doesn't need `config/`, `menu/` or a rules header.
  Keep the runtime check and logging, and add structure when a second responsibility appears.
- A mod whose configuration lives in an ESP and MCM (Papyrus) reads its settings from game
  forms or globals at runtime. The table-driven TOML store doesn't apply, though a pure-rules
  layer still does.
- If a mod already has a working structure that differs from this, keep it. Don't reorganise
  without a concrete problem to solve (duplicated logic, untestable decisions, files mixing
  unrelated responsibilities).
