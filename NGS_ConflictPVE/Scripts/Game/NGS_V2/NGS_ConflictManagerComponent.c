// The mission loop. Put this component on the GameMode entity (server runs the logic).
enum NGS_EState
{
	IDLE,
	ASSAULT,
	DEFEND,
	CLEANUP
}

[ComponentEditorProps(category: "NGS", description: "NGS Conflict PVE mission manager")]
class NGS_ConflictManagerComponentClass : ScriptComponentClass
{
}

class NGS_ConflictManagerComponent : ScriptComponent
{
	protected static const int TICK_MS = 2000;
	protected static const int TICK_S = 2;
	protected static const int CREW_DELAY_MS = 8000;

	[Attribute(desc: "Mission configuration (inline or a .conf file)")]
	protected ref NGS_ConflictConfig m_Config;

	protected NGS_EState m_eState = NGS_EState.IDLE;
	protected int m_iTimer;
	protected int m_iWaveTimer;
	protected int m_iRetakeTimer;
	protected bool m_bGarrisonSeen;
	protected bool m_bHasObjective;

	protected NGS_FOBSiteComponent m_Site;
	protected NGS_FOBSiteComponent m_LastSite;
	protected NGS_FOBLayout m_Layout;
	protected vector m_vCenter;
	protected IEntity m_Objective;

	// Weak references: they become null automatically when the game deletes the entity
	protected ref array<IEntity> m_aProps = {};
	protected ref array<IEntity> m_aVehicles = {};
	protected ref array<IEntity> m_aWaypoints = {};
	protected ref array<IEntity> m_aCrew = {};
	protected ref array<SCR_AIGroup> m_aGroups = {};
	protected ref array<SCR_AIGroup> m_aAttackers = {};

	override void OnPostInit(IEntity owner)
	{
		SetEventMask(owner, EntityEvent.INIT);
	}

	override void EOnInit(IEntity owner)
	{
		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;

		if (!m_Config)
		{
			Print("[NGS] Manager has no config. System disabled.", LogLevel.ERROR);
			return;
		}

		Math.Randomize(-1);
		m_iTimer = m_Config.m_iCooldown;
		GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
	}

	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Tick);

		super.OnDelete(owner);
	}

	protected void Tick()
	{
		switch (m_eState)
		{
			case NGS_EState.IDLE: TickIdle(); break;
			case NGS_EState.ASSAULT: TickAssault(); break;
			case NGS_EState.DEFEND: TickDefend(); break;
			case NGS_EState.CLEANUP: TickCleanup(); break;
		}
	}

	//---------------------------------------------------------------- IDLE
	protected void TickIdle()
	{
		if (GetGame().GetPlayerManager().GetPlayerCount() == 0)
			return;

		m_iTimer -= TICK_S;
		if (m_iTimer > 0)
			return;

		if (!StartMission())
			m_iTimer = 30;
	}

	protected bool StartMission()
	{
		if (!m_Config.m_aLayouts || m_Config.m_aLayouts.IsEmpty())
			return false;

		array<NGS_FOBSiteComponent> candidates = {};
		foreach (NGS_FOBSiteComponent site : NGS_FOBSiteComponent.GetAll())
		{
			if (!NGS_Util.AnyPlayerWithin(site.GetPosition(), m_Config.m_fMinPlayerDistance))
				candidates.Insert(site);
		}

		// Avoid the same site twice in a row when there is a choice
		if (candidates.Count() > 1)
			candidates.RemoveItem(m_LastSite);

		if (candidates.IsEmpty())
			return false;

		m_Site = candidates.GetRandomElement();
		m_LastSite = m_Site;
		m_Layout = m_Config.m_aLayouts.GetRandomElement();
		m_vCenter = m_Site.GetPosition();
		m_bGarrisonSeen = false;

		SpawnComposition();
		SpawnObjective();
		SpawnGarrison();
		SpawnVehicles();

		m_eState = NGS_EState.ASSAULT;
		Notify(string.Format("Enemy %1 located at grid %2 %3", m_Layout.m_sName, Math.Floor(m_vCenter[0] / 100), Math.Floor(m_vCenter[2] / 100)));
		return true;
	}

	protected void SpawnComposition()
	{
		if (m_Layout.m_sComposition.IsEmpty())
			return;

		float yaw = m_Site.GetOwner().GetYawPitchRoll()[0];
		IEntity comp = NGS_Util.Spawn(m_Layout.m_sComposition, NGS_Util.Ground(m_vCenter), yaw);
		if (comp)
			m_aProps.Insert(comp);
	}

	protected void SpawnObjective()
	{
		m_bHasObjective = false;
		if (m_Layout.m_sObjective.IsEmpty())
			return;

		vector pos = NGS_Util.Ground(m_Site.GetOwner().CoordToParent(m_Layout.m_vObjectiveOffset));
		m_Objective = NGS_Util.Spawn(m_Layout.m_sObjective, pos);
		if (!m_Objective)
			return;

		m_bHasObjective = true;
		m_aProps.Insert(m_Objective);
	}

	//---------------------------------------------------------------- Spawning
	protected void SpawnGarrison()
	{
		if (!m_Layout.m_aGroups)
			return;

		foreach (NGS_GroupEntry entry : m_Layout.m_aGroups)
		{
			vector pos = NGS_Util.Ground(m_Site.GetOwner().CoordToParent(entry.m_vOffset));
			SCR_AIGroup group = SpawnGroup(entry.m_sPrefab, pos);
			if (!group)
				continue;

			AIWaypoint wp;
			SCR_EAISpawnImportance importance = SCR_EAISpawnImportance.NORMAL;
			if (entry.m_fPatrolRadius > 0)
			{
				wp = CreatePatrol(entry.m_fPatrolRadius, 0);
				importance = SCR_EAISpawnImportance.LOW;
			}
			else
			{
				wp = CreateWaypoint(m_Config.m_sDefendWaypoint, pos);
			}

			if (wp)
				group.AddWaypoint(wp);

			// Members exist only while a player is near (saves server CPU)
			group.SetImportance(importance);
			group.SetLifecyclePolicy(SCR_EAIGroupLifecyclePolicy.ProximityDriven, 600, 800);
			group.RequestSpawn(-1, group.GetSpawnDistance());
			m_aGroups.Insert(group);
		}
	}

	protected SCR_AIGroup SpawnGroup(ResourceName prefab, vector pos)
	{
		SCR_AIGroup.IgnoreSpawning(true);
		SCR_AIGroup group = SCR_AIGroup.Cast(NGS_Util.Spawn(prefab, pos));
		SCR_AIGroup.IgnoreSpawning(false);
		return group;
	}

	protected void SpawnVehicles()
	{
		if (!m_Layout.m_aVehicles)
			return;

		foreach (NGS_VehicleEntry entry : m_Layout.m_aVehicles)
		{
			vector pos = m_Site.GetOwner().CoordToParent(entry.m_vOffset);
			// Air units also start on the ground: an uncrewed helicopter in the air would fall
			IEntity vehicle = NGS_Util.Spawn(entry.m_sPrefab, NGS_Util.Ground(pos, 0.5));
			if (!vehicle)
				continue;

			m_aVehicles.Insert(vehicle);

			if (entry.m_bSpawnCrew)
			{
				SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
				if (seats)
				{
					array<ECompartmentType> types = {ECompartmentType.PILOT, ECompartmentType.TURRET};
					seats.SpawnDefaultOccupants(types);
				}
			}

			AIWaypoint route;
			if (entry.m_fPatrolRadius > 0)
			{
				float wpHeight = 0;
				if (entry.m_bAir)
					wpHeight = entry.m_fAltitude;

				route = CreatePatrol(entry.m_fPatrolRadius, wpHeight);
			}

			GetGame().GetCallqueue().CallLater(OrderCrew, CREW_DELAY_MS, false, vehicle, route);
		}
	}

	// Crew spawns over several frames, so orders are given a few seconds later
	protected void OrderCrew(IEntity vehicle, AIWaypoint route)
	{
		if (!vehicle)
			return;

		SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!seats)
			return;

		// Remember the crew so that cleanup also removes those who dismount
		array<IEntity> gunners = {};
		seats.GetOccupantsOfType(gunners, ECompartmentType.TURRET);
		foreach (IEntity gunner : gunners)
		{
			m_aCrew.Insert(gunner);
		}

		array<IEntity> drivers = {};
		seats.GetOccupantsOfType(drivers, ECompartmentType.PILOT);
		foreach (IEntity driver : drivers)
		{
			m_aCrew.Insert(driver);
		}

		if (!route || drivers.IsEmpty())
			return;

		AIControlComponent control = AIControlComponent.Cast(drivers[0].FindComponent(AIControlComponent));
		if (!control || !control.GetControlAIAgent())
			return;

		SCR_AIGroup group = SCR_AIGroup.Cast(control.GetControlAIAgent().GetParentGroup());
		if (!group)
		{
			group = SpawnGroup(m_Config.m_sEmptyGroup, vehicle.GetOrigin());
			if (!group)
				return;

			group.AddAIEntityToGroup(drivers[0]);
		}

		if (!m_aGroups.Contains(group))
			m_aGroups.Insert(group);

		group.AddWaypoint(route);
	}

	protected AIWaypoint CreateWaypoint(ResourceName prefab, vector pos)
	{
		AIWaypoint wp = AIWaypoint.Cast(NGS_Util.Spawn(prefab, pos));
		if (wp)
			m_aWaypoints.Insert(wp);

		return wp;
	}

	// Four points around the FOB, repeated forever
	protected AIWaypoint CreatePatrol(float radius, float height)
	{
		array<AIWaypoint> points = {};
		float start = Math.RandomFloat(0, 360);
		for (int i = 0; i < 4; i++)
		{
			vector pos = NGS_Util.RingPoint(m_vCenter, radius, start + i * 90);
			pos[1] = pos[1] + height;
			AIWaypoint point = CreateWaypoint(m_Config.m_sMoveWaypoint, pos);
			if (point)
				points.Insert(point);
		}

		if (points.IsEmpty())
			return null;

		AIWaypointCycle cycle = AIWaypointCycle.Cast(CreateWaypoint(m_Config.m_sCycleWaypoint, m_vCenter));
		if (!cycle)
			return points[0];

		cycle.SetWaypoints(points);
		cycle.SetRerunCounter(-1);
		return cycle;
	}

	//---------------------------------------------------------------- ASSAULT
	protected void TickAssault()
	{
		if (m_bHasObjective && NGS_Util.IsDestroyed(m_Objective))
		{
			EndMission("Target destroyed. Mission complete.");
			return;
		}

		// Nothing to check while no player is near the FOB
		if (!NGS_Util.AnyPlayerWithin(m_vCenter, 700))
			return;

		float radius = m_Config.m_fZoneRadius;
		if (NGS_Util.CountAlive(m_vCenter, radius, m_Config.m_sEnemyFaction) > 0)
		{
			m_bGarrisonSeen = true;
			return;
		}

		if (!NGS_Util.AnyPlayerWithin(m_vCenter, radius))
			return;

		// Never count an empty FOB as captured before its defenders appeared
		bool hasGarrison = m_Layout.m_aGroups && !m_Layout.m_aGroups.IsEmpty();
		if (hasGarrison && !m_bGarrisonSeen)
			return;

		m_eState = NGS_EState.DEFEND;
		m_iTimer = m_Config.m_iDefendSeconds;
		m_iWaveTimer = 30;
		m_iRetakeTimer = 0;
		Notify("FOB captured. Enemy counter-attack incoming. Hold the position!");
	}

	//---------------------------------------------------------------- DEFEND
	protected void TickDefend()
	{
		m_iTimer -= TICK_S;
		m_iWaveTimer -= TICK_S;

		if (m_iWaveTimer <= 0)
		{
			SpawnWave();
			m_iWaveTimer = m_Config.m_iWaveInterval;
		}

		float radius = m_Config.m_fZoneRadius;
		bool playersHere = NGS_Util.AnyPlayerWithin(m_vCenter, radius);
		bool enemyHere = NGS_Util.CountAlive(m_vCenter, radius, m_Config.m_sEnemyFaction) > 0;

		if (enemyHere && !playersHere)
			m_iRetakeTimer += TICK_S;
		else
			m_iRetakeTimer = 0;

		if (m_iRetakeTimer >= m_Config.m_iRetakeSeconds)
		{
			EndMission("The enemy has retaken the FOB.");
			return;
		}

		if (m_iTimer > 0)
			return;

		if (playersHere)
			EndMission("Defence successful. Mission complete.");
		else
			EndMission("The position was abandoned. Mission failed.");
	}

	protected void SpawnWave()
	{
		if (!m_Config.m_aAttackGroups || m_Config.m_aAttackGroups.IsEmpty())
			return;

		for (int i = m_aAttackers.Count() - 1; i >= 0; i--)
		{
			if (!m_aAttackers[i] || m_aAttackers[i].GetAgentsCount() == 0)
			{
				NGS_Util.DeleteGroup(m_aAttackers[i]);
				m_aAttackers.Remove(i);
			}
		}

		for (int n = 0; n < m_Config.m_iGroupsPerWave; n++)
		{
			if (m_aAttackers.Count() >= m_Config.m_iMaxAttackGroups)
				return;

			vector pos;
			bool found = false;
			for (int attempt = 0; attempt < 10; attempt++)
			{
				pos = NGS_Util.RingPoint(m_vCenter, m_Config.m_fAttackDistance, Math.RandomFloat(0, 360));
				if (!NGS_Util.IsWater(pos) && !NGS_Util.AnyPlayerWithin(pos, 200))
				{
					found = true;
					break;
				}
			}
			if (!found)
				continue;

			NGS_GroupEntry entry = m_Config.m_aAttackGroups.GetRandomElement();
			SCR_AIGroup group = SpawnGroup(entry.m_sPrefab, pos);
			if (!group)
				continue;

			AIWaypoint wp = CreateWaypoint(m_Config.m_sAttackWaypoint, m_vCenter);
			if (wp)
				group.AddWaypoint(wp);

			group.SetImportance(SCR_EAISpawnImportance.HIGH);
			group.RequestSpawn(-1);
			m_aAttackers.Insert(group);
		}
	}

	//---------------------------------------------------------------- CLEANUP
	protected void EndMission(string message)
	{
		Notify(message);
		m_eState = NGS_EState.CLEANUP;
		m_iTimer = 0;
	}

	protected void TickCleanup()
	{
		m_iTimer += TICK_S;
		if (m_iTimer < m_Config.m_iCleanupDelay)
			return;

		bool playersNear = NGS_Util.AnyPlayerWithin(m_vCenter, m_Config.m_fCleanupDistance);
		if (playersNear && m_iTimer < m_Config.m_iCleanupTimeout)
			return;

		Cleanup();
		m_eState = NGS_EState.IDLE;
		m_iTimer = m_Config.m_iCooldown;
	}

	protected void Cleanup()
	{
		foreach (SCR_AIGroup group : m_aGroups)
		{
			NGS_Util.DeleteGroup(group);
		}

		foreach (SCR_AIGroup attacker : m_aAttackers)
		{
			NGS_Util.DeleteGroup(attacker);
		}

		foreach (IEntity vehicle : m_aVehicles)
		{
			// Vehicles that players took stay with them
			if (vehicle && !NGS_Util.HasPlayerInside(vehicle) && vector.DistanceXZ(vehicle.GetOrigin(), m_vCenter) < 1000)
				NGS_Util.DeleteEntity(vehicle);
		}

		foreach (IEntity crew : m_aCrew)
		{
			if (crew && GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(crew) <= 0 && vector.DistanceXZ(crew.GetOrigin(), m_vCenter) < 1000)
				NGS_Util.DeleteEntity(crew);
		}

		foreach (IEntity prop : m_aProps)
		{
			NGS_Util.DeleteEntity(prop);
		}

		foreach (IEntity waypoint : m_aWaypoints)
		{
			NGS_Util.DeleteEntity(waypoint);
		}

		// Bodies and wrecks left in the area (player bodies are kept)
		array<IEntity> leftovers = {};
		leftovers.Copy(NGS_Util.Query(m_vCenter, m_Config.m_fCleanupDistance));
		foreach (IEntity ent : leftovers)
		{
			if (!ent || !NGS_Util.IsDestroyed(ent))
				continue;

			bool isBody = SCR_ChimeraCharacter.Cast(ent) && GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(ent) <= 0;
			bool isWreck = Vehicle.Cast(ent) && !NGS_Util.HasPlayerInside(ent);
			if (isBody || isWreck)
				NGS_Util.DeleteEntity(ent);
		}

		m_aGroups.Clear();
		m_aAttackers.Clear();
		m_aVehicles.Clear();
		m_aProps.Clear();
		m_aWaypoints.Clear();
		m_aCrew.Clear();
	}

	//---------------------------------------------------------------- Messages
	protected void Notify(string message)
	{
		Print("[NGS] " + message);
		Rpc(RpcDo_Notify, message);
		RpcDo_Notify(message);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_Notify(string message)
	{
		if (System.IsConsoleApp())
			return;

		SCR_HintManagerComponent.ShowCustomHint(message, "NGS Conflict PVE", 10);
	}
}
