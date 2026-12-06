// NGS_ConfigLoader.c
// Loads preset, gameplay, and modpack JSON configs with safe fallback defaults.
// Config files are loaded from addon resources using the addon's GUID-prefixed path.

class NGS_GameplayConfigPaths : Managed
{
	string fobLoop;
	string cleanup;
	string aiAndVehicles;
}

class NGS_PresetLimits : Managed
{
	int maxActiveEnemyFobs = -1;
	int maxPlayers = -1;
	int maxActiveEnemyAi = -1;
	int maxActiveEnemyVehicles = -1;
	int maxActiveEnemyAircraft = -1;
	int maxActiveFriendlyAircraft = -1;
	int maxActivePatrolHelicopters = -1;
}

class NGS_PresetConfig : Managed
{
	int configVersion = -1;
	string name;
	ref NGS_GameplayConfigPaths gameplay = new NGS_GameplayConfigPaths();
	string modpack;
	ref NGS_PresetLimits limits = new NGS_PresetLimits();
}

class NGS_FobLoopConfig : Managed
{
	int configVersion = -1;
	int captureDefenseDurationSeconds = -1;
	int nextFobDelaySeconds = -1;
	int maxActiveEnemyFobs = -1;
	bool requireMapperPlacedSpawnSlots = true;
}

class NGS_CleanupConfig : Managed
{
	int configVersion = -1;
	bool enabled;
	int intervalSeconds = -1;
	int maxEntitiesPerPass = -1;
	int minimumEntityAgeSeconds = -1;
	bool cleanupCorpses = true;
	bool cleanupWrecks = true;
	bool cleanupLooseItems = true;
}

class NGS_AiAndVehiclesConfig : Managed
{
	int configVersion = -1;
	int maxActiveEnemyAi = -1;
	int maxActiveEnemyVehicles = -1;
	int maxActiveEnemyAircraft = -1;
	int maxActiveFriendlyAircraft = -1;
	int maxActivePatrolHelicopters = -1;
	int maxActiveSpecialistsPerFob = -1;
	int spawnBatchSize = -1;
	int spawnIntervalSeconds = -1;
}

class NGS_ModpackResources : Managed
{
	ref array<string> friendlyMob;
	ref array<string> friendlyFob;
	ref array<string> supplyPoints;
	ref array<string> enemyFob;
	ref array<string> enemyAi;
	ref array<string> enemyGroundVehicles;
	ref array<string> enemyPatrolHelicopters;
	ref array<string> enemyAircraft;
	ref array<string> friendlyAircraft;
}

class NGS_ModpackConfig : Managed
{
	int configVersion = -1;
	string name;
	ref NGS_ModpackResources resources = new NGS_ModpackResources();
}

class NGS_ConfigBundle
{
	ref NGS_PresetConfig preset;
	ref NGS_FobLoopConfig fobLoop;
	ref NGS_CleanupConfig cleanup;
	ref NGS_AiAndVehiclesConfig aiAndVehicles;
	ref NGS_ModpackConfig modpack;

	void NGS_ConfigBundle()
	{
		preset = new NGS_PresetConfig();
		preset.configVersion = 1;
		preset.name = "default";
		preset.gameplay.fobLoop = "Configs/gameplay/fob_loop.json";
		preset.gameplay.cleanup = "Configs/gameplay/cleanup.json";
		preset.gameplay.aiAndVehicles = "Configs/gameplay/ai_and_vehicles.json";
		preset.modpack = "Configs/modpacks/vanilla.json";
		preset.limits.maxActiveEnemyFobs = 1;
		preset.limits.maxPlayers = 64;
		preset.limits.maxActiveEnemyAi = 48;
		preset.limits.maxActiveEnemyVehicles = 8;
		preset.limits.maxActiveEnemyAircraft = 2;
		preset.limits.maxActiveFriendlyAircraft = 2;
		preset.limits.maxActivePatrolHelicopters = 1;

		fobLoop = new NGS_FobLoopConfig();
		fobLoop.configVersion = 1;
		fobLoop.captureDefenseDurationSeconds = 600;
		fobLoop.nextFobDelaySeconds = 120;
		fobLoop.maxActiveEnemyFobs = 1;

		cleanup = new NGS_CleanupConfig();
		cleanup.configVersion = 1;
		cleanup.enabled = false;
		cleanup.intervalSeconds = 60;
		cleanup.maxEntitiesPerPass = 32;
		cleanup.minimumEntityAgeSeconds = 300;

		aiAndVehicles = new NGS_AiAndVehiclesConfig();
		aiAndVehicles.configVersion = 1;
		aiAndVehicles.maxActiveEnemyAi = 128;
		aiAndVehicles.maxActiveEnemyVehicles = 32;
		aiAndVehicles.maxActiveEnemyAircraft = 8;
		aiAndVehicles.maxActiveFriendlyAircraft = 8;
		aiAndVehicles.maxActivePatrolHelicopters = 4;
		aiAndVehicles.maxActiveSpecialistsPerFob = 4;
		aiAndVehicles.spawnBatchSize = 4;
		aiAndVehicles.spawnIntervalSeconds = 10;

		modpack = new NGS_ModpackConfig();
		modpack.configVersion = 1;
		modpack.name = "vanilla";
		modpack.resources.friendlyMob = new array<string>();
		modpack.resources.friendlyFob = new array<string>();
		modpack.resources.supplyPoints = new array<string>();
		modpack.resources.enemyFob = new array<string>();
		modpack.resources.enemyAi = new array<string>();
		modpack.resources.enemyGroundVehicles = new array<string>();
		modpack.resources.enemyPatrolHelicopters = new array<string>();
		modpack.resources.enemyAircraft = new array<string>();
		modpack.resources.friendlyAircraft = new array<string>();
	}
}

class NGS_ConfigLoader
{
	protected static const string ADDON_ROOT = "{6AE6BE58951AB9B0}";
	protected static const string DEFAULT_PRESET_PATH = "Configs/presets/default.json";

	static ref NGS_ConfigBundle LoadDefault()
	{
		return LoadPreset(DEFAULT_PRESET_PATH);
	}

	static ref NGS_ConfigBundle LoadPreset(string presetPath)
	{
		ref NGS_ConfigBundle result = new NGS_ConfigBundle();
		ref NGS_PresetConfig preset = new NGS_PresetConfig();
		string resolvedPresetPath = ResolveConfigPath(presetPath);

		if (!LoadJsonConfig(resolvedPresetPath, preset))
		{
			Warn("Could not load preset '" + resolvedPresetPath + "'. Using safe preset defaults.");
			preset = new NGS_PresetConfig();
		}

		ValidatePreset(preset);
		result.preset = preset;

		LoadFobLoop(preset.gameplay.fobLoop, result);
		LoadCleanup(preset.gameplay.cleanup, result);
		LoadAiAndVehicles(preset.gameplay.aiAndVehicles, result);
		LoadModpack(preset.modpack, result);

		return result;
	}

	protected static string ResolveConfigPath(string relativePath)
	{
		return ADDON_ROOT + relativePath;
	}

	protected static bool LoadJsonConfig(string path, Managed config)
	{
		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(path))
			return false;

		return context.ReadValue("", config);
	}

	protected static void LoadFobLoop(string relativePath, NGS_ConfigBundle result)
	{
		string path = ResolveConfigPath(relativePath);
		ref NGS_FobLoopConfig config = new NGS_FobLoopConfig();

		if (!LoadJsonConfig(path, config))
		{
			Warn("Could not load FOB loop config '" + path + "'. Using safe defaults.");
			return;
		}

		if (config.configVersion != 1)
		{
			Warn("Unsupported configVersion in '" + path + "'. Using safe FOB loop defaults.");
			return;
		}

		if (config.captureDefenseDurationSeconds < 60 || config.captureDefenseDurationSeconds > 86400)
		{
			Warn("Invalid captureDefenseDurationSeconds in '" + path + "'. Using 600.");
			config.captureDefenseDurationSeconds = 600;
		}

		if (config.nextFobDelaySeconds < 0 || config.nextFobDelaySeconds > 3600)
		{
			Warn("Invalid nextFobDelaySeconds in '" + path + "'. Using 120.");
			config.nextFobDelaySeconds = 120;
		}

		if (config.maxActiveEnemyFobs != 1)
		{
			Warn("maxActiveEnemyFobs must be 1 in '" + path + "'. Using 1.");
			config.maxActiveEnemyFobs = 1;
		}

		result.fobLoop = config;
	}

	protected static void LoadCleanup(string relativePath, NGS_ConfigBundle result)
	{
		string path = ResolveConfigPath(relativePath);
		ref NGS_CleanupConfig config = new NGS_CleanupConfig();

		if (!LoadJsonConfig(path, config))
		{
			Warn("Could not load cleanup config '" + path + "'. Using safe defaults.");
			return;
		}

		if (config.configVersion != 1)
		{
			Warn("Unsupported configVersion in '" + path + "'. Using safe cleanup defaults.");
			return;
		}

		if (config.intervalSeconds < 10 || config.intervalSeconds > 3600)
		{
			Warn("Invalid intervalSeconds in '" + path + "'. Using 60.");
			config.intervalSeconds = 60;
		}

		if (config.maxEntitiesPerPass < 1 || config.maxEntitiesPerPass > 128)
		{
			Warn("Invalid maxEntitiesPerPass in '" + path + "'. Using 32.");
			config.maxEntitiesPerPass = 32;
		}

		if (config.minimumEntityAgeSeconds < 30 || config.minimumEntityAgeSeconds > 86400)
		{
			Warn("Invalid minimumEntityAgeSeconds in '" + path + "'. Using 300.");
			config.minimumEntityAgeSeconds = 300;
		}

		result.cleanup = config;
	}

	protected static void LoadAiAndVehicles(string relativePath, NGS_ConfigBundle result)
	{
		string path = ResolveConfigPath(relativePath);
		ref NGS_AiAndVehiclesConfig config = new NGS_AiAndVehiclesConfig();

		if (!LoadJsonConfig(path, config))
		{
			Warn("Could not load AI and vehicles config '" + path + "'. Using safe defaults.");
			return;
		}

		if (config.configVersion != 1)
		{
			Warn("Unsupported configVersion in '" + path + "'. Using safe AI and vehicle defaults.");
			return;
		}

		if (config.maxActiveEnemyAi < 0 || config.maxActiveEnemyAi > 128)
		{
			Warn("Invalid maxActiveEnemyAi in '" + path + "'. Using 48.");
			config.maxActiveEnemyAi = 48;
		}

		if (config.maxActiveEnemyVehicles < 0 || config.maxActiveEnemyVehicles > 32)
		{
			Warn("Invalid maxActiveEnemyVehicles in '" + path + "'. Using 8.");
			config.maxActiveEnemyVehicles = 8;
		}

		if (config.maxActiveEnemyAircraft < 0 || config.maxActiveEnemyAircraft > 8)
		{
			Warn("Invalid maxActiveEnemyAircraft in '" + path + "'. Using 2.");
			config.maxActiveEnemyAircraft = 2;
		}

		if (config.maxActiveFriendlyAircraft < 0 || config.maxActiveFriendlyAircraft > 8)
		{
			Warn("Invalid maxActiveFriendlyAircraft in '" + path + "'. Using 2.");
			config.maxActiveFriendlyAircraft = 2;
		}

		if (config.maxActivePatrolHelicopters < 0 || config.maxActivePatrolHelicopters > 4)
		{
			Warn("Invalid maxActivePatrolHelicopters in '" + path + "'. Using 1.");
			config.maxActivePatrolHelicopters = 1;
		}

		if (config.maxActiveSpecialistsPerFob < 0 || config.maxActiveSpecialistsPerFob > 16)
		{
			Warn("Invalid maxActiveSpecialistsPerFob in '" + path + "'. Using 4.");
			config.maxActiveSpecialistsPerFob = 4;
		}

		if (config.spawnBatchSize < 1 || config.spawnBatchSize > 16)
		{
			Warn("Invalid spawnBatchSize in '" + path + "'. Using 4.");
			config.spawnBatchSize = 4;
		}

		if (config.spawnIntervalSeconds < 1 || config.spawnIntervalSeconds > 300)
		{
			Warn("Invalid spawnIntervalSeconds in '" + path + "'. Using 10.");
			config.spawnIntervalSeconds = 10;
		}

		result.aiAndVehicles = config;
	}

	protected static void LoadModpack(string relativePath, NGS_ConfigBundle result)
	{
		string path = ResolveConfigPath(relativePath);
		ref NGS_ModpackConfig config = new NGS_ModpackConfig();

		if (!LoadJsonConfig(path, config))
		{
			Warn("Could not load modpack '" + path + "'. Using empty vanilla resource lists.");
			return;
		}

		if (config.configVersion != 1)
		{
			Warn("Unsupported configVersion in '" + path + "'. Using empty vanilla resource lists.");
			return;
		}

		if (config.name == "")
		{
			Warn("Modpack is missing name in '" + path + "'. Using 'vanilla'.");
			config.name = "vanilla";
		}

		if (!config.resources)
		{
			Warn("Missing resources in modpack '" + path + "'. Using empty resource lists.");
			config.resources = new NGS_ModpackResources();
		}

		if (!config.resources.friendlyMob)
		{
			Warn("Modpack is missing friendlyMob. Using an empty resource list.");
			config.resources.friendlyMob = new array<string>();
		}
		if (!config.resources.friendlyFob)
		{
			Warn("Modpack is missing friendlyFob. Using an empty resource list.");
			config.resources.friendlyFob = new array<string>();
		}
		if (!config.resources.supplyPoints)
		{
			Warn("Modpack is missing supplyPoints. Using an empty resource list.");
			config.resources.supplyPoints = new array<string>();
		}
		if (!config.resources.enemyFob)
		{
			Warn("Modpack is missing enemyFob. Using an empty resource list.");
			config.resources.enemyFob = new array<string>();
		}
		if (!config.resources.enemyAi)
		{
			Warn("Modpack is missing enemyAi. Using an empty resource list.");
			config.resources.enemyAi = new array<string>();
		}
		if (!config.resources.enemyGroundVehicles)
		{
			Warn("Modpack is missing enemyGroundVehicles. Using an empty resource list.");
			config.resources.enemyGroundVehicles = new array<string>();
		}
		if (!config.resources.enemyPatrolHelicopters)
		{
			Warn("Modpack is missing enemyPatrolHelicopters. Using an empty resource list.");
			config.resources.enemyPatrolHelicopters = new array<string>();
		}
		if (!config.resources.enemyAircraft)
		{
			Warn("Modpack is missing enemyAircraft. Using an empty resource list.");
			config.resources.enemyAircraft = new array<string>();
		}
		if (!config.resources.friendlyAircraft)
		{
			Warn("Modpack is missing friendlyAircraft. Using an empty resource list.");
			config.resources.friendlyAircraft = new array<string>();
		}

		result.modpack = config;
	}

	protected static void ValidatePreset(NGS_PresetConfig preset)
	{
		if (preset.configVersion != 1)
		{
			Warn("Unsupported preset configVersion. Using preset defaults.");
			preset.configVersion = 1;
		}

		if (preset.name == "")
		{
			Warn("Preset is missing name. Using 'default'.");
			preset.name = "default";
		}

		if (!preset.gameplay)
		{
			Warn("Preset is missing gameplay paths. Using default gameplay paths.");
			preset.gameplay = new NGS_GameplayConfigPaths();
		}

		if (preset.gameplay.fobLoop == "")
		{
			Warn("Preset is missing the fobLoop path. Using the default path.");
			preset.gameplay.fobLoop = "Configs/gameplay/fob_loop.json";
		}

		if (preset.gameplay.cleanup == "")
		{
			Warn("Preset is missing the cleanup path. Using the default path.");
			preset.gameplay.cleanup = "Configs/gameplay/cleanup.json";
		}

		if (preset.gameplay.aiAndVehicles == "")
		{
			Warn("Preset is missing the aiAndVehicles path. Using the default path.");
			preset.gameplay.aiAndVehicles = "Configs/gameplay/ai_and_vehicles.json";
		}

		if (!preset.limits)
		{
			Warn("Preset is missing limits. Using safe limit defaults.");
			preset.limits = new NGS_PresetLimits();
		}

		if (preset.modpack == "")
		{
			Warn("Preset is missing the modpack path. Using the vanilla modpack.");
			preset.modpack = "Configs/modpacks/vanilla.json";
		}

		if (preset.limits.maxActiveEnemyFobs != 1)
		{
			Warn("Preset maxActiveEnemyFobs must be 1. Using 1.");
			preset.limits.maxActiveEnemyFobs = 1;
		}

		if (preset.limits.maxPlayers < 1 || preset.limits.maxPlayers > 128)
		{
			Warn("Invalid preset limit maxPlayers. Using 64.");
			preset.limits.maxPlayers = 64;
		}

		if (preset.limits.maxActiveEnemyAi < 0 || preset.limits.maxActiveEnemyAi > 128)
		{
			Warn("Invalid preset maxActiveEnemyAi. Using 48.");
			preset.limits.maxActiveEnemyAi = 48;
		}

		if (preset.limits.maxActiveEnemyVehicles < 0 || preset.limits.maxActiveEnemyVehicles > 32)
		{
			Warn("Invalid preset maxActiveEnemyVehicles. Using 8.");
			preset.limits.maxActiveEnemyVehicles = 8;
		}

		if (preset.limits.maxActiveEnemyAircraft < 0 || preset.limits.maxActiveEnemyAircraft > 8)
		{
			Warn("Invalid preset maxActiveEnemyAircraft. Using 2.");
			preset.limits.maxActiveEnemyAircraft = 2;
		}

		if (preset.limits.maxActiveFriendlyAircraft < 0 || preset.limits.maxActiveFriendlyAircraft > 8)
		{
			Warn("Invalid preset maxActiveFriendlyAircraft. Using 2.");
			preset.limits.maxActiveFriendlyAircraft = 2;
		}

		if (preset.limits.maxActivePatrolHelicopters < 0 || preset.limits.maxActivePatrolHelicopters > 4)
		{
			Warn("Invalid preset maxActivePatrolHelicopters. Using 1.");
			preset.limits.maxActivePatrolHelicopters = 1;
		}
	}

	protected static void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
