// Hides the "start building" action inside NGS protected zones for non-admins.
modded class SCR_CampaignBuildingStartUserAction
{
	override bool CanBeShownScript(IEntity user)
	{
		if (NGS_ProtectedZoneComponent.IsBuildBlocked(user))
			return false;

		return super.CanBeShownScript(user);
	}
}
