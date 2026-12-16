# Workflow and reporting

How work on an SKSE mod is run, from the first look at the repository to the report. EquipLoad
was refactored over many review rounds in this workflow. Exhausting Combat was refactored with
the same audit-first approach.

## Contents

- Phases
- Auditing a repository
- Planning
- Implementing
- Validating
- Reporting
- Delivering changes
- When to stop and ask

## Phases

1. **Audit**: read the repository before proposing anything (checklist below).
2. **Plan**: list findings and the proposed changes, ordered by risk and dependency. Mark
   each one: bug fix, behaviour change, refactor (no behaviour change), or investigation.
3. **Implement** in small batches, one concern per commit, each building and passing tests.
4. **Validate** each batch: build or syntax check, unit tests, protected files unchanged,
   and an in-game checklist for whatever only the game can show.
5. **Report** what was done and what is still open, in the fixed format below.

The phases repeat. In-game results start the next round: compare them with the expected
log lines, update the engine notes, decide, then implement the next batch.

Large refactors start with **characterisation tests**: pull the existing decisions into pure
functions *unchanged* and pin their current behaviour with tests before anything else moves
(EquipLoad commit "Tests: pin encumbrance rules before refactoring"; Exhausting Combat "Add
engine-independent stamina formulas and rules with unit tests"). Every later commit can then
show it didn't change gameplay by accident.

## Auditing a repository

Every repository is audited on its own terms. Nothing from another mod is assumed. Record
the answers; they decide which reference patterns apply.

| Area | Questions |
| --- | --- |
| Purpose | What does the mod change in the game? For whom: the player, NPCs, both? What has the owner said is working and must not change? |
| Runtimes | Which Skyrim runtimes (SE 1.5.97, AE 1.6.x, VR, GOG) are supported, and which were the hooks actually verified on? Is there a runtime check at load? |
| Library | Which CommonLib fork and commit (powerof3, CommonLibSSE-NG, alandtse/VR, ...)? Address Library IDs or offsets? `RELOCATION_ID` / `REL::RelocationID` for multi-runtime? |
| Build | xmake, CMake + vcpkg, other? Lock file? CI? How are dependencies pinned (submodules, packages)? |
| Dependencies | Third-party headers in the tree (`src/API/`, `extern/`, `lib/`): which are read-only? Optional runtime dependencies (other plugins' APIs)? |
| Structure | Namespaces, file layout, where hooks live, where game logic lives, globals, header/source split |
| Configuration | Format (TOML, INI, JSON, MCM via Papyrus), file location, who writes it (menu, user, MCM), validation, defaults in code vs file |
| Menus | SKSE Menu Framework, FUCK, MCM Helper, none? |
| Hooks | Each hook: kind (call, branch, prologue, vtable), target ID/offset, whether the original is still called, what it replaces, the evidence it's correct |
| Threads | Which threads reach each hook and event sink? Shared state between them? |
| Logging | Logger setup, levels, whether the level is configurable, flushing |
| Tests | Any? What is testable without the game? |
| Docs | README, in-game test notes, engine notes, disassembly notes, TODOs. Which of them are authoritative? |
| History | `git log` for why things are the way they are, earlier attempts and reverted changes |

Classify each finding: **bug** (with the evidence), **risk** (could break: unchecked
pointers, unverified hooks, data races), **maintainability**, or **question for the owner**.
Don't fix during the audit.

Notes from other tools or earlier sessions (summaries, LLM-written notes) are leads, not
evidence. In EquipLoad a summary file of the disassembly had a wrong function name and a
wrong conclusion. The disassembly itself was the source of truth, and the summary was
corrected against it.

## Planning

- Preserve what works. If the owner says a behaviour works ("the over-encumbered message is
  right", "running is right"), it is a constraint. Changes around it need a reason.
- Prefer the simplest change that fixes the root cause. Before adding a mechanism (a sync, a
  cache, a thread hop), check whether the engine already provides one. EquipLoad replaced a
  direct actor-value write with the engine's own change notification once the logs showed why
  the write had been needed.
- Separate decisions that are the owner's (gameplay, supported runtimes, NPC support, file
  names users already have) from engineering ones. Ask about the former. Decide the latter
  and explain.
- A behaviour change gets its own commit and its own line in the report.

## Implementing

- One concern per commit. The commit message says what changed, why, and which evidence
  supports it (a disassembly file, a log line, a test).
- Keep the build and tests green at every commit, so any commit can be checked out, bisected
  or reverted.
- Never edit vendored or third-party code (`extern/`, `lib/`, API headers from other mods).
  Wrap it instead (see `cpp-conventions.md`, "Third-party headers").
- Diagnostics added to answer a question are removed once the question is answered (EquipLoad
  removed its UI-state probe after the round that answered it). Diagnostics that explain
  normal behaviour stay.
- A fix built on a hypothesis is labelled as such in code, commit and checklist, together
  with the log line that will confirm or refute it. If it's refuted, it's removed (see
  `engine-investigation.md`).

## Validating

Per batch, as far as the environment allows:

1. Build the plugin, or at least compile every changed source (`testing-and-validation.md`
   describes a syntax check that works without Windows).
2. Build and run the unit tests with warnings as errors.
3. Check that protected paths are unchanged: `git diff <base>..HEAD -- extern lib src/API`.
4. Write or update the in-game checklist: each item says what to do and which log line to
   expect.
5. Re-read the diff as a reviewer would.

State plainly which of these ran. "Compiles" isn't "tested in game".

## Reporting

A fixed format, so the owner can scan any round the same way. Sections with nothing to say
are written as "None".

| Section | Contents |
| --- | --- |
| **Outcome** | One or two sentences: what this round achieved, and whether the main question is answered |
| **Verification** | What was run (build, syntax check, unit tests with counts, protected-file check) and what was not (in-game) |
| **Changes** | Per commit: hash, title, what and why |
| **Behaviour changes** | Every change a player could notice, including fixed bugs. "None" for pure refactors |
| **Investigations** | Questions examined, the evidence, and the conclusion (confirmed, refuted, open) |
| **Decisions** | Choices made with their reasons and the alternatives rejected |
| **Open issues** | What is unresolved, what needs disassembly or in-game testing, and the checklist items for it |
| **Corrections** | Anything an earlier report got wrong, stated plainly with the corrected version |

Separate the four kinds of statement: done (in the code), verified (by a named check), assumed
(not checked, with the reason it's believed), and unresolved. Corrections matter. EquipLoad's
round-8 report retracted the round-6 reading of a log, and that correction is what led to the
right fix.

## Delivering changes

Use whatever the owner works with. Without push access, deliver both:

- a **git bundle** of the new commits on top of the owner's last commit
  (`git bundle create out.bundle <base>..<branch>`), applied with
  `git fetch out.bundle <branch>:<branch>`
- **patches** (`git format-patch <base>..<branch>`), applied with `git am --keep-cr`

Before sending, apply the patches to a fresh checkout of the base and compare the result with
the bundle: the two trees must match (`git rev-parse HEAD^{tree}`).

## When to stop and ask

- A hook target, offset or structure layout can't be verified from what's available: ask
  for the disassembly of the function (name, ID, the instructions around the call site).
- A question only the running game can answer: write the checklist item with the exact log
  line that decides it, and ask for the log.
- Gameplay or compatibility decisions: present the options with trade-offs and a
  recommendation.
- Anything destructive or hard to reverse: removing a setting users already have, renaming the
  config file, dropping a runtime.
