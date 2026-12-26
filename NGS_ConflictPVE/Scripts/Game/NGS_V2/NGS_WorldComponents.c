// Components the world builder places on entities in the map.

//---------------------------------------------------------------- FOB candidate spot
[ComponentEditorProps(category: "NGS", description: "Possible enemy FOB position. Rotate the entity to rotate the FOB")]
class NGS_FOBSiteComponentClass : ScriptComponentClass
{
}

class NGS_FOBSiteComponent : ScriptComponent
{
	protected static ref array<NGS_FOBSiteComponent> s_aSites = {};

	static array<NGS_FOBSiteComponent> GetAll()
	{
		return s_aSites;
	}

	vector GetPosition()
	{
		return GetOwner().GetOrigin();
	}

	override void OnPostInit(IEntity owner)
	{
		if (GetGame().InPlayMode())
			s_aSites.Insert(this);
	}

	override void OnDelete(IEntity owner)
	{
		s_aSites.RemoveItem(this);
		super.OnDelete(owner);
	}
}

//---------------------------------------------------------------- No-build zone (MOB / FOB)
[ComponentEditorProps(category: "NGS", description: "Only admins may open building mode inside this radius")]
class NGS_ProtectedZoneComponentClass : ScriptComponentClass
{
}

class NGS_ProtectedZoneComponent : ScriptComponent
{
	protected static ref array<NGS_ProtectedZoneComponent> s_aZones = {};

	[Attribute("200", UIWidgets.EditBox, "Radius in metres")]
	protected float m_fRadius;

	static bool IsBuildBlocked(IEntity user)
	{
		if (!user)
			return false;

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user);
		if (SCR_Global.IsAdmin(playerId))
			return false;

		foreach (NGS_ProtectedZoneComponent zone : s_aZones)
		{
			if (vector.DistanceXZ(user.GetOrigin(), zone.GetOwner().GetOrigin()) <= zone.m_fRadius)
				return true;
		}
		return false;
	}

	override void OnPostInit(IEntity owner)
	{
		if (GetGame().InPlayMode())
			s_aZones.Insert(this);
	}

	override void OnDelete(IEntity owner)
	{
		s_aZones.RemoveItem(this);
		super.OnDelete(owner);
	}
}

//---------------------------------------------------------------- Supply point
[ComponentEditorProps(category: "NGS", description: "Refills the supplies of this entity over time")]
class NGS_SupplyPointComponentClass : ScriptComponentClass
{
}

class NGS_SupplyPointComponent : ScriptComponent
{
	[Attribute("100", UIWidgets.EditBox, "Supplies added each interval")]
	protected float m_fAmount;

	[Attribute("60", UIWidgets.EditBox, "Interval in seconds")]
	protected int m_iInterval;

	override void OnPostInit(IEntity owner)
	{
		SetEventMask(owner, EntityEvent.INIT);
	}

	override void EOnInit(IEntity owner)
	{
		if (GetGame().InPlayMode() && Replication.IsServer())
			GetGame().GetCallqueue().CallLater(Refill, Math.Max(m_iInterval, 5) * 1000, true);
	}

	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Refill);

		super.OnDelete(owner);
	}

	protected void Refill()
	{
		SCR_ResourceComponent resources = SCR_ResourceComponent.FindResourceComponent(GetOwner());
		if (!resources)
			return;

		SCR_ResourceContainer container = resources.GetContainer(EResourceType.SUPPLIES);
		if (container)
			container.SetResourceValue(container.GetResourceValue() + m_fAmount);
	}
}

//---------------------------------------------------------------- Vehicle / aircraft pad
[ComponentEditorProps(category: "NGS", description: "Respawns a vehicle, helicopter or modded jet on this pad")]
class NGS_VehiclePadComponentClass : ScriptComponentClass
{
}

class NGS_VehiclePadComponent : ScriptComponent
{
	protected static const int CHECK_S = 10;

	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et")]
	protected ResourceName m_sVehicle;

	[Attribute("300", UIWidgets.EditBox, "Seconds after the vehicle is lost or has left")]
	protected int m_iRespawnSeconds;

	[Attribute("2", UIWidgets.EditBox, "Max intact vehicles from this pad at once")]
	protected int m_iMaxAlive;

	protected ref array<IEntity> m_aSpawned = {};
	protected IEntity m_Current;
	protected int m_iWaited;

	override void OnPostInit(IEntity owner)
	{
		SetEventMask(owner, EntityEvent.INIT);
	}

	override void EOnInit(IEntity owner)
	{
		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;

		m_iWaited = m_iRespawnSeconds;
		GetGame().GetCallqueue().CallLater(Check, CHECK_S * 1000, true);
	}

	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Check);

		super.OnDelete(owner);
	}

	protected void Check()
	{
		vector pad = GetOwner().GetOrigin();

		for (int i = m_aSpawned.Count() - 1; i >= 0; i--)
		{
			if (!m_aSpawned[i] || NGS_Util.IsDestroyed(m_aSpawned[i]))
				m_aSpawned.Remove(i);
		}

		bool onPad = m_Current && !NGS_Util.IsDestroyed(m_Current) && vector.Distance(m_Current.GetOrigin(), pad) < 30;
		if (onPad || m_aSpawned.Count() >= m_iMaxAlive)
		{
			m_iWaited = 0;
			return;
		}

		m_iWaited += CHECK_S;
		if (m_iWaited < m_iRespawnSeconds)
			return;

		// Wait while something is parked on the pad
		foreach (IEntity ent : NGS_Util.Query(pad, 8))
		{
			if (Vehicle.Cast(ent))
				return;
		}

		m_Current = NGS_Util.Spawn(m_sVehicle, pad + "0 0.5 0", GetOwner().GetYawPitchRoll()[0]);
		if (m_Current)
			m_aSpawned.Insert(m_Current);

		m_iWaited = 0;
	}
}
