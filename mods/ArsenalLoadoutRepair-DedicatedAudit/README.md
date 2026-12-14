# Arsenal Loadout Repair Dedicated Audit

This Workbench project is a test addon for a private dedicated server and one client. It pairs with Arsenal Loadout Repair and the British Faircroft pack. Use the same packages and startup defines on both ends.

The dedicated server walks every prefab in the loaded faction arsenal catalogs and checks placement against worn pouch fixtures. The TSV at `$profile:dedicated-arsenal.tsv` records whether the prefab spawned and which storage accepted it. The fixture list covers Minnesinger and GRS pouches with known mounts in the pack.

On a private test server the addon assigns a test character and creates an arsenal when a client connects. The client sends a Bacon Add request for a 10-round FAL magazine and checks that the server's 2AR slot replicates back. Use `-scrDefine BLR_NETWORK_ONLY` on both processes to skip the full catalog run. Use the mounted mission path `$faircroft18:faircroft1.8.ent` for a direct server launch.

The server runs used all 154 advertised Task Force Lizard mod versions and checked 3,180 arsenal prefab references. The first run exposed two placement mismatches for the same non-replicated ammo tin. After the replication check was added, the rerun recorded 17,333 successful placements and 198,568 expected rejections across the spawnable, replicated inventory prefabs. The focused network run verified the 2AR prefab ID fix and the 10-round FAL request.
