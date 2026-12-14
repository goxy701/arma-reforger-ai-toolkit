modded class SCR_InventoryStorageManagerComponent
{
	override bool CanInsertItemInActualStorage(IEntity item, BaseInventoryStorageComponent storage, int slotID = -1)
	{
		if (!BLR_IsExplicitGearTarget(item, storage))
			return super.CanInsertItemInActualStorage(item, storage, slotID);

		return IsAnimationReady() && !IsInventoryLocked() &&
			BLR_InventoryPlacement.FindManualDestination(this, storage, item, slotID) != null;
	}

	override void InsertItem(IEntity pItem, BaseInventoryStorageComponent pStorageTo = null,
		BaseInventoryStorageComponent pStorageFrom = null, SCR_InvCallBack cb = null)
	{
		if (!BLR_InsertIntoSelectedGear(pItem, pStorageTo, pStorageFrom, cb))
			super.InsertItem(pItem, pStorageTo, pStorageFrom, cb);
	}

	bool BLR_InsertIntoSelectedGear(IEntity item, BaseInventoryStorageComponent storage,
		BaseInventoryStorageComponent source, SCR_InvCallBack callback)
	{
		if (!BLR_IsExplicitGearTarget(item, storage))
			return false;

		if (!IsAnimationReady() || IsInventoryLocked() || !CanMoveItem(item))
		{
			if (callback)
				callback.InternalFailed();
			return true;
		}

		// Pocket frameworks use global routing for pickup. An explicit drag stays within its selected destination.
		int slotId = -1;
		BaseInventoryStorageComponent destination = BLR_InventoryPlacement.FindManualDestination(this, storage, item, slotId);
		if (!destination)
		{
			if (callback)
				callback.InternalFailed();
			SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_INV_DROP_ERROR);
			return true;
		}

		SetInventoryLocked(true);
		bool moved;
		if (BLR_InventoryPlacement.GetItemSlot(item))
			moved = TryMoveItemToStorage(item, destination, slotId, callback);
		else
			moved = TryInsertItemInStorage(item, destination, slotId, callback);
		SetInventoryLocked(false);

		if (moved)
		{
			SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_INV_CONTAINER_DIFR_DROP);
			if (m_CharacterController && !source)
				m_CharacterController.TryPlayItemGesture(EItemGesture.EItemGesturePickUp);
		}
		else
			SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_INV_DROP_ERROR);
		return true;
	}

	bool BLR_IsExplicitGearTarget(IEntity item, BaseInventoryStorageComponent storage)
	{
		if (!item || !storage || storage == GetCharacterStorage() || SCR_WeaponAttachmentsStorageComponent.Cast(storage))
			return false;
		if (!DlcManager.Get().CanUseEntity(GetOwner(), item))
			return false;
		IEntity owner = storage.GetOwner();
		return owner && (storage.GetHierarchyManager() == this || owner.GetRootParent() == GetOwner());
	}
}

modded class SCR_EquipmentStorageComponent
{
	override protected InventoryStorageSlot GetEmptySlotForItem(IEntity item)
	{
		if (!item || !item.FindComponent(BaseMagazineComponent))
			return super.GetEmptySlotForItem(item);

		// Native inventory callers can request a pouch without supplying an individual slot.
		for (int index = 0, count = GetSlotsCount(); index < count; index++)
		{
			InventoryStorageSlot slot = GetSlot(index);
			if (slot && !slot.GetAttachedEntity() && !slot.IsLocked() && CanStoreItem(item, slot.GetID()))
				return slot;
		}
		return null;
	}
}

modded class SCR_EquipmentStorageSlot
{
	override void OnDetachedEntity(IEntity entity)
	{
		super.OnDetachedEntity(entity);
		BaseInventoryStorageComponent storage = GetStorage();
		if (!storage || !entity || !entity.FindComponent(BaseMagazineComponent))
			return;

		typename grsStorage = "GRS_EquipmentStorageComponent".ToType();
		if (!grsStorage || (storage.Type() != grsStorage && !storage.Type().IsInherited(grsStorage)))
			return;

		// Queue ahead of the slot's deferred refill, which otherwise moves another inventory item.
		GetGame().GetCallqueue().CallLater(BLR_KeepMagazineSlotEmpty, 0, false, storage, entity);
	}

	protected static void BLR_KeepMagazineSlotEmpty(BaseInventoryStorageComponent storage, IEntity magazine)
	{
		if (!storage)
			return;

		InventoryStorageSlot destination = BLR_InventoryPlacement.GetItemSlot(magazine);
		if (destination && SCR_WeaponAttachmentsStorageComponent.Cast(destination.GetStorage()))
			return;

		GetGame().GetCallqueue().RemoveByName(storage, "TryRefillVisibleSlotFromInventory");
	}
}
