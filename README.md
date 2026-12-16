# skse-engineering

**Version 1.0.0** · [Changelog](CHANGELOG.md) · [Maintaining and releasing](MAINTAINING.md)

A versioned Claude skill holding the engineering standard for Skyrim SKSE plugins:
workflow, architecture, configuration and menus, hooks and runtime safety, engine
investigation, logging, testing, C++ conventions and build/CI. It's distilled from the
refactors of **EquipLoad** (`er-equipload`, branch `phase-3`) and **Exhausting Combat**
(`refactor/phase-3`): what was actually implemented, tested and learned, not the original
plans.

The skill is written to adapt to each mod. It tells Claude to audit a repository first and to
use only the patterns that fit it.

## Contents

```
SKILL.md                 core instructions (loaded when the skill is used)
references/              detailed guidance, read on demand
  workflow-and-reporting.md   phases, audit checklist, report format, delivery
  architecture.md             layers, layout, naming, single sources of truth
  configuration-and-menus.md  table-driven settings, TOML store, menu integration
  hooks-and-runtime.md        hook kinds, verification, runtimes, pointers, threads, integrations
  engine-investigation.md     evidence, disassembly, engine notes, hypotheses, reading logs
  logging-and-diagnostics.md  levels, line format, tracing, flushing
  testing-and-validation.md   unit tests, build checks without Windows, in-game checklists
  cpp-conventions.md          formatting, safety, concurrency, abstractions, comments
  build-and-ci.md             xmake, dependencies, warnings, CI, CMake equivalents
examples/                complete renamed source, tests, build files and doc templates
maintenance/             check-examples.sh (compiles the examples and runs their tests)
MAINTAINING.md           versioning rules, release process, quality checklist
CHANGELOG.md
```

## Installation

The repository root is the skill folder: `SKILL.md` sits at the top. Claude Code finds a skill
at `.claude/skills/<name>/SKILL.md` in a project, or at `~/.claude/skills/<name>/SKILL.md` for
every project on the machine. The folder name should be `skse-engineering`, matching `name:` in
`SKILL.md`.

### In a mod repository (git submodule, pinned to a release)

```
git submodule add https://github.com/coderhombus/skse-engineering.git .claude/skills/skse-engineering
git -C .claude/skills/skse-engineering checkout v1.0.0
git add .gitmodules .claude/skills/skse-engineering
git commit -m "Add skse-engineering skill v1.0.0"
```

The superproject records the exact commit, so the mod keeps that version until you update it
on purpose. Cloning the mod needs `--recurse-submodules` (or `git submodule update --init`
afterwards).

### For yourself, in every project

```
git clone https://github.com/coderhombus/skse-engineering.git ~/.claude/skills/skse-engineering
git -C ~/.claude/skills/skse-engineering checkout v1.0.0
```

A personal skill with the same name takes precedence over a project's copy, so don't install
both if projects pin different versions.

### Checking it is loaded

Run `/skills` in Claude Code. `skse-engineering` should be listed. It's also used automatically
when a task matches its description (work on an SKSE plugin), or explicitly with
`/skse-engineering`.

## Updating and switching versions

In a mod repository:

```
cd .claude/skills/skse-engineering
git fetch --tags
git checkout v1.1.0          # or any tag or commit
cd -
git add .claude/skills/skse-engineering
git commit -m "Update skse-engineering skill to v1.1.0"
```

Read the [changelog](CHANGELOG.md) before moving to a new major version. To go back, check out
the earlier tag the same way. `git submodule status` shows which commit each project uses.

## Versioning

[Semantic Versioning](https://semver.org): `MAJOR.MINOR.PATCH`, tags `vX.Y.Z`. In short:
**major** when the skill would make Claude act differently on the same task in a way a project
could object to (a removed or reversed rule, a changed report format), **minor** for new
guidance or examples, **patch** for corrections and clarifications. Details:
[MAINTAINING.md](MAINTAINING.md).

## Provenance and licensing

The guidance is new text. Code in `examples/` is adapted from the two projects:

- From **EquipLoad** (GPL-3.0 with a modding exception): `src/config/*`, `src/menu/*`,
  `src/hooks.*`, `src/threading/*`, `src/main.cpp`, `src/plugin-info.h`, `src/logging.h`,
  `src/pch.h`, `tests/main.cpp`, parts of `tests/config-tests.cpp`, `build/*`.
- From **Exhausting Combat** (Styyx Source Available License v1.0, which allows viewing,
  studying and modifying for personal use and sharing source changes, and restricts public
  redistribution of derivative works in binary form): `src/rules/event-deduplicator.h`, the
  profile-builder approach in `src/config/settings.cpp`, parts of `tests/config-tests.cpp`.

This repository has **no license file yet**. The owner decides that, taking the terms above
into account. Until then, treat it as private.
