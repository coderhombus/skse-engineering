# Configuration and menus

A table-driven configuration: every setting is declared once, and loading, validation, the
shipped file, the in-game menu and Reset Defaults are all derived from that declaration. Both
reference projects use it. EquipLoad's version adds atomic values and a single change hook,
Exhausting Combat's adds profile builders. The complete code is in `examples/src/config/`
and `examples/src/menu/`, with tests in `examples/tests/config-tests.cpp`.

## Contents

- Why table-driven
- The parameter
- The table
- Loading and validation
- Serialising and saving
- The shipped file and the drift test
- Menu integration
- Applying changes
- Renaming and migrating settings
- Alternatives

## Why table-driven

Both mods started with settings spread over a config class, a menu file and a hand-written
TOML file. The bugs this caused:

- Exhausting Combat: entries missing from the shipped TOML (fixed by hand before the
  refactor), and support for a separate custom TOML file next to the base file.
- EquipLoad: a REX store whose `Save()` truncated and rewrote the file in place, a second
  `-custom.toml` read on load that nothing wrote and that would override menu changes, and
  type mismatches that fell back to defaults silently.

With one table, a new setting is one entry, and its TOML key, menu widget and documentation
can't disagree.

## The parameter

`Parameter<T>` (`examples/src/config/parameter.h`) holds a `ParameterSpec<T>`:

```cpp
template <class T>
struct ParameterSpec
{
    std::string section;     // TOML table, dotted for nested tables ("Costs.Player")
    std::string key;         // TOML key ("fPlayerCostMult")
    std::string label;       // menu label; ImGui "##suffix" keeps ids unique across groups
    std::string description; // menu tooltip and TOML comment
    T defaultValue{};
    T minValue{};
    T maxValue{};
    Group group        = Group::General;
    bool visibleInMenu = true;
};
```

plus the current value, which:

- **is always in range**: `SetValue` clamps, and the loader validates. Gameplay code reads
  values without re-checking them.
- **is a `std::atomic<T>` with relaxed ordering** (EquipLoad). The menu writes from its render
  thread while hooks read from the main and script threads. Exhausting Combat used a plain `T`
  and relied on x64 not tearing the store, which is still a data race in C++. On x64, relaxed
  loads and stores of `bool`/`float`/`int32_t` compile to the same plain moves, so the atomic
  costs nothing. A `static_assert(std::atomic<T>::is_always_lock_free)` keeps it that way.
  Relaxed ordering is enough because each setting is independent and a value one frame old is
  harmless. If several settings must change together, they need a lock or a snapshot, not
  this.

Supported types are `bool`, `float` and `int32_t`, iterated through
`using ParameterRef = std::variant<BoolParameter*, FloatParameter*, IntParameter*>`. Add a type
only when a setting needs it (an enum stored as `int32_t` with a range works for most
choices).

The atomic makes `Parameter` non-copyable and non-movable. Aggregate initialisation and
returning prvalues still work, thanks to C++17's guaranteed copy elision.

## The table

`examples/src/config/settings.h/.cpp`. Settings are grouped in plain structs
(`GeneralSettings`, `ActorProfile`) inside one `Settings`, constructed with designated
initialisers so every field of every spec is named at the point of definition.

- `Settings::All()` lists every parameter in file and menu order. It's the only list, and the
  loader, serialiser, menu and reset all iterate it.
- `Settings& Get()` returns a function-local static.
- Naming in the reference projects: a type prefix on the key (`b` bool, `f` float, `i` int) and
  the actor type in the key (`fPlayerCostMult`), because users edit the file by hand.

**Repeated groups: build them, don't copy them** (Exhausting Combat). When the player and
NPCs have the same settings, one `ProfileDefaults` struct holds the canonical defaults and a
`MakeProfile(names)` function builds each copy with its own section, key infix and label
suffix. A test checks that the NPC defaults equal the player's. EquipLoad has one profile and
no builder; a builder is worth it from the second copy on.

**Hidden settings.** `visibleInMenu = false` keeps a setting loadable and saved but out of the
menu (Exhausting Combat hides multipliers for features that are not implemented yet). Use it
sparingly, and say in the description why it's hidden.

**Descriptions** are both the tooltip and the TOML comment:

- one line per `\n`, no empty lines, no trailing newline
- **no `%`**: the FUCK menu passes tooltips to ImGui as printf-style format strings, so
  "50% at" is read as a conversion (Exhausting Combat). A test enforces it.
- say what the value does and what the extremes mean ("1.0 keeps the base cost, 0 makes
  everything free"), and when a change takes effect

## Loading and validation

`LoadFromString` / `LoadFromFile` (`examples/src/config/config-store.cpp`) reset everything to
defaults, then apply the file. They return a `LoadReport` of diagnostics instead of logging,
so the store needs no engine and tests can inspect the result:

| Input | Result | Severity |
| --- | --- | --- |
| missing key | default | Info |
| wrong type | default (an integer is accepted for a float) | Warning |
| NaN or infinity | default | Warning |
| out of range | clamped | Warning |
| unknown key or section | ignored (catches typos and outdated keys) | Warning |
| file does not parse | every setting at its default | Error |
| file missing | defaults (it is created on the first save) | Info |

`main.cpp` logs every diagnostic at its severity and then one line with **every effective
value** (EquipLoad), so a user's log answers "what was the mod configured to do?". Exhausting
Combat logged only the counts.

Load the configuration **before installing hooks**, because hooks read settings from the first
frame. Apply the log level right after loading, so the load diagnostics themselves follow the
configured level.

## Serialising and saving

`Serialize(settings)` writes the full document: a header explaining where the file is read and
how invalid values are handled, then every section with every setting preceded by its
description, `# Default: X | Valid: A to B`, and its value. Floats always carry a decimal
point (`1.0`), so they stay TOML floats.

`SaveToFile` writes to `<file>.tmp` and renames it over the target, so an interrupted save
never leaves a truncated file. On failure the old file is untouched and an error string is
returned.

**One file** for both loading and saving. Both projects removed their "custom" override files:
a second file that silently wins over the first makes menu changes appear lost.

## The shipped file and the drift test

`release/<mod>.toml` is not written by hand. It's `Serialize()` of the defaults, written by
the test binary:

```
my-mod-tests --write-default-config release/my-mod.toml
```

A test compares the shipped file with `Serialize(defaults)` and fails if they differ (it reads
the file through a `MY_MOD_SOURCE_DIR` define set by the build, and strips `\r` for CRLF
checkouts). To change a default you change the table, regenerate, and commit both. A
default can't change in one place only.

## Menu integration

`examples/src/menu/settings-menu.cpp` is the FUCK menu framework version (via StyyxUtils'
`FUCKUtil` widgets). The structure carries over to other menu frameworks:

- **Widgets are generated from the table**: one `DrawWidget` overload per parameter type, and
  `DrawGroup(group)` draws every visible parameter of a group in table order. A new setting
  needs no menu code.
- **Save on close, only when something changed**: an `std::atomic_bool m_dirty` set by any
  widget change or Reset Defaults, exchanged in `OnClose()`. That avoids rewriting the file
  every time the menu is opened.
- **Reset Defaults** calls `Settings::ResetToDefaults()`, then the change hook for every
  parameter, then marks dirty.
- **Missing framework**: if the menu framework isn't installed, log at info level where the file
  can be edited instead, and carry on.
- Labels need unique ImGui ids: a `##suffix` per group (`"Enabled##player"`,
  `"Enabled##npc"`), checked by a test.
- The plugin name passed to the framework must match the DLL name (`plugin-info.h` `kName`).

## Applying changes

Most settings are read where they're used, so a change takes effect on the next read. A few
need an action at the moment they change, such as the log level. EquipLoad routes every change
through one function:

```cpp
/// Applies settings that must take effect the moment they change, not only on the next read.
void OnChanged(const void* a_parameter)
{
    auto& settings = Config::Get();
    if (a_parameter == &settings.general.logLevel)
    {
        SetLogLevel(settings.general.logLevel.GetValue());
    }
}
```

The widget path and Reset Defaults both call it, so they can't diverge. Exhausting Combat
handled the log level inside the int widget and again in Reset Defaults.

A change that needs engine work on the main thread (EquipLoad's enable toggle, which
rewrites an actor value) is noticed in a main-thread update by comparing with the last seen
value, not executed from the menu thread.

## Renaming and migrating settings

- Before the first release, renaming is free: the old key loads as "unknown setting ... ignored"
  with the default. A test with the old file documents this.
- After release, users have files with the old key. Either keep the old key, or read it as a
  fallback for the new one with an info diagnostic, and say in the changelog which key
  replaced which. Never change the meaning of an existing key silently.
- Changing the config file's name or location is a compatibility decision for the owner.

## Alternatives

| Alternative | When it fits | Why the reference projects didn't use it |
| --- | --- | --- |
| INI via SimpleIni / `CSimpleIniA` | Mods with a few flat settings, existing INI users | No types, no nested sections. Still workable with the same table approach |
| REX TOML settings store | Quick setup | In EquipLoad: silent fallbacks, in-place truncating save, a separate custom file |
| MCM (Papyrus + ESP) | Mods that already ship an ESP and want the familiar MCM | Needs Papyrus and an ESP. Settings live in globals or a JSON via MCM Helper |
| JSON (nlohmann) | Data-heavy configuration (lists of forms, per-item rules) | Can't hold comments, so the file can't document itself |

The table-driven idea carries over to each: one declaration per setting, everything else
derived from it.
