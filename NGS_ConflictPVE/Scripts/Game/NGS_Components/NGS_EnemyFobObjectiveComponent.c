[ComponentEditorProps(category: "NGS/Conflict PVE", description: "Notifies the GameMode when the enemy FOB is destroyed or changes faction.")]
class NGS_EnemyFobObjectiveComponentClass : ScriptComponentClass
{
}

class NGS_EnemyFobObjectiveComponent : ScriptComponent
{
	protected static const int FACTION_POLL_INTERVAL_MS = 1000;

	protected IEntity m_Owner;
	protected SCR_DamageManagerComponent m_DamageManager;
	protected FactionAffiliationComponent m_FactionAffiliation;
	protected Faction m_InitialFaction;
	protected bool m_bCompletionNotified;
	protected bool m_bWarnedMissingCaptureSignal;
	protected bool m_bWarnedMissingCallQueue;
	protected bool m_bFactionPollScheduled;

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		m_Owner = owner;

		if (!NGS_GameApiAdapter.IsServer())
			return;

		if (!m_Owner)
		{
			Warn("Enemy FOB objective has no owning entity.");
			return;
		}

		m_DamageManager = SCR_DamageManagerComponent.Cast(m_Owner.FindComponent(SCR_DamageManagerComponent));
		if (m_DamageManager)
			m_DamageManager.GetOnDamageStateChanged().Insert(OnDamageStateChanged);

		m_FactionAffiliation = FactionAffiliationComponent.Cast(m_Owner.FindComponent(FactionAffiliationComponent));
		if (m_FactionAffiliation)
		{
			m_InitialFaction = m_FactionAffiliation.GetAffiliatedFaction();
			if (!m_InitialFaction)
				m_InitialFaction = m_FactionAffiliation.GetDefaultAffiliatedFaction();

			ScheduleFactionPoll();
		}

		if (!m_DamageManager && !m_FactionAffiliation && !m_bWarnedMissingCaptureSignal)
		{
			Warn("Enemy FOB objective has no damage or faction component; automatic completion is unavailable.");
			m_bWarnedMissingCaptureSignal = true;
		}
	}

	override void OnDelete(IEntity owner)
	{
		if (m_DamageManager)
			m_DamageManager.GetOnDamageStateChanged().Remove(OnDamageStateChanged);

		if (m_bFactionPollScheduled)
		{
			ArmaReforgerScripted game = NGS_GameApiAdapter.GetGameInstance();
			if (game)
			{
				ScriptCallQueue callQueue = game.GetCallqueue();
				if (callQueue)
					callQueue.Remove(PollFaction);
			}

			m_bFactionPollScheduled = false;
		}

		super.OnDelete(owner);
	}

	protected void OnDamageStateChanged(EDamageState state)
	{
		if (state == EDamageState.DESTROYED)
			NotifyCompletion(true);
	}

	protected void ScheduleFactionPoll()
	{
		if (!NGS_GameApiAdapter.IsServer() || !m_Owner || !m_FactionAffiliation || m_bCompletionNotified || m_bFactionPollScheduled)
			return;

		ArmaReforgerScripted game = NGS_GameApiAdapter.GetGameInstance();
		if (!game)
			return;

		ScriptCallQueue callQueue = game.GetCallqueue();
		if (!callQueue)
		{
			if (!m_bWarnedMissingCallQueue)
			{
				Warn("Could not monitor FOB capture because the game call queue is unavailable.");
				m_bWarnedMissingCallQueue = true;
			}

			return;
		}

		callQueue.CallLater(PollFaction, FACTION_POLL_INTERVAL_MS, false);
		m_bFactionPollScheduled = true;
	}

	protected void PollFaction()
	{
		m_bFactionPollScheduled = false;
		if (!NGS_GameApiAdapter.IsServer() || !m_Owner || !m_FactionAffiliation || m_bCompletionNotified)
			return;

		Faction currentFaction = m_FactionAffiliation.GetAffiliatedFaction();
		if (!currentFaction)
			currentFaction = m_FactionAffiliation.GetDefaultAffiliatedFaction();

		if (currentFaction)
		{
			if (!m_InitialFaction)
				m_InitialFaction = currentFaction;
			else if (currentFaction != m_InitialFaction)
			{
				NotifyCompletion(false);
				return;
			}
		}

		ScheduleFactionPoll();
	}

	protected void NotifyCompletion(bool destroyed)
	{
		if (m_bCompletionNotified || !NGS_GameApiAdapter.IsServer() || !m_Owner)
			return;

		NGS_ConflictGameMode gameMode = NGS_ConflictGameMode.Cast(NGS_GameApiAdapter.GetGameMode());
		if (!gameMode)
		{
			Warn("Could not notify GameMode that the enemy FOB objective is complete.");
			return;
		}

		bool notified;
		if (destroyed)
			notified = gameMode.NotifyEnemyFobDestroyed(m_Owner);
		else
			notified = gameMode.NotifyEnemyFobCaptured(m_Owner);

		if (notified)
			m_bCompletionNotified = true;
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
