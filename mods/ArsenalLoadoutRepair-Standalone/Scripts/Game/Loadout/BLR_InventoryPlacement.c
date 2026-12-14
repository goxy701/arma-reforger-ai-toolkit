class BLR_InventoryPlacement
{
	static BaseInventoryStorageComponent FindManualDestination(SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent storage, IEntity item, inout int slotId)
	{
		if (!manager || !storage || !item || !DlcManager.Get().CanUseEntity(manager.GetOwner(), item))
			return null;

		if (slotId >= 0)
		{
			if (CanUseSlot(manager, storage, item, storage.GetSlot(slotId)))
				return storage;
			return null;
		}

		// An opened equipment storage is already a concrete target.
		if (EquipmentStorageComponent.Cast(storage))
			return FindEquipmentSlot(manager, storage, item, slotId);

		IEntity gear = storage.GetOwner();
		if (!gear || gear == item)
			return null;

		set<BaseInventoryStorageComponent> candidates = new set<BaseInventoryStorageComponent>();
		if (ClothNodeStorageComponent.Cast(storage))
		{
			set<IEntity> visited = new set<IEntity>();
			CollectGearStorages(gear, visited, candidates);
		}
		else
		{
			// Some pouch widgets expose their bulk storage while their visible slots live on the same entity.
			SCR_PlayerArsenalLoadout.FindStorageComponents(gear, candidates);
		}

		foreach (BaseInventoryStorageComponent candidate : candidates)
		{
			if (!EquipmentStorageComponent.Cast(candidate) || SCR_WeaponAttachmentsStorageComponent.Cast(candidate))
				continue;
			if (FindEquipmentSlot(manager, candidate, item, slotId))
				return candidate;
		}
		if (!ClothNodeStorageComponent.Cast(storage) && CanPlace(manager, storage, item, -1))
			return storage;
		foreach (BaseInventoryStorageComponent candidate : candidates)
		{
			if (candidate && candidate != storage && !EquipmentStorageComponent.Cast(candidate)
				&& !ClothNodeStorageComponent.Cast(candidate) && CanPlace(manager, candidate, item, -1))
				return candidate;
		}
		return null;
	}

	protected static BaseInventoryStorageComponent FindEquipmentSlot(SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent storage, IEntity item, inout int slotId)
	{
		for (int i = 0, count = storage.GetSlotsCount(); i < count; i++)
		{
			InventoryStorageSlot slot = storage.GetSlot(i);
			if (!CanUseSlot(manager, storage, item, slot))
				continue;
			slotId = slot.GetID();
			return storage;
		}
		return null;
	}

	protected static bool CanUseSlot(SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent storage, IEntity item, InventoryStorageSlot slot)
	{
		return slot && slot.GetStorage() == storage && !slot.GetAttachedEntity() && !slot.IsLocked() &&
			storage.CanStoreItem(item, slot.GetID()) && CanPlace(manager, storage, item, slot.GetID());
	}

	protected static bool CanPlace(SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent storage, IEntity item, int slotId)
	{
		// An editor-only prefab can pass slot checks but cannot be sent to a multiplayer inventory.
		if (RplSession.Mode() != RplMode.None)
		{
			RplComponent replication = RplComponent.Cast(item.FindComponent(RplComponent));
			if (!replication || !replication.Id().IsValid())
				return false;
		}
		InventoryStorageSlot source = GetItemSlot(item);
		if (source && source.GetStorage() == storage && slotId < 0)
			return false;
		if (source)
			return manager.CanMoveItemToStorage(item, storage, slotId);
		return manager.CanInsertItemInStorage(item, storage, slotId);
	}

	static InventoryStorageSlot GetItemSlot(IEntity item)
	{
		if (!item)
			return null;
		InventoryItemComponent itemComponent = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (itemComponent)
			return itemComponent.GetParentSlot();
		return null;
	}

	static bool IsPlaced(IEntity item, BaseInventoryStorageComponent storage, int slotId)
	{
		if (!item)
			return false;
		if (slotId >= 0)
		{
			InventoryStorageSlot exactSlot = storage.GetSlot(slotId);
			return exactSlot && exactSlot.GetAttachedEntity() == item;
		}
		InventoryStorageSlot actualSlot = GetItemSlot(item);
		if (!actualSlot)
			return false;
		if (actualSlot.GetStorage() == storage)
			return true;
		if (EquipmentStorageComponent.Cast(storage))
			return false;

		set<BaseInventoryStorageComponent> allowed = new set<BaseInventoryStorageComponent>();
		if (ClothNodeStorageComponent.Cast(storage))
		{
			set<IEntity> visited = new set<IEntity>();
			CollectGearStorages(storage.GetOwner(), visited, allowed);
		}
		else
		{
			SCR_PlayerArsenalLoadout.FindStorageComponents(storage.GetOwner(), allowed);
		}
		return allowed.Contains(actualSlot.GetStorage());
	}

	protected static void CollectGearStorages(IEntity gear, set<IEntity> visited, set<BaseInventoryStorageComponent> allowed)
	{
		if (!gear || !visited.Insert(gear))
			return;

		set<BaseInventoryStorageComponent> storages = new set<BaseInventoryStorageComponent>();
		SCR_PlayerArsenalLoadout.FindStorageComponents(gear, storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			if (!storage)
				continue;
			allowed.Insert(storage);
			// Only follow worn attachment slots, so a weapon or container inside a pocket stays untouched.
			for (int i = 0, count = storage.GetSlotsCount(); i < count; i++)
			{
				LoadoutSlotInfo slot = LoadoutSlotInfo.Cast(storage.GetSlot(i));
				if (slot)
					CollectGearStorages(slot.GetAttachedEntity(), visited, allowed);
			}
		}
	}
}
