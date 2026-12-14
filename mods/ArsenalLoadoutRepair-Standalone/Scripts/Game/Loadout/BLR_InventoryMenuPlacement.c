modded class SCR_InventoryMenuUI
{
	protected bool m_bBLRDragStarted;
	protected IEntity m_BLRDragItem;
	protected InventoryStorageSlot m_BLRDragSource;

	override void Action_OnDrag()
	{
		bool alreadyDragging = m_DraggedSlot != null;
		super.Action_OnDrag();
		if (alreadyDragging || !m_DraggedSlot || SCR_ArsenalInventorySlotUI.Cast(m_DraggedSlot))
			return;

		InventoryItemComponent item = m_DraggedSlot.GetInventoryItemComponent();
		if (!item)
			return;
		m_bBLRDragStarted = true;
		m_BLRDragItem = item.GetOwner();
		m_BLRDragSource = item.GetParentSlot();
	}

	override protected void Action_Drop()
	{
		if (m_bBLRDragStarted)
		{
			InventoryItemComponent currentItem;
			if (m_DraggedSlot)
				currentItem = m_DraggedSlot.GetInventoryItemComponent();
			// A pouch refresh can reuse the same row for a different item during a drag.
			if (!currentItem || currentItem.GetOwner() != m_BLRDragItem || currentItem.GetParentSlot() != m_BLRDragSource)
			{
				DeselectSlot();
				SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_INV_DROP_ERROR);
				return;
			}
			m_pSelectedSlotUI = m_DraggedSlot;
		}
		super.Action_Drop();
	}

	override void Action_DragUp()
	{
		super.Action_DragUp();
		m_bBLRDragStarted = false;
		m_BLRDragItem = null;
		m_BLRDragSource = null;
	}

	override void MoveItemToStorageSlot()
	{
		if (m_pFocusedSlotUI && !SCR_InventorySlotWeaponSlotsUI.Cast(m_pFocusedSlotUI))
		{
			SCR_InventoryStorageBaseUI targetUI = m_pFocusedSlotUI.GetStorageUI();
			if (targetUI && targetUI != m_pQuickSlotStorage)
			{
				BaseInventoryStorageComponent target = m_pFocusedSlotUI.GetAsStorage();
				if (target)
				{
					SCR_InventoryOpenedStorageUI opened = GetOpenedStorage(target);
					if (opened)
						targetUI = opened;
				}
				else if (targetUI != m_pStorageListUI)
					target = targetUI.GetCurrentNavigationStorage();

				if (BLR_MoveToSelectedGear(targetUI, target))
					return;
			}
		}
		super.MoveItemToStorageSlot();
	}

	override void MoveItem(SCR_InventoryStorageBaseUI pStorageBaseUI = null)
	{
		SCR_InventoryStorageBaseUI targetUI = pStorageBaseUI;
		if (!targetUI)
			targetUI = m_pActiveHoveredStorageUI;
		if (targetUI && targetUI != m_pStorageListUI && targetUI != m_pQuickSlotStorage
			&& BLR_MoveToSelectedGear(targetUI, targetUI.GetCurrentNavigationStorage()))
			return;

		super.MoveItem(pStorageBaseUI);
	}

	protected bool BLR_MoveToSelectedGear(SCR_InventoryStorageBaseUI targetUI, BaseInventoryStorageComponent target)
	{
		SCR_InventorySlotUI selected = m_DraggedSlot;
		if (!selected)
			selected = m_pSelectedSlotUI;
		if (!selected || !m_InventoryManager || !target || IsStorageArsenal(target))
			return false;

		SCR_InventoryStorageBaseUI sourceUI = selected.GetStorageUI();
		if (!sourceUI || sourceUI == targetUI || IsStorageArsenal(sourceUI.GetCurrentNavigationStorage()))
			return false;

		InventoryItemComponent itemComponent = selected.GetInventoryItemComponent();
		if (!itemComponent || !m_InventoryManager.BLR_IsExplicitGearTarget(itemComponent.GetOwner(), target))
			return false;

		InventoryStorageSlot sourceSlot = itemComponent.GetParentSlot();
		if (sourceSlot && SCR_WeaponAttachmentsStorageComponent.Cast(sourceSlot.GetStorage()))
			return false;

		// Use the exact UI target before another inventory override can replace it with a global search.
		IEntity item = itemComponent.GetOwner();
		SCR_InvCallBack callback = new SCR_InvCallBack();
		callback.m_pItem = item;
		callback.m_pMenu = this;
		callback.m_pStorageFrom = sourceUI;
		callback.m_pStorageTo = targetUI;
		callback.m_pStorageToFocus = targetUI;
		callback.m_iSlotToFocus = targetUI.GetFocusedSlotId();
		callback.m_sItemToFocus = selected.GetItemResource();
		DeselectSlot();
		BaseInventoryStorageComponent source;
		if (sourceSlot)
			source = sourceSlot.GetStorage();
		return m_InventoryManager.BLR_InsertIntoSelectedGear(item, target, source, callback);
	}
}
