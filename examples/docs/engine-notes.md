# Engine notes (Skyrim AE 1.6.1170)

<!-- Template, from EquipLoad's docs/engine-notes.md. One table per topic. A fact goes in only
     with its evidence; anything unconfirmed goes under "Open questions" instead. -->

What the mod relies on, with the evidence for each point. "Disassembly" refers to the files
in `ghidra/` (or wherever the mod keeps them); "log" to results in `docs/in-game-testing.md`.

## Weights

| Fact | Evidence |
| --- | --- |
| The `InventoryWeight` actor value (0x1F) is a per-actor cached base value: `GetBaseActorValue` looks it up first and only computes it on a miss, so a cached value is returned until the entry is removed. | Disassembly `GetBaseActorValue` (ID 38464); log: live equipped 9, actor value still 50 |
| Equipped ammunition never counts towards equipped weight (the item's form type `0x2A` is skipped before its weight is read). | Disassembly `GetEquippedWeight` (ID 16126), `CMP byte ptr [RCX+0x1A],0x2A` |

## Threads

| Fact | Evidence |
| --- | --- |
| Hotkey equips dispatch `TESEquipEvent` on worker threads; menu and console equips on the main thread. | Log: `[equip]` lines on threads 528-548, everything else on 384 |

## What each hook still does

| Hook | Responsibility | Still needed? Why |
| --- | --- | --- |
| `Actor::IsOverEncumbered` | Decide with the live weight | Yes: vanilla reads the cached value, which can lag (perks: 50 cached vs 9 live) |

## Open questions

### Short title of the question

What was observed (with log excerpt or address), the explanations that fit, and which test or
disassembly would tell them apart. Move it to a table above once answered, and say which
explanation was wrong.
