modded class SCR_LoadoutManager
{
	override array<ref SCR_BasePlayerLoadout> GetPlayerLoadouts()
	{
		BLR_RegisterFaircroftTemplate();
		return super.GetPlayerLoadouts();
	}

	override bool IsFactionSupportingCsutomLoadouts(notnull Faction faction)
	{
		BLR_RegisterFaircroftTemplate();
		return super.IsFactionSupportingCsutomLoadouts(faction);
	}

	protected void BLR_RegisterFaircroftTemplate()
	{
		string worldFile = GetGame().GetWorldFile();
		if (!worldFile.EndsWith("faircroft1.8.ent") || !m_aPlayerLoadouts)
			return;

		bool hasFaircroftRoster = false;
		foreach (SCR_BasePlayerLoadout loadout : m_aPlayerLoadouts)
		{
			SCR_FactionPlayerLoadout factionLoadout = SCR_FactionPlayerLoadout.Cast(loadout);
			if (!factionLoadout || factionLoadout.GetFactionKey() != "US")
				continue;
			if (SCR_PlayerArsenalLoadout.Cast(factionLoadout))
				return;
			if (factionLoadout.GetLoadoutName() == "CPR_US_Player")
				hasFaircroftRoster = true;
		}
		if (!hasFaircroftRoster)
			return;

		// Use the US saved-kit prefab from the scenario's upstream CPR loadout manager.
		SCR_PlayerArsenalLoadout savedLoadout = new SCR_PlayerArsenalLoadout();
		savedLoadout.m_sLoadoutName = "#AR-Loadout_Editor_SavedArsenalLoadout_Name";
		savedLoadout.m_sLoadoutResource = "{BE7CA93E188A5B58}Prefabs/Characters/Campaign/Final/Campaign_US_Base.et";
		savedLoadout.m_sAffiliatedFaction = "US";
		m_aPlayerLoadouts.Insert(savedLoadout);
		Print("[Arsenal Loadout Repair] Registered the US saved-loadout template for Faircroft PvE 1.8.");
	}
}
