// NGS Conflict PVE - data classes. Everything a world builder can tune lives here.
// All prefabs are ResourceName pickers, so vanilla and modded content both work.

[BaseContainerProps()]
class NGS_GroupEntry
{
	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et", desc: "AI group prefab")]
	ResourceName m_sPrefab;

	[Attribute("0 0 0", UIWidgets.EditBox, "Offset from the FOB site (x right, y up, z forward)")]
	vector m_vOffset;

	[Attribute("0", UIWidgets.EditBox, "0 = stay near offset, >0 = patrol ring radius in metres")]
	float m_fPatrolRadius;
}

[BaseContainerProps()]
class NGS_VehicleEntry
{
	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et", desc: "Vehicle or AI helicopter prefab")]
	ResourceName m_sPrefab;

	[Attribute("0 0 0", UIWidgets.EditBox, "Offset from the FOB site")]
	vector m_vOffset;

	[Attribute("0", UIWidgets.EditBox, "0 = guard (parked), >0 = patrol ring radius in metres")]
	float m_fPatrolRadius;

	[Attribute("1", UIWidgets.CheckBox, "Spawn the default driver and gunner")]
	bool m_bSpawnCrew;

	[Attribute("0", UIWidgets.CheckBox, "Air unit: spawn and patrol at altitude (needs an AI pilot mod)")]
	bool m_bAir;

	[Attribute("150", UIWidgets.EditBox, "Height above ground for air units")]
	float m_fAltitude;
}

[BaseContainerProps()]
class NGS_FOBLayout
{
	[Attribute("FOB", UIWidgets.EditBox, "Name shown to players")]
	string m_sName;

	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et", desc: "Composition prefab: bunkers, walls, tents")]
	ResourceName m_sComposition;

	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et", desc: "Optional target. Destroying it completes the mission")]
	ResourceName m_sObjective;

	[Attribute("0 0 0", UIWidgets.EditBox)]
	vector m_vObjectiveOffset;

	[Attribute()]
	ref array<ref NGS_GroupEntry> m_aGroups;

	[Attribute()]
	ref array<ref NGS_VehicleEntry> m_aVehicles;
}

[BaseContainerProps(configRoot: true)]
class NGS_ConflictConfig
{
	[Attribute()]
	ref array<ref NGS_FOBLayout> m_aLayouts;

	[Attribute(desc: "Group prefabs used for counter-attacks")]
	ref array<ref NGS_GroupEntry> m_aAttackGroups;

	[Attribute("US", UIWidgets.EditBox, "Player faction key")]
	string m_sFriendlyFaction;

	[Attribute("USSR", UIWidgets.EditBox, "Enemy faction key")]
	string m_sEnemyFaction;

	// Waypoint prefabs: pick them in Workbench (Prefabs/AI/Waypoints)
	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et")]
	ResourceName m_sMoveWaypoint;

	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et")]
	ResourceName m_sDefendWaypoint;

	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et")]
	ResourceName m_sAttackWaypoint;

	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et")]
	ResourceName m_sCycleWaypoint;

	[Attribute(uiwidget: UIWidgets.ResourceNamePicker, params: "et", desc: "Empty group (Group_Base) for vehicle crews")]
	ResourceName m_sEmptyGroup;

	[Attribute("60", UIWidgets.EditBox, "Seconds between missions")]
	int m_iCooldown;

	[Attribute("600", UIWidgets.EditBox, "Do not spawn a FOB if a player is closer than this")]
	float m_fMinPlayerDistance;

	[Attribute("150", UIWidgets.EditBox, "Capture and defence radius")]
	float m_fZoneRadius;

	[Attribute("600", UIWidgets.EditBox, "Seconds players must hold after capture")]
	int m_iDefendSeconds;

	[Attribute("120", UIWidgets.EditBox, "Seconds between attack waves")]
	int m_iWaveInterval;

	[Attribute("2", UIWidgets.EditBox, "Attack groups per wave")]
	int m_iGroupsPerWave;

	[Attribute("6", UIWidgets.EditBox, "Max attack groups alive at once")]
	int m_iMaxAttackGroups;

	[Attribute("400", UIWidgets.EditBox, "Attack spawn distance from the FOB")]
	float m_fAttackDistance;

	[Attribute("60", UIWidgets.EditBox, "Seconds enemies must hold the zone alone to retake it")]
	int m_iRetakeSeconds;

	[Attribute("60", UIWidgets.EditBox, "Minimum seconds before cleanup")]
	int m_iCleanupDelay;

	[Attribute("600", UIWidgets.EditBox, "Force cleanup after this many seconds")]
	int m_iCleanupTimeout;

	[Attribute("300", UIWidgets.EditBox, "Cleanup waits until players are this far away")]
	float m_fCleanupDistance;
}
