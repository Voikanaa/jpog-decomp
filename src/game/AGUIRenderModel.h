#pragma once

#include "common/layout.h"
#include "game/AGUIRenderObject.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"

class AUnitFactoryUnitType;

// Shows a type of units, such as the building the player may build (SimJP.exe). The types' "PreviewScene" says what
// is in the picture and where the camera is.
class AGUIRenderModel : public AGUIRenderObject
{
	JPOG_DECLARE_GAME_WIDGET()

public:
	// The camera goes round the model every 12 seconds, or stands still. Nothing uses the second parameter.
	explicit AGUIRenderModel(bool isTurning = true, bool unused = true);
	~AGUIRenderModel() override;

	AGUIRenderModel* Clone() const override;
	bool OnUpdate(float deltaTime) override;

	void Load(AUnitFactoryUnitType* type); // adds to what is there
	AAnimatableObject* SetModel(const char* name, const char* folder);
	void AddTreesToPreview(AAnimatableObject* object); // on the model's bones for trees

	void SetModelAngle(float angle);
	void SetModelOffset(const Toshi::TVector3& offset); // where the camera looks if it turns
	void SetViewPosition(const Toshi::TVector3& position);
	void SetViewAngle(float angle); // down
	void SetViewRadius(float radius);

protected:
	AGUIRenderModel(const AGUIRenderModel& other);

	void UpdateCamera(float deltaTime);
	void UpdateCameraSettings(); // does nothing

	Toshi::TQuaternion m_oRotation; // of the model, then of the camera

private:
	float m_fViewAngle = 0.0f;
	float m_fViewRadius = 10.0f; // nothing uses it
	bool m_bTurning;
	bool m_bUnused;
	Toshi::TVector3 m_oModelOffset;
	Toshi::TVector3 m_oViewPosition;
	float m_fTime = 0.0f;
};

JPOG_ASSERT_SIZE(AGUIRenderModel, 0x104);
