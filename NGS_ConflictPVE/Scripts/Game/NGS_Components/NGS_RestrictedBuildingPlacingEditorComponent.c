[ComponentEditorProps(category: "NGS/Conflict PVE", description: "Prevents unauthorized building inside registered MOB and FOB zones.")]
class NGS_RestrictedBuildingPlacingEditorComponentClass : SCR_CampaignBuildingPlacingEditorComponentClass
{
}

class NGS_RestrictedBuildingPlacingEditorComponent : SCR_CampaignBuildingPlacingEditorComponent
{
	protected bool m_bWarnedMissingPlacementParams;

	override protected bool CanPlaceEntityServer(IEntityComponentSource editableEntitySource, out EEditableEntityBudget blockingBudget, bool updatePreview, bool showNotification, int prefabID = -1, int playerID = -1, SCR_EditorPreviewParams params = null)
	{
		if (!super.CanPlaceEntityServer(editableEntitySource, blockingBudget, updatePreview, showNotification, prefabID, playerID, params))
			return false;

		if (!params)
		{
			if (!m_bWarnedMissingPlacementParams)
			{
				Print("[NGS][WARN] Placement parameters are missing; denying building placement.");
				m_bWarnedMissingPlacementParams = true;
			}

			return false;
		}

		vector placementTransform[4];
		params.GetWorldTransform(placementTransform);

		return NGS_ZoneBuildRestrictionComponent.IsBuildAllowedByZones(playerID, placementTransform[3]);
	}
}
