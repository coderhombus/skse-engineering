# Engine investigation

How to find out what the engine actually does before changing a mod's behaviour, and how to
keep what was learned. Most of the hard problems in EquipLoad were engine behaviour that the
code had guessed wrong: a cached value, a missing notification, events on unexpected threads.
They were solved by evidence, not by trying fixes.

## Contents

- Evidence first
- Sources of evidence and their weight
- Asking for disassembly
- Engine notes
- Hypotheses
- Reading logs correctly
- Diagnostics that change behaviour
- Worked example: the stale InventoryWeight

## Evidence first

Before changing behaviour, be able to say:

1. what the engine does on the path in question (functions, IDs, what calls what)
2. what the mod currently does to that path
3. which observation shows the problem (a log excerpt, a user report with steps)
4. why the change fixes the cause and not just the symptom

If one of these is missing, the next step is getting it (disassembly, a diagnostic log line,
an in-game test), not a fix.

## Sources of evidence and their weight

| Source | Weight | Notes |
| --- | --- | --- |
| Disassembly of the exact runtime (Ghidra / IDA listing with addresses and bytes) | Authoritative for what the code does | Decompiler output is a reading aid; check it against the listing for anything that matters (flags, offsets, call targets) |
| In-game log from the current build | Authoritative for what happened | Only for the paths and conditions the test covered |
| CommonLib headers (names, layouts, IDs) | Strong, not infallible | Layouts and IDs are community-maintained. Verify the ones a hook depends on |
| Other mods' source | A lead | Their runtime and assumptions may differ |
| Notes, summaries, earlier reports (including LLM-written ones) | A lead | EquipLoad's summary of its own disassembly had a wrong function name and conclusion, and was corrected against the listing |

Code comments and docs cite their evidence: `ghidra/can_run.md`, "round-5 log, 11:27:10",
"`CMP byte ptr [RCX+0x1A],0x2A` at `0x1402365AC`".

## Asking for disassembly

If the environment has no disassembler or game binary, ask the owner for exactly what's
needed:

- the function, by Address Library ID and runtime ("ID 37453, AE 1.6.1170")
- listing *and* decompiler output, with addresses and instruction bytes
- for a call hook, the instructions around the offset; for a prologue hook, the first ~16
  bytes
- the callers or callees that matter ("what calls 38489", "the function at `+0x68` of the
  `ActorValueInfo`")

Keep what you receive in the repository (EquipLoad has `ghidra/*.md`), so later rounds and
reviewers can check the reasoning. Treat that folder as read-only evidence.

## Engine notes

`docs/engine-notes.md` (template: `examples/docs/engine-notes.md`) records every engine fact
the mod relies on, as a table of **fact | evidence**, grouped by topic. EquipLoad's has
weights, notifications, the inventory bottom bar, menus and timing, threads, and "what each
hook still does".

- A fact goes in only with its evidence. Anything unconfirmed goes under "Open questions",
  with the explanations that fit and the test that would decide between them.
- When a question is answered, move it into a table and say which explanation was wrong.
- Code comments point to the notes rather than repeating them.
- A "what each hook still does" table (hook | responsibility | still needed and why) keeps
  simplification honest. A hook or mechanism is removed when the table says what now covers its
  job, with evidence, and never on the assumption that it's probably redundant.

## Hypotheses

A fix based on an unconfirmed explanation is allowed only when all of the following hold:

- it's labelled as a hypothesis in the code comment, the commit message and the checklist
- it comes with a log line that shows whether it fired, and a checklist item that says which
  result confirms it and which refutes it
- the existing safety net stays in place until the hypothesis is confirmed

When the result comes back, act on it. EquipLoad's round 6 added a forced cache invalidation
for "a worker thread re-caching an old value". The round-6 log showed the invalidation never
fired and the stale value appeared anyway, so round 7 removed it. The cause turned out to be
something else (below).

When an expensive mechanism looks redundant, keep it and **log whether it changed anything**
("already current" or "changed by this sync"). EquipLoad's equip sync logged that on every run.
After several rounds, the logs showed exactly which equips still needed it (19 of 19 weapon and
torch equips), and that evidence pointed to the real fix.

When replacing a mechanism, keep the old one as a **logged fallback** for a round: run the new
path, check the result, use the old path only if it failed, and log that at warning level.
A clean in-game round then justifies removing the fallback.

## Reading logs correctly

Two traps that each cost EquipLoad a round:

**Nested calls log out of order.** A log line written *after* a call returns appears *after*
every line logged inside that call. In EquipLoad the sync's line (`... 16 -> 27 | changed by
this sync`) was written after its `SetActorValue` returned. Everything logged during
`SetActorValue` appeared before it: the engine's notification, the movement update, our hook
announcing 16 -> 27. Read top to bottom, it looked as if the new weight had been announced
and then reverted. In fact all of it happened inside the sync. To avoid this:

- log the input of an operation before it runs when ordering matters, or log "begin/end"
- know which of your hooks can run inside which engine calls (notification sinks call back into
  hooked functions)
- before drawing a conclusion from the order, check which call each line came from

**Absence of a line means something only if the line would have been written.** A debug-level
"value changed" line says nothing about reads that didn't change the value. EquipLoad added
trace-level lines for agreeing reads specifically to tell "no read happened" from "a read
happened and agreed".

## Diagnostics that change behaviour

Logging must not change what's being observed:

- **Calling the original for comparison has side effects.** EquipLoad's trace branch called
  vanilla `IsOverEncumbered` to log "vanilla would say". That reads `GetActorValue`, which can
  recompute and cache a value, so at trace level the weight was recomputed every frame. Use
  the log level whose side effects don't interfere with the check (EquipLoad's round-8
  checklist says "use iLogLevel 1, not 0"), or compute the comparison without engine calls.
- **Reading engine state from the wrong thread** (UI state, caches) to log it is itself a
  thread-safety problem.
- Compute expensive arguments only when the level is enabled (`if (IsTraceEnabled())`).

## Worked example: the stale InventoryWeight

EquipLoad makes only equipped items count towards carry weight. The investigation, in short:

1. **Symptom**: after equipping in the inventory, the bottom bar showed the old weight until
   the menu closed.
2. **Disassembly** showed `InventoryWeight` is a cached per-actor value. On a cache miss the
   engine recomputes it through `GetWeightInContainer`, which the mod hooks. Vanilla
   `GetInventoryWeight` sends an actor-value change notification after each recompute, and the
   notification's sink removes the cached entry. The mod's hook bypassed that function, so
   nothing removed the entry.
3. **Fix**: the hook does what vanilla does and sends the notification when the weight changes.
4. **Thread check**: the hook is also reached from Papyrus and worker threads, so the
   notification (which runs movement and HUD code) is only sent on the main thread. Other
   threads defer to the next player update.
5. **Remaining symptom**: an equip-event sync still corrected the value after every weapon or
   torch equip by hotkey. The first hypothesis (a worker-thread read re-caching the old value)
   got a labelled fix, which the next log showed never fired. A trace-level log then showed
   *no* weight read at all between the equip and the sync, which ruled out the second one too
   (the engine writing the old value back). Vanilla
   weapon equips don't change inventory weight, so the engine never recomputes it.
6. **Simplification**: the sync now reports equips through the same notification as every
   other change, with the old direct write kept as a logged fallback. The in-game round
   confirmed it (one notification per equip, the fallback never ran).

Each step was a separate round with its own checklist, and steps 5 and 6 include a correction
of the earlier reading.
