# Upstream 1.24h fixes: triage against our 1.23ca TU8 port

Upstream range: `6bd6dec` (1.23ca) .. `3aa32ee` (1.24h), 121 commits (branch `upstream/tu6-backport`).
Policy (CLAUDE.md): stay on 1.23ca, cherry-pick fixes only. 1.24 rebuilt the hook layer (Detour_t, dependency system,
Lua API, vtable D3D hooks), so most commits are refactors or TU7 porting, not fixes we lack.

## Applied (session 1, after `7059128`)
| Upstream | What | Where |
|---|---|---|
| `dfe1968` "speedy cutscenes fix" | Turbo no longer speeds up cutscenes: the isCutscene check moved to the start of the cheat path | `DeepTurbo.cpp` detour2 |
| `0909e5a` "fix mislabel in pyro & hellbat" | enemy ids 17/18 were labelled the wrong way round | `EnemyData.hpp` |
| `0909e5a` Enemy Swapper UI | double-click an entry resets it; the misleading name label replaced | `EnemySwapper.cpp` |

## Not applicable: TU7 porting that our TU8 work already covers
`ec44fa4` HeavyDay/NoScreenShake new patterns (we compute HeavyDay's targets from rel8/rel32 and re-derived
NoScreenShake), `198bb16` EndLvlHooks exitSecretMission (static remapped to TU8), `8744764` AllStartManual (static
remapped), `cda80a9` VergilAirTrickNoSS by name (we resolve it from the TU8 method table), `179687d` ui3500 doOnClosed
+0xE (a pattern-offset quirk of their pattern; we use the exact RVA), `925f601` LDK mission manager static (remapped),
`8bcf851` controller hook address (same function on TU8, see PORTING), `fab545a`/`1b27df1` D3D hook rework (our D3D
handling is different, see PORTING infrastructure fixes), `f2c663e` REF-before-trainer init crash (ours: boot-race fixes).

## Not applicable: 1.24-only infrastructure
Dependency system (`a833454`, `0c170c5`, `840b7ab`, `9799aa4`, `b6f626c` deps part, `cda80a9` deps part), Lua API
(`7b9e733`…), AOB cache disable (`fa5e876`, ours verifies cached addresses instead), mod search/UI restyling.

## Open: needs a decision or a reported symptom
- `925f601` AllStart "guard cancel fix": 1.24 reads Dante's held style button from the player's pad input (entity
  `+0xEF0 → +0x48`, bit 0x1000) instead of `GameInput::holdframes`. Port only if guard-cancel-everything misbehaves
  (offsets would need TU8 verification).
- `775dd9d` missing `ImGui::End()` in `draw_panels`: 1.24's panel layout differs (StriVe panel); not present in ours.
- New 1.24 features (not fixes): Breaker Switcher, Hold to Mash, Doppelganger Weapons, Display Enemy HP in Orbs, No
  One Takes Damage, menu Turbo, Dante Long Barrel charge multiplier, Taunt Selector updates, reworked Enemy Spawner.
  Port only on request.

When a tester reports a 1.23ca issue, check here and in `git log 6bd6dec..3aa32ee -- src/mods/<Mod>.*` first.
