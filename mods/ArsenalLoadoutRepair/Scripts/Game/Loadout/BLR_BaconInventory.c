modded class Bacon_GunBuilderUI_Network_Request
{
	void Bacon_GunBuilderUI_Network_Request()
	{
		Bacon_GunBuilderUI_Network_StorageRequest storageRequest = Bacon_GunBuilderUI_Network_StorageRequest.Cast(this);
		if (storageRequest && GetGame())
			BLR_BaconPlacement.RetainRequest(storageRequest);
	}
}

modded class Bacon_GunBuilderUI_InvCb
{
	protected bool m_bBLRPlacementChecked;

	override void OnComplete()
	{
		if (Bacon_GunBuilderUI_InvCb_DeleteTemporaryEntityOnFailure.Cast(this))
			GetGame().GetCallqueue().CallLater(BLR_RunPlacementCheck, 50, false, this, request, true);
		else
			super.OnComplete();
	}

	override void OnFailed()
	{
		if (Bacon_GunBuilderUI_InvCb_DeleteTemporaryEntityOnFailure.Cast(this))
			GetGame().GetCallqueue().CallLater(BLR_RunPlacementCheck, 50, false, this, request, false);
		else
			super.OnFailed();
	}

	// Keep the callback and its request alive after the native inventory operation releases them.
	protected static void BLR_RunPlacementCheck(Bacon_GunBuilderUI_InvCb callback, Bacon_GunBuilderUI_Network_Request pendingRequest, bool originalSucceeded)
	{
		callback.BLR_CheckPlacement(pendingRequest, originalSucceeded);
	}

	protected void BLR_CheckPlacement(Bacon_GunBuilderUI_Network_Request pendingRequest, bool originalSucceeded)
	{
		if (m_bBLRPlacementChecked)
			return;
		m_bBLRPlacementChecked = true;

		Bacon_GunBuilderUI_InvCb_DeleteTemporaryEntityOnFailure addition = Bacon_GunBuilderUI_InvCb_DeleteTemporaryEntityOnFailure.Cast(this);
		Bacon_GunBuilderUI_Network_StorageRequest storageRequest = Bacon_GunBuilderUI_Network_StorageRequest.Cast(pendingRequest);
		PlayerController player;
		if (component)
			player = PlayerController.Cast(component.GetOwner());
		if (!player || !storageRequest)
		{
			if (originalSucceeded && addition.temporaryEntity && !BLR_BaconPlacement.GetItemSlot(addition.temporaryEntity))
				SCR_EntityHelper.DeleteEntityAndChildren(addition.temporaryEntity);
			if (component && pendingRequest)
				component.SendActionResponse(pendingRequest, false, messageFailed);
			return;
		}

		BLR_BaconInsertCallback placement = new BLR_BaconInsertCallback();
		placement.m_Component = component;
		placement.m_Request = storageRequest;
		placement.m_MessageOk = messageOk;
		placement.m_Manager = component.GetPlayerInventoryManager(player.GetPlayerId());
		if (originalSucceeded)
			placement.m_Item = addition.temporaryEntity;

		BaseInventoryStorageComponent storage = BaseInventoryStorageComponent.Cast(Replication.FindItem(storageRequest.storageRplId));
		if (!placement.m_Manager || !storage)
		{
			#ifdef ENABLE_DIAG
			PrintFormat("[Arsenal Loadout Repair] Bacon target lookup: manager %1, storage %2, id %3.", placement.m_Manager, storage, storageRequest.storageRplId);
			#endif
			placement.Fail();
			return;
		}

		IEntity character = placement.m_Manager.GetOwner();
		IEntity gear = storage.GetOwner();
		if (!character || !gear || (storage.GetHierarchyManager() != placement.m_Manager && gear != character && gear.GetRootParent() != character))
		{
			#ifdef ENABLE_DIAG
			PrintFormat("[Arsenal Loadout Repair] Bacon storage %1 is outside the controlled inventory.", gear);
			#endif
			placement.Fail();
			return;
		}

		int slotId = storageRequest.storageSlotId;
		if (originalSucceeded && BLR_BaconPlacement.IsPlaced(placement.m_Item, storage, slotId))
		{
			#ifdef ENABLE_DIAG
			PrintFormat("[Arsenal Loadout Repair] Bacon already placed %1.", storageRequest.prefab);
			#endif
			component.SendActionResponse(storageRequest, true, messageOk);
			return;
		}

		// Bacon deletes its temporary entity itself when the first operation fails.
		if (!placement.m_Item)
			placement.m_Item = Bacon_GunBuilderUI_Helpers.PrepareTemporaryEntityAtCoords(storageRequest.prefab, character.GetOrigin());
		if (!placement.m_Item)
		{
			placement.Fail();
			return;
		}

		placement.m_Destination = BLR_BaconPlacement.FindDestination(placement.m_Manager, storage, placement.m_Item, slotId);
		placement.m_SlotId = slotId;
		#ifdef ENABLE_DIAG
		PrintFormat("[Arsenal Loadout Repair] Bacon retry for %1 in %2: destination %3, slot %4.", storageRequest.prefab, gear, placement.m_Destination, slotId);
		#endif
		if (!placement.m_Destination)
		{
			placement.Fail();
			return;
		}

		bool started;
		if (BLR_BaconPlacement.GetItemSlot(placement.m_Item))
			started = placement.m_Manager.TryMoveItemToStorage(placement.m_Item, placement.m_Destination, slotId, placement);
		else
			started = placement.m_Manager.TryInsertItemInStorage(placement.m_Item, placement.m_Destination, slotId, placement);
		if (!started)
			placement.Fail();
	}
}

class BLR_BaconPlacement
{
	protected static ref array<ref Bacon_GunBuilderUI_Network_StorageRequest> s_PendingRequests = {};

	static void RetainRequest(Bacon_GunBuilderUI_Network_StorageRequest request)
	{
		// Bacon's native inventory callback stores a weak pointer to its RPC request.
		s_PendingRequests.Insert(request);
		GetGame().GetCallqueue().CallLater(ReleaseRequest, 15000, false, request);
	}

	protected static void ReleaseRequest(Bacon_GunBuilderUI_Network_StorageRequest request)
	{
		s_PendingRequests.RemoveItem(request);
	}

	static BaseInventoryStorageComponent FindDestination(SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent storage, IEntity item, inout int slotId)
	{
		if (!DlcManager.Get().CanUseEntity(manager.GetOwner(), item))
			return null;

		if (slotId >= 0)
		{
			if (CanUseSlot(manager, storage, item, storage.GetSlot(slotId)))
				return storage;
			return null;
		}

		set<IEntity> visited = new set<IEntity>();
		set<BaseInventoryStorageComponent> allowed = new set<BaseInventoryStorageComponent>();
		CollectGearStorages(storage.GetOwner(), visited, allowed);
		allowed.Insert(storage);

		// The automatic slot request can accept a scripted pouch without choosing its real slot.
		foreach (BaseInventoryStorageComponent candidate : allowed)
		{
			if (!SCR_EquipmentStorageComponent.Cast(candidate) || SCR_WeaponAttachmentsStorageComponent.Cast(candidate))
				continue;
			for (int i = 0, count = candidate.GetSlotsCount(); i < count; i++)
			{
				InventoryStorageSlot slot = candidate.GetSlot(i);
				if (!CanUseSlot(manager, candidate, item, slot))
					continue;
				slotId = slot.GetID();
				return candidate;
			}
		}

		BaseInventoryStorageComponent automatic = manager.FindStorageForInsert(item, storage, EStoragePurpose.PURPOSE_ANY);
		if (automatic && allowed.Contains(automatic) && !SCR_EquipmentStorageComponent.Cast(automatic) &&
			CanPlace(manager, automatic, item, -1))
			return automatic;

		foreach (BaseInventoryStorageComponent candidate : allowed)
		{
			if (!SCR_EquipmentStorageComponent.Cast(candidate) && CanPlace(manager, candidate, item, -1))
				return candidate;
		}
		return null;
	}

	protected static bool CanUseSlot(SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent storage, IEntity item, InventoryStorageSlot slot)
	{
		return slot && slot.GetStorage() == storage && !slot.GetAttachedEntity() && !slot.IsLocked() &&
			storage.CanStoreItem(item, slot.GetID()) && CanPlace(manager, storage, item, slot.GetID());
	}

	static BaseInventoryStorageComponent FindManualDestination(SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent storage, IEntity item, inout int slotId)
	{
		if (ClothNodeStorageComponent.Cast(storage) && slotId < 0)
			return FindDestination(manager, storage, item, slotId);

		if (slotId >= 0)
		{
			if (CanUseSlot(manager, storage, item, storage.GetSlot(slotId)))
				return storage;
			return null;
		}

		if (SCR_EquipmentStorageComponent.Cast(storage))
		{
			for (int i = 0; i < storage.GetSlotsCount(); i++)
			{
				InventoryStorageSlot slot = storage.GetSlot(i);
				if (CanUseSlot(manager, storage, item, slot))
				{
					slotId = slot.GetID();
					return storage;
				}
			}
			return null;
		}

		if (CanPlace(manager, storage, item, -1))
			return storage;
		return null;
	}

	protected static bool CanPlace(SCR_InventoryStorageManagerComponent manager,
		BaseInventoryStorageComponent storage, IEntity item, int slotId)
	{
		// An editor-only prefab can pass slot checks but cannot be sent to a multiplayer inventory.
		if (RplSession.Mode() != RplMode.None && !Bacon_GunBuilderUI_Helpers.GetEntityRplId(item).IsValid())
			return false;
		if (GetItemSlot(item))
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

		set<IEntity> visited = new set<IEntity>();
		set<BaseInventoryStorageComponent> allowed = new set<BaseInventoryStorageComponent>();
		CollectGearStorages(storage.GetOwner(), visited, allowed);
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

class BLR_BaconInsertCallback : ScriptedInventoryOperationCallback
{
	Bacon_GunBuilderUI_PlayerControllerComponent m_Component;
	ref Bacon_GunBuilderUI_Network_StorageRequest m_Request;
	string m_MessageOk;
	IEntity m_Item;
	BaseInventoryStorageComponent m_Destination;
	SCR_InventoryStorageManagerComponent m_Manager;
	int m_SlotId;
	protected bool m_bResponded;

	override protected void OnComplete()
	{
		GetGame().GetCallqueue().CallLater(RunPlacementConfirmation, 50, false, this);
	}

	protected static void RunPlacementConfirmation(BLR_BaconInsertCallback callback)
	{
		callback.ConfirmPlacement();
	}

	protected void ConfirmPlacement()
	{
		if (m_bResponded)
			return;

		if (!BLR_BaconPlacement.IsPlaced(m_Item, m_Destination, m_SlotId))
		{
			Fail();
			return;
		}

		m_bResponded = true;
		if (m_Component)
			m_Component.SendActionResponse(m_Request, true, m_MessageOk);
	}

	override protected void OnFailed()
	{
		Fail();
	}

	void Fail()
	{
		if (m_bResponded)
			return;
		m_bResponded = true;

		if (m_Item && (!m_Manager || !m_Manager.TryDeleteItem(m_Item)))
			SCR_EntityHelper.DeleteEntityAndChildren(m_Item);

		if (m_Component)
		{
			RefundSupplies();
			m_Component.SendActionResponse(m_Request, false, "The selected gear has no compatible space for this item");
		}
	}

	protected void RefundSupplies()
	{
		if (!SCR_ResourceSystemHelper.IsGlobalResourceTypeEnabled())
			return;
		IEntity arsenal = Bacon_GunBuilderUI_Helpers.GetEntityFromRplId(m_Request.arsenalEntityRplId);
		if (!arsenal)
			return;
		SCR_ArsenalComponent arsenalComponent = SCR_ArsenalComponent.Cast(arsenal.FindComponent(SCR_ArsenalComponent));
		if (!arsenalComponent)
			return;
		float cost = Bacon_GunBuilderUI_Helpers.GetItemSupplyCost(arsenalComponent, m_Request.prefab);
		if (cost < 0.1)
			return;
		SCR_ResourceComponent resources = SCR_ResourceComponent.FindResourceComponent(arsenal);
		if (!resources)
			return;
		SCR_ResourceConsumer consumer = resources.GetConsumer(EResourceGeneratorID.DEFAULT, EResourceType.SUPPLIES);
		if (consumer)
			m_Component.TryRefundFixedCost(arsenal, cost * consumer.GetBuyMultiplier());
	}
}
