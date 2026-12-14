class BLR_WaistRegression
{
	protected static const ResourceName CHARACTER = "{BE7CA93E188A5B58}Prefabs/Characters/Campaign/Final/Campaign_US_Base.et";
	protected static const ResourceName BISON = "{01D4758E17A25811}Prefabs/Belts/Bison Belts/GRS_Bison_Belt_RG.et";
	protected static const ResourceName VIRTUS = "{04769A221F1E35EB}Assets/Character/Belts/Virtus_H_rig/Prefab/Virtus_H_Olive.et";
	protected static const ResourceName GATORZ = "{1615D4BB9E21B0E7}Prefabs/Characters/Eyewear/GATORZ_Magnum/GATORZ_Magnum_Base.et";
	protected static const ResourceName BEARD = "{9E52D0126D571F28}Prefabs/Clothing/LONG_BEARD_BLACK.et";

	static void Run()
	{
		for (int index = 0; index < 2; index++)
		{
			IEntity owner = Spawn(CHARACTER);
			if (!owner)
				return;
			SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(owner.FindComponent(SCR_InventoryStorageManagerComponent));
			BaseInventoryStorageComponent clothes = inventory.GetCharacterStorage();
			SCR_JsonLoadContext context = new SCR_JsonLoadContext();
			bool applied = context.LoadFromFile(string.Format("$profile:bacon-%1.json", index)) &&
				SCR_PlayerArsenalLoadout.ApplyLoadoutString(owner, context);
			PrintFormat("[BLRWAIST] Save %1 applied=%2", index, applied);
			for (int i = 0; i < clothes.GetSlotsCount(); i++)
			{
				LoadoutSlotInfo slot = LoadoutSlotInfo.Cast(clothes.GetSlot(i));
				if (!slot || !slot.GetAreaType())
					continue;
				IEntity worn = slot.GetAttachedEntity();
				ResourceName prefab = "";
				if (worn)
					prefab = SCR_ResourceNameUtils.GetPrefabName(worn);
				PrintFormat("[BLRWAIST] Save %1 slot %2 area %3 item %4", index, slot.GetID(), slot.GetAreaType().Type(), prefab);
			}
			ProbeWear(inventory, clothes, BISON, 27);
			ProbeWear(inventory, clothes, VIRTUS, 19);
			ProbeWear(inventory, clothes, GATORZ, 9);
			ProbeWear(inventory, clothes, BEARD, 11);
			JsonSaveContext saved = new JsonSaveContext();
			JsonLoadContext standardLoad = new JsonLoadContext();
			JsonSaveContext resaved = new JsonSaveContext();
			IEntity standardTarget = Spawn(CHARACTER);
			bool roundTrip = standardTarget && SCR_PlayerArsenalLoadout.ReadLoadoutString(owner, saved) &&
				standardLoad.LoadFromString(saved.SaveToString()) && SCR_PlayerArsenalLoadout.ApplyLoadoutString(standardTarget, standardLoad) &&
				SCR_PlayerArsenalLoadout.ReadLoadoutString(standardTarget, resaved);
			saved.SaveToFile(string.Format("$profile:bacon-restored-%1.json", index));
			resaved.SaveToFile(string.Format("$profile:standard-restored-%1.json", index));
			PrintFormat("[BLRWAIST] Standard round trip %1 equal=%2", index, roundTrip && saved.SaveToString() == resaved.SaveToString());
			if (standardTarget)
				SCR_EntityHelper.DeleteEntityAndChildren(standardTarget);
			SCR_EntityHelper.DeleteEntityAndChildren(owner);
		}
		ProbeMagazines();
		Print("[BLRWAIST] Done");
	}

	protected static void ProbeWear(SCR_InventoryStorageManagerComponent inventory, BaseInventoryStorageComponent storage, ResourceName prefab, int savedId)
	{
		IEntity item = Spawn(prefab);
		if (!item)
		{
			PrintFormat("[BLRWAIST] Could not spawn %1", prefab);
			return;
		}
		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(item.FindComponent(BaseLoadoutClothComponent));
		for (int i = 0; cloth && i < storage.GetSlotsCount(); i++)
		{
			LoadoutSlotInfo slot = LoadoutSlotInfo.Cast(storage.GetSlot(i));
			if (!slot || !slot.GetAreaType() || (slot.GetID() != savedId && cloth.GetAreaType().Type() != slot.GetAreaType().Type()))
				continue;
			PrintFormat("[BLRWAIST] Probe %1 saved %2 actual %3 area %4 / %5 insert=%6 replace=%7", prefab, savedId, slot.GetID(),
				cloth.GetAreaType().Type(), slot.GetAreaType().Type(), inventory.CanInsertItemInStorage(item, storage, slot.GetID()),
				inventory.CanReplaceItem(item, storage, slot.GetID()));
		}
		SCR_EntityHelper.DeleteEntityAndChildren(item);
	}

	protected static void ProbeMagazines()
	{
		IEntity owner = Spawn(CHARACTER);
		IEntity belt = Spawn(BISON);
		IEntity pouch = Spawn("{9FF96CE108DDA22B}Prefabs/Pouches/Flat Earth/GRS_SOFLCS_Dual_AR_Pouch_RG.et");
		if (!owner || !belt || !pouch)
			return;
		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(owner.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!manager.TryInsertItemInStorage(belt, manager.GetCharacterStorage(), 27))
			return;
		BaseInventoryStorageComponent mount = BaseInventoryStorageComponent.Cast(belt.FindComponent(ClothNodeStorageComponent));
		if (!manager.TryInsertItemInStorage(pouch, mount, 10))
			return;
		BaseInventoryStorageComponent storage = BaseInventoryStorageComponent.Cast(pouch.FindComponent(GRS_EquipmentStorageComponent));
		if (!storage)
			return;
		for (int i = 0; i < storage.GetSlotsCount(); i++)
		{
			IEntity placeholder = storage.Get(i);
			if (placeholder)
				manager.TryDeleteItem(placeholder);
		}
		array<ResourceName> magazines = {};
		array<ResourceName> pouches = {};
		BLR_DedicatedFixtures.ExtraMagazines(magazines);
		SCR_EntityCatalogManagerComponent catalog = SCR_EntityCatalogManagerComponent.GetInstance();
		array<Faction> factions = {};
		GetGame().GetFactionManager().GetFactionsList(factions);
		foreach (Faction baseFaction : factions)
		{
			SCR_Faction faction = SCR_Faction.Cast(baseFaction);
			if (!faction)
				continue;
			array<SCR_ArsenalItem> items = {};
			catalog.GetFactionArsenalItems(items, faction);
			foreach (SCR_ArsenalItem entry : items)
			{
				ResourceName resource = entry.GetItemResourceName();
				string path = resource;
				path.ToLower();
				if ((path.Contains("magaz") || path.Contains("_mag")) && (path.Contains("556") || path.Contains("5.56") || path.Contains("fal")) &&
					!magazines.Contains(resource))
					magazines.Insert(resource);
				if ((path.Contains("grs_arsingle") || path.Contains("grs_bfg_10speed") || path.Contains("grs_singlem4") ||
					path.Contains("grs_soflcs") || path.Contains("grs_sps556") || path.Contains("grs_spud") ||
					path.Contains("grs_dump_v2") || path.Contains("grs_dump_v3")) && !pouches.Contains(resource))
					pouches.Insert(resource);
			}
		}
		foreach (ResourceName prefab : magazines)
		{
			IEntity mag = Spawn(prefab);
			if (!mag)
				continue;
			InventoryItemComponent inventory = InventoryItemComponent.Cast(mag.FindComponent(InventoryItemComponent));
			MagazineComponent magazine = MagazineComponent.Cast(mag.FindComponent(MagazineComponent));
			if (!magazine || !magazine.GetMagazineWell() || !inventory)
			{
				SCR_EntityHelper.DeleteEntityAndChildren(mag);
				continue;
			}
			GRS_EquipmentStorageSlot slot = GRS_EquipmentStorageSlot.Cast(storage.GetSlot(0));
			bool compatible = slot.IsItemCompatible(mag);
			bool volume = storage.PerformVolumeValidation(mag);
			int destination = -1;
			BaseInventoryStorageComponent target = BLR_BaconPlacement.FindDestination(manager, storage, mag, destination);
			bool placed = target == storage && manager.TryInsertItemInStorage(mag, target, destination) &&
				BLR_BaconPlacement.IsPlaced(mag, target, destination);
			PrintFormat("[BLRWAIST] Mag %1 type %2 well %3 compatible=%4 inserted=%5 volume=%6", prefab,
				typename.EnumToString(ECommonItemType, inventory.GetAttributes().GetCommonType()), magazine.GetMagazineWell().Type().ToString(),
				compatible, placed, volume);
			if (!placed || !manager.TryDeleteItem(mag))
				SCR_EntityHelper.DeleteEntityAndChildren(mag);
		}
		CheckBeltVariants(pouches, magazines);
		TestMoveAndRefill(owner, manager, storage);
	}

	protected static void CheckBeltVariants(array<ResourceName> pouches, array<ResourceName> magazines)
	{
		array<ResourceName> hosts = {};
		array<ResourceName> unusedPouches = {};
		array<string> hostAreas = {};
		array<string> unusedAreas = {};
		BLR_DedicatedFixtures.Get(hosts, hostAreas, unusedPouches, unusedAreas);
		FileHandle report = FileIO.OpenFile("$profile:grs-waist-matrix.tsv", FileMode.WRITE);
		if (report)
			report.WriteLine("belt\tpouch\tmagazine\tstatus");
		foreach (ResourceName beltPrefab : hosts)
		{
			string beltPath = beltPrefab;
			if (!beltPath.Contains("Prefabs/Belts/"))
				continue;
			IEntity owner = Spawn(CHARACTER);
			IEntity belt = Spawn(beltPrefab);
			if (!owner || !belt)
				continue;
			SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(owner.FindComponent(SCR_InventoryStorageManagerComponent));
			if (!Mount(manager, manager.GetCharacterStorage(), belt))
				continue;
			BaseInventoryStorageComponent mount = BaseInventoryStorageComponent.Cast(belt.FindComponent(ClothNodeStorageComponent));
			foreach (ResourceName pouchPrefab : pouches)
			{
				IEntity pouch = Spawn(pouchPrefab);
				if (!pouch)
					continue;
				GRS_EquipmentStorageComponent storage = GRS_EquipmentStorageComponent.Cast(pouch.FindComponent(GRS_EquipmentStorageComponent));
				if (!storage || !Mount(manager, mount, pouch))
				{
					if (report)
						report.WriteLine(beltPrefab + "\t" + pouchPrefab + "\t\tunavailable mount");
					SCR_EntityHelper.DeleteEntityAndChildren(pouch);
					continue;
				}
				for (int i = 0; i < storage.GetSlotsCount(); i++)
				{
					IEntity existing = storage.Get(i);
					if (existing)
						manager.TryDeleteItem(existing);
				}
				foreach (ResourceName magazine : magazines)
				{
					IEntity mag = Spawn(magazine);
					if (!mag)
						continue;
					int slotId = -1;
					BaseInventoryStorageComponent destination = BLR_BaconPlacement.FindDestination(manager, storage, mag, slotId);
					string status = "rejected";
					if (destination)
					{
						if (destination == storage && manager.TryInsertItemInStorage(mag, destination, slotId) && BLR_BaconPlacement.IsPlaced(mag, destination, slotId))
							status = "placed";
						else
							status = "failed after acceptance";
					}
					if (report)
						report.WriteLine(beltPrefab + "\t" + pouchPrefab + "\t" + magazine + "\t" + status);
					if (status != "placed" || !manager.TryDeleteItem(mag))
						SCR_EntityHelper.DeleteEntityAndChildren(mag);
				}
				manager.TryDeleteItem(pouch);
			}
			SCR_EntityHelper.DeleteEntityAndChildren(owner);
		}
		if (report)
			report.Close();
	}

	protected static void TestMoveAndRefill(IEntity owner, SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent storage)
	{
		ResourceName prefab = "{51A58D5B28B870DD}Prefabs/Weapons/Magazines/FN_FAL/Magazine_FN_FAL_762x51_10rnd_M80_Ball.et";
		IEntity standardBelt = Spawn(VIRTUS);
		IEntity taco = Spawn("{802B8A77F25129CC}Prefabs/Characters/Pouches/SinglePouch/TACO_Olive.et");
		if (!Mount(manager, manager.GetCharacterStorage(), standardBelt))
		{
			Print("[BLRWAIST] Could not mount standard waist fixture", LogLevel.ERROR);
			return;
		}
		BaseInventoryStorageComponent carrier = BaseInventoryStorageComponent.Cast(standardBelt.FindComponent(ClothNodeStorageComponent));
		if (!Mount(manager, carrier, taco))
		{
			Print("[BLRWAIST] Could not mount standard waist pouch", LogLevel.ERROR);
			return;
		}
		BaseInventoryStorageComponent standard = BaseInventoryStorageComponent.Cast(taco.FindComponent(Minne_PocketStorageComponent));
		for (int i = 0; i < standard.GetSlotsCount(); i++)
		{
			IEntity existing = standard.Get(i);
			if (existing)
				manager.TryDeleteItem(existing);
		}
		IEntity active = Spawn(prefab);
		IEntity reserve = Spawn(prefab);
		manager.TryInsertItemInStorage(active, storage, 0);
		manager.TryInsertItemInStorage(reserve, standard, 0);
		manager.InsertItem(active, standard, storage);
		PrintFormat("[BLRWAIST] Manual move from GRS to standard waist: %1", standard.Get(1) == active && storage.Get(0) == null);
		GetGame().GetCallqueue().CallLater(CheckRefill, 300, false, owner, manager, storage, standard, active, reserve);
	}

	protected static void CheckRefill(IEntity owner, SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent storage,
		BaseInventoryStorageComponent standard, IEntity active, IEntity reserve)
	{
		PrintFormat("[BLRWAIST] Manual move survived refill: %1", storage.Get(0) == null && standard.Get(0) == reserve && standard.Get(1) == active);
		manager.InsertItem(active, storage, standard);
		PrintFormat("[BLRWAIST] Manual move back from standard to GRS waist: %1", storage.Get(0) == active && standard.Get(1) == null);
		bool filled = manager.TryInsertItemInStorage(Spawn("{FB5EB0F6D447E858}Prefabs/Weapons/Magazines/Magazine_556x45_STANAG_30rnd_M193_Ball.et"), storage, 1);
		int slotId = -1;
		IEntity overflow = Spawn("{51A58D5B28B870DD}Prefabs/Weapons/Magazines/FN_FAL/Magazine_FN_FAL_762x51_10rnd_M80_Ball.et");
		PrintFormat("[BLRWAIST] Full GRS pouch rejects overflow: %1", filled && !BLR_BaconPlacement.FindDestination(manager, storage, overflow, slotId));
		SCR_EntityHelper.DeleteEntityAndChildren(overflow);
		SCR_EntityHelper.DeleteEntityAndChildren(owner);
	}

	protected static bool Mount(SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent storage, IEntity entity)
	{
		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(entity.FindComponent(BaseLoadoutClothComponent));
		for (int i = 0; storage && cloth && i < storage.GetSlotsCount(); i++)
		{
			LoadoutSlotInfo slot = LoadoutSlotInfo.Cast(storage.GetSlot(i));
			if (slot && slot.GetAreaType().Type() == cloth.GetAreaType().Type() && !slot.GetAttachedEntity() &&
				manager.TryInsertItemInStorage(entity, storage, slot.GetID()))
				return true;
		}
		return false;
	}

	protected static IEntity Spawn(ResourceName prefab)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;
		EntitySpawnParams params = new EntitySpawnParams();
		params.Transform[3] = "4839.453 4.15 7783.75";
		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}
}
