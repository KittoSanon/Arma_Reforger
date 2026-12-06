enum NGS_FriendlyBaseType
{
	NGS_BASE_MOB,
	NGS_BASE_FOB
}

[ComponentEditorProps(category: "NGS/Conflict PVE", description: "Registers a static friendly MOB or FOB for GameMode systems.")]
class NGS_FriendlyBaseComponentClass : ScriptComponentClass
{
}

class NGS_FriendlyBaseComponent : ScriptComponent
{
	[Attribute("0", UIWidgets.ComboBox, "Friendly base role.", "", enums: ParamEnumArray.FromEnum(NGS_FriendlyBaseType))]
	protected NGS_FriendlyBaseType m_eBaseType;

	[Attribute("0", UIWidgets.CheckBox, "Mark this MOB as having a fixed-wing airfield.")]
	protected bool m_bHasAirfield;

	[Attribute("0", UIWidgets.CheckBox, "Mark this FOB as having a helicopter pad.")]
	protected bool m_bHasHelipad;

	[Attribute("0", UIWidgets.CheckBox, "Mark this base as having a supply depot.")]
	protected bool m_bHasSupplyDepot;

	[Attribute("0", UIWidgets.CheckBox, "Mark this FOB as having a field hospital.")]
	protected bool m_bHasFieldHospital;

	protected IEntity m_Owner;
	protected bool m_bRegistered;

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		m_Owner = owner;

		if (!NGS_GameApiAdapter.IsServer())
			return;

		if (!m_Owner)
		{
			Warn("Friendly base component has no owning entity.");
			return;
		}

		NGS_ConflictGameMode gameMode = NGS_ConflictGameMode.Cast(NGS_GameApiAdapter.GetGameMode());
		if (!gameMode)
		{
			Warn("Friendly base could not find NGS_ConflictGameMode; it remains unregistered.");
			return;
		}

		m_bRegistered = gameMode.RegisterFriendlyBase(m_Owner, m_eBaseType);
		ValidateFacilityFlags();
	}

	override void OnDelete(IEntity owner)
	{
		if (m_bRegistered && NGS_GameApiAdapter.IsServer())
		{
			NGS_ConflictGameMode gameMode = NGS_ConflictGameMode.Cast(NGS_GameApiAdapter.GetGameMode());
			if (gameMode)
				gameMode.UnregisterFriendlyBase(m_Owner, m_eBaseType);
		}

		super.OnDelete(owner);
	}

	NGS_FriendlyBaseType GetBaseType()
	{
		return m_eBaseType;
	}

	bool HasAirfield()
	{
		return m_bHasAirfield;
	}

	bool HasHelipad()
	{
		return m_bHasHelipad;
	}

	bool HasSupplyDepot()
	{
		return m_bHasSupplyDepot;
	}

	bool HasFieldHospital()
	{
		return m_bHasFieldHospital;
	}

	protected void ValidateFacilityFlags()
	{
		if (m_eBaseType == NGS_FriendlyBaseType.NGS_BASE_FOB && (!m_bHasHelipad || !m_bHasSupplyDepot || !m_bHasFieldHospital))
			Warn("Friendly FOB is missing one or more configured helipad, supply depot, or field hospital facilities.");

		if (m_eBaseType == NGS_FriendlyBaseType.NGS_BASE_MOB && !m_bHasAirfield)
			Warn("Friendly MOB is not marked as having a fixed-wing airfield.");
	}

	protected void Warn(string message)
	{
		Print("[NGS][WARN] " + message);
	}
}
