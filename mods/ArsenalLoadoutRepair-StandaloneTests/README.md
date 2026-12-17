# Standalone loadout repair tests

These Workbench projects run on private servers. The release project requires only base Arma Reforger. The network audit mounts Bacon, GRS and Minnesinger for testing.

The [Faircroft revision snapshot](fixtures/faircroft-tfl-revisions.json) records
the 154 advertised mod GUIDs and revisions tested on retail Reforger 1.9.0.42.
It preserves advertised order. Add the repair and the appropriate test add-on
when building the test launch list. Check the mounted revisions in the actual
server and client logs. Run the installed server from its own directory.

## Dedicated inventory tests

Pack the standalone project and `Dedicated/addon.gproj` with the toolkit's pack script. Mount both packages with the Faircroft test mod list and include `E2C816A35FC64017` and `F46320BE985AE4D2` in the add-on list. Use `-server '$faircroft18:faircroft1.8.ent'` and an isolated profile. Use the original server order in one run and the tested alternate order in another. Put Minnesinger Core and Gear early and GRS late for the alternate order. The mods' categories can change with order.

The test reads `input-0.json` and `input-1.json` in the server's `profile` directory. Use test kits with both waist slots, two Bison-mounted GRS SOFLCS pouches and a Minnesinger TACO chest placard. Include personal documents in old snapshots and a changed component source GUID in one fixture. The test saves the result of the actual deploy callback, the authoritative arsenal save, and the JSON import entry point used by editors. The Python verifier compares prefab counts and container paths and checks the run from the console log.

The optional `pouch-matrix.txt` input lists each mounted carrier and pouch as `@carrier-prefab|pouch-prefab` followed by one inventory prefab per line. The matrix compares exact slot eligibility with placement and removal, counts automatic Add mismatches and distinguishes templates that cannot replicate in multiplayer. Use `--previous-report` once per additional pouch report when replaying the full audit. Seed loadouts and game logs remain local.

```powershell
python verify_standalone_regression.py <server-profile>/profile --prepare <seed-folder> --pair-fixture <two-pouch-kit.json> --waist-report <waist-report.tsv> --matrix full --previous-report <pouch-audit.tsv>
python verify_standalone_regression.py <server-profile>/profile --verify <console.log>
```

## Bacon network and faction arsenal tests

Pack `Network/addon.gproj` with the standalone repair and the test mods mounted. Add `8E96E7BD1A128F54` to both a private dedicated server and its client. The client sends three real Bacon Add requests for the same compatible magazine to a two-slot pouch. Confirm the server replicates the first two items and the third request creates no ground item.

The server then saves the fixture and applies the preset twice with Bacon's own server actions. The isolated profile uses a disposable identity because direct local multiplayer has no backend identity. The client first checks that ordinary possession issued a document, then checks that both character handoffs keep the magazines and issue none. For a focused run, create an empty `network-only` file in the server's `profile` folder. Otherwise the server also checks the faction arsenal catalogs against worn storage fixtures and writes `dedicated-arsenal.tsv`.

Bacon's character preview requires an in-game visual check. These tests cover inventory and character possession.

## Verified Faircroft result for Workshop 1.0.2

- 521,809 carrier, pouch and magazine cases in the usual TFL test order, with zero placement failures or native Add mismatches. Of those, 1,099 tested safe rejection of templates that cannot replicate as carried items.
- 22,560 GRS waist cases in the server's advertised order, with zero placement failures. The older kit retained four magazines in other compatible storage after the original pouches refused them.
- 3,180 faction arsenal prefab references across 69 worn storage fixtures, with 215,901 placement attempts and zero failures. Four GRS dual M4 pouch variants had no compatible worn carrier in the fixture set.
- Both older kits restored with all saved gear. Deploy and preset import both ignored old document copies. Two Bacon requests filled a two-slot pouch and a third left no magazine on the ground.
- The published 1.0.1 build issued a fresh document during the first Bacon character handoff. The corrected build completed two handoffs with zero documents and both magazines still in the pouch. The preceding ordinary possession still issued one document.
- The base-game smoke test also passed native magazine transfer and an exact stock kit save/load with only the standalone repair and the dedicated test add-on.
