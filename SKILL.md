---
name: skse-engineering
description: Engineering standard for Skyrim SKSE plugins (C++, CommonLibSSE). Use for any work on an SKSE mod - auditing, refactoring, adding features, hooks or settings, fixing bugs, reviewing, or investigating engine behaviour - and when planning in-game tests or reporting on such work. Covers workflow, architecture, configuration and menus, hooks and runtime checks, threads, logging, unit and in-game testing, C++ conventions and build/CI.
---

# SKSE engineering

An engineering standard for SKSE plugins, distilled from two refactors (EquipLoad and
Exhausting Combat). It is guidance for judgement, not a template. Every mod has its own
runtimes, libraries, build system and history. Audit the mod first, then use the parts that
fit it.

## Principles

- **Understand before changing.** Read the code, its history and its docs before proposing
  anything. Find out why something is the way it is.
- **Preserve what works.** What the owner says works is a constraint. Improve the problems,
  keep the good solutions, and don't rewrite for style.
- **Root causes, with evidence.** Know what the engine does on the path in question (from
  disassembly or logs) before changing behaviour. No speculative fixes. A change built on a
  hypothesis must be labelled, logged and tested, and removed if the hypothesis is refuted.
- **Simplest thing that is correct.** Check whether the engine or the existing code already
  does the job before adding a mechanism. Add abstractions only when a second real use exists.
- **Correctness, maintainability, readability, performance**, in that order, over
  sophistication.
- **Small, reviewable steps.** One concern per commit; build and tests green at every commit.
- **Say what is known.** Separate what was done, what was verified (and how), what is assumed,
  and what is unresolved. Correct earlier mistakes explicitly.

## Workflow

Follow these phases (details: [references/workflow-and-reporting.md](references/workflow-and-reporting.md)):

1. **Audit** the repository on its own: purpose, supported runtimes, CommonLib fork, build
   system, dependencies and which of them are read-only, structure, configuration, menus,
   every hook and its evidence, threads, logging, tests, docs, git history. Note what the owner
   says works.
2. **Plan**: findings classified as bug, risk, maintainability or question. For each change,
   say whether it changes behaviour. Ask the owner for gameplay and compatibility decisions.
3. **Implement** in small commits. Start large refactors with characterisation tests that pin
   current behaviour.
4. **Validate**: build or syntax-check, unit tests with warnings as errors, protected files
   unchanged, an in-game checklist for what only the game can show.
5. **Report** in the fixed format: Outcome, Verification, Changes, Behaviour changes,
   Investigations, Decisions, Open issues, Corrections.

Stop and ask when a hook target can't be verified (request the disassembly: function, ID,
runtime, listing with bytes), when only the running game can answer (write the checklist item
with the deciding log line), or before anything hard to reverse.

## Never carry over project-specific assumptions

The reference projects are AE 1.6.1170-only, player-focused, built with xmake and powerof3's
CommonLibSSE, use StyyxUtils and the FUCK menu, and keep configuration in TOML. **None of that is
a rule.** For each mod, establish its own:

- supported runtimes (SE, AE, VR, GOG; one or several via CommonLibSSE-NG). Never drop support
  without the owner's decision.
- library and IDs (Address Library IDs, `REL::RelocationID`, offsets), verified for *its*
  runtimes
- build system (xmake, CMake + vcpkg), menu framework (FUCK, SKSE Menu Framework, MCM, none),
  configuration format and file names users already have
- setting names, gameplay rules, log tags, namespaces

Copy a reference pattern only after checking that the problem it solves exists in this mod,
and adapt it to the mod's conventions. Reject it where the mod's situation differs.

## Core practices

These hold for any SKSE plugin. Details are in the references.

- **Thin hooks, pure rules.** Hooks translate arguments and call in; decisions live in
  engine-independent functions that unit tests pin.
- **Hooks call the original.** When the mod is disabled or the case isn't the mod's (NPCs,
  null, other actors), return the original's result. Add to vanilla's decision rather than
  replacing it. Use the narrowest hook kind that works.
- **Verify every patch target** against the runtime's disassembly, and check prologue bytes at
  runtime before patching. Compute the trampoline size from the hooks installed.
- **Refuse unverified runtimes** at load, with a critical log line listing the supported ones.
- **Check every engine pointer**; on failure, fall back to vanilla.
- **Know your threads.** Settings that other threads read are atomics. Event sinks do only
  thread-safe work. Engine work
  vanilla drives from the main thread (actor-value notifications, HUD, movement) is deferred to
  a main-thread update.
- **One source of truth per fact.** For a mod with its own settings file: one table drives
  loading, validation, the generated shipped file (with a drift test), the menu and Reset
  Defaults.
- **Log so a stranger's log explains the session**: all settings and hook states at load; one
  line per event with every input, the result and the outcome; skipped events say why; readable
  names rather than bare FormIDs; per-frame lines at trace only.
- **Diagnostics must not change behaviour**, and are removed when their question is answered.
- **Never edit third-party code** (`extern/`, `lib/`, other mods' API headers). Wrap it.

## References

Read the reference that matches the task. Each starts with a contents list.

| Task | Read |
| --- | --- |
| Starting on a repository, planning, reporting, delivering patches | [references/workflow-and-reporting.md](references/workflow-and-reporting.md) |
| Project structure, layers, naming, where code goes | [references/architecture.md](references/architecture.md) |
| Settings, TOML, validation, the in-game settings menu | [references/configuration-and-menus.md](references/configuration-and-menus.md) |
| Writing or reviewing hooks, runtime checks, threads, plugin lifecycle, optional plugin APIs | [references/hooks-and-runtime.md](references/hooks-and-runtime.md) |
| Finding out what the engine does, engine notes, hypotheses, reading logs | [references/engine-investigation.md](references/engine-investigation.md) |
| Log levels, line format, tracing calculations | [references/logging-and-diagnostics.md](references/logging-and-diagnostics.md) |
| Unit tests, validating builds (also without Windows), in-game checklists | [references/testing-and-validation.md](references/testing-and-validation.md) |
| C++ style, safety, includes, abstractions, comments | [references/cpp-conventions.md](references/cpp-conventions.md) |
| Build system, dependencies, warnings, CI | [references/build-and-ci.md](references/build-and-ci.md) |

`examples/` holds complete, renamed code (namespace `MyMod`) taken from the two projects:
configuration, menu, plugin entry, logging, hooks, threading, rules with tests, build and CI
files, and checklist and engine-notes templates. `examples/README.md` lists where each file
comes from and what to change when adapting it. The engine-independent parts compile and their
tests pass. The engine parts are syntax-checked against CommonLibSSE.
