modded class SCR_InventoryStorageManagerComponent
{
	override bool CanInsertItemInActualStorage(IEntity item, BaseInventoryStorageComponent storage, int slotID = -1)
	{
		if (!BLR_IsExplicitGearTarget(item, storage))
			return super.CanInsertItemInActualStorage(item, storage, slotID);

		return IsAnimationReady() && !IsInventoryLocked() &&
			BLR_BaconPlacement.FindManualDestination(this, storage, item, slotID) != null;
	}

	override void InsertItem(IEntity pItem, BaseInventoryStorageComponent pStorageTo = null,
		BaseInventoryStorageComponent pStorageFrom = null, SCR_InvCallBack cb = null)
	{
		if (!BLR_IsExplicitGearTarget(pItem, pStorageTo))
		{
			super.InsertItem(pItem, pStorageTo, pStorageFrom, cb);
			return;
		}

		if (!IsAnimationReady() || IsInventoryLocked())
			return;

		// Pocket frameworks use global routing for pickup. An explicit drag stays within its selected destination.
		int slotId = -1;
		BaseInventoryStorageComponent destination = BLR_BaconPlacement.FindManualDestination(this, pStorageTo, pItem, slotId);
		if (!destination)
		{
			if (cb)
				cb.InternalFailed();
			SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_INV_DROP_ERROR);
			return;
		}

		SetInventoryLocked(true);
		bool moved;
		if (BLR_BaconPlacement.GetItemSlot(pItem))
			moved = TryMoveItemToStorage(pItem, destination, slotId, cb);
		else
			moved = TryInsertItemInStorage(pItem, destination, slotId, cb);
		SetInventoryLocked(false);

		if (moved)
		{
			SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_INV_CONTAINER_DIFR_DROP);
			if (m_CharacterController && !pStorageFrom)
				m_CharacterController.TryPlayItemGesture(EItemGesture.EItemGesturePickUp);
		}
		else
			SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_INV_DROP_ERROR);
	}

	protected bool BLR_IsExplicitGearTarget(IEntity item, BaseInventoryStorageComponent storage)
	{
		if (!item || !storage || storage == GetCharacterStorage() || SCR_WeaponAttachmentsStorageComponent.Cast(storage))
			return false;
		if (!item.FindComponent(MagazineComponent) && !SCR_EquipmentStorageComponent.Cast(storage) && !ClothNodeStorageComponent.Cast(storage))
			return false;
		if (!DlcManager.Get().CanUseEntity(GetOwner(), item))
			return false;
		IEntity owner = storage.GetOwner();
		return owner && (storage.GetHierarchyManager() == this || owner.GetRootParent() == GetOwner());
	}
}
