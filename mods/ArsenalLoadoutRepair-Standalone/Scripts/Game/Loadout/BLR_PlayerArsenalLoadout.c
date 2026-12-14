modded class SCR_ArsenalManagerComponent
{
	override protected void DoSetPlayerLoadout(int playerId, string loadoutString, GameEntity characterEntity,
		SCR_EArsenalSupplyCostType arsenalSupplyType)
	{
		// Vanilla has already checked the faction, equipment and save permissions before reaching this call.
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(characterEntity);
		if (character && !loadoutString.IsEmpty() && character.GetFaction())
		{
			JsonSaveContext context = new JsonSaveContext();
			if (context.WriteValue(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_FACTION_KEY, character.GetFaction().GetFactionKey())
				&& SCR_PlayerArsenalLoadout.BLR_WriteKit(character, context))
				loadoutString = context.SaveToString();
		}
		super.DoSetPlayerLoadout(playerId, loadoutString, characterEntity, arsenalSupplyType);
	}
}

modded class SCR_PlayerArsenalLoadout
{
	override void OnLoadoutSpawned(GenericEntity pOwner, int playerId)
	{
		SCR_ArsenalManagerComponent arsenal;
		SCR_ArsenalPlayerLoadout record;
		UUID identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		if (!pOwner || !SCR_ArsenalManagerComponent.GetArsenalManager(arsenal)
			|| !arsenal.GetPlayerArsenalLoadout(identity, record))
		{
			super.OnLoadoutSpawned(pOwner, playerId);
			return;
		}

		FactionAffiliationComponent factionComponent = FactionAffiliationComponent.Cast(pOwner.FindComponent(FactionAffiliationComponent));
		if (!factionComponent)
			return;
		factionComponent.SetAffiliatedFactionByKey(GetFactionKey());
		Faction faction = factionComponent.GetAffiliatedFaction();
		JsonLoadContext context = new JsonLoadContext();
		string savedFaction;
		if (!faction || !context.LoadFromString(record.loadout) || !context.ReadValue(ARSENALLOADOUT_FACTION_KEY, savedFaction)
			|| savedFaction == ARSENALLOADOUT_FACTIONKEY_NONE || savedFaction != faction.GetFactionKey())
		{
			arsenal.SetPlayerArsenalLoadout(playerId, null, null, SCR_EArsenalSupplyCostType.RESPAWN_COST);
			return;
		}

		// Deploy uses the class's original static restore unless this instance callback selects the repair.
		if (!BLR_ReadKit(pOwner, context))
			Print("[Arsenal Loadout Repair] Saved kit could not be fully restored during deployment.", LogLevel.WARNING);
		if (ShouldApplyCamouflage(playerId))
			ApplyCamouflageToCharacter(pOwner);
	}

	override static bool ReadLoadoutString(IEntity owner, SaveContext context)
	{
		return BLR_WriteKit(owner, context);
	}

	static bool BLR_WriteKit(IEntity owner, SaveContext context)
	{
		if (!context.StartObject(ARSENALLOADOUT_KEY))
			return false;

		bool saved = BLR_SaveEntity(owner, context) && ReadCharacterDataLoadoutString(owner, context);
		return context.EndObject() && saved;
	}

	protected static bool BLR_SaveEntity(IEntity owner, SaveContext context)
	{
		if (!context.WriteValue("prefab", SCR_ResourceNameUtils.GetPrefabName(owner)) || !ReadEntityCustomDataString(owner, context))
			return false;

		set<BaseInventoryStorageComponent> candidates = new set<BaseInventoryStorageComponent>();
		FindStorageComponents(owner, candidates);
		array<typename> standardStorages = {};
		SCR_ArsenalManagerComponent.GetArsenalLoadoutComponentsToCheck(standardStorages);
		array<BaseInventoryStorageComponent> storages = {};
		foreach (BaseInventoryStorageComponent candidate : candidates)
		{
			if (candidate && BLR_ShouldSaveStorage(candidate, standardStorages))
				storages.Insert(candidate);
		}

		int storageCount = storages.Count();
		if (storageCount == 0)
			return true;
		if (!context.StartArray("storages", storageCount))
			return false;

		bool saved = true;
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			if (!context.StartObject())
			{
				saved = false;
				break;
			}
			saved = context.WriteValue("id", GetComponentIdentifier(owner, storage)) && BLR_SaveSlots(storage, context);
			if (!context.EndObject() || !saved)
			{
				saved = false;
				break;
			}
		}
		return context.EndArray() && saved;
	}

	protected static bool BLR_ShouldSaveStorage(BaseInventoryStorageComponent storage, array<typename> standardStorages)
	{
		if (SCR_IdentityItemStorageComponent.Cast(storage))
			return false;

		typename storageType = storage.Type();
		foreach (typename standardType : standardStorages)
		{
			if (storageType == standardType || storageType.IsInherited(standardType))
				return true;
		}
		return false;
	}

	protected static bool BLR_SaveSlots(BaseInventoryStorageComponent storage, SaveContext context)
	{
		array<InventoryStorageSlot> slots = {};
		map<int, IEntity> items = new map<int, IEntity>();

		// Preserve vanilla's dependency order for weapon attachments.
		foreach (InventoryItemComponent item : GetSlotItems(storage))
		{
			if (item)
				slots.Insert(item.GetParentSlot());
		}
		// Some visible attachments are mounted directly by the gear's slot script.
		for (int i = 0, count = storage.GetSlotsCount(); i < count; i++)
			slots.Insert(storage.GetSlot(i));

		array<int> slotIds = {};
		foreach (InventoryStorageSlot slot : slots)
		{
			if (!slot || slot.GetStorage() != storage || items.Contains(slot.GetID()))
				continue;
			IEntity itemEntity = slot.GetAttachedEntity();
			if (!itemEntity || itemEntity.FindComponent(SCR_IdentityInventoryItemComponent)
				|| SCR_ResourceNameUtils.GetPrefabName(itemEntity).IsEmpty())
				continue;
			items.Insert(slot.GetID(), itemEntity);
			slotIds.Insert(slot.GetID());
		}

		int slotCount = slotIds.Count();
		if (!context.StartMap("slots", slotCount))
			return false;
		bool saved = true;
		foreach (int slotId : slotIds)
		{
			if (!context.WriteMapKey(slotId.ToString()) || !context.StartObject())
			{
				saved = false;
				break;
			}
			saved = BLR_SaveEntity(items.Get(slotId), context);
			if (!context.EndObject() || !saved)
			{
				saved = false;
				break;
			}
		}
		return context.EndMap() && saved;
	}

	override static bool ApplyLoadoutString(IEntity owner, LoadContext context)
	{
		if (!BLR_ReadKit(owner, context))
			return false;

		if (Replication.IsServer())
		{
			SCR_EditableCharacterComponent character = SCR_EditableCharacterComponent.Cast(owner.FindComponent(SCR_EditableCharacterComponent));
			if (character && character.GetIsPlayerPending())
				character.BLR_SkipIdentityOnKitHandoff();
		}
		return true;
	}

	protected static bool BLR_ReadKit(IEntity owner, LoadContext context)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(owner.FindComponent(InventoryStorageManagerComponent));
		if (!manager || !context.StartObject(ARSENALLOADOUT_KEY))
			return false;

		array<IEntity> deferredMagazines = {};
		bool loaded = ApplyEntityCustomDataString(owner, context) &&
			BLR_ApplyStorage(owner, context, manager, deferredMagazines) &&
			ApplyCharacterDataLoadoutString(owner, context);
		loaded = context.EndObject() && loaded;
		BLR_PlaceDeferredMagazines(manager, deferredMagazines, loaded);
		return loaded;
	}

	override protected static bool ApplyEntityStorageString(
		IEntity owner, LoadContext context, InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent parentStorage = null, int slotId = -1)
	{
		array<IEntity> deferredMagazines = {};
		bool loaded = BLR_ApplyStorage(owner, context, manager, deferredMagazines);
		BLR_PlaceDeferredMagazines(manager, deferredMagazines, loaded);
		return loaded;
	}

	protected static bool BLR_ApplyStorage(IEntity owner, LoadContext context,
		InventoryStorageManagerComponent manager, array<IEntity> deferredMagazines)
	{
		if (!context.DoesKeyExist("storages"))
			return true;
		int storageCount;
		if (!context.StartArray("storages", storageCount))
		{
			PrintFormat("[Arsenal Loadout Repair] Invalid storage array on %1.", SCR_ResourceNameUtils.GetPrefabName(owner), level: LogLevel.WARNING);
			return false;
		}

		set<BaseInventoryStorageComponent> candidates = new set<BaseInventoryStorageComponent>();
		FindStorageComponents(owner, candidates);
		bool read = true;
		for (int i = 0; i < storageCount; i++)
		{
			if (!context.StartObject())
			{
				read = false;
				break;
			}

			string id;
			read = context.Read(id);
			// The identity manager owns this slot and issues new documents during possession.
			if (read && !id.StartsWith("SCR_IdentityItemStorageComponent:"))
			{
				BaseInventoryStorageComponent storage = BLR_FindSavedStorage(owner, candidates, id);
				if (storage)
				{
					candidates.RemoveItem(storage);
					read = BLR_ApplySlots(storage, context, manager, deferredMagazines);
				}
				else
				{
					PrintFormat("[Arsenal Loadout Repair] Missing storage %1 on %2. Continuing.", id, SCR_ResourceNameUtils.GetPrefabName(owner), level: LogLevel.WARNING);
				}
			}
			if (!context.EndObject() || !read)
			{
				read = false;
				break;
			}
		}
		bool closed = context.EndArray();
		if (!closed || !read)
			PrintFormat("[Arsenal Loadout Repair] Could not read storage data on %1.", SCR_ResourceNameUtils.GetPrefabName(owner), level: LogLevel.WARNING);
		return closed && read;
	}

	protected static BaseInventoryStorageComponent BLR_FindSavedStorage(IEntity owner,
		set<BaseInventoryStorageComponent> candidates, string id)
	{
		BaseInventoryStorageComponent sameType;
		int typeCount;
		foreach (BaseInventoryStorageComponent candidate : candidates)
		{
			if (!candidate)
				continue;
			if (GetComponentIdentifier(owner, candidate) == id)
				return candidate;
			if (id.StartsWith(candidate.ClassName() + ":"))
			{
				sameType = candidate;
				typeCount++;
			}
		}
		// The character prefab used for respawn can give the same component a different source GUID.
		if (typeCount == 1)
			return sameType;
		return null;
	}

	protected static bool BLR_ApplySlots(BaseInventoryStorageComponent storage, LoadContext context,
		InventoryStorageManagerComponent manager, array<IEntity> deferredMagazines)
	{
		int slotCount;
		if (!context.StartMap("slots", slotCount))
		{
			PrintFormat("[Arsenal Loadout Repair] Invalid slot map in %1 on %2.", storage.ClassName(), SCR_ResourceNameUtils.GetPrefabName(storage.GetOwner()), level: LogLevel.WARNING);
			return false;
		}

		array<string> keys = {};
		set<int> savedIds = new set<int>();
		for (int i = 0; i < slotCount; i++)
		{
			string key;
			if (!context.ReadMapKey(i, key))
			{
				context.EndMap();
				return false;
			}
			int id = key.ToInt(-1);
			if (id < 0 || savedIds.Contains(id))
			{
				context.EndMap();
				return false;
			}
			keys.Insert(key);
			savedIds.Insert(id);
		}

		bool clothes = CharacterInventoryStorageComponent.Cast(storage) || ClothNodeStorageComponent.Cast(storage);
		set<int> restoredIds = new set<int>();
		array<InventoryItemComponent> defaults = {};
		storage.GetOwnedItems(defaults, false);
		// Defaults can fill limited-capacity pouches before the saved slots are restored.
		if (!clothes)
			BLR_ClearDefaults(storage, manager, defaults, savedIds);

		bool read = true;
		foreach (string key : keys)
		{
			if (!context.StartObject(key))
			{
				read = false;
				break;
			}
			read = BLR_ApplySlot(storage, key.ToInt(), context, manager, clothes, restoredIds, savedIds, deferredMagazines);
			if (!context.EndObject() || !read)
			{
				read = false;
				break;
			}
		}
		bool closed = context.EndMap();
		if (clothes && closed && read)
			BLR_ClearDefaults(storage, manager, defaults, restoredIds);
		if (!closed || !read)
			PrintFormat("[Arsenal Loadout Repair] Could not read slots in %1 on %2.", storage.ClassName(), SCR_ResourceNameUtils.GetPrefabName(storage.GetOwner()), level: LogLevel.WARNING);
		return closed && read;
	}

	protected static void BLR_ClearDefaults(BaseInventoryStorageComponent storage, InventoryStorageManagerComponent manager,
		array<InventoryItemComponent> defaults, set<int> keep)
	{
		foreach (InventoryItemComponent item : defaults)
		{
			if (!item || SCR_IdentityInventoryItemComponent.Cast(item))
				continue;
			InventoryStorageSlot slot = item.GetParentSlot();
			if (slot && slot.GetStorage() == storage && !keep.Contains(slot.GetID()) && !manager.TryDeleteItem(item.GetOwner()))
				PrintFormat("[Arsenal Loadout Repair] Could not clear default from %1 slot %2.", storage.ClassName(), slot.GetID(), level: LogLevel.WARNING);
		}
	}

	protected static bool BLR_ApplySlot(BaseInventoryStorageComponent storage, int slotId, LoadContext context,
		InventoryStorageManagerComponent manager, bool clothes, set<int> restoredIds, set<int> savedIds,
		array<IEntity> deferredMagazines)
	{
		ResourceName prefab;
		if (!context.Read(prefab))
			return false;

		IEntity item = storage.Get(slotId);
		if (item && SCR_IdentityInventoryItemComponent.Cast(item.FindComponent(SCR_IdentityInventoryItemComponent))
			&& SCR_ResourceNameUtils.GetPrefabName(item) == prefab)
			return true;

		if (!item || SCR_ResourceNameUtils.GetPrefabName(item) != prefab || restoredIds.Contains(slotId))
		{
			Resource resource = Resource.Load(prefab);
			if (!resource || !resource.IsValid())
			{
				if (item)
					restoredIds.Insert(slotId);
				BLR_LogSlotFailure(storage, slotId, prefab);
				return true;
			}
			if (BLR_IsIdentityPrefab(resource))
				return true;
			if (clothes)
				item = BLR_RestoreClothing(storage, slotId, manager, resource, prefab, restoredIds, savedIds);
			else
			{
				if (item && !manager.TryDeleteItem(item))
				{
					BLR_LogSlotFailure(storage, slotId, prefab);
					return true;
				}
				item = null;
				if (manager.TrySpawnPrefabToStorage(prefab, storage, slotId))
					item = storage.Get(slotId);
				if (!item)
					item = BLR_InsertEntity(storage, slotId, manager, resource, deferredMagazines);
			}
			if (!item || SCR_ResourceNameUtils.GetPrefabName(item) != prefab)
			{
				BLR_LogSlotFailure(storage, slotId, prefab);
				return true;
			}
		}

		restoredIds.Insert(slotId);
		return ApplyEntityCustomDataString(item, context) && BLR_ApplyStorage(item, context, manager, deferredMagazines);
	}

	protected static bool BLR_IsIdentityPrefab(Resource prefab)
	{
		IEntitySource source = prefab.GetResource().ToEntitySource();
		if (!source)
			return false;

		for (int index = 0, count = source.GetComponentCount(); index < count; index++)
		{
			IEntityComponentSource component = source.GetComponent(index);
			if (component && component.GetClassName().ToType().IsInherited(SCR_IdentityInventoryItemComponent))
				return true;
		}
		return false;
	}

	protected static IEntity BLR_RestoreClothing(BaseInventoryStorageComponent storage, inout int slotId,
		InventoryStorageManagerComponent manager, Resource resource, ResourceName prefab, set<int> restoredIds, set<int> savedIds)
	{
		IEntity entity = BLR_SpawnEntity(storage, resource);
		if (!entity)
			return null;

		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(entity.FindComponent(BaseLoadoutClothComponent));
		LoadoutSlotInfo exact = LoadoutSlotInfo.Cast(storage.GetSlot(slotId));
		LoadoutAreaType area;
		if (cloth)
			area = cloth.GetAreaType();
		bool exactArea = exact && exact.GetAreaType() && area && exact.GetAreaType().Type() == area.Type();
		int destination = slotId;
		bool character = CharacterInventoryStorageComponent.Cast(storage) != null;
		// Mod order can renumber clothing slots. Prefer the saved slot when its equipment area agrees.
		if (area && !exactArea)
		{
			destination = -1;
			for (int i = 0; i < storage.GetSlotsCount(); i++)
			{
				LoadoutSlotInfo candidate = LoadoutSlotInfo.Cast(storage.GetSlot(i));
				if (!candidate || !candidate.GetAreaType() || candidate.GetAreaType().Type() != area.Type())
					continue;
				int candidateId = candidate.GetID();
				if (restoredIds.Contains(candidateId) || (!character && savedIds.Contains(candidateId)))
					continue;
				destination = candidateId;
				break;
			}
		}
		if (destination >= 0 && !restoredIds.Contains(destination))
		{
			IEntity existing = storage.Get(destination);
			if (existing && SCR_ResourceNameUtils.GetPrefabName(existing) == prefab)
			{
				SCR_EntityHelper.DeleteEntityAndChildren(entity);
				slotId = destination;
				return existing;
			}
			if (existing)
			{
				if (manager.CanReplaceItem(entity, storage, destination)
					&& manager.TryReplaceItem(entity, storage, destination) && storage.Get(destination) == entity)
				{
					manager.TryDeleteItem(existing);
					slotId = destination;
					return entity;
				}
				// Keep the spawn template's clothing if the saved replacement cannot be equipped.
				restoredIds.Insert(destination);
			}
			else if (!existing && manager.TryInsertItemInStorage(entity, storage, destination) && storage.Get(destination) == entity)
			{
				slotId = destination;
				return entity;
			}
		}
		SCR_EntityHelper.DeleteEntityAndChildren(entity);
		return null;
	}

	protected static IEntity BLR_SpawnEntity(BaseInventoryStorageComponent storage, Resource resource)
	{
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		storage.GetOwner().GetWorldTransform(params.Transform);
		return GetGame().SpawnEntityPrefab(resource, storage.GetOwner().GetWorld(), params);
	}

	protected static IEntity BLR_InsertEntity(BaseInventoryStorageComponent storage, int slotId,
		InventoryStorageManagerComponent manager, Resource resource, array<IEntity> deferredMagazines)
	{
		// Some scripted gear slots validate the entity's attributes rather than its prefab.
		IEntity entity = BLR_SpawnEntity(storage, resource);
		if (!entity)
			return null;
		if (manager.TryInsertItemInStorage(entity, storage, slotId) && storage.Get(slotId) == entity)
			return entity;

		if (entity.FindComponent(BaseMagazineComponent) && !BLR_InventoryPlacement.GetItemSlot(entity))
		{
			deferredMagazines.Insert(entity);
			return entity;
		}
		SCR_EntityHelper.DeleteEntityAndChildren(entity);
		return null;
	}

	protected static void BLR_PlaceDeferredMagazines(InventoryStorageManagerComponent manager, array<IEntity> magazines, bool loaded)
	{
		// Wait until all the saved clothing is equipped before searching for usable reserve storage.
		foreach (IEntity magazine : magazines)
		{
			if (!magazine)
				continue;
			if (loaded && manager.TryInsertItem(magazine, EStoragePurpose.PURPOSE_DEPOSIT) && manager.Contains(magazine))
				continue;
			PrintFormat("[Arsenal Loadout Repair] No compatible storage for saved magazine %1.",
				SCR_ResourceNameUtils.GetPrefabName(magazine), level: LogLevel.WARNING);
			SCR_EntityHelper.DeleteEntityAndChildren(magazine);
		}
	}

	protected static void BLR_LogSlotFailure(BaseInventoryStorageComponent storage, int slotId, ResourceName prefab)
	{
		PrintFormat("[Arsenal Loadout Repair] Could not restore %1 to %2 slot %3 on %4. Continuing.",
			prefab, storage.ClassName(), slotId, SCR_ResourceNameUtils.GetPrefabName(storage.GetOwner()), level: LogLevel.WARNING);
	}
}
