modded class SCR_BaseGameMode
{
	override protected void OnGameStart()
	{
		super.OnGameStart();
		if (Replication.IsServer() && RplSession.Mode() == RplMode.Dedicated)
			GetGame().GetCallqueue().CallLater(BLR_StandaloneSmoke.Run, 1000, false);
	}
}

modded class SCR_IdentityManagerComponent
{
	void BLR_TestCharacterPossession(IEntity character)
	{
		OnCharacterPossessed(character);
	}
}

modded class SCR_ArsenalManagerComponent
{
	bool BLR_ProbeServerSave(GameEntity character)
	{
		const int testPlayer = 0;
		UUID identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(testPlayer);
		SCR_ArsenalPlayerLoadout previous;
		bool hadPrevious = m_aPlayerLoadouts.Find(identity, previous);
		m_aPlayerLoadouts.Remove(identity);

		DoSetPlayerLoadout(testPlayer, "{\"faction\":\"US\",\"arsenalLoadout\":{}}", character, SCR_EArsenalSupplyCostType.RESPAWN_COST);
		SCR_ArsenalPlayerLoadout saved;
		bool hasSave = GetPlayerArsenalLoadout(identity, saved);
		if (hadPrevious)
			m_aPlayerLoadouts.Set(identity, previous);
		else
			m_aPlayerLoadouts.Remove(identity);

		if (!hasSave)
			return false;
		FileHandle result = FileIO.OpenFile("$profile:server-saved.json", FileMode.WRITE);
		if (!result)
			return false;
		result.WriteLine(saved.loadout);
		result.Close();
		return true;
	}

	void BLR_ProbeRespawn(GenericEntity character, string savedKit)
	{
		const int testPlayer = 0;
		UUID identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(testPlayer);
		SCR_ArsenalPlayerLoadout previous;
		bool hadPrevious = m_aPlayerLoadouts.Find(identity, previous);
		SCR_ArsenalPlayerLoadout record = new SCR_ArsenalPlayerLoadout();
		record.loadout = savedKit;
		m_aPlayerLoadouts.Set(identity, record);

		SCR_PlayerArsenalLoadout template = new SCR_PlayerArsenalLoadout();
		template.m_sAffiliatedFaction = "US";
		template.OnLoadoutSpawned(character, testPlayer);

		if (hadPrevious)
			m_aPlayerLoadouts.Set(identity, previous);
		else
			m_aPlayerLoadouts.Remove(identity);
	}
}

class BLR_StandaloneSmoke
{
	protected static const ResourceName BASE_CHARACTER = "{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et";
	protected static const ResourceName CAMPAIGN_CHARACTER = "{BE7CA93E188A5B58}Prefabs/Characters/Campaign/Final/Campaign_US_Base.et";
	protected static const ResourceName MAGAZINE = "{FB5EB0F6D447E858}Prefabs/Weapons/Magazines/Magazine_556x45_STANAG_30rnd_M193_Ball.et";
	protected static const ResourceName DOUBLE_POUCH = "{9FF96CE108DDA22B}Prefabs/Pouches/Flat Earth/GRS_SOFLCS_Dual_AR_Pouch_RG.et";
	protected static const ResourceName TACO_PLACARD = "{AE8CF1184FBFB550}Prefabs/Characters/Pouches/Placards/TACO_Placard_Olive.et";
	protected static const ResourceName FAL = "{5A9F3C1D2E6B7F26}";
	protected static IEntity s_ExitCharacter;
	protected static IEntity s_ExitItem;
	protected static IEntity s_ExitSpare;
	protected static BaseInventoryStorageComponent s_ExitPouch;
	protected static BaseInventoryStorageComponent s_ExitCargo;

	static void Run()
	{
		IEntity standard = Spawn(BASE_CHARACTER);
		IEntity target = Spawn(BASE_CHARACTER);
		if (!standard || !target)
			return;

		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(standard.FindComponent(SCR_InventoryStorageManagerComponent));
		IEntity magazine = Spawn(MAGAZINE);
		array<BaseInventoryStorageComponent> storages = {};
		manager.GetStorages(storages, EStoragePurpose.PURPOSE_DEPOSIT);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			if (!SCR_UniversalInventoryStorageComponent.Cast(storage))
				continue;
			manager.InsertItem(magazine, storage);
			if (BLR_InventoryPlacement.IsPlaced(magazine, storage, -1))
				break;
		}
		PrintFormat("[BLRSTANDALONE] Native magazine transfer: %1", manager.Contains(magazine));

		JsonSaveContext saved = new JsonSaveContext();
		JsonSaveContext after = new JsonSaveContext();
		JsonLoadContext loaded = new JsonLoadContext();
		bool ok = SCR_PlayerArsenalLoadout.ReadLoadoutString(standard, saved) &&
			loaded.LoadFromString(saved.SaveToString()) &&
			SCR_PlayerArsenalLoadout.ApplyLoadoutString(target, loaded) &&
			SCR_PlayerArsenalLoadout.ReadLoadoutString(target, after);
		PrintFormat("[BLRSTANDALONE] Stock kit exact save/load: %1", ok && saved.SaveToString() == after.SaveToString());
		if (!manager.Contains(magazine))
			SCR_EntityHelper.DeleteEntityAndChildren(magazine);
		SCR_EntityHelper.DeleteEntityAndChildren(standard);
		SCR_EntityHelper.DeleteEntityAndChildren(target);

		RestoreFixture(0);
		RestoreFixture(1);
		if (!s_ExitCharacter)
			BLR_StandaloneMatrix.Run();
	}

	protected static void RestoreFixture(int index)
	{
		string input = string.Format("$profile:input-%1.json", index);
		if (!FileIO.FileExists(input))
			return;
		IEntity character = Spawn(CAMPAIGN_CHARACTER);
		if (!character)
			return;

		FileHandle fixture = FileIO.OpenFile(input, FileMode.READ);
		if (!fixture)
			return;
		string contents;
		fixture.ReadLine(contents);
		fixture.Close();

		SCR_ArsenalManagerComponent arsenal;
		bool restored = SCR_ArsenalManagerComponent.GetArsenalManager(arsenal);
		if (restored)
			arsenal.BLR_ProbeRespawn(GenericEntity.Cast(character), contents);
		JsonSaveContext saved = new JsonSaveContext();
		restored = restored && SCR_PlayerArsenalLoadout.ReadLoadoutString(character, saved);
		if (restored)
			saved.SaveToFile(string.Format("$profile:restored-%1.json", index));
		PrintFormat("[BLRSTANDALONE] Existing kit %1 applied: %2", index, restored);
		if (restored && index == 0)
		{
			PrintFormat("[BLRSTANDALONE] Authoritative arsenal saver wrote a kit: %1", arsenal.BLR_ProbeServerSave(GameEntity.Cast(character)));
			ProbePresetImport(contents);
			if (ProbeExistingPouches(character))
				return;
		}
		SCR_EntityHelper.DeleteEntityAndChildren(character);
	}

	protected static void ProbePresetImport(string contents)
	{
		IEntity character = Spawn(CAMPAIGN_CHARACTER);
		if (!character)
			return;

		SCR_EditableCharacterComponent editable = SCR_EditableCharacterComponent.Cast(character.FindComponent(SCR_EditableCharacterComponent));
		if (editable)
			editable.SetIsPlayerPending(1);
		SCR_JsonLoadContext imported = new SCR_JsonLoadContext();
		imported.ImportFromString(contents);
		JsonSaveContext saved = new JsonSaveContext();
		bool applied = SCR_PlayerArsenalLoadout.ApplyLoadoutString(character, imported)
			&& SCR_PlayerArsenalLoadout.BLR_WriteKit(character, saved);
		if (applied)
			saved.SaveToFile("$profile:import-restored.json");
		PrintFormat("[BLRSTANDALONE] Legacy preset import restored: %1", applied);

		SCR_IdentityManagerComponent identities = SCR_IdentityManagerComponent.GetInstance();
		if (applied && editable && identities)
		{
			identities.BLR_TestCharacterPossession(character);
			PrintFormat("[BLRSTANDALONE] Preset handoff issues no document: %1", !HasIdentityDocument(character));
			identities.BLR_TestCharacterPossession(character);
			PrintFormat("[BLRSTANDALONE] Later ordinary possession can issue a document: %1", HasIdentityDocument(character));
		}
		SCR_EntityHelper.DeleteEntityAndChildren(character);
	}

	protected static bool HasIdentityDocument(IEntity character)
	{
		SCR_IdentityItemStorageComponent identity = SCR_IdentityItemStorageComponent.Cast(character.FindComponent(SCR_IdentityItemStorageComponent));
		if (identity && identity.Get(0))
			return true;
		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		array<IEntity> items = {};
		inventory.GetItems(items);
		foreach (IEntity item : items)
		{
			if (item && item.FindComponent(SCR_IdentityInventoryItemComponent))
				return true;
		}
		return false;
	}

	protected static bool ProbeExistingPouches(IEntity character)
	{
		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		array<BaseInventoryStorageComponent> storages = {};
		manager.GetStorages(storages);
		array<BaseInventoryStorageComponent> pouches = {};
		BaseInventoryStorageComponent chest;
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			if (!EquipmentStorageComponent.Cast(storage))
				continue;
			ResourceName prefab = SCR_ResourceNameUtils.GetPrefabName(storage.GetOwner());
			if (prefab == DOUBLE_POUCH)
				pouches.Insert(storage);
			else if (prefab == TACO_PLACARD)
				chest = storage;
		}
		PrintFormat("[BLRSTANDALONE] Waist pair and chest pouch present: %1", pouches.Count() == 2 && chest != null);
		if (pouches.Count() != 2 || !chest)
			return false;

		array<ResourceName> magazines = {
			"{51A58D5B28B870DD}Prefabs/Weapons/Magazines/FN_FAL/Magazine_FN_FAL_762x51_10rnd_M80_Ball.et",
			"{AE7FD00FA84CE09B}Prefabs/Weapons/Magazines/FN_FAL/Magazine_FN_FAL_762x51_20rnd_M80_Ball.et",
			"{3A99BB9AB0B97D28}Prefabs/Weapons/Magazines/FN_FAL/Magazine_FN_FAL_762x51_30rnd_M80_Ball.et",
			MAGAZINE
		};
		IEntity rifle = Spawn(FAL);
		BaseMuzzleComponent muzzle;
		if (rifle)
		{
			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(rifle.FindComponent(BaseWeaponComponent));
			array<BaseMuzzleComponent> muzzles = {};
			if (weapon && weapon.GetMuzzlesList(muzzles) > 0)
				muzzle = muzzles[0];
		}
		foreach (int index, ResourceName magazine : magazines)
			ProbeMagazine(manager, pouches[0], pouches[1], chest, magazine, muzzle, index);
		ProbeRejectedMagazine(manager, pouches[0]);
		ProbeMagazineCatalog(manager, pouches[0], chest);
		if (rifle)
			SCR_EntityHelper.DeleteEntityAndChildren(rifle);
		return StartPouchExit(character, manager, pouches[0]);
	}

	protected static bool StartPouchExit(IEntity character, SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent pouch)
	{
		BaseInventoryStorageComponent cargo = EquipTestBackpack(manager);
		if (!cargo)
			return false;
		FileHandle list = FileIO.OpenFile("$profile:magazines.txt", FileMode.READ);
		if (!list)
			return false;
		string prefab;
		while (list.ReadLine(prefab) >= 0)
		{
			IEntity magazine = Spawn(prefab);
			if (!magazine)
				continue;
			int slotId = -1;
			if (!BLR_InventoryPlacement.FindManualDestination(manager, pouch, magazine, slotId))
			{
				SCR_EntityHelper.DeleteEntityAndChildren(magazine);
				continue;
			}
			IEntity spare = Spawn(prefab);
			if (spare && manager.CanInsertItemInStorage(spare, cargo) && manager.TryInsertItemInStorage(spare, cargo)
				&& manager.TryInsertItemInStorage(magazine, pouch, slotId))
			{
				list.Close();
				s_ExitCharacter = character;
				s_ExitItem = magazine;
				s_ExitSpare = spare;
				s_ExitPouch = pouch;
				s_ExitCargo = cargo;
				manager.BLR_InsertIntoSelectedGear(magazine, cargo, pouch, null);
				GetGame().GetCallqueue().CallLater(CheckPouchToCargo, 100, false);
				return true;
			}
			if (spare && !manager.TryDeleteItem(spare))
				SCR_EntityHelper.DeleteEntityAndChildren(spare);
			if (!manager.TryDeleteItem(magazine))
				SCR_EntityHelper.DeleteEntityAndChildren(magazine);
		}
		list.Close();
		Print("[BLRSTANDALONE] No compatible GRS magazine and ordinary cargo fixture");
		return false;
	}

	static BaseInventoryStorageComponent EquipTestBackpack(SCR_InventoryStorageManagerComponent manager)
	{
		SCR_CharacterInventoryStorageComponent clothes = SCR_CharacterInventoryStorageComponent.Cast(manager.GetCharacterStorage());
		if (!clothes)
			return null;
		IEntity existing = clothes.GetClothFromArea(LoadoutBackpackArea);
		if (existing)
			return SCR_UniversalInventoryStorageComponent.Cast(existing.FindComponent(SCR_UniversalInventoryStorageComponent));

		IEntity backpack = Spawn("{06B68C58B72EAAC6}Prefabs/Items/Equipment/Backpacks/Backpack_ALICE_Medium.et");
		if (!backpack)
			return null;
		for (int index = 0; index < clothes.GetSlotsCount(); index++)
		{
			LoadoutSlotInfo slot = LoadoutSlotInfo.Cast(clothes.GetSlot(index));
			if (slot && LoadoutBackpackArea.Cast(slot.GetAreaType()) && !slot.GetAttachedEntity()
				&& manager.TryInsertItemInStorage(backpack, clothes, slot.GetID()))
				return SCR_UniversalInventoryStorageComponent.Cast(backpack.FindComponent(SCR_UniversalInventoryStorageComponent));
		}
		SCR_EntityHelper.DeleteEntityAndChildren(backpack);
		return null;
	}

	protected static void CheckPouchToCargo()
	{
		PrintFormat("[BLRSTANDALONE] Pouch to cargo leaves pouch empty and spare untouched: %1",
			BLR_InventoryPlacement.IsPlaced(s_ExitItem, s_ExitCargo, -1)
			&& BLR_InventoryPlacement.IsPlaced(s_ExitSpare, s_ExitCargo, -1)
			&& !s_ExitPouch.Get(0) && !s_ExitPouch.Get(1));
		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(s_ExitCharacter.FindComponent(SCR_InventoryStorageManagerComponent));
		manager.BLR_InsertIntoSelectedGear(s_ExitItem, s_ExitPouch, s_ExitCargo, null);
		bool movedBack = BLR_InventoryPlacement.IsPlaced(s_ExitItem, s_ExitPouch, -1);
		bool dropped = movedBack && manager.TryRemoveItemFromInventory(s_ExitItem, s_ExitPouch);
		GetGame().GetCallqueue().CallLater(CheckPouchToGround, 100, false, dropped);
	}

	protected static void CheckPouchToGround(bool dropped)
	{
		PrintFormat("[BLRSTANDALONE] Pouch to ground leaves pouch empty and spare untouched: %1",
			dropped && !BLR_InventoryPlacement.GetItemSlot(s_ExitItem)
			&& BLR_InventoryPlacement.IsPlaced(s_ExitSpare, s_ExitCargo, -1)
			&& !s_ExitPouch.Get(0) && !s_ExitPouch.Get(1));
		if (s_ExitItem && !BLR_InventoryPlacement.GetItemSlot(s_ExitItem))
			SCR_EntityHelper.DeleteEntityAndChildren(s_ExitItem);
		SCR_EntityHelper.DeleteEntityAndChildren(s_ExitCharacter);
		s_ExitCharacter = null;
		BLR_StandaloneMatrix.Run();
	}

	protected static void ProbeMagazine(SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent first,
		BaseInventoryStorageComponent second, BaseInventoryStorageComponent chest, ResourceName magazine,
		BaseMuzzleComponent muzzle, int index)
	{
		array<IEntity> initialItems = {};
		manager.GetItems(initialItems);
		foreach (IEntity initialItem : initialItems)
		{
			if (initialItem && initialItem.FindComponent(BaseMagazineComponent))
				manager.TryDeleteItem(initialItem);
		}
		IEntity item = Spawn(magazine);
		if (!item)
		{
			PrintFormat("[BLRSTANDALONE] Magazine %1 spawned: 0", index);
			return;
		}
		if (!first.CanStoreItem(item, -1))
		{
			BaseInventoryStorageComponent automaticTarget = manager.FindStorageForInsert(item, first, EStoragePurpose.PURPOSE_ANY);
			manager.BLR_InsertIntoSelectedGear(item, first, null, null);
			PrintFormat("[BLRSTANDALONE] Magazine %1 native waist rejection keeps ground source: %2", index,
				!automaticTarget && !BLR_InventoryPlacement.GetItemSlot(item));
			if (manager.TryInsertItem(item, EStoragePurpose.PURPOSE_DEPOSIT))
			{
				InventoryStorageSlot source = BLR_InventoryPlacement.GetItemSlot(item);
				if (source)
				{
					manager.BLR_InsertIntoSelectedGear(item, first, source.GetStorage(), null);
					PrintFormat("[BLRSTANDALONE] Magazine %1 native waist rejection keeps carried source: %2", index,
						BLR_InventoryPlacement.GetItemSlot(item) == source);
				}
			}
			if (!manager.TryDeleteItem(item))
				SCR_EntityHelper.DeleteEntityAndChildren(item);
			return;
		}
		int originalReserve;
		if (muzzle)
			originalReserve = manager.GetMagazineCountByMuzzle(null, muzzle);
		manager.BLR_InsertIntoSelectedGear(item, first, null, null);
		PrintFormat("[BLRSTANDALONE] Magazine %1 ground to selected waist: %2", index, BLR_InventoryPlacement.IsPlaced(item, first, -1));
		if (index < 3)
			PrintFormat("[BLRSTANDALONE] Magazine %1 counts as FAL reserve: %2", index,
				muzzle && manager.GetMagazineCountByMuzzle(null, muzzle) == originalReserve + 1);
		manager.BLR_InsertIntoSelectedGear(item, second, first, null);
		PrintFormat("[BLRSTANDALONE] Magazine %1 pouch to pouch: %2", index, BLR_InventoryPlacement.IsPlaced(item, second, -1));
		if (index < 3)
		{
			manager.BLR_InsertIntoSelectedGear(item, chest, second, null);
			if (index == 0)
			{
				PrintFormat("[BLRSTANDALONE] TACO rejects FAL 10-round and keeps source: %1",
					!chest.CanStoreItem(item, -1) && BLR_InventoryPlacement.IsPlaced(item, second, -1));
			}
			else
			{
				PrintFormat("[BLRSTANDALONE] Magazine %1 waist to chest: %2", index, BLR_InventoryPlacement.IsPlaced(item, chest, -1));
				manager.BLR_InsertIntoSelectedGear(item, second, chest, null);
				PrintFormat("[BLRSTANDALONE] Magazine %1 chest to waist: %2", index, BLR_InventoryPlacement.IsPlaced(item, second, -1));
			}
		}
		IEntity filler = Spawn(magazine);
		BaseInventoryStorageComponent automatic = manager.FindStorageForInsert(filler, second, EStoragePurpose.PURPOSE_ANY);
		bool automaticallyPlaced = automatic == second && manager.TryInsertItemInStorage(filler, automatic)
			&& BLR_InventoryPlacement.IsPlaced(filler, second, -1);
		PrintFormat("[BLRSTANDALONE] Magazine %1 native automatic Add: %2", index, automaticallyPlaced);
		if (!automaticallyPlaced)
			manager.BLR_InsertIntoSelectedGear(filler, second, null, null);
		IEntity extra = Spawn(magazine);
		manager.BLR_InsertIntoSelectedGear(extra, first, null, null);
		manager.BLR_InsertIntoSelectedGear(extra, second, first, null);
		PrintFormat("[BLRSTANDALONE] Magazine %1 full target keeps source: %2", index,
			BLR_InventoryPlacement.IsPlaced(item, second, -1) && BLR_InventoryPlacement.IsPlaced(filler, second, -1)
			&& BLR_InventoryPlacement.IsPlaced(extra, first, -1));
		if (extra && !manager.TryDeleteItem(extra))
			SCR_EntityHelper.DeleteEntityAndChildren(extra);
		if (filler && !manager.TryDeleteItem(filler))
			SCR_EntityHelper.DeleteEntityAndChildren(filler);
		if (!manager.TryDeleteItem(item))
			SCR_EntityHelper.DeleteEntityAndChildren(item);
	}

	protected static void ProbeRejectedMagazine(SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent target)
	{
		ResourceName prefab = "{FF26FD166271367F}Prefabs/Weapons/Magazines/556x45_MAG5_60_60rnd/Magazine_556x45_MAG5_60_60rnd_Ball_M855.et";
		IEntity item = Spawn(prefab);
		if (!item)
			return;
		BaseInventoryStorageComponent automatic = manager.FindStorageForInsert(item, target, EStoragePurpose.PURPOSE_ANY);
		manager.BLR_InsertIntoSelectedGear(item, target, null, null);
		PrintFormat("[BLRSTANDALONE] 60-round magazine rejected by 2AR stays at source: %1",
			!target.CanStoreItem(item, -1) && !automatic && !BLR_InventoryPlacement.GetItemSlot(item));
		SCR_EntityHelper.DeleteEntityAndChildren(item);
	}

	protected static void ProbeMagazineCatalog(SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent waist, BaseInventoryStorageComponent chest)
	{
		FileHandle list = FileIO.OpenFile("$profile:magazines.txt", FileMode.READ);
		if (!list)
			return;
		array<BaseInventoryStorageComponent> pouches = {waist, chest};
		string line;
		int count;
		int failures;
		while (list.ReadLine(line) >= 0)
		{
			if (line.IsEmpty())
				continue;
			foreach (BaseInventoryStorageComponent pouch : pouches)
			{
				IEntity item = Spawn(line);
				if (!item)
				{
					failures++;
					continue;
				}
				bool fits;
				for (int slotId = 0; slotId < pouch.GetSlotsCount(); slotId++)
				{
					if (pouch.CanStoreItem(item, slotId) && manager.CanInsertItemInStorage(item, pouch, slotId))
					{
						fits = true;
						break;
					}
				}
				manager.BLR_InsertIntoSelectedGear(item, pouch, null, null);
				InventoryStorageSlot actual = BLR_InventoryPlacement.GetItemSlot(item);
				if ((fits && (!actual || actual.GetStorage() != pouch)) || (!fits && actual))
				{
					failures++;
					PrintFormat("[BLRSTANDALONE] Catalog mismatch %1 in %2 (expected fit: %3)",
						line, SCR_ResourceNameUtils.GetPrefabName(pouch.GetOwner()), fits);
				}
				if (!manager.TryDeleteItem(item))
					SCR_EntityHelper.DeleteEntityAndChildren(item);
				count++;
			}
		}
		list.Close();
		PrintFormat("[BLRSTANDALONE] Magazine catalog cases: %1, failures: %2", count, failures);
		PrintFormat("[BLRSTANDALONE] Catalog moves respect native pouch rules: %1", count >= 150 && failures == 0);
	}

	static IEntity Spawn(ResourceName name)
	{
		Resource prefab = Resource.Load(name);
		if (!prefab || !prefab.IsValid())
			return null;
		EntitySpawnParams params = new EntitySpawnParams();
		BaseWorld world = GetGame().GetWorld();
		params.Transform[3] = Vector(1000, world.GetSurfaceY(1000, 1000) + 0.15, 1000);
		return GetGame().SpawnEntityPrefab(prefab, world, params);
	}
}
