[ComponentEditorProps(category: "NGS/Conflict PVE", description: "Registers a mapper-placed enemy FOB spawn slot.")]
class NGS_FOBSpawnPointComponentClass : ScriptComponentClass
{
}

class NGS_FOBSpawnPointComponent : ScriptComponent
{
	protected int m_iSpawnSlotId = -1;
	protected bool m_bRegistered;

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!NGS_GameApiAdapter.IsServer())
			return;

		if (!owner)
		{
			Warn("FOB spawn point has no owning entity and cannot be registered.");
			return;
		}

		m_iSpawnSlotId = owner.GetID();
		NGS_ConflictGameMode gameMode = NGS_ConflictGameMode.Cast(NGS_GameApiAdapter.GetGameMode());
		if (!gameMode)
		{
			Warn("FOB spawn point could not find NGS_ConflictGameMode; it remains unregistered.");
			return;
		}

		m_bRegistered = gameMode.RegisterFobSpawnSlot(m_iSpawnSlotId);
	}

	override void OnDelete(IEntity owner)
	{
		if (m_bRegistered && NGS_GameApiAdapter.IsServer())
		{
			NGS_ConflictGameMode gameMode = NGS_ConflictGameMode.Cast(NGS_GameApiAdapter.GetGameMode());
			if (gameMode)
				gameMode.UnregisterFobSpawnSlot(m_iSpawnSlotId);
		}

		super.OnDelete(owner);
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
