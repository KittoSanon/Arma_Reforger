class NGS_ConflictGameModeClass : SCR_BaseGameModeClass
{
}

class NGS_ConflictGameMode : SCR_BaseGameMode
{
	protected static const int FOB_LOOP_TICK_INTERVAL_MS = 1000;

	protected ref NGS_FobStateMachine m_FobStateMachine = new NGS_FobStateMachine();
	protected ref NGS_CleanupManager m_CleanupManager = new NGS_CleanupManager();
	protected ref NGS_ConfigBundle m_Config;
	protected IEntity m_ActiveFobEntity;
	protected int m_iSpawnedFobSlotId = -1;
	protected int m_iLastSpawnAttemptSlotId = -1;
	protected bool m_bFobLoopTickScheduled;
	protected bool m_bWarnedMissingEnemyFobResources;

	override void OnGameStart()
	{
		super.OnGameStart();

		if (!NGS_GameApiAdapter.IsServer())
			return;

		ref NGS_ConfigBundle config = NGS_ConfigLoader.LoadDefault();
		if (!config || !config.fobLoop)
		{
			Warn("Could not initialize the FOB loop; safe defaults remain inactive.");
			return;
		}

		m_Config = config;
		m_FobStateMachine.Initialize(config.fobLoop);
		m_CleanupManager.Initialize(config.cleanup);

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

	bool RegisterFobSpawnSlot(int slotId)
	{
		if (!m_FobStateMachine)
		{
			Warn("Cannot register a FOB spawn slot before the state machine is available.");
			return false;
		}

		return m_FobStateMachine.RegisterSpawnSlot(slotId);
	}

	bool UnregisterFobSpawnSlot(int slotId)
	{
		if (!m_FobStateMachine)
			return false;

		return m_FobStateMachine.UnregisterSpawnSlot(slotId);
	}

	bool NotifyActiveFobCaptured()
	{
		if (!m_FobStateMachine)
			return false;

		if (!m_FobStateMachine.NotifyActiveFobCaptured())
			return false;

		m_ActiveFobEntity = null;
		m_iSpawnedFobSlotId = -1;
		m_iLastSpawnAttemptSlotId = -1;
		return true;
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
			return NGS_FOB_LOOP_UNINITIALIZED;

		return m_FobStateMachine.GetState();
	}

	int GetActiveFobSpawnSlotId()
	{
		if (!m_FobStateMachine)
			return -1;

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
		if (m_FobStateMachine.GetState() == NGS_FOB_LOOP_ACTIVE)
			TrySpawnActiveFob();

		if (m_FobStateMachine.GetState() != NGS_FOB_LOOP_CLEANUP || !m_CleanupManager)
			return;

		m_CleanupManager.Tick(1.0);
		if (m_CleanupManager.IsComplete())
			m_FobStateMachine.NotifyCleanupComplete();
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

		int slotId = m_FobStateMachine.GetCurrentSpawnSlotId();
		if (slotId < 0 || slotId == m_iSpawnedFobSlotId || slotId == m_iLastSpawnAttemptSlotId)
			return;

		m_iLastSpawnAttemptSlotId = slotId;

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
			m_iSpawnedFobSlotId = slotId;
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
