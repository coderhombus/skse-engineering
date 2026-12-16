# Hooks and runtime

How the reference projects hook the engine, verify what they patch, restrict themselves to the
runtimes they were verified on, handle threads, and talk to optional plugins. Code:
`examples/src/hooks.h/.cpp`, `examples/src/main.cpp`, `examples/src/plugin-info.h`,
`examples/src/threading/`.

## Contents

- Choosing a hook kind
- The hook struct
- Calling the original
- Verifying the target
- Trampoline size
- Runtime compatibility
- Pointer safety
- Threads
- Plugin lifecycle
- Optional integrations
- Failure handling

## Choosing a hook kind

| Kind | Patches | Use when | Original callable? |
| --- | --- | --- | --- |
| **Virtual function** (`write_vfunc`) | One vtable slot of one class | The behaviour is a virtual function (`Actor::Update` slot 0xAD, `MagicCaster` slots) | Yes, returned by the write |
| **Call site** (`write_call<5>`) | One `call` instruction inside a function | One caller's use of a function should change; other callers keep vanilla | Yes, decoded from the call |
| **Prologue** (branch at entry + stub) | The first bytes of a function | Every caller should see the change, and the function has no single call site or vtable slot | Yes, through the stub that runs the copied bytes |
| **Branch without stub** (`write_branch<5>`) | Function entry | Full replacement where the original is never needed | **No**. The "original" decoded from a prologue is garbage |

Prefer the narrowest hook that does the job. A call-site hook leaves every other caller alone.
EquipLoad's container-weight hook runs inside `GetWeightInContainer` for every container and
NPC. The bug fixed there was a hook that changed the result for all of them when only the
player's should change.

A full replacement without the original is the last resort. EquipLoad's first versions
replaced `Actor::CanRun` outright and silently dropped two vanilla checks (an AI-process state
for every actor, and holding a heavy object with the grab key). Turning both into prologue
hooks that call the original restored them.

## The hook struct

The convention both projects use (and StyyxUtils' helpers expect):

```cpp
struct PlayerUpdateHook
{
    static void Call(RE::PlayerCharacter* a_this, float a_deltaTime)
    {
        if (a_this)
        {
            // mod work
        }
        func(a_this, a_deltaTime); // the original
    }
    static inline REL::Relocation<decltype(Call)> func;
};

WriteVFunc<RE::PlayerCharacter, 0, 0xAD, PlayerUpdateHook>();   // StyyxUtils
WriteCall5<JumpGetScaleHook>(REL::ID(37257), 0x17F);            // StyyxUtils
```

`WriteCall5` and `WriteVFunc` are thin wrappers around CommonLib's `trampoline.write_call<5>`
and `REL::Relocation::write_vfunc`. Without StyyxUtils, call those directly. The function
signature must match what the engine actually passes, according to the disassembly. EquipLoad
retyped a hook's parameter from `TESObjectREFR*` to `InventoryChanges*` once the disassembly
showed what the call at `+0x4E` really received.

## Calling the original

Every hook decides first whether the case is the mod's to handle. If it isn't, it returns the
original's result unchanged:

```cpp
static bool thunk(RE::Actor* a_this)
{
    if (!Config::Get().player.enabled.GetValue() || !a_this || !a_this->IsPlayerRef())
    {
        return func(a_this); // disabled, null, or an NPC: vanilla
    }
    ...
}
```

- **Disabling the mod in its settings turns every hook into a pass-through** (EquipLoad's
  `bPlayerEnabled`), so a user can rule the mod out without uninstalling it.
- **Add to vanilla rather than replacing it** when possible. EquipLoad's `CanRun` returns
  `decision == kVanilla && func(a_this)`: the mod adds its own block, and every vanilla reason
  to stop running still applies.
- When the original is called for comparison only (to log what vanilla would have decided),
  remember that calling it has side effects. See `engine-investigation.md`, "Diagnostics that
  change behaviour".

## Verifying the target

What a hook patches must be checked against the runtime's disassembly, not assumed from an ID
database or from another mod:

- the Address Library ID resolves to the function you think it does
- for a call hook: the offset lands on a `call` (`E8 rel32`) to the expected function
- for a prologue hook: the exact first bytes, and that they contain no RIP-relative operand or
  branch, since those bytes are copied and run elsewhere

**Prologue hooks verify the bytes at runtime** (EquipLoad):

```cpp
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
```

with `static constexpr std::array<std::uint8_t, 6> kPrologue{0x40, 0x53, 0x48, 0x83, 0xEC,
0x30}; // push rbx; sub rsp, 0x30` in the hook struct. If another mod already hooked the
function, or the runtime differs, the hook is skipped with an error and vanilla behaviour
stays. Copying someone else's jump into a stub would crash.

The reference projects' call hooks don't check the `E8` byte at the call site before patching.
Doing so is cheap and gives the same protection. Consider it for new call hooks, and treat it as
a suggestion that wasn't tested in these projects.

## Trampoline size

Compute it from what is installed rather than allocating a guessed 1024 bytes. Exhausting
Combat:

```cpp
inline constexpr std::size_t kCallHookCount    = 4;
inline constexpr std::size_t kBytesPerCallHook = 14;
inline constexpr std::size_t kTrampolineBytes  = kCallHookCount * kBytesPerCallHook;
```

EquipLoad adds prologue hooks, which also allocate their stub (copied bytes plus a 14-byte
jump back): `calls * 14 + prologues * (14 + prologueBytes + 14)`. Vtable hooks need no
trampoline. In `Install()`, a `static_assert` on the counts reminds whoever adds a hook to
update the size:

```cpp
static_assert(kPrologueHookCount == 2 && kCallHookCount == 1, "update the hook counts in hooks.h when adding or removing hooks");
```

## Runtime compatibility

Address Library lets a DLL load on any runtime it has IDs for, whether or not the hooks were
verified there. Both projects list the verified runtimes and refuse others
(`examples/src/plugin-info.h`, `IsSupportedRuntime` in `examples/src/main.cpp`):

```cpp
inline constexpr bool kEnforceSupportedRuntime = true;   // false only for local testing; never ship it
inline constexpr std::array kSupportedRuntimes{
    SKSE::RUNTIME_SSE_1_6_1170,
};
```

On an unlisted runtime the plugin logs a critical line naming the supported runtimes and
returns `false` from `SKSEPluginLoad`. Adding a runtime means verifying every hook on it
first, then adding it to the list.

The reference projects target one AE runtime, because that's what the owner plays and
verified. That's a property of those projects, not a rule. A mod built on CommonLibSSE-NG
for several runtimes uses `REL::RelocationID(seID, aeID)` (and `REL::VariantID` /
`REL::VariantOffset` where VR differs), verifies each target on every runtime it claims, and
enforces that list the same way. Its runtime check may compare against several versions or
ranges. Never remove runtime support a mod
already has without the owner's decision.

## Pointer safety

- Check every engine pointer a hook receives before dereferencing it, and every pointer
  returned by a lookup (`GetSingleton()`, `As<T>()`, `GetEquippedObject()`,
  `currentSpell`). Exhausting Combat had a crash from an unchecked weapon
  lookup, and its refactor added a guard for every engine pointer.
- When a guard fails, fall through to the original or do nothing. Never invent a value.
- Use `As<T>()` / `skyrim_cast` for engine casts, never a C-style or `reinterpret_cast`
  between engine types.
- Don't `const_cast` engine objects to call a non-const getter. Find the const API or the
  engine's own function (Exhausting Combat removed one).
- Prefer references in the engine layer once a pointer has been checked
  (`void Charge(RE::Actor& a_actor)`), so the check happens once.
- Engine objects can disappear between frames. Don't keep raw `RE::Actor*` across frames.
  Store a handle (`RE::ActorHandle`) or a FormID and look it up again.

## Threads

Not everything runs on the main thread. Observed in EquipLoad's and Exhausting Combat's logs:

| Caller | Thread |
| --- | --- |
| `SKSEPluginLoad`, SKSE messages, `PlayerCharacter::Update`, most hooks | main |
| `TESEquipEvent` from hotkeys | worker threads (menu and console equips: main) |
| `Actor::CanRun` | worker threads, several times per frame |
| Papyrus natives and anything they reach (`GetActorValue`, `IsOverEncumbered`) | script threads |
| The FUCK / ImGui menu | render thread |

Consequences:

- **Settings are atomics** (`configuration-and-menus.md`).
- **Engine work that vanilla only drives from the main thread** (actor-value change
  notifications, movement updates, HUD messages) **is only done there.** Record the main thread at
  load (`examples/src/threading/main-thread.h`). Code running elsewhere sets an atomic flag, and
  the next main-thread update (the player's `Update` hook) acts on it. In EquipLoad, a weight
  change seen on a worker thread is reported by the next player update.
- **Event sinks do only thread-safe work**: look up the form, log, set a flag. EquipLoad's equip
  sink used to read UI state and an actor's cached values on worker threads; it was reduced
  to exactly this.
- State only one thread touches can stay plain data. Say so in a comment ("main thread only").
- Shared, multi-field state needs a mutex (Exhausting Combat's `EventDeduplicator`) or a design
  that avoids sharing.
- To find out which thread runs what, log the thread id. powerof3's CommonLibSSE sets the SKSE
  log pattern to `[%T.%e] [%=5t] [%L] %v`, which shows it on every line (`[14:04:06.086] [ 404 ] [D] ...`), and the table above was built from it.

## Plugin lifecycle

`examples/src/main.cpp` follows this order:

| Step | Where | Why there |
| --- | --- | --- |
| `SKSE::Init`, record main thread | `SKSEPluginLoad` | Logging is available from here; SKSE calls it on the main thread |
| Runtime check | `SKSEPluginLoad` | Before patching anything |
| Load config, apply log level | `SKSEPluginLoad` | Hooks read settings from the first frame |
| `AllocTrampoline`, install hooks | `SKSEPluginLoad` | Before the game runs the patched code |
| Detect optional plugins, register event sinks | `kPostLoad` | All SKSE plugins are loaded |
| Look up forms, register the menu | `kDataLoaded` | Forms and the data handler exist |

## Optional integrations

When the mod uses another plugin's API (Exhausting Combat: Perk Entry Point Extender, PEPE),
keep everything about it behind one adapter in `integrations/`:

- **Detect once**, at `kPostLoad`, and cache the result. PEPE's `RequestInterface()` repeats its
  lookup, and its log line, on every call when PEPE is missing.
- **Log the outcome once** at load: info when found, one warning when missing. A missing
  optional plugin isn't an error, and gameplay continues without it.
- **The adapter owns the contract**: which categories or entry points the mod uses, what the
  extra arguments mean, and how results are sanitised (`Apply` always clamps the result to
  >= 0, with NaN becoming 0, whether or not PEPE is present). The mod's own code calls
  `PerkEntryPoints::Apply(...)` and never the API directly.
- **The API header is read-only**: include it in one `.cpp`, under
  `#pragma warning(push, 0)`, so `--werror` builds work.
- **Document what users and other authors depend on**: Exhausting Combat's category strings
  are part of its public interface (perk authors target them), so they're constants with a
  comment saying so. Unused ones are kept so the names stay stable.
- Log non-success results at debug, with a readable name for each result code.

## Failure handling

| Failure | Response |
| --- | --- |
| Unsupported runtime | `critical` with the supported list; `SKSEPluginLoad` returns `false` |
| A hook target doesn't match the verification | `error` naming the hook; skip it, vanilla stays; the "hooks installed" line shows it as `NO` |
| Config unreadable | defaults, `error` diagnostic, continue |
| Optional plugin missing | one `warn`, continue without it |
| Messaging listener registration fails | `error` naming what won't initialise |
| A lookup returns null at runtime | return the vanilla result or skip; `debug` log if it's an event the user would notice |

The plugin never throws across the SKSE boundary, and nothing that can be recovered from aborts
the game.
