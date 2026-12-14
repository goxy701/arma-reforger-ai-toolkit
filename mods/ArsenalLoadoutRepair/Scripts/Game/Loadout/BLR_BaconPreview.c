modded class ArmaReforgerScripted
{
	override void OnUpdate(BaseWorld world, float timeslice)
	{
		Bacon_GunBuilderUI bacon = Bacon_GunBuilderUI.GetInstance();
		if (bacon)
			BLR_BaconPreview.Stabilize(bacon.m_wPreviewWidgetComponent, timeslice);
		super.OnUpdate(world, timeslice);
	}
}

class BLR_BaconPreview
{
	static void Stabilize(GunBuilderUI_PreviewUIComponent preview, float timeSlice)
	{
		if (!preview || !preview.m_PreviewWorld || !preview.m_PreviewEntity)
			return;

		vector matrix[4];
		preview.m_PreviewWorld.GetCamera(preview.m_PreviewCamera, matrix);

		vector look = preview.m_targetCameraLookPosition;
		if (!IsFinite(look))
			look = preview.m_previewedEntityCenterWorld;
		if (!IsFinite(look))
			look = "0 0.5 0";
		vector direction = preview.m_cameraTargetDirection;
		if (!CanLook(direction))
			direction = "1 0.25 1";
		float distance = preview.m_cameraTargetDistance;
		if (!(distance >= 0.05 && distance <= 100))
			distance = 2;

		preview.m_targetCameraLookPosition = look;
		preview.m_cameraTargetDirection = direction.Normalized();
		preview.m_cameraTargetDistance = distance;
		vector eye = look + preview.m_cameraTargetDirection * distance;
		if (!IsFinite(preview.m_LightAnglesTarget))
			preview.m_LightAnglesTarget = vector.Zero;

		vector oldLook = preview.m_currentCameraLookPosition;
		vector oldEye = matrix[3];
		if (CanLook(matrix[2]) && IsFinite(oldLook) && IsFinite(oldEye))
		{
			float eyeBlend = vector.Distance(oldEye, eye) * timeSlice * 4;
			float lookBlend = vector.Distance(oldLook, look) * timeSlice * 5;
			vector nextSight = vector.Lerp(oldLook, look, lookBlend) - vector.Lerp(oldEye, eye, eyeBlend);
			if (eyeBlend <= 1 && lookBlend <= 1 && CanLook(nextSight))
				return;
		}

		// Bacon's sealed preview extrapolates on a long frame and cannot recover a degenerate camera.
		preview.m_currentCameraLookPosition = look;
		Math3D.DirectionAndUpMatrix(-preview.m_cameraTargetDirection, vector.Up, matrix);
		matrix[3] = eye;
		preview.m_PreviewWorld.SetCameraEx(preview.m_PreviewCamera, matrix);
	}

	protected static bool CanLook(vector direction)
	{
		return IsFinite(direction) && direction.LengthSq() > 0.000001 &&
			Math.AbsFloat(direction.Normalized()[1]) < 0.995;
	}

	protected static bool IsFinite(vector value)
	{
		return value[0] >= -10000 && value[0] <= 10000 &&
			value[1] >= -10000 && value[1] <= 10000 &&
			value[2] >= -10000 && value[2] <= 10000;
	}
}
