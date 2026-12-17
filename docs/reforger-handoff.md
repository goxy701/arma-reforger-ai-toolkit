# Arma Reforger modding handoff

Start here when continuing the loadout repair or combined single-player preset.
The toolkit is the source of record. The maintained downloader lives in its
[own repository](https://github.com/goxy701/arma-reforger-mod-downloader).

## Loadout repair

- The active project is [`ArsenalLoadoutRepair-Standalone`](../mods/ArsenalLoadoutRepair-Standalone/README.md). Its project ID is `ArsenalLoadoutRepairStandalone`. The public item is **Arsenal Loadout Repair 2**, GUID `E2C816A35FC64017`. Version **1.0.2** was published and the backend download matched the tested `data.pak` SHA-256. Its source and tests are in [commit `2ffea39`](https://github.com/goxy701/arma-reforger-ai-toolkit/commit/2ffea397e10eee62c4a9dcc0c8f70106b622270f). [Workshop changelog](https://reforger.armaplatform.com/workshop/E2C816A35FC64017-ArsenalLoadoutRepair2/changelog)
- The [original dependency-based project](../mods/ArsenalLoadoutRepair/README.md) is kept under GUID `9BF37E1A4056D2C8`. Its archived source is 1.0.11. It has editor-specific and prefab-specific patches that help explain the standalone design. Select one repair per session. The original has a category registration collision with RHS Status Quo.
- The [loadout troubleshooting reference](../skill/arma-reforger-modding/reference/loadout-repair.md) covers the first missing-item and invalid-template reports through the belt, FAL magazine, Deploy, and Bacon identity regressions. The [regression projects](../mods/ArsenalLoadoutRepair-StandaloneTests/README.md) include a pinned Faircroft mod inventory and describe which tests need a private dedicated server.
- The latest public build passed both Bacon handoffs, Deploy restoration of both legacy fixtures, **544,369** pouch cases across two orders and **215,901** faction arsenal placement attempts on Arma 1.9.0.42. The official copy also launched in the regular profile with all 154 TFL add-ons at the pinned versions plus the repair.
- The standalone Bacon black-character preview still needs visual reproduction through the weapon-box/editor flow. Four GRS dual M4 pouch variants have no compatible worn carrier in the existing fixture set. FAL rifle jitter was deferred to a separate mod. Waist attachments still follow each carrier's native compatibility rules.

## Single-player preset

**British + ArmaDudes 1 (SP)** was saved as a third preset in the regular game
profile. It mounts 241 of the 268 unique add-ons from **British 123** and
**ArmaDudes 1 - PVE Linear COE2**. The exact selection procedure, exclusions,
and results are in the [combined-preset reference](../skill/arma-reforger-modding/reference/combined-presets.md).
The same selection started Faircroft and base COE2 – Everon. The custom AD
Linear mission requires the removed winter packs.

## Build, release and test in the regular profile

1. Open the existing `addon.gproj` from Workbench's project picker. Keep a saved entry for the source project. Stage a local candidate under a separate directory and verify the loaded path and versions in `console.log`.
2. Use the already installed dedicated server with the pinned test list, a matching retail game client and disposable profiles. The server on the original test machine was under `%LOCALAPPDATA%\Reforger Mod Downloader\downloads\armar-server`. Run that executable from its own directory.
3. After source and relevant regressions pass, commit the repair and any reusable test or toolkit changes to the toolkit and verify the push. Keep player kits, profile files, extracted third-party material, raw logs and packages local.
4. Publish when requested, using the existing Workshop GUID. Preserve the listing and preview on routine updates. After the cache-busted changelog shows the new version, download the published revision into a clean cache, compare the component hashes, and install the genuine Workshop folder. See [the publishing guide](workshop-publishing.md).
5. When asked to launch for a user test, use the normal profile and the requested mod list. Mount the official package for a Workshop test. Check `Entities load` and `OnGameStart` in the new log, then verify the visible window is in front. Reuse an existing correct session and keep only one game instance unless a regression needs a client and its private server.
