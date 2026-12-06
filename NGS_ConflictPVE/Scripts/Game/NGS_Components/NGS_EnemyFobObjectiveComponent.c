[ComponentEditorProps(category: "NGS/Conflict PVE", description: "Notifies the GameMode when the enemy FOB is destroyed or changes faction.")]
class NGS_EnemyFobObjectiveComponentClass : ScriptComponentClass
{
}

class NGS_EnemyFobObjectiveComponent : ScriptComponent
{
	protected IEntity m_Owner;
	protected SCR_DamageManagerComponent m_DamageManager;
	protected FactionAffiliationComponent m_FactionAffiliation;
	protected Faction m_InitialFaction;
	protected bool m_bCompletionNotified;
	protected bool m_bWarnedMissingCaptureSignal;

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

			m_FactionAffiliation.GetOnFactionChanged().Insert(OnFactionChanged);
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

		if (m_FactionAffiliation)
			m_FactionAffiliation.GetOnFactionChanged().Remove(OnFactionChanged);

		super.OnDelete(owner);
	}

	protected void OnDamageStateChanged(EDamageState state)
	{
		if (state == EDamageState.DESTROYED)
			NotifyCompletion(true);
	}

	protected void OnFactionChanged(FactionAffiliationComponent owner, Faction previousFaction, Faction newFaction)
	{
		if (!newFaction)
			return;

		if (!m_InitialFaction)
		{
			m_InitialFaction = newFaction;
			return;
		}

		if (newFaction != m_InitialFaction)
			NotifyCompletion(false);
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
