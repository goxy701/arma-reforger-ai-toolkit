---
name: arma-reforger-modding
description: Build, inspect, patch and repack Arma Reforger mods and addons with AI - browse vanilla and workshop content, read or write Enforce Script, edit prefabs/configs, drive a live Workbench over its NET API, and compile a distributable .pak. Use for any Arma Reforger / Enfusion Workbench task, any addon in a local addons folder, or any launcher addon preset.
---

# Arma Reforger modding

Everything here is reversible and works against an installed game. Follow the
rules in **Ground rules** before touching a file.

## Ground rules

1. **Never edit files inside `Documents\My Games\ArmaReforger\addons`.** Those are
   Workshop downloads; the launcher overwrites them on update and a modified
   `data.pak` fails the checksum. Extract first, edit the copy.
2. **Work in `<repo>\work\`, pack to `<repo>\build\`.** Both are disposable and
   ignored by git.
3. **Verify before you claim success.** Workbench CLI exits `0` even when packing
   fails. Check that `data.pak` exists, is non-trivial in size, and lists the
   expected paths - see `reference/pak-and-build.md`.
4. **Clean the bridge out before publishing.** A live Workbench session injects
   handler scripts into the open mod; leaving them in ships debug code.
5. Prefer MCP tools over hand-rolled automation when they exist, and the shipped
   scripts over new ones.

## Where things are

`<repo>` is the toolkit root - the folder holding `README.md`, `tools\`, `work\`
and `skill\`. Paths starting `scripts/` or `reference/` are relative to this
skill's own folder.
If using an installed copy of this skill, find the checkout at
[goxy701/arma-reforger-ai-toolkit](https://github.com/goxy701/arma-reforger-ai-toolkit).
The project handoff is `docs/reforger-handoff.md` in that checkout.

Run `powershell -File <repo>\install.ps1 -Check` to print resolved paths.

| What | Where |
| --- | --- |
| Workbench | `<Steam>\steamapps\common\Arma Reforger Tools\Workbench\ArmaReforgerWorkbenchSteamDiag.exe` |
| Game data | `<Steam>\steamapps\common\Arma Reforger\addons\data` (base addon `58D0FB3206B6F859`) |
| Installed addons | `Documents\My Games\ArmaReforger\addons\<Name>_<GUID>` |
| Launcher presets | `Documents\My Games\ArmaReforger\profile\.save\app<id>_user<steamid>\settings\ReforgerGameSettings.conf` |
| Workbench logs | `Documents\My Games\ArmaReforgerWorkbench\logs\logs_<timestamp>\console.log` |
| Workbench profile | `Documents\My Games\ArmaReforgerWorkbench\profile` |
| Inventory | `<repo>\context\INDEX.md`, `presets.json`, `manifests.json` |
| Extracted code | `<repo>\work\<preset>\<addon folder>\` |

## Choose the surface

| Need | Surface |
| --- | --- |
| Read vanilla scripts/prefabs, search the API, look up a class | `game_read`, `game_browse`, `asset_search`, `api_search`, `component_search` (MCP) |
| Read or write files in a mod project | `project` tool, or normal file tools on the extracted copy |
| Scaffold a new mod | `mod` (create/validate/build), `script_create`, `prefab`, `layout_create`, `config_create`, `scenario_create_conflict` |
| Change a live open world (entities, layers, camera, resources) | `wb_*` tools (needs Workbench running) |
| Compile a distributable addon | `scripts/pack-addon.ps1`, or `mod build` |
| Retire / delete a published mod | `scripts/remove-addon.ps1` (stub project + Workbench menu; one confirm per mod) |
| Crack open a shipped `.pak` | `scripts/refpak.py` |
| Understand a binary, a crash, or an obfuscated behaviour | a reverse-engineering MCP (e.g. REA) |

`wb_*` tools auto-launch Workbench and inject their handler scripts. Do not start
Workbench by hand first - you will get a Workbench without the bridge.

## The edit -> test -> pack loop

1. **Extract** the addon you are changing (once):
   `python scripts/refpak.py extract "<addons>\<Name>_<GUID>\data.pak" "<repo>\work\<Name>"`
   For a whole preset use
   `python <repo>\tools\build-index.py extract "My Preset"`.
2. **Edit** `.c` / `.et` / `.conf` / `.layout` in the extracted folder. Text
   resources only - models, textures and audio are not extracted by default.
3. **Open it** in Workbench: `wb_launch` with `gprojPath` =
   `...\work\<Name>\addon.gproj`. If `wb_state` reports `game`, call `wb_stop` -
   entity and layer tools only work in edit mode.
4. **Iterate without restarting**: after editing a script call `wb_reload`
   (`target: "scripts"`). Then `wb_play` / `wb_stop` to test, `wb_state` to see
   why something did not load. Compilation is async; check the log before
   concluding a fix did not work.
5. **Pack** when the behaviour is right:
   `powershell -File scripts\pack-addon.ps1 -Project <folder> -Out <repo>\build\<Name>`.
   Confirm the three output files and read `console.log` for compile errors.
6. **Clean** the bridge out of the project before publishing.

For a game-mode test outside Workbench, pass the extracted folder as a mod:
`ArmaReforgerSteam.exe -addonsDir "<parent of the addon folder>" -addons "<folder name>"`.
That is the documented mount path; if the game rejects the folder, pack it.

## Working with presets

`<repo>\context\INDEX.md` is the generated inventory,
`<repo>\context\presets.json` the machine readable one (per-mod GUID,
dependencies, scenarios), and `<repo>\context\manifests.json` every file in
every addon's pak. Regenerate with `tools\build-index.py index` after installing
or enabling mods.

- Load order is resolved by dependency GUIDs **and** by mount order, not by the
  order you think is natural. For same-path overrides the addon mounted last
  wins, so a patch must come after the mod it patches.
- To add a mod safely, check its dependencies in `presets.json` and keep them
  enabled.
- For a merged single-player preset, validate compilation and then launch each
  target mission with the same selected order. See
  [combined presets](reference/combined-presets.md) for the 241-add-on
  British/ArmaDudes case, snow pack dependency decisions, and save procedure.

## Diagnose arsenal, inventory and preview regressions

See [loadout repair](reference/loadout-repair.md) for the active Workshop item,
the two repair projects and the regression paths.

- Reproduce against the exact saved preset and scenario. Use one game process and a
  disposable `-profile`, and check the game log for the mounted addon path,
  version or hash, script compilation, and actual mission. The CLI can prefer an
  installed copy of the same GUID over workspace source. Put the candidate
  package first in the addon search path and confirm the path in the log.
- Trace the actual entry point before patching. Test standard and external
  arsenal save/load separately. Check the restored prefab and physical slot in
  the inventory tree. A saved template can be missing even when the scenario
  has ordinary faction loadouts. When a stored resource is unavailable, record
  the failure and verify later slots still restore.
- Exercise the server's Deploy callback and the editor's import path as well as
  direct serialization. A patched static serializer can pass a direct test
  while the game's spawn callback still calls its original implementation.
  Legacy snapshots can contain personal documents under nested pockets. Omit
  those copies and leave scenario-issued identity items to the identity manager.
  When an editor imports into a replacement player character, test the possession
  callback as well. The game can issue a fresh document at the handoff even
  when the serialized preset and the imported inventory contain none.
- Audit each relevant magazine prefab by carrier, pocket, and operation.
  Record the requested and actual destination for ground pickup, transfers,
  arsenal add, and save/load. An exact native slot check can distinguish a
  pocket restriction from a global routing override. Include full and
  incompatible pockets, a competing valid pocket, and ground versus an
  already-stored item. Give runtime test characters stable footing and retry
  blocked animation states before treating those rows as compatibility failures.
- Verify removals after the next inventory update. A visible GRS slot can queue
  a refill and move a spare after the drag has already succeeded. Seed a spare
  in ordinary cargo and assert that it stays there. Separate non-replicated
  weapon-magazine templates from usable multiplayer inventory items.
- Verify external arsenal additions with a real dedicated server request when a
  client is available. Check the destination, total item count, and vicinity
  after a successful request and after a request to a full pouch.
- Check acceptance, reserve discovery, and actual reload independently.
  A visible attachment-only pocket can hold a magazine while the weapon's
  reserve search skips it. Test the magazine well and capacity separately.
  Capacity-based rules can misclassify compact rifle magazines as pistol ammo.
  A 10-round FAL case can fail even when 20- and 30-round cases pass.
- Open the live editor's character and weapon previews during smoke testing.
  Follow the first relevant exception in `console.log`. Check camera updates
  during frame stalls, coincident eye and target, and switching views. Verify
  whether an upstream class is sealed before choosing an extension point.
- Keep the Workshop staging folder separate from the package mounted by the
  game. A mounted PAK can block repacking with a Windows sharing violation.
  Verify the published manifest GUID, version, dependencies and package hash.
  Confirm that the Workshop finished processing the upload before reporting it.

## Retire a published mod

There is no web or CLI delete. `reforger.armaplatform.com` has no author or
login routes at all, the Workbench binary has no removal switch, and no
`WorkbenchAPI` method is exposed. The only route is **File > Remove from
Workshop** in Workbench - irreversible, and it acts on the currently open
project matched by GUID.

The original source is not needed: a stub project carrying the published GUID is
enough. `scripts/remove-addon.ps1` writes one per ID, opens Workbench on it and
waits for the window to close, so the only manual step is the menu item.

- `remove-addon.ps1 -Author <name> -List` lists published GUIDs with a verified
  live/deleted status (the search index itself lags and keeps showing deleted
  items).
- `remove-addon.ps1 -Id <GUID>[,<GUID>...]` prepares and opens each one;
  `-PrepareOnly` just writes the stubs if you want to drive Workbench yourself.
- The stub **must** contain a `Configurations` block. Without it Workbench dies
  with `Can't get base configurations from game project file` before any window
  appears.
- Close the game **and any dedicated server** first; either one holding the
  Steam identity makes Workbench hang or `WorkshopApi/DeleteAsset` time out.
  Retrying the menu item after a timeout is safe - the delete is idempotent.
- Success is `Addon was successfully removed from the Workshop`, but the page is
  the authority. Cached 200s are the main trap: only
  `/workshop/<GUID>?cb=<random>` returns a truthful 404. Both the plain page and
  `api.reforgermods.net` lag for minutes and will make a finished deletion look
  live.
- Sequential windows are the safe default (~1 GB each). Parallel with ~20 s
  stagger does work, but the non-first instances often report a timeout first.

`reference/workshop-removal.md` has the full verified detail, log lines and
failure modes.

## Limits you must not paper over

- Workbench is a GUI application. Its CLI covers project open, script
  compilation, packing, publishing, data builds, validation and plugins - not
  terrain sculpting, material graphs, animation or audio editors. Anything the
  MCP tools do not expose can be added as a `NetApiHandler` script compiled into
  the open mod.
- **You cannot patch a compiled `.pak` without repacking.** Editing an extracted
  copy changes what the *project* builds; the shipped `data.pak` stays untouched
  until you pack. There is no byte-patch path that keeps the pak valid.
- Packed data is compressed and indexed for distribution and cannot be restored
  into the original source tree byte-for-byte. Keep the extracted source.
- A `.c` edit only reaches the game after Workbench recompiles scripts (reload or
  pack). Enforce Script is compiled, not interpreted from disk at runtime.
- **Deleting a published addon is irreversible and GUI-only.** No CLI switch, no
  web route, no script hook - only `File > Remove from Workshop`. Prepare
  everything with `scripts/remove-addon.ps1`, then confirm the dialog yourself.

## References

- `reference/workbench-cli.md` - every CLI switch, verified against the binary.
- `reference/pak-and-build.md` - pak format, extract/pack, validation.
- `reference/mcp-tools.md` - the MCP tool surface, grouped by task.
- `reference/presets.md` - preset file format, load order, dependency traps.
- `reference/combined-presets.md` - test, trim and save a combined preset.
- `reference/loadout-repair.md` - loadout, Deploy, placement and editor regressions.
- `reference/recipes.md` - worked end-to-end workflows.
- `reference/workshop-removal.md` - deleting a published addon: stub projects,
  the menu route, log lines, timeout retries and cache-busted verification.
- `reference/reforgermods-api.md` - full offline copy of the reforgermods.net
  API (mod + server data, exact Workshop sizes, dependency analysis, storage
  planning). Use it instead of re-probing the API.
