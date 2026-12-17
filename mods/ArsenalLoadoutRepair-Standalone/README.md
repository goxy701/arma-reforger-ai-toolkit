# Arsenal Loadout Repair Standalone

Workshop publishes this project as **Arsenal Loadout Repair 2** with GUID
`E2C816A35FC64017`. Source for version 1.0.2 is in
[commit `2ffea39`](https://github.com/goxy701/arma-reforger-ai-toolkit/commit/2ffea397e10eee62c4a9dcc0c8f70106b622270f).
[Workshop changelog](https://reforger.armaplatform.com/workshop/E2C816A35FC64017-ArsenalLoadoutRepair2/changelog)

This local Workbench project requires only the base Arma Reforger add-on. The package contains the repair's own Enforce scripts and project metadata. The project ships no third-party scripts, prefab overrides, models, textures, or branding.

It preserves saved clothing, occupied inventory slots, nested storage, and supported weapon attachments. The server's deploy callback applies the same repair after a death. It looks for the correct equipment area when a clothing slot is renumbered, and can match a storage component by class when its source GUID changes and there is only one candidate. Faircroft 1.8 can also use the base game's US saved-loadout template when the scenario supplies the regular US campaign roster.

Dragging into worn gear uses the selected container and asks the game to check fit and capacity. Automatic magazine placement checks which actual slot is free and compatible. When a magazine is moved away from a GRS pouch, the repair stops the deferred refill from pulling another item into the vacated slot.

The game manages personal documents separately from saved kits. The repair omits or skips saved copies and prevents a live preset import from issuing another document as control passes to the replacement character. Ordinary possession and deployment follow the scenario's identity rules.

Other mods can remain installed. The repair saves and restores their items through Arma's inventory APIs when the original prefabs are available. The other mods still control their own interface and storage rules, including scripted magazine compatibility, automatic refill, and whether a pouch counts as reserve ammunition storage.

Use either this standalone project or the existing Arsenal Loadout Repair build in a session, since both patch the same game functions. Multiplayer deployment requires the repair on the server.

See the [dedicated regression fixtures](../ArsenalLoadoutRepair-StandaloneTests/README.md) and the
[loadout troubleshooting reference](../../skill/arma-reforger-modding/reference/loadout-repair.md).
