# Maintaining and releasing

This skill is a product that projects pin and depend on. Changes are deliberate, versioned
and recorded.

## Versioning rules

Versions are `MAJOR.MINOR.PATCH` ([Semantic Versioning](https://semver.org)), tagged `vX.Y.Z`.
The "public interface" of a skill is how it makes Claude behave on a task. A version number says
how much that can change for a project that updates.

| Change | Version | Examples |
| --- | --- | --- |
| Claude would act differently on the same task in a way a project might object to | **MAJOR** | Removing or reversing a rule; changing the report format or the workflow phases; renaming the skill or a reference file that projects link to; changing the description so the skill triggers on different tasks |
| New guidance or capability that existing projects can ignore | **MINOR** | A new reference or section; a new example; a new alternative (e.g. CMake equivalents); widening a rule with a new case |
| Corrections and clarifications that don't change intended behaviour | **PATCH** | Fixing a wrong claim, a broken link or path, a typo, an example that didn't compile; rewording for clarity |

If unsure between two levels, pick the higher one.

## Making a change

1. One concern per commit. The commit message says what changed and why: which project,
   commit, log or disassembly the new guidance comes from.
2. Add an entry under `## [Unreleased]` in `CHANGELOG.md` (Added / Changed / Fixed / Removed).
3. Run the quality checklist below for the parts you touched.

New guidance must come from something that was **implemented and verified** in a real mod
(code that shipped, a test, an in-game result, disassembly). Ideas that weren't tried go in as
"options to consider", clearly labelled, or not at all.

## Releasing

1. Run the full quality checklist.
2. Decide the version from the changelog entries (rules above).
3. In `CHANGELOG.md`, rename `[Unreleased]` to `[X.Y.Z] - YYYY-MM-DD`, add a new empty
   `[Unreleased]`, and update the comparison links.
4. Update the version line at the top of `README.md` and any version in the install commands.
5. Commit: `Release vX.Y.Z`.
6. Tag with an annotated tag: `git tag -a vX.Y.Z -m "skse-engineering vX.Y.Z"`, and push the
   branch and the tag.

Tags are never moved or deleted after they're pushed: projects pin them. A broken release is
fixed by a new patch release.

## Quality checklist

Run before every release (v1.0.0's results are recorded below):

- [ ] `SKILL.md` frontmatter is valid: `name` matches the folder name (kebab-case, at most 64
      characters), `description` at most 1024 characters with no angle brackets, no other
      `SKILL.md` anywhere in the repository. (Anthropic's `skill-creator` ships
      `scripts/quick_validate.py` for this.)
- [ ] `SKILL.md` stays short (well under 500 lines) and links every reference file.
- [ ] Every path mentioned in `SKILL.md`, `README.md`, `references/` and `examples/README.md`
      exists.
- [ ] `maintenance/check-examples.sh` passes with g++ and clang (tests green, release file
      current).
- [ ] Engine examples changed since the last release are compiled against CommonLibSSE, either
      by building a test mod or with the syntax check in `references/testing-and-validation.md`.
- [ ] Every claim about the reference projects still matches their code or history. Cite the
      commit when adding one.
- [ ] Nothing project-specific is stated as a rule: read `SKILL.md` and the references with a
      different mod in mind (SE/AE/VR, CMake, no menu, MCM-configured, Papyrus-native-only) and
      check that each rule either holds or says when it applies.
- [ ] No duplicated guidance between references. Each topic has one home, and other files link
      to it.
- [ ] `/skills` in Claude Code lists the skill when installed as `.claude/skills/skse-engineering`.

## v1.0.0 validation record

| Check | Result |
| --- | --- |
| Frontmatter | `quick_validate.py`: valid; description 433 characters |
| Paths | Every referenced path checked by script: all exist |
| Host-compiled examples | g++ 13.3 and clang 18 with `-Werror`: 12 test cases, 161 assertions pass; release file current |
| Engine examples | `main.cpp`, `hooks.cpp`, `menu/settings-menu.cpp`, `threading/main-thread.cpp`, config sources: clang 18 syntax check against CommonLibSSE a11cc72 and StyyxUtils fd1ee11, 0 errors, 0 warnings. Not built with MSVC |
| Claims | Checked against EquipLoad a0d0075 and Exhausting Combat 94b6cc8 (code and commit messages) |
| Different-mod review | Read against a hypothetical CommonLibSSE-NG, CMake + vcpkg, SE+AE+VR plugin that only adds Papyrus natives and is configured through an MCM. Reworded before release: "settings are atomics" applies to settings other threads read; the settings table applies to mods with their own settings file; logging names instead of FormIDs allows editor IDs or plugin + FormID where names are ambiguous; multi-runtime IDs (`RelocationID`, `VariantID`/`VariantOffset`) and runtime lists with several versions. Already covered: no-hook plugins (rules and logging still apply), CMake equivalents, MCM and INI as configuration alternatives, script threads for Papyrus natives |
| Discovery | Layout matches Claude Code's documented skill locations; `/skills` not run here (no Claude Code CLI in the build environment) |
