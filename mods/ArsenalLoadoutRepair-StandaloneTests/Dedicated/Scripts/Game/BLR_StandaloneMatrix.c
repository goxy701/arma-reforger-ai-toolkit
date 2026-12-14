class BLR_StandaloneMatrix
{
	protected static ref BLR_StandaloneMatrix s_Run;
	protected ref FileHandle m_Cases;
	protected IEntity m_Character;
	protected SCR_InventoryStorageManagerComponent m_Inventory;
	protected BaseInventoryStorageComponent m_Pouch;
	protected BaseInventoryStorageComponent m_Cargo;
	protected ResourceName m_CarrierName;
	protected ResourceName m_PouchName;
	protected int m_Tested;
	protected int m_Unavailable;
	protected int m_Failures;
	protected int m_Automatic;
	protected int m_Transfers;
	protected int m_AutomaticFailures;
	protected int m_CargoTransfers;
	protected int m_NonReplicated;

	static void Run()
	{
		FileHandle cases = FileIO.OpenFile("$profile:pouch-matrix.txt", FileMode.READ);
		if (!cases)
		{
			Print("[BLRSTANDALONE] FINISHED");
			return;
		}
		s_Run = new BLR_StandaloneMatrix();
		s_Run.m_Cases = cases;
		GetGame().GetCallqueue().CallLater(s_Run.Advance, 0, false);
	}

	protected void Advance()
	{
		string line;
		for (int count = 0; count < 200; count++)
		{
			if (m_Cases.ReadLine(line) < 0)
			{
				Finish();
				return;
			}
			if (line.StartsWith("@"))
			{
				array<string> names = {};
				line.Substring(1, line.Length() - 1).Split("|", names, false);
				if (names.Count() == 2)
					Setup(names[0], names[1]);
			}
			else if (!line.IsEmpty())
				Check(line);
		}
		GetGame().GetCallqueue().CallLater(Advance, 0, false);
	}

	protected void Setup(ResourceName carrierPrefab, ResourceName pouchPrefab)
	{
		if (m_Character)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Character);
		m_Character = BLR_StandaloneSmoke.Spawn("{BE7CA93E188A5B58}Prefabs/Characters/Campaign/Final/Campaign_US_Base.et");
		m_Pouch = null;
		m_Cargo = null;
		m_CarrierName = carrierPrefab;
		m_PouchName = pouchPrefab;
		if (!m_Character)
			return;

		m_Inventory = SCR_InventoryStorageManagerComponent.Cast(m_Character.FindComponent(SCR_InventoryStorageManagerComponent));
		IEntity carrier = BLR_StandaloneSmoke.Spawn(carrierPrefab);
		if (!carrier || !Mount(m_Inventory.GetCharacterStorage(), carrier))
		{
			if (carrier)
				SCR_EntityHelper.DeleteEntityAndChildren(carrier);
			return;
		}
		BaseInventoryStorageComponent mounts = BaseInventoryStorageComponent.Cast(carrier.FindComponent(ClothNodeStorageComponent));
		if (!mounts)
			return;

		IEntity pouch;
		for (int index = 0; index < mounts.GetSlotsCount(); index++)
		{
			IEntity equipped = mounts.Get(index);
			if (equipped && SCR_ResourceNameUtils.GetPrefabName(equipped) == pouchPrefab)
			{
				pouch = equipped;
				break;
			}
		}
		if (!pouch)
		{
			pouch = BLR_StandaloneSmoke.Spawn(pouchPrefab);
			if (!pouch || !Mount(mounts, pouch))
			{
				if (pouch)
					SCR_EntityHelper.DeleteEntityAndChildren(pouch);
				return;
			}
		}
		m_Pouch = SCR_EquipmentStorageComponent.Cast(pouch.FindComponent(SCR_EquipmentStorageComponent));
		if (!m_Pouch)
			m_Pouch = SCR_UniversalInventoryStorageComponent.Cast(pouch.FindComponent(SCR_UniversalInventoryStorageComponent));
		if (m_Pouch)
		{
			m_Cargo = BLR_StandaloneSmoke.EquipTestBackpack(m_Inventory);
			array<IEntity> contents = {};
			m_Inventory.GetItems(contents);
			foreach (IEntity item : contents)
			{
				if (item && item.FindComponent(BaseMagazineComponent))
					m_Inventory.TryDeleteItem(item);
			}
		}
	}

	protected bool Mount(BaseInventoryStorageComponent storage, IEntity item)
	{
		if (!storage)
			return false;

		for (int index = 0; index < storage.GetSlotsCount(); index++)
		{
			InventoryStorageSlot slot = storage.GetSlot(index);
			if (slot && !slot.GetAttachedEntity() && m_Inventory.CanInsertItemInStorage(item, storage, slot.GetID())
				&& m_Inventory.TryInsertItemInStorage(item, storage, slot.GetID())
				&& BLR_InventoryPlacement.IsPlaced(item, storage, slot.GetID()))
				return true;
		}
		return false;
	}

	protected void Check(ResourceName magazinePrefab)
	{
		IEntity magazine;
		if (m_Pouch)
			magazine = BLR_StandaloneSmoke.Spawn(magazinePrefab);
		if (!magazine)
		{
			if (m_Unavailable < 12)
				PrintFormat("[BLRMATRIX] unavailable %1 | %2 | %3", m_CarrierName, m_PouchName, magazinePrefab);
			m_Unavailable++;
			return;
		}

		m_Tested++;
		RplComponent replication = RplComponent.Cast(magazine.FindComponent(RplComponent));
		if (!replication || !replication.Id().IsValid())
		{
			// Editor-only and mounted-weapon templates cannot be carried in a multiplayer inventory.
			m_NonReplicated++;
			m_Inventory.BLR_InsertIntoSelectedGear(magazine, m_Pouch, null, null);
			if (BLR_InventoryPlacement.GetItemSlot(magazine))
				Failure("non-replicated template entered inventory", magazinePrefab);
			SCR_EntityHelper.DeleteEntityAndChildren(magazine);
			return;
		}

		bool fits;
		if (EquipmentStorageComponent.Cast(m_Pouch))
		{
			for (int index = 0; index < m_Pouch.GetSlotsCount(); index++)
			{
				InventoryStorageSlot slot = m_Pouch.GetSlot(index);
				if (slot && !slot.GetAttachedEntity() && !slot.IsLocked() && m_Pouch.CanStoreItem(magazine, slot.GetID())
					&& m_Inventory.CanInsertItemInStorage(magazine, m_Pouch, slot.GetID()))
				{
					fits = true;
					break;
				}
			}
		}
		else
			fits = m_Inventory.CanInsertItemInStorage(magazine, m_Pouch);

		BaseInventoryStorageComponent nativeTarget = m_Inventory.FindStorageForInsert(magazine, m_Pouch);
		bool automaticPlaced;
		if (nativeTarget == m_Pouch && m_Inventory.TryInsertItemInStorage(magazine, nativeTarget))
		{
			automaticPlaced = BLR_InventoryPlacement.IsPlaced(magazine, m_Pouch, -1);
			if (automaticPlaced)
				m_Automatic++;
			if (!m_Inventory.TryRemoveItemFromInventory(magazine, m_Pouch))
			{
				Failure("native removal after Add", magazinePrefab);
				m_Inventory.TryDeleteItem(magazine);
				return;
			}
		}
		if (fits != automaticPlaced)
			m_AutomaticFailures++;

		m_Inventory.BLR_InsertIntoSelectedGear(magazine, m_Pouch, null, null);
		InventoryStorageSlot actual = BLR_InventoryPlacement.GetItemSlot(magazine);
		if ((fits && (!actual || actual.GetStorage() != m_Pouch)) || (!fits && actual))
			Failure("ground placement", magazinePrefab);

		if (actual && actual.GetStorage() == m_Pouch)
		{
			if (m_Cargo && m_Inventory.CanMoveItemToStorage(magazine, m_Cargo))
			{
				m_Inventory.BLR_InsertIntoSelectedGear(magazine, m_Cargo, m_Pouch, null);
				if (BLR_InventoryPlacement.IsPlaced(magazine, m_Cargo, -1))
				{
					m_Inventory.BLR_InsertIntoSelectedGear(magazine, m_Pouch, m_Cargo, null);
					if (BLR_InventoryPlacement.IsPlaced(magazine, m_Pouch, -1))
						m_CargoTransfers++;
					else
						Failure("cargo back to pouch", magazinePrefab);
				}
				else
					Failure("pouch to cargo", magazinePrefab);
			}
			if (m_Inventory.TryRemoveItemFromInventory(magazine, m_Pouch) && !BLR_InventoryPlacement.GetItemSlot(magazine))
				m_Transfers++;
			else
				Failure("pouch to ground", magazinePrefab);
		}
		if (!m_Inventory.TryDeleteItem(magazine))
			SCR_EntityHelper.DeleteEntityAndChildren(magazine);
	}

	protected void Failure(string operation, ResourceName magazine)
	{
		if (m_Failures < 30)
			PrintFormat("[BLRMATRIX] %1 | %2 | %3 | %4", operation, m_CarrierName, m_PouchName, magazine);
		m_Failures++;
	}

	protected void Finish()
	{
		m_Cases.Close();
		if (m_Character)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Character);
		PrintFormat("[BLRMATRIX] tested=%1, unavailable=%2, failed=%3, automatic=%4, transfers=%5",
			m_Tested, m_Unavailable, m_Failures, m_Automatic, m_Transfers);
		PrintFormat("[BLRMATRIX] automatic mismatches=%1, cargo round trips=%2", m_AutomaticFailures, m_CargoTransfers);
		PrintFormat("[BLRMATRIX] non-replicated templates rejected=%1", m_NonReplicated);
		Print("[BLRSTANDALONE] FINISHED");
	}
}
