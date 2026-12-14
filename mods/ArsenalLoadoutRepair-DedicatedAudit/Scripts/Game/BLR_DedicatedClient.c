modded class SCR_BaseGameMode
{
	protected override void OnPlayerRegistered(int playerId)
	{
		super.OnPlayerRegistered(playerId);
		if (RplSession.Mode() == RplMode.Dedicated)
			GetGame().GetCallqueue().CallLater(BLR_DedicatedClient.Prepare, 1500, false, playerId);
	}
}

modded class ArmaReforgerScripted
{
	override void OnUpdate(BaseWorld world, float timeslice)
	{
		super.OnUpdate(world, timeslice);
		if (RplSession.Mode() == RplMode.Client)
			BLR_DedicatedClient.Update(timeslice);
	}
}

class BLR_DedicatedClient
{
	protected static const ResourceName ARSENAL = "{B642B7B2BF172CF5}Prefabs/Compositions/Misc/CustomEntities/InteractionPoints/ArsenalBox_US_Weapons_NoAffiliation.et";
	protected static const ResourceName MAGAZINE = "{51A58D5B28B870DD}Prefabs/Weapons/Magazines/FN_FAL/Magazine_FN_FAL_762x51_10rnd_M80_Ball.et";
	#ifdef BLR_WAIST_TEST
	protected static const ResourceName BELT = "{01D4758E17A25811}Prefabs/Belts/Bison Belts/GRS_Bison_Belt_RG.et";
	protected static const ResourceName POUCH = "{9FF96CE108DDA22B}Prefabs/Pouches/Flat Earth/GRS_SOFLCS_Dual_AR_Pouch_RG.et";
	#else
	protected static const ResourceName BELT = "{1E8B7B0148FD0208}Assets/Character/Belts/MTAC_Belt/Prefab/Mtac_RPS_Coyote.et";
	protected static const ResourceName POUCH = "{E8CBB36FB02FD6E6}Prefabs/Characters/Pouches/SinglePouch/ATAKA_RG.et";
	#endif
	protected static IEntity s_Arsenal;
	protected static BaseInventoryStorageComponent s_Pouch;
	protected static float s_Time;
	protected static bool s_Requested;

	static void Prepare(int playerId)
	{
		PlayerController player = GetGame().GetPlayerManager().GetPlayerController(playerId);
		if (!player)
			return;
		vector origin = "4830 0 7740";
		origin[1] = GetGame().GetWorld().GetSurfaceY(origin[0], origin[2]) + 0.15;
		IEntity character = Spawn("{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et", origin);
		IEntity belt = Spawn(BELT, origin);
		IEntity pouch = Spawn(POUCH, origin);
		Spawn("{8EF8A5F46FAFC199}Prefabs/Characters/Pouches/SinglePouch/ATAKA_MM14.et", origin + "1 0 0");
		s_Arsenal = Spawn(ARSENAL, origin + "2 0 0");
		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory || !Attach(inventory, inventory.GetCharacterStorage(), belt) ||
			!Attach(inventory, BaseInventoryStorageComponent.Cast(belt.FindComponent(ClothNodeStorageComponent)), pouch))
		{
			Print("[BLRNETWORK] Could not mount test pouch", LogLevel.ERROR);
			return;
		}
		#ifdef BLR_WAIST_TEST
		BaseInventoryStorageComponent pouchStorage = BaseInventoryStorageComponent.Cast(pouch.FindComponent(GRS_EquipmentStorageComponent));
		if (!pouchStorage)
			return;
		for (int i = 0; i < pouchStorage.GetSlotsCount(); i++)
		{
			IEntity existing = pouchStorage.Get(i);
			if (existing)
				inventory.TryDeleteItem(existing);
		}
		#endif
		SCR_BaseGameMode.Cast(GetGame().GetGameMode()).SetResourceTypeEnabled(false);
		PrintFormat("[BLRNETWORK] Server assigned replicated fixture %1", player.SetControlledEntity(character));
	}

	static void Update(float timeSlice)
	{
		s_Time += timeSlice;
		if (s_Requested || s_Time < 0.5)
			return;
		s_Time = 0;
		PlayerController player = GetGame().GetPlayerController();
		if (!player || !player.GetControlledEntity())
			return;
		IEntity character = player.GetControlledEntity();
		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory)
			return;
		array<BaseInventoryStorageComponent> storages = {};
		inventory.GetStorages(storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			#ifdef BLR_WAIST_TEST
			if (SCR_ResourceNameUtils.GetPrefabName(storage.GetOwner()) == POUCH && GRS_EquipmentStorageComponent.Cast(storage))
			#else
			if (SCR_ResourceNameUtils.GetPrefabName(storage.GetOwner()) == POUCH && Minne_PocketStorageComponent.Cast(storage))
			#endif
			{
				s_Pouch = storage;
				break;
			}
		}
		if (!s_Pouch)
			return;
		character.GetWorld().QueryEntitiesBySphere(character.GetOrigin(), 7, FindArsenal);
		if (!s_Arsenal)
			return;
		RplId target = Replication.FindItemId(s_Pouch);
		RplId arsenal = Bacon_GunBuilderUI_Helpers.GetEntityRplId(s_Arsenal);
		Bacon_GunBuilderUI_PlayerControllerComponent bacon = Bacon_GunBuilderUI_PlayerControllerComponent.Cast(player.FindComponent(Bacon_GunBuilderUI_PlayerControllerComponent));
		if (!target.IsValid() || !arsenal.IsValid() || !bacon)
			return;

		Bacon_GunBuilderUI_Network_StorageRequest request = new Bacon_GunBuilderUI_Network_StorageRequest();
		request.actionType = Bacon_GunBuilderUI_ActionType.ADD_ITEM;
		request.prefab = MAGAZINE;
		request.storageRplId = target;
		request.arsenalEntityRplId = arsenal;
		s_Requested = true;
		bacon.RequestAction(request);
		Print("[BLRNETWORK] Client sent Bacon Add to dedicated server");
		GetGame().GetCallqueue().CallLater(CheckResult, 4000, false);
	}

	protected static bool FindArsenal(IEntity entity)
	{
		if (SCR_ResourceNameUtils.GetPrefabName(entity) != ARSENAL)
			return true;
		s_Arsenal = entity;
		return false;
	}

	protected static void CheckResult()
	{
		IEntity item = s_Pouch.Get(0);
		if (!item)
			item = s_Pouch.Get(1);
		bool placed = item && SCR_ResourceNameUtils.GetPrefabName(item) == MAGAZINE;
		PrintFormat("[BLRNETWORK] Client sees the 10-round FAL magazine in the server-controlled pouch: %1", placed);
	}

	protected static bool Attach(SCR_InventoryStorageManagerComponent inventory, BaseInventoryStorageComponent storage, IEntity entity)
	{
		if (!storage || !entity)
			return false;
		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(entity.FindComponent(BaseLoadoutClothComponent));
		if (!cloth || !cloth.GetAreaType())
			return false;
		for (int i = 0; i < storage.GetSlotsCount(); i++)
		{
			LoadoutSlotInfo slot = LoadoutSlotInfo.Cast(storage.GetSlot(i));
			if (!slot || !slot.GetAreaType() || slot.GetAreaType().Type() != cloth.GetAreaType().Type())
				continue;
			IEntity original = slot.GetAttachedEntity();
			if (original && !inventory.TryDeleteItem(original))
				continue;
			if (inventory.TryInsertItemInStorage(entity, storage, slot.GetID()))
				return true;
		}
		return false;
	}

	protected static IEntity Spawn(ResourceName prefab, vector position)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;
		EntitySpawnParams params = new EntitySpawnParams();
		params.Transform[3] = position;
		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}
}
