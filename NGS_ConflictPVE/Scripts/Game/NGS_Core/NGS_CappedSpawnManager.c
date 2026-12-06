class NGS_CappedSpawnManager
{
	protected static const int HARD_MAX_ENEMY_AI = 128;
	protected static const int HARD_MAX_VEHICLES = 32;
	protected static const int HARD_MAX_AIRCRAFT = 8;
	protected static const int HARD_MAX_RESOURCE_IDS = 128;
	protected static const float MAX_TICK_SECONDS = 5.0;
	protected static const float SPAWN_RADIUS_METERS = 250.0;

	protected ref array<IEntity> m_aEnemyAi = new array<IEntity>();
	protected ref array<IEntity> m_aEnemyGroundVehicles = new array<IEntity>();
	protected ref array<IEntity> m_aEnemyPatrolHelicopters = new array<IEntity>();
	protected ref array<IEntity> m_aEnemyAircraft = new array<IEntity>();
	protected ref array<IEntity> m_aFriendlyAircraft = new array<IEntity>();
	protected ref NGS_ModpackResources m_Resources;
	protected int m_iMaxEnemyAi;
	protected int m_iMaxEnemyVehicles;
	protected int m_iMaxEnemyPatrolHelicopters;
	protected int m_iMaxEnemyAircraft;
	protected int m_iMaxFriendlyAircraft;
	protected int m_iMaxSpecialistsPerFob;
	protected int m_iSpawnBatchSize;
	protected int m_iSpawnIntervalSeconds;
	protected int m_iWaveNumber;
	protected float m_fSecondsUntilNextWave;
	protected bool m_bInitialized;
	protected bool m_bWarnedMissingEnemyAi;
	protected bool m_bWarnedMissingEnemyVehicles;
	protected bool m_bWarnedMissingEnemyHelicopters;
	protected bool m_bWarnedMissingEnemyAircraft;
	protected bool m_bWarnedMissingFriendlyAircraft;
	protected ref array<string> m_aWarnedOversizedResourceCategories = new array<string>();
	protected ref array<string> m_aWarnedSpawnFailureCategories = new array<string>();

	void Initialize(NGS_AiAndVehiclesConfig config, NGS_PresetLimits limits, NGS_ModpackResources resources)
	{
		if (!NGS_GameApiAdapter.IsServer())
			return;

		m_aEnemyAi.Clear();
		m_aEnemyGroundVehicles.Clear();
		m_aEnemyPatrolHelicopters.Clear();
		m_aEnemyAircraft.Clear();
		m_aFriendlyAircraft.Clear();
		m_Resources = resources;
		m_bInitialized = true;
		m_iMaxEnemyAi = 0;
		m_iMaxEnemyVehicles = 0;
		m_iMaxEnemyPatrolHelicopters = 0;
		m_iMaxEnemyAircraft = 0;
		m_iMaxFriendlyAircraft = 0;
		m_iMaxSpecialistsPerFob = 0;
		m_iSpawnBatchSize = 1;
		m_iSpawnIntervalSeconds = 10;
		m_fSecondsUntilNextWave = 0;
		m_iWaveNumber = 0;

		if (!config || config.configVersion != 1)
		{
			Warn("AI and vehicle config is missing or invalid; all dynamic spawners remain disabled.");
			m_bInitialized = false;
			return;
		}

		m_iMaxEnemyAi = ClampLimit(config.maxActiveEnemyAi, HARD_MAX_ENEMY_AI);
		m_iMaxEnemyVehicles = ClampLimit(config.maxActiveEnemyVehicles, HARD_MAX_VEHICLES);
		m_iMaxEnemyPatrolHelicopters = ClampLimit(config.maxActivePatrolHelicopters, 4);
		m_iMaxEnemyAircraft = ClampLimit(config.maxActiveEnemyAircraft, HARD_MAX_AIRCRAFT);
		m_iMaxFriendlyAircraft = ClampLimit(config.maxActiveFriendlyAircraft, HARD_MAX_AIRCRAFT);
		m_iMaxSpecialistsPerFob = ClampLimit(config.maxActiveSpecialistsPerFob, 16);
		m_iSpawnBatchSize = ClampLimit(config.spawnBatchSize, 16);
		m_iSpawnIntervalSeconds = ClampLimit(config.spawnIntervalSeconds, 300);

		if (limits)
		{
			m_iMaxEnemyAi = MinLimit(m_iMaxEnemyAi, limits.maxActiveEnemyAi);
			m_iMaxEnemyVehicles = MinLimit(m_iMaxEnemyVehicles, limits.maxActiveEnemyVehicles);
			m_iMaxEnemyPatrolHelicopters = MinLimit(m_iMaxEnemyPatrolHelicopters, limits.maxActivePatrolHelicopters);
			m_iMaxEnemyAircraft = MinLimit(m_iMaxEnemyAircraft, limits.maxActiveEnemyAircraft);
			m_iMaxFriendlyAircraft = MinLimit(m_iMaxFriendlyAircraft, limits.maxActiveFriendlyAircraft);
		}

		if (!m_Resources)
		{
			Warn("Modpack resources are missing; dynamic spawners will remain inactive.");
			m_bInitialized = false;
		}
	}

	void SpawnInitialEnemyDefenders(IEntity fobEntity)
	{
		if (!m_bInitialized || !NGS_GameApiAdapter.IsServer() || !fobEntity)
			return;

		PruneTrackedEntities();
		int specialistCount = m_iMaxSpecialistsPerFob;
		if (specialistCount > m_iMaxEnemyAi)
			specialistCount = m_iMaxEnemyAi;

		SpawnFromList(m_Resources.enemyAi, m_aEnemyAi, m_iMaxEnemyAi, specialistCount, fobEntity, 80.0, m_bWarnedMissingEnemyAi, "enemyAi", true);

		if (m_iMaxEnemyVehicles > 0)
			SpawnFromList(m_Resources.enemyGroundVehicles, m_aEnemyGroundVehicles, m_iMaxEnemyVehicles, 1, fobEntity, SPAWN_RADIUS_METERS, m_bWarnedMissingEnemyVehicles, "enemyGroundVehicles");

		if (m_iMaxEnemyPatrolHelicopters > 0)
			SpawnFromList(m_Resources.enemyPatrolHelicopters, m_aEnemyPatrolHelicopters, m_iMaxEnemyPatrolHelicopters, 1, fobEntity, SPAWN_RADIUS_METERS, m_bWarnedMissingEnemyHelicopters, "enemyPatrolHelicopters");

		if (m_iMaxEnemyAircraft > 0)
			SpawnFromList(m_Resources.enemyAircraft, m_aEnemyAircraft, m_iMaxEnemyAircraft, 1, fobEntity, SPAWN_RADIUS_METERS, m_bWarnedMissingEnemyAircraft, "enemyAircraft");
	}

	void TickCounterattack(IEntity fobEntity, float deltaSeconds)
	{
		if (!m_bInitialized || !NGS_GameApiAdapter.IsServer() || !fobEntity || deltaSeconds <= 0)
			return;

		PruneTrackedEntities();
		if (deltaSeconds > MAX_TICK_SECONDS)
			deltaSeconds = MAX_TICK_SECONDS;

		m_fSecondsUntilNextWave -= deltaSeconds;
		if (m_fSecondsUntilNextWave > 0)
			return;

		m_fSecondsUntilNextWave = m_iSpawnIntervalSeconds;
		m_iWaveNumber++;

		int remainingBatch = m_iSpawnBatchSize;
		int availableAiSlots = m_iMaxEnemyAi - GetTrackedAiCount();
		int aiBatchCount = m_iSpawnBatchSize;
		if (aiBatchCount > availableAiSlots)
			aiBatchCount = availableAiSlots;

		if (aiBatchCount > 0)
			remainingBatch -= SpawnFromList(m_Resources.enemyAi, m_aEnemyAi, m_iMaxEnemyAi, aiBatchCount, fobEntity, SPAWN_RADIUS_METERS, m_bWarnedMissingEnemyAi, "enemyAi", true);

		if (remainingBatch > 0 && m_aEnemyGroundVehicles.Count() < m_iMaxEnemyVehicles)
			remainingBatch -= SpawnFromList(m_Resources.enemyGroundVehicles, m_aEnemyGroundVehicles, m_iMaxEnemyVehicles, 1, fobEntity, SPAWN_RADIUS_METERS, m_bWarnedMissingEnemyVehicles, "enemyGroundVehicles");

		if (remainingBatch > 0 && m_aEnemyPatrolHelicopters.Count() < m_iMaxEnemyPatrolHelicopters)
			remainingBatch -= SpawnFromList(m_Resources.enemyPatrolHelicopters, m_aEnemyPatrolHelicopters, m_iMaxEnemyPatrolHelicopters, 1, fobEntity, SPAWN_RADIUS_METERS, m_bWarnedMissingEnemyHelicopters, "enemyPatrolHelicopters");

		if (remainingBatch > 0 && m_iWaveNumber % 3 == 0 && m_aEnemyAircraft.Count() < m_iMaxEnemyAircraft)
			SpawnFromList(m_Resources.enemyAircraft, m_aEnemyAircraft, m_iMaxEnemyAircraft, 1, fobEntity, SPAWN_RADIUS_METERS, m_bWarnedMissingEnemyAircraft, "enemyAircraft");
	}

	void SpawnFriendlyAircraftAtBase(IEntity baseEntity)
	{
		if (!m_bInitialized || !NGS_GameApiAdapter.IsServer() || !baseEntity)
			return;

		PruneTrackedEntities();
		int availableAircraftSlots = m_iMaxFriendlyAircraft - m_aFriendlyAircraft.Count();
		if (availableAircraftSlots <= 0)
			return;

		SpawnFromList(m_Resources.friendlyAircraft, m_aFriendlyAircraft, m_iMaxFriendlyAircraft, availableAircraftSlots, baseEntity, 50.0, m_bWarnedMissingFriendlyAircraft, "friendlyAircraft");
	}

	void RegisterMissionEntitiesForCleanup(NGS_CleanupManager cleanupManager)
	{
		if (!NGS_GameApiAdapter.IsServer() || !cleanupManager)
			return;

		RegisterArrayForCleanup(m_aEnemyAi, cleanupManager);
		RegisterArrayForCleanup(m_aEnemyGroundVehicles, cleanupManager);
		RegisterArrayForCleanup(m_aEnemyPatrolHelicopters, cleanupManager);
		RegisterArrayForCleanup(m_aEnemyAircraft, cleanupManager);
	}

	void ResetAfterCleanup()
	{
		m_aEnemyAi.Clear();
		m_aEnemyGroundVehicles.Clear();
		m_aEnemyPatrolHelicopters.Clear();
		m_aEnemyAircraft.Clear();
		m_fSecondsUntilNextWave = 0;
		m_iWaveNumber = 0;
	}

	protected void RegisterArrayForCleanup(array<IEntity> entities, NGS_CleanupManager cleanupManager)
	{
		foreach (IEntity entity : entities)
		{
			if (entity)
				cleanupManager.RegisterCandidate(entity, NGS_CleanupCategory.NGS_CLEANUP_MISSION_ENTITY);
		}
	}

	protected int SpawnFromList(array<string> resources, array<IEntity> trackedEntities, int hardLimit, int requestedCount, IEntity anchor, float radius, inout bool warnedMissingResources, string resourceCategory, bool countAiMembers = false)
	{
		if (!resources || resources.Count() == 0)
		{
			if (!warnedMissingResources)
			{
				Warn("No " + resourceCategory + " prefab IDs are configured; this spawn category is skipped.");
				warnedMissingResources = true;
			}

			return 0;
		}

		if (resources.Count() > HARD_MAX_RESOURCE_IDS && !m_aWarnedOversizedResourceCategories.Contains(resourceCategory))
		{
			Warn("Resource list '" + resourceCategory + "' exceeds 128 entries; only the first 128 are used.");
			m_aWarnedOversizedResourceCategories.Insert(resourceCategory);
		}

		int resourceCount = resources.Count();
		if (resourceCount > HARD_MAX_RESOURCE_IDS)
			resourceCount = HARD_MAX_RESOURCE_IDS;

		int attemptCount = requestedCount;
		if (attemptCount > m_iSpawnBatchSize)
			attemptCount = m_iSpawnBatchSize;
		if (attemptCount > 16)
			attemptCount = 16;

		int spawnedCount = 0;
		int trackedCount = trackedEntities.Count();
		if (countAiMembers)
			trackedCount = GetTrackedAiCount();

		for (int spawnIndex = 0; spawnIndex < attemptCount && trackedCount < hardLimit; spawnIndex++)
		{
			int startIndex = Math.RandomInt(0, resourceCount);
			bool spawned = false;
			for (int attempt = 0; attempt < resourceCount; attempt++)
			{
				int resourceIndex = startIndex + attempt;
				if (resourceIndex >= resourceCount)
					resourceIndex -= resourceCount;

				string resourceId = resources[resourceIndex];
				if (resourceId == "")
					continue;

				IEntity entity = NGS_GameApiAdapter.SpawnPrefabNear(resourceId, anchor, radius);
				if (!entity)
					continue;

				int entityCount = 1;
				if (countAiMembers)
					entityCount = GetAiAgentCount(entity);

				if (entityCount > hardLimit - trackedCount)
				{
					RplComponent.DeleteRplEntity(entity, false);
					if (!m_aWarnedSpawnFailureCategories.Contains(resourceCategory))
					{
						Warn("Prefab in '" + resourceCategory + "' exceeds the remaining AI cap; it was removed.");
						m_aWarnedSpawnFailureCategories.Insert(resourceCategory);
					}

					return spawnedCount;
				}

				trackedEntities.Insert(entity);
				spawnedCount += entityCount;
				trackedCount += entityCount;
				spawned = true;
				break;
			}

			if (!spawned)
			{
				if (!m_aWarnedSpawnFailureCategories.Contains(resourceCategory))
				{
					Warn("All configured '" + resourceCategory + "' prefab resources failed to spawn; remaining attempts are skipped.");
					m_aWarnedSpawnFailureCategories.Insert(resourceCategory);
				}

				return spawnedCount;
			}
		}

		return spawnedCount;
	}

	protected int GetTrackedAiCount()
	{
		int count = 0;
		foreach (IEntity entity : m_aEnemyAi)
		{
			if (entity)
				count += GetAiAgentCount(entity);
		}

		return count;
	}

	protected int GetAiAgentCount(IEntity entity)
	{
		AIGroup aiGroup = AIGroup.Cast(entity);
		if (!aiGroup)
			return 1;

		int agentCount = aiGroup.GetServerAgentsCount();
		if (agentCount < 1)
			return 1;

		return agentCount;
	}

	protected void PruneTrackedEntities()
	{
		PruneArray(m_aEnemyAi);
		PruneArray(m_aEnemyGroundVehicles);
		PruneArray(m_aEnemyPatrolHelicopters);
		PruneArray(m_aEnemyAircraft);
		PruneArray(m_aFriendlyAircraft);
	}

	protected void PruneArray(array<IEntity> entities)
	{
		for (int i = entities.Count() - 1; i >= 0; i--)
		{
			if (!entities[i])
				entities.Remove(i);
		}
	}

	protected int ClampLimit(int value, int hardLimit)
	{
		if (value < 0)
			return 0;
		if (value > hardLimit)
			return hardLimit;

		return value;
	}

	protected int MinLimit(int value, int presetLimit)
	{
		if (presetLimit < value)
			return presetLimit;

		return value;
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
