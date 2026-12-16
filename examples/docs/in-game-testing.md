# In-game test checklist

<!-- Template, from the format EquipLoad and Exhausting Combat converged on. Keep it in the mod's
     repository as docs/in-game-testing.md; the person testing ticks items and pastes results. -->

Unit tests cover the rules and the configuration. Everything below needs the game
(Skyrim AE 1.6.1170 — replace with the runtimes this mod supports). Set `iLogLevel = 1` in
`my-mod.toml` first (`0` adds per-frame checks); the log is
`Documents/My Games/Skyrim Special Edition/SKSE/my-mod.log`.

Each item is "do X, expect log line Y". Items marked ★ confirm or refute a hypothesis; say so
in the item. Marks: `[x]` passed, `[-]` partly, `[ ]` still to test. Results are pasted as
quotes under their item and kept, so later rounds can compare.

## Open: round 2 (commit abc1234: one line on what changed)

One sentence on what this round decides, and which log level to use.

- [ ] ★ Equip a weapon by hotkey a few times: one `[equip]` line, then
      `[sync] ... updated by the notification`. A `[W] ... set directly` line refutes the fix:
      send the lines from `[equip]` to it.
- [ ] Unchanged behaviour (spot check): slowdown and running follow the weight.

## Closed: round 1 (commit 0123abc)

- [x] Loading: `config loaded ... (0 warnings, 0 errors): iLogLevel = 2, ...` and
      `hooks installed: ...` with every hook `yes`.
> Result: one line per item, or the log excerpt that answered it.

## Standing checks (every release)

- [ ] Loading: config line with every value, every hook installed, no warnings or errors.
- [ ] Temporarily remove the runtime from `kSupportedRuntimes`: a critical line naming the
      supported runtimes, and the plugin does not load.
- [ ] Menu: every setting is shown with its tooltip; changing one logs the save on close;
      Reset Defaults restores the shipped file's values.
- [ ] Without the optional dependencies: one warning each, no errors afterwards.
