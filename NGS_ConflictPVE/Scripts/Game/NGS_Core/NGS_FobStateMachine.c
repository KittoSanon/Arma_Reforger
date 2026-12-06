enum NGS_FobLoopState
{
	NGS_FOB_LOOP_UNINITIALIZED,
	NGS_FOB_LOOP_WAITING_FOR_SLOTS,
	NGS_FOB_LOOP_ACTIVE,
	NGS_FOB_LOOP_COUNTERATTACK,
	NGS_FOB_LOOP_CLEANUP,
	NGS_FOB_LOOP_COOLDOWN
}

class NGS_FobStateMachine
{
	protected static const int HARD_MAX_SPAWN_SLOTS = 128;
	protected static const float MAX_TICK_SECONDS = 5.0;

	protected ref array<EntityID> m_aSpawnSlotIds = new array<EntityID>();
	protected NGS_FobLoopState m_eState = NGS_FobLoopState.NGS_FOB_LOOP_UNINITIALIZED;
	protected EntityID m_iCurrentSpawnSlotId;
	protected EntityID m_iLastSpawnSlotId;
	protected bool m_bHasCurrentSpawnSlot;
	protected bool m_bHasLastSpawnSlot;
	protected int m_iCounterattackDurationSeconds = 600;
	protected int m_iNextFobDelaySeconds = 120;
	protected float m_fStateTimeRemainingSeconds;
	protected bool m_bInitialized;
	protected bool m_bWarnedInvalidTransition;
	protected bool m_bWarnedSlotLimit;

	void Initialize(NGS_FobLoopConfig config)
	{
		if (!NGS_GameApiAdapter.IsServer())
			return;

		m_iCounterattackDurationSeconds = 600;
		m_iNextFobDelaySeconds = 120;

		if (!config)
		{
			Warn("FOB loop config is missing; using safe timing defaults.");
		}
		else
		{
			if (config.configVersion != 1)
			{
				Warn("Unsupported FOB loop config version; using safe timing defaults.");
			}
			else
			{
				if (config.captureDefenseDurationSeconds >= 60 && config.captureDefenseDurationSeconds <= 86400)
					m_iCounterattackDurationSeconds = config.captureDefenseDurationSeconds;
				else
					Warn("Invalid captureDefenseDurationSeconds; using 600 seconds.");

				if (config.nextFobDelaySeconds >= 0 && config.nextFobDelaySeconds <= 3600)
					m_iNextFobDelaySeconds = config.nextFobDelaySeconds;
				else
					Warn("Invalid nextFobDelaySeconds; using 120 seconds.");
			}

			if (config.maxActiveEnemyFobs != 1)
				Warn("FOB loop requires maxActiveEnemyFobs to be 1; enforcing a single active FOB.");

			if (!config.requireMapperPlacedSpawnSlots)
				Warn("Only mapper-registered FOB spawn slots are supported; waiting for those slots.");
		}

		m_bInitialized = true;
		m_iCurrentSpawnSlotId = null;
		m_iLastSpawnSlotId = null;
		m_bHasCurrentSpawnSlot = false;
		m_bHasLastSpawnSlot = false;
		m_fStateTimeRemainingSeconds = 0;
		m_eState = NGS_FobLoopState.NGS_FOB_LOOP_WAITING_FOR_SLOTS;

		if (m_aSpawnSlotIds.Count() > 0)
			ActivateNextFob();
	}

	bool RegisterSpawnSlot(EntityID slotId)
	{
		if (!NGS_GameApiAdapter.IsServer())
			return false;

		if (!slotId)
		{
			Warn("Cannot register a spawn slot without a valid entity ID.");
			return false;
		}

		foreach (EntityID registeredSlotId : m_aSpawnSlotIds)
		{
			if (registeredSlotId == slotId)
				return true;
		}

		if (m_aSpawnSlotIds.Count() >= HARD_MAX_SPAWN_SLOTS)
		{
			if (!m_bWarnedSlotLimit)
			{
				Warn("Spawn slot limit reached; additional mapper slots are ignored.");
				m_bWarnedSlotLimit = true;
			}

			return false;
		}

		m_aSpawnSlotIds.Insert(slotId);

		if (m_bInitialized && m_eState == NGS_FobLoopState.NGS_FOB_LOOP_WAITING_FOR_SLOTS)
			ActivateNextFob();

		return true;
	}

	bool UnregisterSpawnSlot(EntityID slotId)
	{
		if (!NGS_GameApiAdapter.IsServer())
			return false;

		int slotIndex = -1;
		int slotCount = m_aSpawnSlotIds.Count();
		for (int i = 0; i < slotCount; i++)
		{
			if (m_aSpawnSlotIds[i] != slotId)
				continue;

			slotIndex = i;
			break;
		}

		if (slotIndex < 0)
			return false;

		m_aSpawnSlotIds.Remove(slotIndex);

		if (m_bInitialized && m_eState == NGS_FobLoopState.NGS_FOB_LOOP_WAITING_FOR_SLOTS && m_aSpawnSlotIds.Count() > 0)
			ActivateNextFob();

		return true;
	}

	bool NotifyActiveFobCaptured()
	{
		if (!NGS_GameApiAdapter.IsServer())
			return false;

		if (m_eState != NGS_FobLoopState.NGS_FOB_LOOP_ACTIVE || !m_bHasCurrentSpawnSlot)
		{
			WarnInvalidTransition("Capture notification ignored because no FOB is active.");
			return false;
		}

		m_eState = NGS_FobLoopState.NGS_FOB_LOOP_COUNTERATTACK;
		m_fStateTimeRemainingSeconds = m_iCounterattackDurationSeconds;
		return true;
	}

	bool NotifyActiveFobDestroyed()
	{
		if (!NGS_GameApiAdapter.IsServer())
			return false;

		if (m_eState != NGS_FobLoopState.NGS_FOB_LOOP_ACTIVE || !m_bHasCurrentSpawnSlot)
		{
			WarnInvalidTransition("Destruction notification ignored because no FOB is active.");
			return false;
		}

		m_eState = NGS_FobLoopState.NGS_FOB_LOOP_CLEANUP;
		m_fStateTimeRemainingSeconds = 0;
		return true;
	}

	void Tick(float deltaSeconds)
	{
		if (!NGS_GameApiAdapter.IsServer() || !m_bInitialized)
			return;

		if (m_eState != NGS_FobLoopState.NGS_FOB_LOOP_COUNTERATTACK && m_eState != NGS_FobLoopState.NGS_FOB_LOOP_COOLDOWN)
			return;

		if (deltaSeconds <= 0)
			return;

		if (deltaSeconds > MAX_TICK_SECONDS)
			deltaSeconds = MAX_TICK_SECONDS;

		m_fStateTimeRemainingSeconds -= deltaSeconds;
		if (m_fStateTimeRemainingSeconds > 0)
			return;

		m_fStateTimeRemainingSeconds = 0;
		if (m_eState == NGS_FobLoopState.NGS_FOB_LOOP_COUNTERATTACK)
		{
			m_eState = NGS_FobLoopState.NGS_FOB_LOOP_CLEANUP;
			return;
		}

		ActivateNextFob();
	}

	bool NotifyCleanupComplete()
	{
		if (!NGS_GameApiAdapter.IsServer())
			return false;

		if (m_eState != NGS_FobLoopState.NGS_FOB_LOOP_CLEANUP)
		{
			WarnInvalidTransition("Cleanup completion ignored because cleanup is not pending.");
			return false;
		}

		m_eState = NGS_FobLoopState.NGS_FOB_LOOP_COOLDOWN;
		m_fStateTimeRemainingSeconds = m_iNextFobDelaySeconds;

		if (m_fStateTimeRemainingSeconds <= 0)
			ActivateNextFob();

		return true;
	}

	NGS_FobLoopState GetState()
	{
		return m_eState;
	}

	EntityID GetCurrentSpawnSlotId()
	{
		return m_iCurrentSpawnSlotId;
	}

	bool HasCurrentSpawnSlot()
	{
		return m_bHasCurrentSpawnSlot;
	}

	float GetStateTimeRemainingSeconds()
	{
		return m_fStateTimeRemainingSeconds;
	}

	protected void ActivateNextFob()
	{
		if (!m_bInitialized || !NGS_GameApiAdapter.IsServer())
			return;

		int slotCount = m_aSpawnSlotIds.Count();
		if (slotCount <= 0)
		{
			m_iCurrentSpawnSlotId = null;
			m_bHasCurrentSpawnSlot = false;
			m_fStateTimeRemainingSeconds = 0;
			m_eState = NGS_FobLoopState.NGS_FOB_LOOP_WAITING_FOR_SLOTS;
			return;
		}

		int selectedIndex = Math.RandomInt(0, slotCount);
		if (slotCount > 1 && m_bHasLastSpawnSlot && m_aSpawnSlotIds[selectedIndex] == m_iLastSpawnSlotId)
		{
			int alternativeIndex = Math.RandomInt(0, slotCount - 1);
			if (alternativeIndex >= selectedIndex)
				alternativeIndex++;

			selectedIndex = alternativeIndex;
		}

		m_iCurrentSpawnSlotId = m_aSpawnSlotIds[selectedIndex];
		m_iLastSpawnSlotId = m_iCurrentSpawnSlotId;
		m_bHasCurrentSpawnSlot = true;
		m_bHasLastSpawnSlot = true;
		m_fStateTimeRemainingSeconds = 0;
		m_eState = NGS_FobLoopState.NGS_FOB_LOOP_ACTIVE;
	}

	protected void WarnInvalidTransition(string message)
	{
		if (m_bWarnedInvalidTransition)
			return;

		Warn(message);
		m_bWarnedInvalidTransition = true;
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
