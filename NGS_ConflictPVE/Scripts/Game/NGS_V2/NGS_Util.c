// Shared helpers. Server side unless noted.
class NGS_Util
{
	protected static ref array<IEntity> s_aFound = {};

	static IEntity Spawn(ResourceName prefab, vector pos, float yaw = 0)
	{
		if (prefab.IsEmpty())
			return null;

		Resource res = Resource.Load(prefab);
		if (!res.IsValid())
		{
			Print(string.Format("[NGS] Invalid prefab: %1", prefab), LogLevel.WARNING);
			return null;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(yaw, 0, 0), params.Transform);
		params.Transform[3] = pos;
		return GetGame().SpawnEntityPrefabEx(prefab, false, params: params);
	}

	static vector Ground(vector pos, float heightOffset = 0)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]) + heightOffset;
		return pos;
	}

	static bool IsWater(vector pos)
	{
		BaseWorld world = GetGame().GetWorld();
		return world.GetSurfaceY(pos[0], pos[2]) <= world.GetOceanBaseHeight();
	}

	static vector RingPoint(vector center, float radius, float angleDeg)
	{
		vector p = center;
		p[0] = center[0] + Math.Cos(angleDeg * Math.DEG2RAD) * radius;
		p[2] = center[2] + Math.Sin(angleDeg * Math.DEG2RAD) * radius;
		return Ground(p);
	}

	static bool IsDestroyed(IEntity ent)
	{
		if (!ent)
			return true;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.Cast(ent.FindComponent(SCR_DamageManagerComponent));
		return damage && damage.GetState() == EDamageState.DESTROYED;
	}

	static string FactionKeyOf(IEntity ent)
	{
		FactionAffiliationComponent comp = FactionAffiliationComponent.Cast(ent.FindComponent(FactionAffiliationComponent));
		if (!comp || !comp.GetAffiliatedFaction())
			return string.Empty;

		return comp.GetAffiliatedFaction().GetFactionKey();
	}

	static bool AnyPlayerWithin(vector pos, float radius, bool aliveOnly = true)
	{
		array<int> ids = {};
		GetGame().GetPlayerManager().GetPlayers(ids);
		foreach (int id : ids)
		{
			IEntity body = GetGame().GetPlayerManager().GetPlayerControlledEntity(id);
			if (!body)
				continue;

			if (aliveOnly && IsDestroyed(body))
				continue;

			if (vector.DistanceSqXZ(body.GetOrigin(), pos) <= radius * radius)
				return true;
		}
		return false;
	}

	protected static bool CollectEntity(IEntity ent)
	{
		s_aFound.Insert(ent);
		return true;
	}

	static array<IEntity> Query(vector pos, float radius)
	{
		s_aFound.Clear();
		GetGame().GetWorld().QueryEntitiesBySphere(pos, radius, CollectEntity);
		return s_aFound;
	}

	static int CountAlive(vector pos, float radius, string factionKey)
	{
		int count = 0;
		foreach (IEntity ent : Query(pos, radius))
		{
			if (!SCR_ChimeraCharacter.Cast(ent) || IsDestroyed(ent))
				continue;

			if (FactionKeyOf(ent) == factionKey)
				count++;
		}
		return count;
	}

	static bool HasPlayerInside(IEntity vehicle)
	{
		SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!seats)
			return false;

		array<ECompartmentType> types = {ECompartmentType.PILOT, ECompartmentType.TURRET, ECompartmentType.CARGO};
		array<IEntity> occupants = {};
		foreach (ECompartmentType type : types)
		{
			occupants.Clear();
			seats.GetOccupantsOfType(occupants, type);
			foreach (IEntity who : occupants)
			{
				if (GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(who) > 0)
					return true;
			}
		}
		return false;
	}

	static void DeleteEntity(IEntity ent)
	{
		if (ent)
			SCR_EntityHelper.DeleteEntityAndChildren(ent);
	}

	// Deleting a group entity alone can leave soldiers behind, so remove members first
	static void DeleteGroup(SCR_AIGroup group)
	{
		if (!group)
			return;

		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (agent)
				DeleteEntity(agent.GetControlledEntity());
		}
		DeleteEntity(group);
	}
}
