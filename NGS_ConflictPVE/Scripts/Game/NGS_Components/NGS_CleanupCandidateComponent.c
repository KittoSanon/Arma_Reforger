[ComponentEditorProps(category: "NGS/Conflict PVE", description: "Registers a safe-to-remove corpse, wreck, or dropped item with the cleanup manager.")]
class NGS_CleanupCandidateComponentClass : ScriptComponentClass
{
}

class NGS_CleanupCandidateComponent : ScriptComponent
{
	[Attribute("1", UIWidgets.ComboBox, "Cleanup category.", "", enums: ParamEnumArray.FromEnum(NGS_CleanupCategory))]
	protected NGS_CleanupCategory m_eCleanupCategory;

	protected IEntity m_Owner;
	protected SCR_DamageManagerComponent m_DamageManager;
	protected bool m_bRegistered;
	protected bool m_bWarnedMissingDamageManager;
	protected bool m_bWarnedRegistrationFailure;

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		m_Owner = owner;

		if (!NGS_GameApiAdapter.IsServer() || !m_Owner)
			return;

		if (m_eCleanupCategory == NGS_CleanupCategory.NGS_CLEANUP_WRECK || m_eCleanupCategory == NGS_CleanupCategory.NGS_CLEANUP_CORPSE)
		{
			m_DamageManager = SCR_DamageManagerComponent.Cast(m_Owner.FindComponent(SCR_DamageManagerComponent));
			if (m_DamageManager)
			{
				m_DamageManager.GetOnDamageStateChanged().Insert(OnDamageStateChanged);
				if (m_DamageManager.GetState() == EDamageState.DESTROYED)
					RegisterForCleanup();
			}
			else if (!m_bWarnedMissingDamageManager)
			{
				Warn("Cleanup candidate has no damage manager; call RegisterForCleanup when it becomes safe to remove.");
				m_bWarnedMissingDamageManager = true;
			}
		}
	}

	override void OnDelete(IEntity owner)
	{
		if (m_DamageManager)
			m_DamageManager.GetOnDamageStateChanged().Remove(OnDamageStateChanged);

		super.OnDelete(owner);
	}

	bool RegisterForCleanup()
	{
		if (!NGS_GameApiAdapter.IsServer() || !m_Owner)
			return false;

		if (m_bRegistered)
			return true;

		NGS_ConflictGameMode gameMode = NGS_ConflictGameMode.Cast(NGS_GameApiAdapter.GetGameMode());
		if (!gameMode)
		{
			Warn("Cannot register cleanup candidate because NGS_ConflictGameMode is unavailable.");
			return false;
		}

		m_bRegistered = gameMode.RegisterCleanupCandidate(m_Owner, m_eCleanupCategory);
		if (!m_bRegistered && !m_bWarnedRegistrationFailure)
		{
			Warn("Cleanup manager refused this candidate; check cleanup settings and category.");
			m_bWarnedRegistrationFailure = true;
		}

		return m_bRegistered;
	}

	protected void OnDamageStateChanged(EDamageState state)
	{
		if (state == EDamageState.DESTROYED)
			RegisterForCleanup();
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
