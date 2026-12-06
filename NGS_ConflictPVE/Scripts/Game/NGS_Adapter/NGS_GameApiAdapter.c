class NGS_GameApiAdapter
{
	protected static const int HARD_MAX_PLAYERS = 128;
	protected static bool s_bWarnedMissingGame;
	protected static bool s_bWarnedMissingWorld;
	protected static bool s_bWarnedMissingPlayerManager;
	protected static bool s_bWarnedMissingGameMode;
	protected static bool s_bWarnedMissingEntity;
	protected static bool s_bWarnedInvalidPrefab;
	protected static bool s_bWarnedPrefabSpawnFailure;
	protected static bool s_bWarnedInvalidAdminPlayerId;
	protected static bool s_bWarnedPlayerCountOverLimit;
	protected static bool s_bWarnedInvalidPlayerCount;
	protected static bool s_bWarnedInvalidPlayerId;

	static ArmaReforgerScripted GetGameInstance()
	{
		ArmaReforgerScripted game = GetGame();
		if (game)
			return game;

		if (!s_bWarnedMissingGame)
		{
			Warn("Game instance is unavailable; returning safe defaults.");
			s_bWarnedMissingGame = true;
		}

		return null;
	}

	static BaseWorld GetWorld()
	{
		ArmaReforgerScripted game = GetGameInstance();
		if (!game)
			return null;

		BaseWorld world = game.GetWorld();
		if (world)
			return world;

		if (!s_bWarnedMissingWorld)
		{
			Warn("Game world is unavailable; world operations are skipped.");
			s_bWarnedMissingWorld = true;
		}

		return null;
	}

	static IEntity FindEntityByID(EntityID entityId)
	{
		BaseWorld world = GetWorld();
		if (!world)
			return null;

		IEntity entity = world.FindEntityByID(entityId);
		if (entity)
			return entity;

		if (!s_bWarnedMissingEntity)
		{
			Warn("Could not find an entity by ID; the requested world operation is skipped.");
			s_bWarnedMissingEntity = true;
		}

		return null;
	}

	static IEntity SpawnPrefabAt(string prefabResourceId, IEntity placementEntity)
	{
		return SpawnPrefabNear(prefabResourceId, placementEntity, 0);
	}

	static IEntity SpawnPrefabNear(string prefabResourceId, IEntity placementEntity, float radiusMeters)
	{
		if (!IsServer())
			return null;

		if (prefabResourceId == "" || !placementEntity)
		{
			if (!s_bWarnedInvalidPrefab)
			{
				Warn("Cannot spawn a prefab with an empty resource ID or missing placement entity.");
				s_bWarnedInvalidPrefab = true;
			}

			return null;
		}

		ArmaReforgerScripted game = GetGameInstance();
		BaseWorld world = GetWorld();
		if (!game || !world)
			return null;

		Resource prefabResource = Resource.Load(prefabResourceId);
		if (!prefabResource || !prefabResource.IsValid())
		{
			if (!s_bWarnedInvalidPrefab)
			{
				Warn("Could not load prefab resource '" + prefabResourceId + "'.");
				s_bWarnedInvalidPrefab = true;
			}

			return null;
		}

		EntitySpawnParams spawnParams = new EntitySpawnParams();
		spawnParams.TransformMode = ETransformMode.WORLD;
		placementEntity.GetTransform(spawnParams.Transform);

		if (radiusMeters < 0)
			radiusMeters = 0;
		else if (radiusMeters > 500)
			radiusMeters = 500;

		if (radiusMeters > 0)
		{
			vector offset = Vector(Math.RandomFloat(-radiusMeters, radiusMeters), 0, Math.RandomFloat(-radiusMeters, radiusMeters));
			spawnParams.Transform[3] = spawnParams.Transform[3] + offset;
		}

		IEntity spawnedEntity = game.SpawnEntityPrefab(prefabResource, world, spawnParams);
		if (!spawnedEntity && !s_bWarnedPrefabSpawnFailure)
		{
			Warn("SpawnEntityPrefab failed for resource '" + prefabResourceId + "'.");
			s_bWarnedPrefabSpawnFailure = true;
		}

		return spawnedEntity;
	}

	static PlayerManager GetPlayerManager()
	{
		ArmaReforgerScripted game = GetGameInstance();
		if (!game)
			return null;

		PlayerManager playerManager = game.GetPlayerManager();
		if (playerManager)
			return playerManager;

		if (!s_bWarnedMissingPlayerManager)
		{
			Warn("Player manager is unavailable; player queries return safe defaults.");
			s_bWarnedMissingPlayerManager = true;
		}

		return null;
	}

	static bool IsPlayerAdmin(int playerId)
	{
		if (playerId < 0)
		{
			if (!s_bWarnedInvalidAdminPlayerId)
			{
				Warn("IsPlayerAdmin received an invalid player ID; denying admin access.");
				s_bWarnedInvalidAdminPlayerId = true;
			}

			return false;
		}

		PlayerManager playerManager = GetPlayerManager();
		if (!playerManager)
			return false;

		return playerManager.HasPlayerRole(playerId, EPlayerRole.ADMINISTRATOR)
			|| playerManager.HasPlayerRole(playerId, EPlayerRole.SESSION_ADMINISTRATOR);
	}

	static BaseGameMode GetGameMode()
	{
		ArmaReforgerScripted game = GetGameInstance();
		if (!game)
			return null;

		BaseGameMode gameMode = game.GetGameMode();
		if (gameMode)
			return gameMode;

		if (!s_bWarnedMissingGameMode)
		{
			Warn("Game mode is unavailable; mode-specific operations are skipped.");
			s_bWarnedMissingGameMode = true;
		}

		return null;
	}

	static int GetPlayerCount()
	{
		PlayerManager playerManager = GetPlayerManager();
		if (!playerManager)
			return 0;

		int playerCount = playerManager.GetPlayerCount();
		if (playerCount < 0)
		{
			if (!s_bWarnedInvalidPlayerCount)
			{
				Warn("Player manager returned a negative player count; using 0.");
				s_bWarnedInvalidPlayerCount = true;
			}

			return 0;
		}

		if (playerCount > HARD_MAX_PLAYERS)
		{
			if (!s_bWarnedPlayerCountOverLimit)
			{
				Warn("Player count exceeds the adapter hard limit of 128; capping the reported count.");
				s_bWarnedPlayerCountOverLimit = true;
			}

			return HARD_MAX_PLAYERS;
		}

		return playerCount;
	}

	static IEntity GetPlayerControlledEntity(int playerId)
	{
		if (playerId < 0)
		{
			if (!s_bWarnedInvalidPlayerId)
			{
				Warn("GetPlayerControlledEntity received an invalid player ID; returning null.");
				s_bWarnedInvalidPlayerId = true;
			}

			return null;
		}

		PlayerManager playerManager = GetPlayerManager();
		if (!playerManager)
			return null;

		return playerManager.GetPlayerControlledEntity(playerId);
	}

	static bool IsServer()
	{
		return Replication.IsServer();
	}

	protected static void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
