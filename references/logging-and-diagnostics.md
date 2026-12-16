# Logging and diagnostics

The log is how a mod author sees what happened in someone else's game, and how in-game tests
are checked. Both reference projects converged on the same conventions. Code:
`examples/src/logging.h`; the per-event line format is from Exhausting Combat's
`stamina/costs.cpp`.

## Contents

- Levels
- Line format
- Calculation tracing
- Hot paths
- Flushing
- Configurable level
- What to log at load
- Diagnostics for an investigation

## Levels

| Level | Use for | Examples |
| --- | --- | --- |
| `trace` | Per-frame or per-check values with their inputs; called many times per second | `[run] Player | payer: Player | perSecond=1.000 dt=0.0167 | ...`; every encumbrance check |
| `debug` | One line per discrete event with every input and the result; state changes | `[attack] ...`, `[equip] ...`, `over-encumbered: false -> true` |
| `info` | Lifecycle and state changes: config loaded/saved, hooks installed, optional plugin found, mod toggled | `config loaded from ... (0 warnings, 0 errors): ...` |
| `warn` | Recoverable problems: invalid config values, missing optional dependency | `config: [General] iLogLevel: 9 is outside 0..6; clamped to 6` |
| `error` | A feature is disabled: a hook couldn't be installed, a save failed | `Actor::CanRun: unexpected instructions at the function entry ...` |
| `critical` | The plugin won't run | `runtime 1-6-640-0 is not supported (supported: 1-6-1170-0); ... will not load` |

The level conventions are written at the top of `logging.h`, with the mod's own examples, so
contributors pick the same level for the same kind of event.

At the default level (`info`), a normal session writes only lifecycle lines and problems. At
`debug` (`iLogLevel = 1`), every event the mod reacts to produces exactly one line. That's
what makes in-game checklists ("do X, expect line Y") work.

## Line format

One line per event, in a fixed shape. Exhausting Combat's charge lines (its README documents
the format) and an EquipLoad line, with illustrative values:

```
[action] actor | payer: payer | inputs | cost <before perks> -> <after perks> | outcome
[action] actor | skipped: reason

[attack] Lydia | payer: Lydia | item=Iron Sword bash=false power=true base=9.00 weight=9.0 (x1.226) attackMult=1.414 powerMult=2.000 skill=1.000 | cost 31.200 -> 31.200 | paid
[jump] Player | skipped: god mode
[inventory-weight] Player | equipped weight 57.00 | change announced (old 46.00, delta 11.00) | game paused: false
```

- `[action]` in brackets and kebab-case, so one `grep` finds every line of a kind.
- **Names, not bare FormIDs** (`Describe(form)`: display name, `<unnamed>`, or `<none>` for null).
  The log is read by people, and load-order-dependent IDs mean nothing in someone else's game.
  Both reference projects log names only. A mod that deals in records (distributors, patchers)
  may need the editor ID or the plugin name plus local FormID as well. Add those where a name
  is ambiguous.
- **Every input that went into the result**, with its value and unit, so the result can be
  recomputed by hand from the line.
- **Before -> after** for values that something else modifies (`cost 31.200 -> 25.000` after
  perks), and **old -> new** for state changes (`can run: true -> false`).
- **Skipped work says why** (`skipped: god mode`, `already charged for this attack`). Then a
  missing line means the event wasn't detected, which is itself a finding. A pure
  `ToString(GateResult)` (`examples/src/rules/rules.h`) keeps the reasons consistent.
- **Who pays / who is affected** when that can differ from the actor (Exhausting Combat's
  `payer:` for a rider whose horse pays).
- Floats with fixed precision (`{:.2f}`, `{:.3f}`), so lines line up and diffs are readable.

A small helper per kind of line (Exhausting Combat's `LogCharge`, `LogSkipped`) keeps the format
in one place.

## Calculation tracing

For anything computed from several inputs, log the inputs and the result together, at the level
that matches how often it happens: debug for events, trace for per-frame. EquipLoad's
`DescribeWeights()` produces one fragment used by every weight-related line: equipped live and
cached, carry weight with and without perks, the actor value, god mode, mounted. Every line can
then be compared with every other.

**Log changes, not repetitions**, for checks that run every frame. EquipLoad logs the
over-encumbered and can-run results at debug only when they change (`false -> true`), and
every evaluation at trace:

```cpp
static std::atomic_bool lastResult{false}; // the check also runs on script threads
if (result != lastResult.exchange(result) && IsDebugEnabled())
{
    logs::debug("[encumbrance] Player | {} | over-encumbered: {} -> {}", DescribeWeights(...), !result, result);
}
else if (IsTraceEnabled())
{
    logs::trace(...);
}
```

## Hot paths

- Guard expensive arguments: `if (IsTraceEnabled()) { logs::trace(..., Describe(actor), ...); }`.
  spdlog skips disabled levels, but the arguments are evaluated first. `IsTraceEnabled()` and
  `IsDebugEnabled()` in `logging.h` are cheap checks on the default logger.
- Don't format strings in the hot path only to throw them away.
- A per-frame line at debug level floods the log and hides the events. Per-frame belongs at
  trace.

## Flushing

```cpp
logger->flush_on(level < spdlog::level::debug ? spdlog::level::debug : level);
spdlog::flush_every(std::chrono::seconds(1));
```

Lines at debug and above are flushed immediately. Trace is flushed at least once a second,
because per-line flushing would be too slow. Exhausting Combat found this the hard way: with
only info and above flushed, isolated attack lines stayed in the buffer and looked missing,
while per-frame trace spam flushed them in bursts.

## Configurable level

`iLogLevel` (spdlog numbers 0 trace … 6 off, default 2 info) is a normal setting. It's applied
right after the config loads, and immediately when changed in the menu (`OnChanged`, see
`configuration-and-menus.md`), so a user can switch to debug, reproduce the problem and switch
back without restarting. Its description says which level logs what and that 0 and 1 write
large logs.

## What to log at load

```
[I] my-mod v1-0-0-0
[I] runtime 1-6-1170-0 is supported
[I] config loaded from Data/SKSE/Plugins/my-mod.toml (0 warnings, 0 errors): iLogLevel = 2, bPlayerEnabled = true, ...
[I] hooks installed: IsOverEncumbered yes, CanRun yes, player update yes
[I] registered settings page with FUCK          (or: FUCK menu framework not available; settings can still be edited in ...)
[W] Perk Entry Point Extender not found: ...     (optional dependency)
[I] My Mod loaded
```

Every effective setting value, every hook with yes or NO, every optional dependency's state.
A user's first 15 lines then answer most support questions.

## Diagnostics for an investigation

- Add a diagnostic to answer a specific question, name the question in the commit and the
  checklist, and remove it when the question is answered. EquipLoad's "F3 read diagnostic" was
  removed in the round after it answered "what does the inventory menu read".
- A diagnostic must not change behaviour or read engine state from the wrong thread
  (`engine-investigation.md`).
- When a mechanism might be redundant, log whether it did anything ("already current" or
  "changed by this sync"). That line is the evidence for keeping or removing it.
