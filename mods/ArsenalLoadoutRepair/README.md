# Arsenal Loadout Repair

This is the original dependency-based project. Ongoing work uses
[Arsenal Loadout Repair Standalone](../ArsenalLoadoutRepair-Standalone/README.md).

An Arma Reforger 1.9 add-on that repairs saved loadouts, Bacon item placement, and magazine transfers.

This is the editable Workbench source for version 1.0.11. The original source is under the [toolkit's MIT license](../../LICENSE). The [Workshop package](https://reforger.armaplatform.com/workshop/9BF37E1A4056D2C8) uses the [Arma Public License](https://www.bohemia.net/en/licenses/arma-public-license). Its dependencies supply their files under their own terms.

## Open or install

1. For editing, extract the source archive and open `ArsenalLoadoutRepair/addon.gproj` in **Arma Reforger Tools → Workbench**. If Workbench asks where to resolve dependencies, add your Arma Reforger game data and your Workshop add-ons folder.
2. For a local test, mount the packed `ArsenalLoadoutRepair_9BF37E1A4056D2C8` folder as a local add-on. Enable **Loadout Save Fix** (`6A2B4F91C7D3E058`), **Bacon Loadout Editor** (`606B100247F5C709`), **GRS Dev Framework** (`65DACC64CE785B6C`), **Minnesinger Core** (`6A6507D034ECFC69`), and **Minnesinger Gear** (`6A65091824BEC7DF`).
3. On a hosted PvE server, the administrator needs to deploy this add-on and its dependency with the server's mod list. Use the same versions on the server and clients. The local build can be mounted using Reforger's `-addonsDir` and `-addons` startup parameters. For normal Workshop distribution, publish the project from Workbench first.
4. Re-equip a kit that previously lost gear and save it to a new slot. Load it at the Bacon arsenal and respawn with a separate copy saved through the standard arsenal. Verify the visible items in their original vest and belt slots as well as the rest of the outfit.

## What it changes

The arsenal saves each item's prefab and recursively records its storage slots. The old loader stopped at its first missing or rejected item. Bacon could then equip the partially restored character, and standard respawn could clear the saved loadout after the failed restore. Some WCS rifle and pistol magazine prefabs also reference item types absent from British, causing applicable GRS slots to reject those items. The add-on registers both missing magazine types within British.

This patch records occupied physical slots, retains the game’s weapon-attachment order, and restores each saved item to its original slot using the inventory manager. It clears default gear that would otherwise occupy saved storage capacity. It logs an item or storage it cannot restore and continues with the other entries. Logs use the prefix `[Arsenal Loadout Repair]`.

Faircroft PvE 1.8 ships with regular US loadouts but omits the US saved-loadout entry. The patch adds the upstream campaign's US saved-kit template for that mission. This enables the standard and Bacon loadout entry points there, subject to Faircroft's normal arsenal restrictions.

The Bacon inventory fix checks that an added item reaches the gear selected in the editor. When Bacon leaves the item loose, the patch tries the gear's available physical slots through the inventory manager. A full or incompatible container produces an error, and the temporary item is removed.

Dragging a magazine onto a worn pouch uses a free slot in that pouch. Dragging onto its carrier searches that carrier's own storage and attached pouches. The game still checks each slot's compatibility and capacity.

The standalone Minnesinger 2AR pouch and the two Perun-6 built-in magazine holders were marked for equipment attachments only. Those six prefabs now also count as deposit storage, so the weapon's regular reserve magazine search can find their contents.

The 10-round Pronto FAL uses the rifle magazine category in Minnesinger pouches. Slot fit and capacity still apply. Bacon's preview also recovers from invalid camera positions during long frames and view changes.

Explicit drops onto worn pouches and carriers also respect the selected destination for other compatible items. In multiplayer, the placement resolver excludes prefabs that the game cannot replicate to clients.

The six storage overrides preserve the original prefab entity IDs so servers and clients agree on the replicated entity layout.

When mod order renumbers clothing slots, loadouts recover each item by its equipment area, including both waist slots. GRS pouches recognize equivalent Minnesinger ammo categories allowed by their existing slot rules. GRS waist pouches stay as placed when a magazine is moved out, instead of silently pulling another from the player's reserve.

Existing saves use the same data format. Gear still needs its original add-ons and a slot that accepts it. An old save that omitted an item must be saved again from the complete kit.

## Verified with Reforger 1.9.0.42

- All 154 add-ons in the local British preset loaded with the patch and the test harness. The stock character kit saved and restored successfully.
- Both standard and Bacon serialization restored an identical kit with a Minnesinger Perun-6 armored vest, GRS Bison battle belt, their visible magazine slots, two different WCS EMAGs, and the remaining clothing and inventory.
- With one vest magazine deliberately changed to an unavailable prefab, the belt and its magazine still restored and the loader reported the unavailable vest magazine.
- Bacon's Add action placed a WCS 30-round magazine into the GRS belt pouch in Faircroft. A simulated loose-item completion placed that same magazine into a compatible slot. A full pouch and a Minnesinger pocket that rejected a 60-round magazine both left the ground clear.

**Compatibility:** Use this build without RHS Status Quo. Both add-ons register the same magazine types, which causes a compile error when loaded together.
