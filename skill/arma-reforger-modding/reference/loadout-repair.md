# Arsenal loadout repair

There are two separate Workshop IDs. Use **Arsenal Loadout Repair 2**
(`E2C816A35FC64017`, project ID `ArsenalLoadoutRepairStandalone`) for ongoing
compatibility work. It requires base Arma (`58D0FB3206B6F859`) and ships its own
scripts and project metadata. The original **Arsenal Loadout Repair**
(`9BF37E1A4056D2C8`) uses Loadout Save Fix, Bacon, GRS, Minnesinger Core and
Minnesinger Gear as declared dependencies. Both repairs patch some of the same
functions. Enable one repair per session. Primary source in the toolkit is
`mods/ArsenalLoadoutRepair-Standalone/`. [Public changelog](https://reforger.armaplatform.com/workshop/E2C816A35FC64017-ArsenalLoadoutRepair2/changelog)

## Save, load and respawn

- **Missing clothing, gloves, visible magazines or a whole belt.** The old loader could stop on the first rejected or unavailable item and leave subsequent valid slots empty. Serialize actual occupied slots recursively, clear default gear that competes for saved capacity, restore attachments in native order, and continue past unavailable entries. Compare both prefab multiset and container paths.
- **Waist items disappear after a Workshop version bump.** Test with an existing save and the new package mounted, including a description-only publication. Storage component source GUIDs and numeric clothing slots can differ after a load-order or version change. Match clothing to its equipment area and use the component-class fallback only when there is one unambiguous storage candidate. Exercise both waist slots simultaneously and keep their native mount rules. The saved data format remains compatible. An item absent from the original snapshot needs to be re-equipped and saved.
- **Invalid arsenal template or save rejected by arsenal properties.** Inspect the mission's loadout manager, faction template and active arsenal restrictions independently. Faircroft 1.8 had regular US loadouts but lacked the US saved-loadout template. The patch supplies the base game's US template when the scenario has the regular US campaign roster. Use the real server validator when verifying a save.
- **Bacon restores a kit and Deploy spawns a naked or partial character.** Exercise the authoritative `DoSetPlayerLoadout` and `SCR_PlayerArsenalLoadout.OnLoadoutSpawned` callbacks. Test a death/redeploy and the editor's import separately. A passing call to the static `ApplyLoadoutString` alone leaves Deploy untested. See `BLR_PlayerArsenalLoadout.c`.
- **Personal Documents on Bacon reload.** Legacy snapshots can contain documents, including under nested storage. Version 1.0.1 skipped those copies. The live editor also creates a replacement character and transfers possession after importing gear. The normal identity manager could issue a fresh document at that handoff. Version 1.0.2 marks an imported pending character after a successful server load and consumes the mark once in `SCR_IdentityManagerComponent.OnCharacterPossessed`. Ordinary possession uses the scenario's normal identity logic. See `BLR_LoadoutIdentity.c`.

## Placement and ammo reserve

- **Bacon reports an item added and leaves it on the ground.** Check the authoritative destination, item count and vicinity when the Add request completes. Use the selected compatible slot while honoring the prefab's capacity. If every slot is full or rejects the item, fail and clear the temporary spawned item. Two accepted Adds and a third rejected Add are covered by the real network test.
- **Dragged items land in another pouch or snap back.** Test drag-to-pouch, drag-to-carrier, pouch-to-pouch, pouch-to-main cargo and pouch-to-ground. Keep the item in its source when the selected slot rejects it. Check again after the next inventory update. A GRS deferred refill can pull a spare into a slot just vacated by manual drag. Seed a spare in normal cargo and verify it stays there. Also retest chest rigs and ordinary containers.
- **A worn pouch holds a magazine that the rifle cannot find.** Placement, reserve discovery and reload are separate checks. Attachment-only storage can hold a visible item while the native reserve scan ignores it. The older dependency-based build added deposit purpose to specific Minnesinger holders. The standalone's behavior depends on native storage and magazine rules as resolved in that session. Separate non-replicated magazine templates from valid carried items.
- **Some similar magazines fit and others fail.** Exercise the 10-, 20- and 30-round Pronto FAL cases, WCS magazines, and a 60-round example in both waist and chest. Small rifle magazines can be misclassified as pistol ammo, and GRS/Minnesinger category registration can change with mounting order. A rejected TACO 10-round FAL or 2AR 60-round magazine is expected where that exact slot's native rules refuse it. In the advertised TFL order one older kit recovered four refused magazines into other eligible gear. Log where they end up and preserve native pouch capacity.

## Regression and troubleshooting workflow

1. Test one known-good and one legacy kit with nested magazines, clothing, ordinary cargo, both waist slots and vest pouches. Include one missing prefab and one changed component source GUID, then verify valid gear after those entries still loads.
2. On Faircroft, match every server mod ID and revision against `mods/ArsenalLoadoutRepair-StandaloneTests/fixtures/faircroft-tfl-revisions.json`. The advertised ordering and the alternate order with Minnesinger Core/Gear early and GRS late are both useful. Confirm which package each peer actually mounted. Use identical retail client/server builds. Mixing retail and diagnostics produced `isDevBinary` mismatch, and using two diagnostic executables still produced a script protocol checksum rejection in that test setup.
3. Test the editor's real Add RPC on a private dedicated server. An isolated loopback client has no Bohemia backend UUID for Bacon's Save/Apply RPC. Use the disposable fixture identity with Bacon's public server Save/Apply methods. The test still exercises the normal stored snapshot, character replacement, possession and client replication. Require ordinary possession to issue one document, then two consecutive Bacon handoffs to issue zero and keep both magazines. Keep this fixture setup outside production code.
4. Use both the pouch matrix and the faction arsenal audit. Count cases, native eligibility and actual destination, and record the carrier/pouch combinations you could mount. Four GRS dual M4 pouches lacked a compatible worn carrier in the existing fixtures.
5. For reports of a black character panel, reproduce from the weapon box with Bacon's weapon chooser, then change preview targets and check the first relevant client exception. The older dependency-based build stabilized the Bacon preview camera directly. Verifying the standalone camera still requires a live UI test. Verify class visibility or sealing before choosing a hook.

Keep game, scenario, and third-party editor or gear assets in their own packages.
For changes meant to remain standalone, add original code against base-game
interfaces. The test fixture may declare dependencies needed to exercise a
third-party mod. A production dependency or redistribution decision needs its
own review. FAL rifle animation/jitter work is outside the saved-kit repair.
