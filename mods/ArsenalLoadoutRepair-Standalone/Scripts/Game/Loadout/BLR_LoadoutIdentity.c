modded class SCR_EditableCharacterComponent
{
	protected bool m_bBLRSkipIdentityOnHandoff;

	void BLR_SkipIdentityOnKitHandoff()
	{
		m_bBLRSkipIdentityOnHandoff = true;
	}

	bool BLR_ConsumeIdentityHandoff()
	{
		bool skip = m_bBLRSkipIdentityOnHandoff;
		m_bBLRSkipIdentityOnHandoff = false;
		return skip;
	}
}

modded class SCR_IdentityManagerComponent
{
	override protected void OnCharacterPossessed(IEntity entity)
	{
		if (entity)
		{
			// A live kit import prepares a replacement character and then hands control to the same player.
			SCR_EditableCharacterComponent character = SCR_EditableCharacterComponent.Cast(entity.FindComponent(SCR_EditableCharacterComponent));
			if (character && character.BLR_ConsumeIdentityHandoff())
				return;
		}
		super.OnCharacterPossessed(entity);
	}
}
