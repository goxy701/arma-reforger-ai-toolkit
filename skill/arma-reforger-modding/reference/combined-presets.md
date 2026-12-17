# Combining multiplayer presets for single-player

1. Read both saved presets, deduplicate by add-on GUID while preserving order, and resolve dependencies from the mounted project descriptors. Accept any `*.gproj` inside the add-on folder, including descriptors with unquoted GUIDs. Compare installed revisions using `ServerData.json` or the package manifests. Include engine-supplied content such as the Rally DLC when a project requires it.
2. Reproduce the complete installed union in one retail client with a disposable `-profile`. Use `console.log` to distinguish compilation from world startup. Verify each requested package in the mount list. Match the actual mission in `Entities load` and wait for entity initialization and game start. Recheck successes in fresh runs because a large list can pass once and crash on the next launch.
3. Try removing a small number of high-impact, optional add-ons. Preserve each desired mission's dependency closure. If a user wants to exclude a required add-on, remove the dependent mission and choose a suitable base mission. Add optional groups back in stages and verify the same final order and list in every mission the result promises to support.
4. Save a separate entry within `m_aPresets` in the normal `ReforgerGameSettings.conf` with the game closed. Back up the settings, preserve the original entries and encoding, and give the new preset and each metadata record their own object GUID. Confirm the saved entry contains the exact ordered, tested list. Keep the source presets available for joining the original servers.

## Read the failure in the right phase

- `ADDON_LOAD_ERROR` can be the UI result of compilation failure. Look earlier in the log for the first script or loader error. This case reported `Too many instructions per function` in unrelated game and add-on files. In a large union, the shared initializer can exceed the script compiler's instruction budget. Removing `config222` made the combined list compile and the menu load. That list still crashed while loading a mission. [Shared initializer write-up](https://reforger.armaplatform.com/workshop/B8ED52DBF80F518C-InitGlobalsBudgetFix)
- A world-load access violation (`-1073741819` on Windows) came after successful compilation. Some missing-resource lines also appeared in working logs. Treat those lines as leads and verify candidate removals in the actual missions. Here, a few larger candidates passed one startup and later crashed or stalled. The final smaller selection passed both mission starts.
- Test with a separate profile, one client at a time, and a startup timeout. Verify the process and its test profile before closing a stalled instance. A successful pack, main menu, or short-lived process does not demonstrate scenario compatibility.

## Verified case on 2026-12-16

**British + ArmaDudes 1 (SP)** combined **ArmaDudes 1 - PVE Linear COE2**
(141 entries) and **British 123** (155 entries). The 28 shared GUIDs made
268 unique entries. The final list kept **241**. Take entries in ArmaDudes
order first and append British-only GUIDs in their original order, then
remove the GUIDs below. The selection includes Arsenal Loadout Repair 2,
Faircroft (`6A22C62755A900D5`) and base COE2 (`60926835F4A7B0CA`).

The same final selection mounted all 241 and started these single-player worlds:

- Faircroft via `-world '$faircroft18:faircroft1.8.ent'`.
- COE2 – Everon via `-world '$COE2:worlds/COE/Eden/COE2_Eden.ent'`.

AD Linear COE2 declares Simple Winter Everon, Wintergear and ORL – Modern USSR
– Winter as dependencies, so its mission is omitted in the snow-free preset.
Base COE2, its patrol and objective add-ons, Modern Russians, and regular ORL
– Modern USSR were retained.

| Excluded add-on | GUID |
| --- | --- |
| Simple Winter Everon | `6AE2238036FDF9B7` |
| Wintergear | `6A78C973402D6C0A` |
| ORL - Modern USSR - Winter | `6AE5776BDBF20BBE` |
| Christmas Trees | `5B188C9C9BFEA1D0` |
| config222 | `6AA45825412D4843` |
| Pegasus Scripts | `68FCC5E030539DBE` |
| Kova x ATAK | `6A49417788E13618` |
| GM Tools | `64F10E068D5880A6` |
| Game Master Enhanced | `5964E0B3BB7410CE` |
| GM Fire Support | `6AAD6520C021B8CE` |
| Server Admin Tools | `5AAAC70D754245DD` |
| GRS - Country Flag Patches | `666EE4009DC2CD99` |
| WCS and RHS Arsenal Lite 1.8 | `66ECB040A9CB447C` |
| WCS Weapons Config | `698E53478E8D8E73` |
| Less Vanilla Items US Arsenal | `670B3970D29C5DBF` |
| All Arsenal Items To Private | `66C751946DC58A1A` |
| Loadout Save Fix | `6A2B4F91C7D3E058` |
| Thomoskis Modernised FIA | `69D007B68A1E8C20` |
| E.o.W. Weapon Overhaul | `65E44DD20628F01C` |
| AD Linear COE2 | `6AB8EE705AD5D630` |
| Pegasus Realistic Radios | `69DAA3CE2A5821AA` |
| ATAK x COMPAT | `6A756C77B915750B` |
| Minnesinger X ATAK Compat | `6A7567D790CA7DBF` |
| Kova x ATAK Plugin Core | `6A497C56E583A9B2` |
| Kova x ATAK Minimap | `6A4A25B3E3203EB1` |
| BM - Modular FAST XP | `66CEE634723A70D4` |
| no ar goggles no Thermal | `6AFA48E77F330456` |

These exclusions describe the tested combination. Verification covered startup
in both worlds and mounting all 241 selected packages.
