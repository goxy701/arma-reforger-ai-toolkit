modded class Minne_PocketSlot
{
	override protected bool PassesTypeRules(IEntity item)
	{
		if (!item)
			return super.PassesTypeRules(item);

		BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
		if (!magazine || magazine.GetMaxAmmoCount() != 10)
			return super.PassesTypeRules(item);

		BaseMagazineWell well = magazine.GetMagazineWell();
		if (!well || well.Type().ToString() != "MagazineWellProntoFNFAL")
			return super.PassesTypeRules(item);

		// Minnesinger's capacity-based rule otherwise classifies this short rifle magazine as pistol ammo.
		if (m_aAllowedTypes.IsEmpty())
			Minne_PocketRules.ParsECommonItemTypes(m_aAllowedTypeStrings, m_aAllowedTypes);
		return Minne_PocketRules.IsItemTypeAllowed(ECommonItemType.MINNE_RIFLE_AMMO, m_aAllowedTypes);
	}
}
