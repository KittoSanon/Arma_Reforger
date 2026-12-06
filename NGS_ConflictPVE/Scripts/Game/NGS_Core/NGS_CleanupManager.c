enum NGS_CleanupCategory
{
	NGS_CLEANUP_CORPSE,
	NGS_CLEANUP_WRECK,
	NGS_CLEANUP_LOOSE_ITEM,
	NGS_CLEANUP_MISSION_ENTITY
}

class NGS_CleanupCandidate : Managed
{
	IEntity entity;
	NGS_CleanupCategory category;
	int registeredAtUnixTime;
}

class NGS_CleanupManager
{
	protected static const int HARD_MAX_CANDIDATES = 4096;
	protected static const int MAX_CANDIDATES_SCANNED_PER_PASS = 512;

	protected ref array<ref NGS_CleanupCandidate> m_aCandidates = new array<ref NGS_CleanupCandidate>();
	protected bool m_bInitialized;
	protected bool m_bEnabled;
	protected bool m_bCleanupCorpses;
	protected bool m_bCleanupWrecks;
	protected bool m_bCleanupLooseItems;
	protected int m_iIntervalSeconds = 60;
	protected int m_iMaxEntitiesPerPass = 32;
	protected int m_iMinimumEntityAgeSeconds = 300;
	protected int m_iCandidateCursor;
	protected float m_fSecondsUntilNextPass;
	protected bool m_bWarnedCandidateLimit;

	void Initialize(NGS_CleanupConfig config)
	{
		if (!NGS_GameApiAdapter.IsServer())
			return;

		m_aCandidates.Clear();
		m_iCandidateCursor = 0;
		m_bInitialized = true;
		m_bEnabled = false;
		m_bCleanupCorpses = false;
		m_bCleanupWrecks = false;
		m_bCleanupLooseItems = false;
		m_iIntervalSeconds = 60;
		m_iMaxEntitiesPerPass = 32;
		m_iMinimumEntityAgeSeconds = 300;
		m_fSecondsUntilNextPass = m_iIntervalSeconds;

		if (!config)
		{
			Warn("Cleanup config is missing; cleanup is disabled for safety.");
			return;
		}

		if (config.configVersion != 1)
		{
			Warn("Unsupported cleanup config version; cleanup is disabled for safety.");
			return;
		}

		m_bEnabled = config.enabled;
		if (!m_bEnabled)
			return;

		m_bCleanupCorpses = config.cleanupCorpses;
		m_bCleanupWrecks = config.cleanupWrecks;
		m_bCleanupLooseItems = config.cleanupLooseItems;

		if (config.intervalSeconds >= 10 && config.intervalSeconds <= 3600)
			m_iIntervalSeconds = config.intervalSeconds;
		else
			Warn("Invalid cleanup intervalSeconds; using 60.");

		if (config.maxEntitiesPerPass >= 1 && config.maxEntitiesPerPass <= 128)
			m_iMaxEntitiesPerPass = config.maxEntitiesPerPass;
		else
			Warn("Invalid cleanup maxEntitiesPerPass; using 32.");

		if (config.minimumEntityAgeSeconds >= 30 && config.minimumEntityAgeSeconds <= 86400)
			m_iMinimumEntityAgeSeconds = config.minimumEntityAgeSeconds;
		else
			Warn("Invalid cleanup minimumEntityAgeSeconds; using 300.");

		m_fSecondsUntilNextPass = m_iIntervalSeconds;
	}

	bool RegisterCandidate(IEntity entity, NGS_CleanupCategory category)
	{
		if (!NGS_GameApiAdapter.IsServer() || !m_bInitialized)
			return false;

		// Callers must classify the entity as safe to remove before registering it.
		if (!m_bEnabled && category != NGS_CleanupCategory.NGS_CLEANUP_MISSION_ENTITY)
			return false;

		if (!entity || !IsCategoryEnabled(category))
			return false;

		int candidateCount = m_aCandidates.Count();
		for (int i = 0; i < candidateCount; i++)
		{
			NGS_CleanupCandidate existingCandidate = m_aCandidates[i];
			if (existingCandidate && existingCandidate.entity == entity)
				return true;
		}

		if (candidateCount >= HARD_MAX_CANDIDATES)
		{
			if (!m_bWarnedCandidateLimit)
			{
				Warn("Cleanup candidate limit reached; additional entities are not queued.");
				m_bWarnedCandidateLimit = true;
			}

			return false;
		}

		ref NGS_CleanupCandidate candidate = new NGS_CleanupCandidate();
		candidate.entity = entity;
		candidate.category = category;
		candidate.registeredAtUnixTime = System.GetUnixTime();
		m_aCandidates.Insert(candidate);
		return true;
	}

	void Tick(float deltaSeconds)
	{
		if (!NGS_GameApiAdapter.IsServer() || !m_bInitialized || (!m_bEnabled && m_aCandidates.Count() == 0))
			return;

		if (deltaSeconds <= 0)
			return;

		if (!m_bEnabled)
		{
			ProcessBatch();
			return;
		}

		if (deltaSeconds > 5.0)
			deltaSeconds = 5.0;

		m_fSecondsUntilNextPass -= deltaSeconds;
		if (m_fSecondsUntilNextPass > 0)
			return;

		m_fSecondsUntilNextPass = m_iIntervalSeconds;
		ProcessBatch();
	}

	bool IsComplete()
	{
		return m_aCandidates.Count() == 0;
	}

	bool UnregisterCandidate(IEntity entity)
	{
		if (!NGS_GameApiAdapter.IsServer() || !entity)
			return false;

		for (int i = m_aCandidates.Count() - 1; i >= 0; i--)
		{
			NGS_CleanupCandidate candidate = m_aCandidates[i];
			if (!candidate || candidate.entity != entity)
				continue;

			m_aCandidates.Remove(i);
			if (i < m_iCandidateCursor)
				m_iCandidateCursor--;

			if (m_iCandidateCursor >= m_aCandidates.Count())
				m_iCandidateCursor = 0;

			return true;
		}

		return false;
	}

	bool DeleteCapturedFob(IEntity entity)
	{
		if (!NGS_GameApiAdapter.IsServer() || !entity)
			return false;

		RplComponent.DeleteRplEntity(entity, false);
		return true;
	}

	int GetPendingCandidateCount()
	{
		return m_aCandidates.Count();
	}

	protected void ProcessBatch()
	{
		int candidateCount = m_aCandidates.Count();
		if (candidateCount <= 0)
			return;

		int scanLimit = m_iMaxEntitiesPerPass * 4;
		if (scanLimit > MAX_CANDIDATES_SCANNED_PER_PASS)
			scanLimit = MAX_CANDIDATES_SCANNED_PER_PASS;

		int scannedCount = 0;
		int deletedCount = 0;
		int now = System.GetUnixTime();

		while (scannedCount < scanLimit && deletedCount < m_iMaxEntitiesPerPass && m_aCandidates.Count() > 0)
		{
			candidateCount = m_aCandidates.Count();
			if (m_iCandidateCursor >= candidateCount)
				m_iCandidateCursor = 0;

			NGS_CleanupCandidate candidate = m_aCandidates[m_iCandidateCursor];
			scannedCount++;

			if (!candidate || !candidate.entity || !IsCategoryEnabled(candidate.category))
			{
				m_aCandidates.Remove(m_iCandidateCursor);
				continue;
			}

			if (candidate.category != NGS_CleanupCategory.NGS_CLEANUP_MISSION_ENTITY && now - candidate.registeredAtUnixTime < m_iMinimumEntityAgeSeconds)
			{
				m_iCandidateCursor++;
				continue;
			}

			IEntity entity = candidate.entity;
			m_aCandidates.Remove(m_iCandidateCursor);
			RplComponent.DeleteRplEntity(entity, false);
			deletedCount++;
		}
	}

	protected bool IsCategoryEnabled(NGS_CleanupCategory category)
	{
		switch (category)
		{
			case NGS_CleanupCategory.NGS_CLEANUP_CORPSE:
				return m_bCleanupCorpses;
			case NGS_CleanupCategory.NGS_CLEANUP_WRECK:
				return m_bCleanupWrecks;
			case NGS_CleanupCategory.NGS_CLEANUP_LOOSE_ITEM:
				return m_bCleanupLooseItems;
			case NGS_CleanupCategory.NGS_CLEANUP_MISSION_ENTITY:
				return true;
		}

		return false;
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
