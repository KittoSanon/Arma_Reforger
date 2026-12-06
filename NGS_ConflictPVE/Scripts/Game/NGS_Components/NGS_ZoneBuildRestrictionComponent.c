[ComponentEditorProps(category: "NGS/Conflict PVE", description: "Restricts building inside a mapper-placed MOB or FOB zone.")]
class NGS_ZoneBuildRestrictionComponentClass : ScriptComponentClass
{
}

class NGS_ZoneBuildRestrictionComponent : ScriptComponent
{
	protected static ref array<NGS_ZoneBuildRestrictionComponent> s_aRegisteredZones = new array<NGS_ZoneBuildRestrictionComponent>();

	[Attribute("150", UIWidgets.EditBox, "Restricted radius in meters around this entity.", "1 2000 1")]
	protected float m_fRestrictedRadius;

	protected IEntity m_ZoneEntity;
	protected bool m_bWarnedInvalidZone;

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		m_ZoneEntity = owner;

		if (!m_ZoneEntity)
		{
			Warn("Zone restriction has no owning entity; build checks will deny placement.");
			m_bWarnedInvalidZone = true;
			return;
		}

		if (!s_aRegisteredZones.Contains(this))
			s_aRegisteredZones.Insert(this);
	}

	override void OnDelete(IEntity owner)
	{
		int zoneCount = s_aRegisteredZones.Count();
		for (int i = 0; i < zoneCount; i++)
		{
			if (s_aRegisteredZones[i] != this)
				continue;

			s_aRegisteredZones.Remove(i);
			break;
		}

		m_ZoneEntity = null;
		super.OnDelete(owner);
	}

	bool IsBuildAllowedAt(int playerId, vector buildPosition)
	{
		if (!NGS_GameApiAdapter.IsServer())
			return false;

		if (!m_ZoneEntity || playerId < 0 || m_fRestrictedRadius <= 0)
		{
			if (!m_bWarnedInvalidZone)
			{
				Warn("Zone restriction has invalid owner, player ID, or radius; build is denied.");
				m_bWarnedInvalidZone = true;
			}

			return false;
		}

		if (NGS_GameApiAdapter.IsPlayerAdmin(playerId))
			return true;

		return vector.Distance(m_ZoneEntity.GetOrigin(), buildPosition) > m_fRestrictedRadius;
	}

	static bool IsBuildAllowedByZones(int playerId, vector buildPosition)
	{
		if (!NGS_GameApiAdapter.IsServer() || playerId < 0)
			return false;

		if (NGS_GameApiAdapter.IsPlayerAdmin(playerId))
			return true;

		foreach (NGS_ZoneBuildRestrictionComponent zone : s_aRegisteredZones)
		{
			if (zone && !zone.IsBuildAllowedAt(playerId, buildPosition))
				return false;
		}

		return true;
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
