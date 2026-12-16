# Changelog

All notable changes to this skill. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and versions follow [Semantic Versioning](https://semver.org) as defined in
[MAINTAINING.md](MAINTAINING.md).

## [Unreleased]

## [1.0.0] - 2026-12-16

First stable release, extracted from EquipLoad (`phase-3` at a0d0075) and Exhausting Combat
(`refactor/phase-3` at 94b6cc8).

### Added

- `SKILL.md`: principles, phased workflow, the rule against carrying over project-specific
  assumptions, core practices, and an index of references.
- References: workflow and reporting, architecture, configuration and menus, hooks and runtime,
  engine investigation, logging and diagnostics, testing and validation, C++ conventions,
  build and CI.
- Examples: table-driven configuration with TOML store, generated release file and tests; FUCK
  settings menu; plugin entry point with runtime check; logging header; prologue, call-site and
  vtable hooks with byte verification and computed trampoline size; main-thread deferral;
  pure rules with characterisation tests; event deduplicator; xmake, CI, clang-format and
  clangd files; in-game checklist and engine-notes templates.
- `maintenance/check-examples.sh` to compile the examples and run their tests.
- `MAINTAINING.md`: versioning rules, release process, quality checklist.

[Unreleased]: https://github.com/coderhombus/skse-engineering/compare/v1.0.0...HEAD
[1.0.0]: https://github.com/coderhombus/skse-engineering/releases/tag/v1.0.0
