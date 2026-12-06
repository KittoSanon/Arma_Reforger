class NGS_PlayerInventoryRegistration : Managed
{
	int playerId;
	SCR_InventoryStorageManagerComponent inventoryManager;
}

class NGS_ConflictGameModeClass : SCR_BaseGameModeClass
{
}

class NGS_ConflictGameMode : SCR_BaseGameMode
{
	protected static const int FOB_LOOP_TICK_INTERVAL_MS = 1000;

	[Attribute("Configs/presets/default.json", UIWidgets.EditBox, "Preset JSON path relative to the addon root.")]
	protected string m_sPresetPath;

	protected ref NGS_FobStateMachine m_FobStateMachine = new NGS_FobStateMachine();
	protected ref NGS_CleanupManager m_CleanupManager = new NGS_CleanupManager();
	protected ref NGS_CappedSpawnManager m_SpawnManager = new NGS_CappedSpawnManager();
	protected ref NGS_ConfigBundle m_Config;
	protected ref array<IEntity> m_aFriendlyMobBases = new array<IEntity>();
	protected ref array<IEntity> m_aFriendlyFobBases = new array<IEntity>();
	protected ref array<ref NGS_PlayerInventoryRegistration> m_aPlayerInventoryRegistrations = new array<ref NGS_PlayerInventoryRegistration>();
	protected IEntity m_ActiveFobEntity;
	protected EntityID m_iSpawnedFobSlotId;
	protected bool m_bHasSpawnedFobSlot;
	protected float m_fSpawnRetrySeconds;
	protected bool m_bFobLoopTickScheduled;
	protected bool m_bMissionCleanupQueued;
	protected bool m_bWarnedMissingEnemyFobResources;
	protected bool m_bWarnedMissingPlayerInventory;
	protected bool m_bWarnedLooseItemRegistrationFailure;
	protected bool m_bWarnedMissingDropCleanupQueue;

	override void OnGameStart()
	{
		super.OnGameStart();

		if (!NGS_GameApiAdapter.IsServer())
			return;

		ref NGS_ConfigBundle config = NGS_ConfigLoader.LoadPreset(m_sPresetPath);
		if (!config || !config.fobLoop)
		{
			Warn("Could not initialize the FOB loop; safe defaults remain inactive.");
			return;
		}

		m_Config = config;
		m_FobStateMachine.Initialize(config.fobLoop);
		m_CleanupManager.Initialize(config.cleanup);
		GetOnPlayerSpawned().Insert(OnNGSPlayerSpawned);
		GetOnPlayerDisconnected().Insert(OnNGSPlayerDisconnected);
		RegisterExistingPlayers();

		NGS_PresetLimits presetLimits;
		if (config.preset)
			presetLimits = config.preset.limits;

		NGS_ModpackResources modpackResources;
		if (config.modpack)
			modpackResources = config.modpack.resources;

		m_SpawnManager.Initialize(config.aiAndVehicles, presetLimits, modpackResources);
		SpawnFriendlyAircraftForRegisteredMobs();

		ArmaReforgerScripted game = NGS_GameApiAdapter.GetGameInstance();
		if (!game)
		{
			Warn("Could not schedule the FOB loop because the game instance is unavailable.");
			return;
		}

		ScriptCallQueue callQueue = game.GetCallqueue();
		if (!callQueue)
		{
			Warn("Could not schedule the FOB loop because the game call queue is unavailable.");
			return;
		}

		callQueue.CallLater(TickFobLoop, FOB_LOOP_TICK_INTERVAL_MS, true);
		m_bFobLoopTickScheduled = true;
	}

	override void OnGameEnd()
	{
		GetOnPlayerSpawned().Remove(OnNGSPlayerSpawned);
		GetOnPlayerDisconnected().Remove(OnNGSPlayerDisconnected);
		UnregisterPlayerInventories();

		if (m_bFobLoopTickScheduled)
		{
			ArmaReforgerScripted game = NGS_GameApiAdapter.GetGameInstance();
			if (game)
			{
				ScriptCallQueue callQueue = game.GetCallqueue();
				if (callQueue)
					callQueue.Remove(TickFobLoop);
			}

			m_bFobLoopTickScheduled = false;
		}

		super.OnGameEnd();
	}

	protected void RegisterExistingPlayers()
	{
		PlayerManager playerManager = NGS_GameApiAdapter.GetPlayerManager();
		if (!playerManager)
			return;

		array<int> playerIds = new array<int>();
		int playerCount = playerManager.GetPlayers(playerIds);
		if (playerCount > 128)
			playerCount = 128;

		for (int i = 0; i < playerCount; i++)
			RegisterPlayerInventory(playerIds[i], NGS_GameApiAdapter.GetPlayerControlledEntity(playerIds[i]));
	}

	protected void OnNGSPlayerSpawned(int playerId, IEntity playerEntity)
	{
		RegisterPlayerInventory(playerId, playerEntity);
	}

	protected void OnNGSPlayerDisconnected(int playerId)
	{
		for (int i = m_aPlayerInventoryRegistrations.Count() - 1; i >= 0; i--)
		{
			NGS_PlayerInventoryRegistration registration = m_aPlayerInventoryRegistrations[i];
			if (!registration || registration.playerId != playerId)
				continue;

			UnregisterPlayerInventory(registration);
			m_aPlayerInventoryRegistrations.Remove(i);
		}
	}

	protected void RegisterPlayerInventory(int playerId, IEntity playerEntity)
	{
		if (!NGS_GameApiAdapter.IsServer() || playerId < 0 || !playerEntity)
			return;

		SCR_InventoryStorageManagerComponent inventoryManager = SCR_InventoryStorageManagerComponent.Cast(playerEntity.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventoryManager)
		{
			if (!m_bWarnedMissingPlayerInventory)
			{
				Warn("Player entity has no inventory manager; dropped-item cleanup is unavailable for that player.");
				m_bWarnedMissingPlayerInventory = true;
			}

			return;
		}

		foreach (NGS_PlayerInventoryRegistration existingRegistration : m_aPlayerInventoryRegistrations)
		{
			if (existingRegistration && existingRegistration.playerId == playerId && existingRegistration.inventoryManager == inventoryManager)
				return;
		}

		for (int i = m_aPlayerInventoryRegistrations.Count() - 1; i >= 0; i--)
		{
			NGS_PlayerInventoryRegistration oldRegistration = m_aPlayerInventoryRegistrations[i];
			if (!oldRegistration || oldRegistration.playerId != playerId)
				continue;

			UnregisterPlayerInventory(oldRegistration);
			m_aPlayerInventoryRegistrations.Remove(i);
		}

		if (m_aPlayerInventoryRegistrations.Count() >= 128)
		{
			if (!m_bWarnedMissingPlayerInventory)
			{
				Warn("Player inventory cleanup registration limit reached; additional players are not tracked.");
				m_bWarnedMissingPlayerInventory = true;
			}

			return;
		}

		ref NGS_PlayerInventoryRegistration registration = new NGS_PlayerInventoryRegistration();
		registration.playerId = playerId;
		registration.inventoryManager = inventoryManager;
		inventoryManager.m_OnItemAddedInvoker.Insert(OnPlayerItemAdded);
		inventoryManager.m_OnItemRemovedInvoker.Insert(OnPlayerItemRemoved);
		m_aPlayerInventoryRegistrations.Insert(registration);
	}

	protected void UnregisterPlayerInventory(NGS_PlayerInventoryRegistration registration)
	{
		if (!registration || !registration.inventoryManager)
			return;

		registration.inventoryManager.m_OnItemAddedInvoker.Remove(OnPlayerItemAdded);
		registration.inventoryManager.m_OnItemRemovedInvoker.Remove(OnPlayerItemRemoved);
	}

	protected void UnregisterPlayerInventories()
	{
		foreach (NGS_PlayerInventoryRegistration registration : m_aPlayerInventoryRegistrations)
			UnregisterPlayerInventory(registration);

		m_aPlayerInventoryRegistrations.Clear();
	}

	protected void OnPlayerItemAdded(IEntity item, BaseInventoryStorageComponent storageOwner)
	{
		if (m_CleanupManager && item)
			m_CleanupManager.UnregisterCandidate(item);
	}

	protected void OnPlayerItemRemoved(IEntity item, BaseInventoryStorageComponent storageOwner)
	{
		if (!NGS_GameApiAdapter.IsServer() || !item || !m_CleanupManager || !m_Config || !m_Config.cleanup)
			return;

		if (!m_Config.cleanup.enabled || !m_Config.cleanup.cleanupLooseItems)
			return;

		ArmaReforgerScripted game = NGS_GameApiAdapter.GetGameInstance();
		ScriptCallQueue callQueue;
		if (game)
			callQueue = game.GetCallqueue();

		if (!callQueue)
		{
			if (!m_bWarnedMissingDropCleanupQueue)
			{
				Warn("Game call queue is unavailable; checking the dropped item immediately.");
				m_bWarnedMissingDropCleanupQueue = true;
			}

			RegisterDroppedItemForCleanup(item);
			return;
		}

		callQueue.CallLater(RegisterDroppedItemForCleanup, 1000, false, item);
	}

	protected void RegisterDroppedItemForCleanup(IEntity item)
	{
		if (!NGS_GameApiAdapter.IsServer() || !item || !m_CleanupManager)
			return;

		InventoryItemComponent inventoryItem = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (inventoryItem && inventoryItem.GetParentSlot())
			return;

		if (!m_CleanupManager.RegisterCandidate(item, NGS_CleanupCategory.NGS_CLEANUP_LOOSE_ITEM) && !m_bWarnedLooseItemRegistrationFailure)
		{
			Warn("Could not register a dropped item for cleanup; verify cleanup capacity and configuration.");
			m_bWarnedLooseItemRegistrationFailure = true;
		}
	}

	bool RegisterFobSpawnSlot(EntityID slotId)
	{
		if (!m_FobStateMachine)
		{
			Warn("Cannot register a FOB spawn slot before the state machine is available.");
			return false;
		}

		return m_FobStateMachine.RegisterSpawnSlot(slotId);
	}

	bool UnregisterFobSpawnSlot(EntityID slotId)
	{
		if (!m_FobStateMachine)
			return false;

		return m_FobStateMachine.UnregisterSpawnSlot(slotId);
	}

	bool RegisterFriendlyBase(IEntity baseEntity, NGS_FriendlyBaseType baseType)
	{
		if (!NGS_GameApiAdapter.IsServer() || !baseEntity)
			return false;

		array<IEntity> bases;
		if (baseType == NGS_FriendlyBaseType.NGS_BASE_MOB)
			bases = m_aFriendlyMobBases;
		else if (baseType == NGS_FriendlyBaseType.NGS_BASE_FOB)
			bases = m_aFriendlyFobBases;
		else
			return false;

		foreach (IEntity registeredBase : bases)
		{
			if (registeredBase == baseEntity)
				return true;
		}

		if (baseType == NGS_FriendlyBaseType.NGS_BASE_MOB && bases.Count() > 0)
		{
			Warn("Only one friendly MOB may be registered; additional MOB entities are ignored.");
			return false;
		}

		if (bases.Count() >= 128)
		{
			Warn("Friendly base registration limit reached; additional bases are ignored.");
			return false;
		}

		bases.Insert(baseEntity);
		if (baseType == NGS_FriendlyBaseType.NGS_BASE_MOB && m_Config)
			SpawnFriendlyAircraftAtMob(baseEntity);

		return true;
	}

	bool UnregisterFriendlyBase(IEntity baseEntity, NGS_FriendlyBaseType baseType)
	{
		array<IEntity> bases;
		if (baseType == NGS_FriendlyBaseType.NGS_BASE_MOB)
			bases = m_aFriendlyMobBases;
		else if (baseType == NGS_FriendlyBaseType.NGS_BASE_FOB)
			bases = m_aFriendlyFobBases;
		else
			return false;

		int baseCount = bases.Count();
		for (int i = 0; i < baseCount; i++)
		{
			if (bases[i] != baseEntity)
				continue;

			bases.Remove(i);
			return true;
		}

		return false;
	}

	IEntity GetFriendlyBase(NGS_FriendlyBaseType baseType, int index = 0)
	{
		array<IEntity> bases;
		if (baseType == NGS_FriendlyBaseType.NGS_BASE_MOB)
			bases = m_aFriendlyMobBases;
		else if (baseType == NGS_FriendlyBaseType.NGS_BASE_FOB)
			bases = m_aFriendlyFobBases;
		else
			return null;

		if (index < 0 || index >= bases.Count())
			return null;

		return bases[index];
	}

	int GetFriendlyBaseCount(NGS_FriendlyBaseType baseType)
	{
		if (baseType == NGS_FriendlyBaseType.NGS_BASE_MOB)
			return m_aFriendlyMobBases.Count();

		if (baseType == NGS_FriendlyBaseType.NGS_BASE_FOB)
			return m_aFriendlyFobBases.Count();

		return 0;
	}

	bool NotifyActiveFobCaptured()
	{
		if (!m_FobStateMachine)
			return false;

		if (!m_FobStateMachine.NotifyActiveFobCaptured())
			return false;

		return true;
	}

	bool NotifyEnemyFobCaptured(IEntity fobEntity)
	{
		if (!fobEntity || fobEntity != m_ActiveFobEntity)
		{
			Warn("Capture notification ignored because the entity is not the active enemy FOB.");
			return false;
		}

		return NotifyActiveFobCaptured();
	}

	bool NotifyEnemyFobDestroyed(IEntity fobEntity)
	{
		if (!fobEntity || fobEntity != m_ActiveFobEntity)
		{
			Warn("Destruction notification ignored because the entity is not the active enemy FOB.");
			return false;
		}

		if (!m_FobStateMachine)
			return false;

		return m_FobStateMachine.NotifyActiveFobDestroyed();
	}

	bool NotifyFobCleanupComplete()
	{
		if (!m_FobStateMachine || !m_CleanupManager || !m_CleanupManager.IsComplete())
			return false;

		return m_FobStateMachine.NotifyCleanupComplete();
	}

	bool RegisterCleanupCandidate(IEntity entity, NGS_CleanupCategory category)
	{
		if (!m_CleanupManager)
			return false;

		return m_CleanupManager.RegisterCandidate(entity, category);
	}

	NGS_FobLoopState GetFobLoopState()
	{
		if (!m_FobStateMachine)
			return NGS_FobLoopState.NGS_FOB_LOOP_UNINITIALIZED;

		return m_FobStateMachine.GetState();
	}

	EntityID GetActiveFobSpawnSlotId()
	{
		if (!m_FobStateMachine)
			return null;

		return m_FobStateMachine.GetCurrentSpawnSlotId();
	}

	IEntity GetActiveEnemyFob()
	{
		return m_ActiveFobEntity;
	}

	float GetFobLoopTimeRemainingSeconds()
	{
		if (!m_FobStateMachine)
			return 0;

		return m_FobStateMachine.GetStateTimeRemainingSeconds();
	}

	protected void TickFobLoop()
	{
		if (!m_FobStateMachine)
			return;

		m_FobStateMachine.Tick(1.0);
		NGS_FobLoopState state = m_FobStateMachine.GetState();
		if (m_fSpawnRetrySeconds > 0)
			m_fSpawnRetrySeconds -= 1.0;

		if (state == NGS_FobLoopState.NGS_FOB_LOOP_ACTIVE)
			TrySpawnActiveFob();

		state = m_FobStateMachine.GetState();
		if (state == NGS_FobLoopState.NGS_FOB_LOOP_COUNTERATTACK && m_SpawnManager)
			m_SpawnManager.TickCounterattack(GetEnemyFobSpawnAnchor(), 1.0);

		if (state == NGS_FobLoopState.NGS_FOB_LOOP_CLEANUP && m_ActiveFobEntity && m_CleanupManager)
		{
			if (!m_CleanupManager.DeleteCapturedFob(m_ActiveFobEntity))
			{
				Warn("Could not remove the captured FOB; delaying the next FOB cycle.");
				return;
			}

			m_ActiveFobEntity = null;
			m_iSpawnedFobSlotId = null;
			m_bHasSpawnedFobSlot = false;
			m_fSpawnRetrySeconds = 0;
		}

		if (state == NGS_FobLoopState.NGS_FOB_LOOP_CLEANUP && !m_bMissionCleanupQueued && m_SpawnManager && m_CleanupManager)
		{
			m_SpawnManager.RegisterMissionEntitiesForCleanup(m_CleanupManager);
			m_bMissionCleanupQueued = true;
		}

		if (m_CleanupManager)
			m_CleanupManager.Tick(1.0);

		if (state == NGS_FobLoopState.NGS_FOB_LOOP_CLEANUP && m_CleanupManager && m_CleanupManager.IsComplete())
		{
			if (m_SpawnManager)
				m_SpawnManager.ResetAfterCleanup();

			m_bMissionCleanupQueued = false;
			m_FobStateMachine.NotifyCleanupComplete();
		}
	}

	protected void TrySpawnActiveFob()
	{
		if (!m_Config || !m_Config.modpack || !m_Config.modpack.resources)
		{
			if (!m_bWarnedMissingEnemyFobResources)
			{
				Warn("Modpack configuration is missing; the selected FOB slot remains empty.");
				m_bWarnedMissingEnemyFobResources = true;
			}

			return;
		}

		EntityID slotId = m_FobStateMachine.GetCurrentSpawnSlotId();
		if (!m_FobStateMachine.HasCurrentSpawnSlot() || !slotId || (m_bHasSpawnedFobSlot && slotId == m_iSpawnedFobSlotId) || m_fSpawnRetrySeconds > 0)
			return;

		m_fSpawnRetrySeconds = 10.0;

		array<string> enemyFobResources = m_Config.modpack.resources.enemyFob;
		if (!enemyFobResources || enemyFobResources.Count() == 0)
		{
			if (!m_bWarnedMissingEnemyFobResources)
			{
				Warn("Modpack has no enemyFob prefab IDs; the selected FOB slot remains empty.");
				m_bWarnedMissingEnemyFobResources = true;
			}

			return;
		}

		IEntity spawnPoint = NGS_GameApiAdapter.FindEntityByID(slotId);
		if (!spawnPoint)
		{
			Warn("Selected FOB spawn slot is no longer available.");
			return;
		}

		int resourceCount = enemyFobResources.Count();
		if (resourceCount > 128)
			resourceCount = 128;

		int startIndex = Math.RandomInt(0, resourceCount);
		string prefabResourceId = "";
		for (int i = 0; i < resourceCount; i++)
		{
			int resourceIndex = startIndex + i;
			if (resourceIndex >= resourceCount)
				resourceIndex -= resourceCount;

			if (enemyFobResources[resourceIndex] == "")
				continue;

			prefabResourceId = enemyFobResources[resourceIndex];
			break;
		}

		if (prefabResourceId == "")
		{
			Warn("Modpack enemyFob list contains no usable prefab IDs.");
			return;
		}

		m_ActiveFobEntity = NGS_GameApiAdapter.SpawnPrefabAt(prefabResourceId, spawnPoint);
		if (m_ActiveFobEntity)
		{
			m_iSpawnedFobSlotId = slotId;
			m_bHasSpawnedFobSlot = true;
			m_fSpawnRetrySeconds = 0;
			if (m_SpawnManager)
				m_SpawnManager.SpawnInitialEnemyDefenders(m_ActiveFobEntity);
		}
	}

	protected void SpawnFriendlyAircraftForRegisteredMobs()
	{
		foreach (IEntity baseEntity : m_aFriendlyMobBases)
			SpawnFriendlyAircraftAtMob(baseEntity);
	}

	protected void SpawnFriendlyAircraftAtMob(IEntity baseEntity)
	{
		if (!baseEntity || !m_SpawnManager)
			return;

		NGS_FriendlyBaseComponent baseComponent = NGS_FriendlyBaseComponent.Cast(baseEntity.FindComponent(NGS_FriendlyBaseComponent));
		if (baseComponent && baseComponent.HasAirfield())
			m_SpawnManager.SpawnFriendlyAircraftAtBase(baseEntity);
	}

	protected IEntity GetEnemyFobSpawnAnchor()
	{
		if (m_ActiveFobEntity)
			return m_ActiveFobEntity;

		if (!m_FobStateMachine)
			return null;

		EntityID slotId = m_FobStateMachine.GetCurrentSpawnSlotId();
		if (!m_FobStateMachine.HasCurrentSpawnSlot() || !slotId)
			return null;

		return NGS_GameApiAdapter.FindEntityByID(slotId);
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
