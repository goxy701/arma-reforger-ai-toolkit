modded class SCR_BaseGameMode
{
	override protected void OnGameStart()
	{
		super.OnGameStart();
		#ifdef BLR_WAIST_TEST
		if (Replication.IsServer() && RplSession.Mode() == RplMode.Dedicated)
			GetGame().GetCallqueue().CallLater(BLR_WaistRegression.Run, 2000, false);
		#else
		#ifndef BLR_NETWORK_ONLY
		if (Replication.IsServer() && RplSession.Mode() == RplMode.Dedicated)
			GetGame().GetCallqueue().CallLater(BLR_DedicatedAudit.Start, 2000, false);
		#endif
		#endif
	}

	override void OnPlayerConnected(int playerId)
	{
		super.OnPlayerConnected(playerId);
		if (Replication.IsServer() && RplSession.Mode() == RplMode.Dedicated)
			PrintFormat("[BLRDEDICATED] Network client connected, slot %1", playerId);
	}
}

class BLR_DedicatedAudit
{
	protected static ref BLR_DedicatedAudit s_Audit;
	protected ref array<ResourceName> m_Prefabs = {};
	protected ref FileHandle m_Report;
	protected IEntity m_Character;
	protected SCR_InventoryStorageManagerComponent m_Inventory;
	protected ref array<BaseInventoryStorageComponent> m_Storages = {};
	protected ref array<SCR_InventoryStorageManagerComponent> m_Managers = {};
	protected ref array<IEntity> m_Fixtures = {};
	protected int m_Index;
	protected int m_PlacementCount;
	protected int m_Failures;

	static void Start()
	{
		s_Audit = new BLR_DedicatedAudit();
		s_Audit.Collect();
	}

	protected void Collect()
	{
		Print("[BLRDEDICATED] Begin dedicated arsenal catalog audit");
		SCR_EntityCatalogManagerComponent catalog = SCR_EntityCatalogManagerComponent.GetInstance();
		FactionManager factionsManager = GetGame().GetFactionManager();
		if (!catalog || !factionsManager)
			return;

		set<ResourceName> seen = new set<ResourceName>();
		array<SCR_ArsenalItem> items = {};
		array<Faction> factions = {};
		factionsManager.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			SCR_Faction arsenalFaction = SCR_Faction.Cast(faction);
			if (!arsenalFaction)
				continue;
			items.Clear();
			catalog.GetFactionArsenalItems(items, arsenalFaction);
			foreach (SCR_ArsenalItem entry : items)
			{
				ResourceName prefab = entry.GetItemResourceName();
				if (!prefab.IsEmpty() && seen.Insert(prefab))
					m_Prefabs.Insert(prefab);
			}
		}
		m_Character = Spawn("{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et");
		if (!m_Character)
			return;
		m_Inventory = SCR_InventoryStorageManagerComponent.Cast(m_Character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!m_Inventory)
			return;

		IEntity belt = Spawn("{1E8B7B0148FD0208}Assets/Character/Belts/MTAC_Belt/Prefab/Mtac_RPS_Coyote.et");
		IEntity vest = Spawn("{646408452F85B683}Assets/Character/Vests/Perun-6/Prefab/Perun_Olive.et");
		IEntity twoAR = Spawn("{E8CBB36FB02FD6E6}Prefabs/Characters/Pouches/SinglePouch/ATAKA_RG.et");
		IEntity taco = Spawn("{802B8A77F25129CC}Prefabs/Characters/Pouches/SinglePouch/TACO_Olive.et");
		BaseInventoryStorageComponent clothing = m_Inventory.GetCharacterStorage();
		if (!Mount(clothing, belt) || !Mount(clothing, vest) ||
			!Mount(BaseInventoryStorageComponent.Cast(belt.FindComponent(ClothNodeStorageComponent)), twoAR) ||
			!Mount(BaseInventoryStorageComponent.Cast(vest.FindComponent(ClothNodeStorageComponent)), taco))
		{
			Print("[BLRDEDICATED] Could not mount belt and vest fixtures", LogLevel.ERROR);
			return;
		}

		m_Storages.Insert(BaseInventoryStorageComponent.Cast(twoAR.FindComponent(Minne_PocketStorageComponent)));
		m_Managers.Insert(m_Inventory);
		m_Storages.Insert(BaseInventoryStorageComponent.Cast(taco.FindComponent(Minne_PocketStorageComponent)));
		m_Managers.Insert(m_Inventory);
		array<BaseInventoryStorageComponent> deposits = {};
		m_Inventory.GetStorages(deposits, EStoragePurpose.PURPOSE_DEPOSIT);
		foreach (BaseInventoryStorageComponent storage : deposits)
		{
			if (SCR_UniversalInventoryStorageComponent.Cast(storage))
			{
				array<IEntity> existing = {};
				storage.GetAll(existing, false);
				foreach (IEntity item : existing)
					m_Inventory.TryDeleteItem(item);
				m_Storages.Insert(storage);
				m_Managers.Insert(m_Inventory);
				break;
			}
		}

		m_Fixtures.Insert(m_Character);
		AddPouchFixtures();
		m_Report = FileIO.OpenFile("$profile:dedicated-arsenal.tsv", FileMode.WRITE);
		if (!m_Report)
			return;
		m_Report.WriteLine("prefab\tstorage\tstatus\tnative_exact_fit");
		PrintFormat("[BLRDEDICATED] %1 arsenal prefabs and %2 worn storage fixtures", m_Prefabs.Count(), m_Storages.Count());
		GetGame().GetCallqueue().CallLater(Batch, 10, false);
	}

	protected void Batch()
	{
		int end = Math.Min(m_Index + 6, m_Prefabs.Count());
		for (; m_Index < end; m_Index++)
			CheckPrefab(m_Prefabs[m_Index]);
		if (m_Index < m_Prefabs.Count())
		{
			GetGame().GetCallqueue().CallLater(Batch, 20, false);
			return;
		}
		m_Report.Close();
		foreach (IEntity fixture : m_Fixtures)
			SCR_EntityHelper.DeleteEntityAndChildren(fixture);
		PrintFormat("[BLRDEDICATED] Done. Catalog prefabs %1, storage attempts %2, failures %3",
			m_Prefabs.Count(), m_PlacementCount, m_Failures);
	}

	protected void CheckPrefab(ResourceName prefab)
	{
		IEntity loose = Spawn(prefab);
		if (!loose)
		{
			m_Report.WriteLine(prefab + "\t\tspawn failed\t");
			return;
		}
		if (!loose.FindComponent(InventoryItemComponent))
		{
			m_Report.WriteLine(prefab + "\t\tnon-inventory prefab\t");
			SCR_EntityHelper.DeleteEntityAndChildren(loose);
			return;
		}
		if (!Bacon_GunBuilderUI_Helpers.GetEntityRplId(loose).IsValid())
		{
			m_Report.WriteLine(prefab + "\t\tnon-replicated inventory prefab\t");
			SCR_EntityHelper.DeleteEntityAndChildren(loose);
			return;
		}
		for (int index = 0; index < m_Storages.Count(); index++)
		{
			BaseInventoryStorageComponent selected = m_Storages[index];
			SCR_InventoryStorageManagerComponent inventory = m_Managers[index];
			if (!selected || !inventory)
				continue;
			if (!loose)
				loose = Spawn(prefab);
			if (!loose)
				break;
			m_PlacementCount++;
			int slotId = -1;
			BaseInventoryStorageComponent target = BLR_BaconPlacement.FindDestination(inventory, selected, loose, slotId);
			string status = "no compatible slot";
			if (target)
			{
				if (inventory.TryInsertItemInStorage(loose, target, slotId) && BLR_BaconPlacement.IsPlaced(loose, target, slotId))
					status = "placed";
				else
				{
					status = "placement failed after acceptance";
					m_Failures++;
				}
			}
			bool exactFit = target == selected;
			if (!target)
			{
				for (int slotIndex = 0; slotIndex < selected.GetSlotsCount(); slotIndex++)
				{
					InventoryStorageSlot slot = selected.GetSlot(slotIndex);
					if (slot && !slot.GetAttachedEntity() && !slot.IsLocked() && selected.CanStoreItem(loose, slot.GetID()) &&
						inventory.CanInsertItemInStorage(loose, selected, slot.GetID()))
					{
						exactFit = true;
						status = "resolver missed a valid slot";
						m_Failures++;
						break;
					}
				}
			}
			m_Report.WriteLine(prefab + "\t" + SCR_ResourceNameUtils.GetPrefabName(selected.GetOwner()) + "\t" + status + "\t" + exactFit.ToString());
			InventoryStorageSlot itemSlot = BLR_BaconPlacement.GetItemSlot(loose);
			if (itemSlot && (!inventory.TryRemoveItemFromStorage(loose, itemSlot.GetStorage()) || BLR_BaconPlacement.GetItemSlot(loose)))
			{
				if (!inventory.TryDeleteItem(loose))
					SCR_EntityHelper.DeleteEntityAndChildren(loose);
				loose = null;
			}
		}
		if (loose)
			SCR_EntityHelper.DeleteEntityAndChildren(loose);
	}

	protected void AddPouchFixtures()
	{
		array<ResourceName> hosts = {};
		array<ResourceName> pouches = {};
		array<string> hostAreas = {};
		array<string> areas = {};
		BLR_DedicatedFixtures.Get(hosts, hostAreas, pouches, areas);
		BLR_DedicatedFixtures.AddFerroAreas(hosts, hostAreas, pouches, areas);
		foreach (int index, ResourceName pouchPrefab : pouches)
		{
			string area = areas[index];
			ResourceName hostPrefab;
			foreach (int hostIndex, string available : hostAreas)
			{
				if (("," + available + ",").Contains("," + area + ","))
				{
					hostPrefab = hosts[hostIndex];
					break;
				}
			}
			if (hostPrefab.IsEmpty())
			{
				PrintFormat("[BLRDEDICATED] No worn carrier for %1", pouchPrefab);
				continue;
			}
			IEntity fixture = Spawn("{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et");
			if (!fixture)
				continue;
			m_Fixtures.Insert(fixture);
			m_Inventory = SCR_InventoryStorageManagerComponent.Cast(fixture.FindComponent(SCR_InventoryStorageManagerComponent));
			IEntity carrier = Spawn(hostPrefab);
			if (!m_Inventory || !Mount(m_Inventory.GetCharacterStorage(), carrier))
				continue;
			BaseInventoryStorageComponent mount = BaseInventoryStorageComponent.Cast(carrier.FindComponent(ClothNodeStorageComponent));
			if (!mount)
				continue;
			IEntity pouch;
			if (area.Contains("PerunBundled"))
			{
				for (int slot = 0; slot < mount.GetSlotsCount(); slot++)
				{
					IEntity worn = mount.Get(slot);
					if (worn && SCR_ResourceNameUtils.GetPrefabName(worn) == pouchPrefab)
					{
						pouch = worn;
						break;
					}
				}
			}
			else
			{
				pouch = Spawn(pouchPrefab);
				if (!Mount(mount, pouch))
				{
					if (pouch)
						SCR_EntityHelper.DeleteEntityAndChildren(pouch);
					pouch = null;
				}
			}
			if (!pouch)
			{
				PrintFormat("[BLRDEDICATED] Could not mount %1", pouchPrefab);
				continue;
			}
			BaseInventoryStorageComponent storage = BaseInventoryStorageComponent.Cast(pouch.FindComponent(Minne_PocketStorageComponent));
			if (!storage)
				storage = BaseInventoryStorageComponent.Cast(pouch.FindComponent(GRS_EquipmentStorageComponent));
			if (storage)
			{
				for (int slot = 0; slot < storage.GetSlotsCount(); slot++)
				{
					IEntity existing = storage.Get(slot);
					if (existing)
						m_Inventory.TryDeleteItem(existing);
				}
				m_Storages.Insert(storage);
				m_Managers.Insert(m_Inventory);
			}
		}
	}

	protected bool Mount(BaseInventoryStorageComponent storage, IEntity entity)
	{
		if (!storage || !entity)
			return false;
		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(entity.FindComponent(BaseLoadoutClothComponent));
		if (!cloth || !cloth.GetAreaType())
			return false;
		for (int i = 0; i < storage.GetSlotsCount(); i++)
		{
			LoadoutSlotInfo slot = LoadoutSlotInfo.Cast(storage.GetSlot(i));
			if (!slot || !slot.GetAreaType() || slot.GetAreaType().Type() != cloth.GetAreaType().Type())
				continue;
			IEntity existing = slot.GetAttachedEntity();
			if (existing && !m_Inventory.TryDeleteItem(existing))
				continue;
			if (m_Inventory.TryInsertItemInStorage(entity, storage, slot.GetID()) && slot.GetAttachedEntity() == entity)
				return true;
		}
		return false;
	}

	protected IEntity Spawn(ResourceName prefab)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;
		EntitySpawnParams params = new EntitySpawnParams();
		params.Transform[3] = "4839.453 4.15 7783.75";
		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}
}
