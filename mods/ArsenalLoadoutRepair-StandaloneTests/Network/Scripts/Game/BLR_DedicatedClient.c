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
	protected static const ResourceName BELT = "{01D4758E17A25811}Prefabs/Belts/Bison Belts/GRS_Bison_Belt_RG.et";
	protected static const ResourceName POUCH = "{9FF96CE108DDA22B}Prefabs/Pouches/Flat Earth/GRS_SOFLCS_Dual_AR_Pouch_RG.et";
	protected static IEntity s_Arsenal;
	protected static BaseInventoryStorageComponent s_Pouch;
	protected static float s_Time;
	protected static bool s_Requested;
	protected static int s_Attempt;
	protected static int s_LooseMagazines;
	protected static int s_PresetAttempt;
	protected static int s_WaitForHandoff;
	protected static RplId s_PreviousCharacter;

	static void Prepare(int playerId)
	{
		SCR_PlayerController player = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!player)
			return;
		vector origin = "4830 0 7740";
		origin[1] = GetGame().GetWorld().GetSurfaceY(origin[0], origin[2]) + 0.15;
		IEntity character = Spawn("{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et", origin);
		IEntity belt = Spawn(BELT, origin);
		IEntity pouch = Spawn(POUCH, origin);
		s_Arsenal = Spawn(ARSENAL, origin + "2 0 0");
		if (!character || !s_Arsenal)
			return;
		SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.Cast(s_Arsenal.FindComponent(SCR_ArsenalComponent));
		arsenal.SetArsenalSaveType(SCR_EArsenalSaveType.NO_RESTRICTIONS);
		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory || !Attach(inventory, inventory.GetCharacterStorage(), belt) ||
			!Attach(inventory, BaseInventoryStorageComponent.Cast(belt.FindComponent(ClothNodeStorageComponent)), pouch))
		{
			Print("[BLRNETWORK] Could not mount test pouch", LogLevel.ERROR);
			return;
		}
		BaseInventoryStorageComponent pouchStorage = BaseInventoryStorageComponent.Cast(pouch.FindComponent(GRS_EquipmentStorageComponent));
		if (!pouchStorage)
			return;
		for (int i = 0; i < pouchStorage.GetSlotsCount(); i++)
		{
			IEntity existing = pouchStorage.Get(i);
			if (existing)
				inventory.TryDeleteItem(existing);
		}
		SCR_BaseGameMode.Cast(GetGame().GetGameMode()).SetResourceTypeEnabled(false);
		player.SetInitialMainEntity(character);
		PrintFormat("[BLRNETWORK] Server assigned replicated fixture %1", player.GetControlledEntity() == character);
		GetGame().GetCallqueue().CallLater(WaitForCompletedAdd, 500, false, playerId, pouchStorage, 100);
	}

	protected static void WaitForCompletedAdd(int playerId, BaseInventoryStorageComponent pouch, int remaining)
	{
		if (!pouch || remaining <= 0)
			return;

		if (pouch.Get(0) && pouch.Get(1))
		{
			GetGame().GetCallqueue().CallLater(ExerciseBaconPreset, 11000, false, playerId, true);
			return;
		}
		GetGame().GetCallqueue().CallLater(WaitForCompletedAdd, 500, false, playerId, pouch, remaining - 1);
	}

	protected static void ExerciseBaconPreset(int playerId, bool saveFirst)
	{
		PlayerController player = GetGame().GetPlayerManager().GetPlayerController(playerId);
		if (!player || !s_Arsenal)
			return;
		Bacon_GunBuilderUI_PlayerControllerComponent bacon = Bacon_GunBuilderUI_PlayerControllerComponent.Cast(player.FindComponent(Bacon_GunBuilderUI_PlayerControllerComponent));
		SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.Cast(s_Arsenal.FindComponent(SCR_ArsenalComponent));
		SCR_ArsenalManagerComponent manager;
		string faction;
		if (!bacon || !arsenal || !SCR_ArsenalManagerComponent.GetArsenalManager(manager)
			|| !Bacon_GunBuilderUI_Helpers.GetPlayerEntityFactionKey(playerId, faction))
			return;

		// The offline server has no backend identity. Run Bacon's normal server actions against a disposable preset.
		const string testIdentity = "standalone_inventory_regression";
		Bacon_GunBuilderUI_Network_LoadoutRequest request = new Bacon_GunBuilderUI_Network_LoadoutRequest();
		request.loadoutSlotId = 0;
		if (saveFirst)
		{
			request.actionType = Bacon_GunBuilderUI_ActionType.SAVE_LOADOUT;
			bacon.Action_SavePlayerLoadout(request, manager, arsenal, testIdentity, faction, playerId);
			string prefab, data;
			float cost;
			bool saved = bacon.m_LoadoutStorageComponent.GetPlayerLoadoutData(playerId, faction, request.loadoutSlotId, prefab, data, cost);
			PrintFormat("[BLRNETWORK] Bacon server action saved fixture: %1", saved);
			if (!saved)
				return;
		}

		request.actionType = Bacon_GunBuilderUI_ActionType.APPLY_LOADOUT;
		bacon.Action_ApplyPlayerLoadout(arsenal, manager, request, testIdentity, faction, playerId);
		if (saveFirst)
			GetGame().GetCallqueue().CallLater(ExerciseBaconPreset, 8500, false, playerId, false);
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
			if (SCR_ResourceNameUtils.GetPrefabName(storage.GetOwner()) == POUCH && GRS_EquipmentStorageComponent.Cast(storage))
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
		s_Attempt++;
		bacon.RequestAction(request);
		PrintFormat("[BLRNETWORK] Client sent Bacon Add #%1 to dedicated server", s_Attempt);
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
		int count;
		for (int index = 0; index < s_Pouch.GetSlotsCount(); index++)
		{
			IEntity item = s_Pouch.Get(index);
			if (item && SCR_ResourceNameUtils.GetPrefabName(item) == MAGAZINE)
				count++;
		}
		s_LooseMagazines = 0;
		IEntity character = GetGame().GetPlayerController().GetControlledEntity();
		character.GetWorld().QueryEntitiesBySphere(character.GetOrigin(), 7, CountLooseMagazines);
		bool passed = count == Math.Min(s_Attempt, 2) && s_LooseMagazines == 0;
		PrintFormat("[BLRNETWORK] Add %1 expected inventory and no ground item: %2", s_Attempt, passed);
		if (passed && s_Attempt < 3)
			s_Requested = false;
		else if (passed)
		{
			PrintFormat("[BLRNETWORK] Ordinary possession issues one document: %1", CountDocuments(character) == 1);
			s_PreviousCharacter = Bacon_GunBuilderUI_Helpers.GetEntityRplId(character);
			s_WaitForHandoff = 45;
			GetGame().GetCallqueue().CallLater(ObservePresetHandoff, 500, false);
		}
		else
			Print("[BLRNETWORK] FINISHED");
	}

	protected static void ObservePresetHandoff()
	{
		IEntity character = GetGame().GetPlayerController().GetControlledEntity();
		if (character && Bacon_GunBuilderUI_Helpers.GetEntityRplId(character) != s_PreviousCharacter)
		{
			s_PresetAttempt++;
			GetGame().GetCallqueue().CallLater(CheckLoadedPreset, 1500, false);
			return;
		}
		s_WaitForHandoff--;
		if (s_WaitForHandoff > 0)
			GetGame().GetCallqueue().CallLater(ObservePresetHandoff, 500, false);
		else
			Print("[BLRNETWORK] FINISHED without a preset handoff");
	}

	protected static void CheckLoadedPreset()
	{
		IEntity character = GetGame().GetPlayerController().GetControlledEntity();
		bool swapped = character && Bacon_GunBuilderUI_Helpers.GetEntityRplId(character) != s_PreviousCharacter;
		int documents = CountDocuments(character);
		int magazines;
		if (swapped)
		{
			SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
			array<BaseInventoryStorageComponent> storages = {};
			inventory.GetStorages(storages);
			foreach (BaseInventoryStorageComponent storage : storages)
			{
				if (!storage || !GRS_EquipmentStorageComponent.Cast(storage) || SCR_ResourceNameUtils.GetPrefabName(storage.GetOwner()) != POUCH)
					continue;
				for (int index = 0; index < storage.GetSlotsCount(); index++)
				{
					IEntity item = storage.Get(index);
					if (item && SCR_ResourceNameUtils.GetPrefabName(item) == MAGAZINE)
						magazines++;
				}
			}
		}
		bool passed = swapped && documents == 0 && magazines == 2;
		PrintFormat("[BLRNETWORK] Preset load %1 leaves both magazines and no personal documents: %2 (swapped %3, documents %4, magazines %5)",
			s_PresetAttempt, passed, swapped, documents, magazines);
		if (passed && s_PresetAttempt < 2)
		{
			s_PreviousCharacter = Bacon_GunBuilderUI_Helpers.GetEntityRplId(character);
			s_WaitForHandoff = 45;
			GetGame().GetCallqueue().CallLater(ObservePresetHandoff, 500, false);
		}
		else
			Print("[BLRNETWORK] FINISHED");
	}

	protected static int CountDocuments(IEntity character)
	{
		if (!character)
			return -1;
		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory)
			return -1;
		array<IEntity> items = {};
		set<IEntity> identityItems = new set<IEntity>();
		inventory.GetItems(items);
		foreach (IEntity item : items)
		{
			if (item && item.FindComponent(SCR_IdentityInventoryItemComponent))
				identityItems.Insert(item);
		}
		SCR_IdentityItemStorageComponent identity = SCR_IdentityItemStorageComponent.Cast(character.FindComponent(SCR_IdentityItemStorageComponent));
		if (identity)
		{
			items.Clear();
			identity.GetAll(items);
			foreach (IEntity item : items)
			{
				if (item && item.FindComponent(SCR_IdentityInventoryItemComponent))
					identityItems.Insert(item);
			}
		}
		return identityItems.Count();
	}

	protected static bool CountLooseMagazines(IEntity entity)
	{
		if (SCR_ResourceNameUtils.GetPrefabName(entity) == MAGAZINE && !BLR_InventoryPlacement.GetItemSlot(entity))
			s_LooseMagazines++;
		return true;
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
