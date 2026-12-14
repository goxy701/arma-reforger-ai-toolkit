modded class SCR_PlayerArsenalLoadout
{
	override static bool ReadLoadoutString(IEntity owner, SaveContext context)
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
		array<BaseInventoryStorageComponent> storages = {};
		foreach (BaseInventoryStorageComponent candidate : candidates)
		{
			if (candidate && ShouldSaveStorage(candidate))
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
			if (!itemEntity || SCR_ResourceNameUtils.GetPrefabName(itemEntity).IsEmpty())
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
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(owner.FindComponent(InventoryStorageManagerComponent));
		if (!manager || !context.StartObject(ARSENALLOADOUT_KEY))
			return false;

		bool loaded = ApplyEntityCustomDataString(owner, context) &&
			ApplyEntityStorageString(owner, context, manager) &&
			ApplyCharacterDataLoadoutString(owner, context);
		return context.EndObject() && loaded;
	}

	override protected static bool ApplyEntityStorageString(
		IEntity owner, LoadContext context, InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent parentStorage = null, int slotId = -1)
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
			if (read)
			{
				BaseInventoryStorageComponent storage;
				foreach (BaseInventoryStorageComponent candidate : candidates)
				{
					if (candidate && GetComponentIdentifier(owner, candidate) == id)
					{
						storage = candidate;
						break;
					}
				}
				if (storage)
				{
					candidates.RemoveItem(storage);
					read = BLR_ApplySlots(storage, context, manager);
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

	protected static bool BLR_ApplySlots(BaseInventoryStorageComponent storage, LoadContext context, InventoryStorageManagerComponent manager)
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
			read = BLR_ApplySlot(storage, key.ToInt(), context, manager, clothes, restoredIds, savedIds);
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
			if (!item)
				continue;
			InventoryStorageSlot slot = item.GetParentSlot();
			if (slot && slot.GetStorage() == storage && !keep.Contains(slot.GetID()) && !manager.TryDeleteItem(item.GetOwner()))
				PrintFormat("[Arsenal Loadout Repair] Could not clear default from %1 slot %2.", storage.ClassName(), slot.GetID(), level: LogLevel.WARNING);
		}
	}

	protected static bool BLR_ApplySlot(BaseInventoryStorageComponent storage, int slotId, LoadContext context,
		InventoryStorageManagerComponent manager, bool clothes, set<int> restoredIds, set<int> savedIds)
	{
		ResourceName prefab;
		if (!context.Read(prefab))
			return false;

		IEntity item = storage.Get(slotId);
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
			if (clothes)
				item = BLR_RestoreClothing(storage, slotId, manager, resource, prefab, restoredIds, savedIds);
			else if (item && !manager.TryDeleteItem(item))
				item = null;
			else if (manager.TrySpawnPrefabToStorage(prefab, storage, slotId))
				item = storage.Get(slotId);
			else
				item = BLR_InsertEntity(storage, slotId, manager, resource);
			if (!item || SCR_ResourceNameUtils.GetPrefabName(item) != prefab)
			{
				BLR_LogSlotFailure(storage, slotId, prefab);
				return true;
			}
		}

		restoredIds.Insert(slotId);
		return ApplyEntityCustomDataString(item, context) && ApplyEntityStorageString(item, context, manager, storage, slotId);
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
			if (existing && manager.CanReplaceItem(entity, storage, destination))
			{
				if (manager.TryReplaceItem(entity, storage, destination) && storage.Get(destination) == entity)
				{
					manager.TryDeleteItem(existing);
					slotId = destination;
					return entity;
				}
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

	protected static IEntity BLR_InsertEntity(BaseInventoryStorageComponent storage, int slotId, InventoryStorageManagerComponent manager, Resource resource)
	{
		// Some scripted gear slots validate the entity's attributes rather than its prefab.
		IEntity entity = BLR_SpawnEntity(storage, resource);
		if (!entity)
			return null;
		if (manager.TryInsertItemInStorage(entity, storage, slotId) && storage.Get(slotId) == entity)
			return entity;

		SCR_EntityHelper.DeleteEntityAndChildren(entity);
		return null;
	}

	protected static void BLR_LogSlotFailure(BaseInventoryStorageComponent storage, int slotId, ResourceName prefab)
	{
		PrintFormat("[Arsenal Loadout Repair] Could not restore %1 to %2 slot %3 on %4. Continuing.",
			prefab, storage.ClassName(), slotId, SCR_ResourceNameUtils.GetPrefabName(storage.GetOwner()), level: LogLevel.WARNING);
	}
}
