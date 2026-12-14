modded class GRS_SlotBase
{
	override protected void InitAllowedTypes()
	{
		super.InitAllowedTypes();
		if (!GRS_EquipmentStorageSlot.Cast(this))
			return;

		// Either ammo category can be applied to the same magazine, depending on addon order.
		if ((m_AllowedTypes.Contains(ECommonItemType.ARMA_RIFLE_AMMO) || m_AllowedTypes.Contains(ECommonItemType.RHS_RIFLE_AMMO)) &&
			!m_AllowedTypes.Contains(ECommonItemType.MINNE_RIFLE_AMMO))
			m_AllowedTypes.Insert(ECommonItemType.MINNE_RIFLE_AMMO);
		if (m_AllowedTypes.Contains(ECommonItemType.ARMA_MARKSMAN_AMMO) && !m_AllowedTypes.Contains(ECommonItemType.MINNE_MARKSMAN_AMMO))
			m_AllowedTypes.Insert(ECommonItemType.MINNE_MARKSMAN_AMMO);
		if ((m_AllowedTypes.Contains(ECommonItemType.ARMA_PISTOL_AMMO) || m_AllowedTypes.Contains(ECommonItemType.RHS_PISTOL_AMMO)) &&
			!m_AllowedTypes.Contains(ECommonItemType.MINNE_PISTOL_AMMO))
			m_AllowedTypes.Insert(ECommonItemType.MINNE_PISTOL_AMMO);
	}
}

modded class GRS_EquipmentStorageComponent
{
	override void TryRefillVisibleSlotFromInventory(GRS_SlotBase visibleSlot)
	{
		// GRS refills with raw attachment calls, which can undo a deliberate move or a loadout restore.
		if (GRS_EquipmentStorageSlot.Cast(visibleSlot) && BLR_IsMountedOnGRSBelt())
			return;
		super.TryRefillVisibleSlotFromInventory(visibleSlot);
	}

	protected bool BLR_IsMountedOnGRSBelt()
	{
		IEntity pouch = GetOwner();
		if (!pouch)
			return false;
		InventoryStorageSlot mount = BLR_BaconPlacement.GetItemSlot(pouch);
		if (!mount || !mount.GetStorage())
			return false;
		IEntity carrier = mount.GetStorage().GetOwner();
		if (!carrier)
			return false;
		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(carrier.FindComponent(BaseLoadoutClothComponent));
		return cloth && cloth.GetAreaType() && cloth.GetAreaType().Type().ToString() == "GRSWaist";
	}
}
