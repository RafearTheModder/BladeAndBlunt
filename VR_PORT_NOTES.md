# VR Port Notes

Branch `vr`: colinswrath/BladeAndBlunt `1-7-Update` at `cc02944`, for Skyrim VR 1.4.15.
The DLL in the Nexus 4.0.6 archive is byte-identical to the one committed in `cc02944` (it reports version 4.0.1).
RafearTheModder's `FixStaminaJump` fixes were re-applied by hand.

**Loads in game (2026-12-30): all hooks installed, all records found, 7717 weapons adjusted, all sites patched in memory. 4.0.6.1 also
played fine in the headset with AVG and Lexicon.** 4.0.6.2 (injury fixes) has only been run headless. See "Untested" and the checklist.

## Build

Run `build_vr.bat`. Output: `contrib/PluginReleaseVR/skse/plugins`. The SE/AE presets are unchanged.

## Hooks (checked against a decrypted SkyrimVR.exe 1.4.15)

| Hook | SE ID | VR | Check |
|---|---|---|---|
| Player update | 35565 | +0x33 (SE 0x1E) | `E8` to 68163 |
| Actor update | 36357 | +0x6D3 | `E8` to 36452. Only installed with TrueHUD |
| Scale patch | 37013 | +0x1A | `E8` to 19238 |
| Armor rating | 42842, 37605 | +0x114, +0x7C | Own VR stub, writes HitData at the VR stack offset |
| Shield power attack scaling (`hitDataPop`) | 42842 | +0x635 | Own VR stub, see below |
| Block cap | 42842 | +0x650 | Reads fBlockMax |
| Absorb cap | 37792 | +0x53 | Expected bytes match |
| Stagger formula | 34188 | +0x61 | `E8` |
| Arrow release | 41778 | +0x133 | `E8` to 17693 |
| Attack / block stamina | 25863, 25864 | function start | Replaced whole |
| Animation events | PlayerCharacter vtable[2] | | RTTI matches |

**hitDataPop**: `main` uses the wrong SE ID (34188); `1-7-Update` corrects it to 42842. Upstream still installs the hook only
on AE. VR has a clean site, so it is included. The VR stub also passes the fifth argument (blocked with weapon), which the AE stub
appears not to set. It checks the bytes first and logs an error instead of patching if they differ.

**VR Address Library errors.** These two IDs point at the wrong settings, so this build uses raw offsets:

| ID | Library gives | Correct |
|---|---|---|
| 505023 | `fVATSDOFRange` (300) | `fBlockMax` (0.75), 0x1E9DCE0 |
| 505721 | `fObstacleUpdateDeltaWhenUnknown` (5) | `fPlayerMaxResistance` (85), 0x1EA0620 |

Blade and Blunt VR 1.0.2's source uses the same IDs, so it very likely caps block at 300% and absorb at 5%.

The armor and block stubs were run outside the game against the real VR bytes: 210 cases, 0 wrong.

## Other VR changes

- Active effects are read with a visitor instead of `GetActiveEffectList` (crashes in VR), also for the ethereal check.
- TrueHUD is optional. No TrueHUD: no stagger bar and no actor update hook.
- Missing records stop the game with a message and are listed in the log, instead of crashing later.
- Actor update hook returns the float the game expects.
- The log is written (CommonLib's logger setup is AE-only). It is now `BladeAndBlunt.log`; 1.0.2 wrote `BladeAndBluntVR.log`.

## Actor Value Generator

4.0 is built around Actor Value Generator (AVG). It adds named values (InjuryResist, StaggerPoints...) that stand in for unused
vanilla ones. B&B VR runs with or without it. Without it:

- DLL: for an unknown name the game returns 164, one past the last actor value, and upstream then reads outside the table, on
  injury rolls. The VR build falls back to the alias: ShieldPerks for InjuryResist, Variable10 + 5 for StaggerPoints.
- Plugins: the records themselves refer to the vanilla values, so without AVG all plugins share them directly:

| AVG name | Vanilla value | Set by | Read by |
|---|---|---|---|
| InjuryResist | ShieldPerks | Adamant | DLL |
| StaggerPower | Variable01 | Mundus | B&B |
| StaggerResist | Variable02 | Adamant | B&B, Starfrost |
| MagickaResist / StaminaResist | Variable05 / 06 | Adamant | B&B |
| StaggerPoints | Variable10 | B&B | stagger bar |

In this load order only Triumvirate's water totem also uses one of them (ShieldPerks, on its own totem). That scan covered effects,
perks, spells, enchantments, potions, idles, races and NPCs, not quests, packages or scripts.
`BladeAndBlunt_AVG.toml` does nothing without AVG and can stay.

What is lost without AVG: very little in this load order. The game (37787) always applies magic resistance to resisted effects and
adds the effect's own resistance on top. AVG changes that second value for 44 effects:

- 37 sun effects: no difference, because nothing here gives actors SunResist.
- 7 magicka and stamina enchantment effects (Thaumaturgy, VAE Reborn): targets with Adamant's Bastion should take less, and do not.

### Using AVG in VR

No port is needed: the official AVG 2.6.2.2 (Nexus 84743) and Lexicon 0.6.8.1 (153176) load and work in Skyrim VR. Confirmed in game on
2026-12-30. Checked by disassembly as well:

- Both export SKSEPlugin_Query. AVG picks virtual slot 0x11A for InitValues on VR (the public 2.3.6 source still writes 0x118).
- Every hook site they use matches the VR exe.
- Of 20 sites compared in the running game with the full load order, 19 were unpatched. Inventory Injector Improved already hooks the
  console call (52065 +0xE2) that Lexicon also hooks; both use a call hook, so they should chain.
- B&B VR asks the game for the value names each time, so it uses AVG's values as soon as AVG is there. AVG's numbers start at 165; the
  "unknown" answer the fallback looks for is 164.

Test on a separate save (AVG stores data in saves):

1. Install Lexicon (with LexiconSKSE.esl), then AVG. Keep BladeAndBlunt_AVG.toml from B&B 4.0.6.
2. The game reaches the main menu with no Lexicon or AVG error box. ActorValueGenerator.log ends its setup with "Hooks installed."
3. Console, before damage: `player.getav StaggerPoints` gives 5. `player.getav InjuryResist` gives a number, not an unknown value error.
4. With Bastion active, `player.getav StaminaResist` and `MagickaResist` rise by 50.
5. Repeat injuries, staggers, spell casting, skill gains and save/load.

The fallback plugin for the 7 effects was not needed and was not finished.

## 3.8.3 to 4.0.6

541 records against 374, new master HearthFires, header 1.71 with ESL flag as before. Needs Skyrim VR ESL Support, as 3.8.3 did.

- **Do not continue a 3.8.3 save expecting it to be clean.** IDs 000001-000006 now hold different records (000002 was the
  controller spell and is now a perk) and ADA176 changed from keyword to perk. The archive's own note only calls 4.0.0 -> 4.0.x
  safe mid-game.
- Removed: MAG_BleedControllerPerk (000830), 000804-000807, 00083E, 000846, 000857, 000895, 0008B7, 0008B8, 0008CA, 0008D4, 0008D7,
  keyword ADA177, perk ADA518.
- Shared perks with a new meaning: ADA511, 514, 516, 517, 521, 522, 523. No later plugin in this load order overrides any of them.
- New loose third-person stagger animations. No conflicts found in the tested load order.
- Every record the DLL needs exists in 4.0.6. No broken references inside the plugin.

**AdamantBlade.esp** (from Adamant 6.0.9): all seven B&B records it uses exist, including 00002D and 00008D.

**Later plugins overriding shared records** (none is a removed or reused ID):

| Plugin | Records |
|---|---|
| Starfrost | 11: injury chances and effects, keywords |
| Mundus | 7: 6 keywords, perk ADA524 |
| Apocalypse | 3 keywords |
| Hand to Hand | AttackSpeedControllerVariable (same value) |
| NPC_Regen_Nerfed | fCombatStaminaRegenRateMult |
| NPC Spell Variance | one combat style |

**SPID/KID**: only B&B's own DISTR.ini refers to it. `Perk = ADA215~Update.esm` has no `0x`; check the SPID log.

## Injuries (4.0.6.2)

**Health penalty was applied twice with SMI: fixed.** SMI applies it with Survival on or off once B&B has told it to; B&B only stood
back while Survival was on. Now B&B stands back whenever SMI applies it, using SMI's own test: MAG_InjuriesSMOnly (00088E) is 0 and
MAG_InjuriesAndRest (00083F) is not. With `bEnableInjuriesOnlyWithSM = true` SMI applies nothing, so B&B does it.

**Very low health.** SMI lowers maximum health without giving back damage. Just before an injury from a hit, B&B now restores what SMI
is about to take. Current health is higher by that amount for up to half a second. Injuries added by the console or by other mods are
not covered.

**Cooldown between levels.** The DLL now keeps its own timer: at least 60 s from 1 to 2 and 180 s from 2 to 3, in unpaused game time.
It is saved, cleared when the injury is healed, and also started by injuries that something else adds. A save from an older version
starts with no cooldown. Waiting, sleeping and fast travel do not shorten it.

The old cooldown effects work with Starfrost too. All three injury spells share a message effect
(00085F-000861) whose script casts cooldown 1 (00084E), or cooldown 2 (000851) for levels 2 and 3. It only runs while the player is in
combat, so an injury added from the console out of combat never gets one. MAG_Injury01_Script no longer uses its cooldown property.
Both effects are still checked as well. They start again with each new fight, as in the original mod.

The limit per attacker (kInjuryCooldownMs) is 3 s in name only: older rolls are removed after 1 s. That is upstream code, not changed.

Headless results, 2026-12-30 (SMI 1.7.0 + VR DLL, Starfrost 2.0, AVG 2.6.2.2, Lexicon 0.6.8.1; 110 health, new character):

| Setup | Loss at injury 1/2/3 | After healing |
|---|---|---|
| SMI, Survival on | 10 / 25 / 50% | full |
| SMI, Survival off | 10 / 25 / 50% | full |
| SMI, `bEnableInjuriesOnlyWithSM = true`, Survival on | 10 / 25 / 50% | full |
| SMI, `bEnableInjuriesOnlyWithSM = true`, Survival off | none | full |
| No SMI (its DLL replaced by an empty one) | 10 / 25 / 50% | full |

- Injury 2 shows as 25.5% at 110 health: 27.5 is rounded to 28.
- Save and reload with an injury: same maximum health and remaining cooldown, also when the save holds B&B's own share of the penalty.
- Very low health: at 2500/20000, an injury that takes 2000 left 2481. At 46000/200000, one that takes 50000 left 42557. The player lived.
- Cooldown, Starfrost active, chance 100%, constant hits, old cooldown effects dispelled: 1 to 2 took 62.9 s and 2 to 3 took 174 s.
  The game's summed frame times ran fast there, so the timer is now capped at real time. On the final build 1 to 2 took 61.4 s.
  **2 to 3 was not timed again**; it should be just over 180 s.
- Healing in the middle of a fight: the next injury is level 1, and the cooldown starts over.
- AVG: InjuryResist keeps its value through save and reload. StaggerPoints drops when hit and recovers.
- The first two rows and the low health figures were measured before the real-time cap, which only touches the timer.

Survival Mode is switched with global 000828 in ccQDRSSE001-SurvivalMode.esl. SMI resets 000826 from it, so setting 000826 does not last.

## Other mods

- **PLANCK** calls the attack stamina function B&B replaces, so it uses B&B's costs. Its shove, grab and yank costs are separate.
- **Poached Bugs VR 0.7.1**: `drawnBowDetection` (needed for bow drain) hooks the same call as the player update and should chain.
  It covers bows only, so crossbow drain may not start. `perkEntryMultipleSpellsApplication = true` must stay on.
- **Survival Mode Improved** takes over the injury health penalty (see "Injuries").
- **Starfrost** wins the injury records by design.
- **HIGGS**: no shared hooks found.
- **Perk Entry Point Extender**: not needed. The two `GROUP__` perks are not used by anything.
- **Attack speed**: VR treats a WeaponSpeedMult of 0 or less as normal speed. The low-stamina slow (75%) should work. The extra 25% attack
  slow on staggered targets has no effect at full stamina; the movement slow is separate.

## Install

The VR package holds only the DLL and PDB (`BladeAndBluntVR-4.0.6.2-dll-only-test.zip`). Everything else comes from the original mod.

1. Copy the MO2 profile, or at least back up saves.
2. Install Blade and Blunt 4.0.6 with its own installer, and pick options there.
3. Install the VR zip and let it win over 4.0.6.
4. Disable Blade and Blunt 3.8.3 and Blade and Blunt VR 1.0.2.
5. Start a new game. Leave `AdamantBlade.esp` off for the first run.

This DLL needs exactly the 4.0.6 plugin records. A later 4.x may need a rebuild; missing records stop the game with a message.

### Installer options

The module plugins are unchanged since 3.8.3, so some no longer match 4.0.6.

| Option | In VR | Why |
|---|---|---|
| No sneaking cost | Good choice | Removes the 4 stamina/s while sneaking and moving, keeps the rest. Still matches 4.0.6 |
| No jumping cost | Optional | Removes the 8 stamina cost; the short regen pause stays. Still matches |
| No swimming cost | Leave off | Removes 4 stamina/s. Still matches |
| No sprinting changes | Leave off | Puts the vanilla-style drain back at 8, but the 4.0.6 armor weight costs still apply on top |
| No casting changes | Leave off | Outdated: 4.0.6 has a second regen penalty (00004F) the module does not remove |
| No power attack changes | Avoid | Outdated: replaces MAG_StaminaControllerPerk with an old version and drops most 4.0.6 rules. Meant for Ordinator |

`bEnableSneakStaminaCost = false` in BladeAndBlunt.ini also works, but removes the whole sneak spell, including its movement noise effect.

## In-game checklist

1. `BladeAndBlunt.log`: "Block power attack VR hook installed", "armor rating VR hook installed", "Bash hook installed", "Forms loaded".
   "TrueHUD not found" is normal. No other errors; 002EDE "(optional)" may be listed.
2. SPID log: no errors for BladeAndBlunt_DISTR.ini.
3. **Injury rolls**: take repeated hits below 50% and 25% health (the chance below 75% is 0 by default). No crash; an injury appears sooner
   or later, and takes 10% off maximum health. At least a minute passes before it becomes 25%, then three before 50%. Rest cures it.
4. Block with a shield at high skill: some damage always gets through (75% cap). Repeat against power attacks, with shield and with weapon.
5. With armor over the cap (`player.modav damageresist 2000`), hits still do sensible damage.
6. Stamina: power attack, bash, block, jump, sprint, sneak and swim cost stamina. With PLANCK, swings cost it once, not twice.
7. Hold a drawn bow: stamina drains, and stops on release. Then try a crossbow (may not drain).
8. Stagger an enemy, parry with a weapon, and time a shield block: stagger and slow apply and wear off. No repeated stagger lock.
9. At zero stamina: slower attacks and movement, back to normal after recovery.
10. Same losses with Survival on and off, and after save and reload.
11. Fight a group of NPCs for several minutes; mount a horse and sprint; save, quit and load.
12. Enable `AdamantBlade.esp`: check Perfect Parry and Deadly Bash.

## Untested

Injury 2 to 3 timing on the final build, injuries at 90% health and InjuryResist 100 on the final build (passed on 4.0.6.1, code not
changed), enemy stagger in fights, whether 3.8.3 saves survive, how the Poached Bugs and PLANCK hooks chain at run time, crossbow drain,
the new stagger animations on VR skeletons, and all behaviour that relies on shared vanilla values in place of AVG.
