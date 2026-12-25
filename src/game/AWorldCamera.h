#pragma once

#include "game/ACamera.h"

class AGeom;
class APrim;

namespace jpog
{
void ClipToTerrain(Toshi::TVector3& position);
} // namespace jpog

// The player's camera over the park (SimJP.exe). Movements start and end softly. It stays above the ground, and its
// focal point out of buildings and fences.
class AWorldCamera : public ACamera
{
public:
	AWorldCamera();
	~AWorldCamera() override;

	Toshi::TClass& GetClass() const override;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;

	// The amounts are parts of the full speed. They count for the next update.
	void InputPushForwards(float amount) override;
	void InputPushBackwards(float amount) override;
	void InputPushRight(float amount) override;
	void InputPushLeft(float amount) override;
	void InputPushUp(float amount) override;   // nothing
	void InputPushDown(float amount) override; // nothing
	void InputRotateLeft(float amount) override;
	void InputRotateLeft() override; // by a quarter
	void InputRotateRight(float amount) override;
	void InputRotateRight() override;
	void InputRotateUp(float amount) override;
	void InputRotateUp() override; // nothing
	void InputRotateDown(float amount) override;
	void InputRotateDown() override; // nothing
	void InputZoomIn(float amount) override;
	void InputZoomIn() override; // by a level
	void InputZoomOut(float amount) override;
	void InputZoomOut() override;

	float ConstMaxDistance() const override;
	float ConstMinDistance() const override;
	bool ConstClipToWorld() const override;
	float ConstMinPitch() const override;
	float ConstMaxPitch() const override; // steeper from further away
	float ConstDefaultDistance() const override;
	float ConstDefaultPitch() const override;
	float ConstRotationAccelerationAngle() const override;
	float ConstRotationMaxVelocity() const override;
	float ConstTerrainOffset() const override;

	const ACamera& operator=(const ACamera& other) override;
	const Toshi::TVector3& GetPosition() const override;

	void SetInterpFovDirect(bool isInterpolated); // whether the field of view changes slowly
	int GetDirection();                           // 0 to 3
	void SetZoomLevel(int level);                 // 0 to 2
	int GetZoomLevel();

	static Toshi::TClass m_sClass;

protected:
	float ConstMinAltitude() const override;
	float ConstMaxAltitude() const override;
	void ClipFocalPoint(Toshi::TVector3& position) override;
	virtual float ConstPushSpeed() const; // faster from further away
	virtual void SetCameraFlags();
	virtual float GetRotateSpeed() const;

	// The y for the camera at a place: higher than its own if that is too close to the ground.
	float GetTerrainOffset(const Toshi::TVector3& position) const;
	Toshi::TVector3 GetCollisionOffset(); // the way out of what the camera is in
	static bool TSTDCALL CanCollideWithCamera(AUnit* unit);

	static const float scm_fOMDampening; // 1 - scm_fDampening
	static const float scm_fMinPushSpeed;
	static const float scm_fMaxPushSpeed;
	static const float scm_fMinRotateSpeed;
	static const float scm_fMaxRotateSpeed;
	static const float scm_fZoomSpeed;
	static const float scm_fAutoZoomHeightDiffBuffer;
	static const float scm_fCollideDeflectSpeed;
	static const float scm_fDampening;

	// The speeds, which follow the input.
	float m_fForwards;
	float m_fRight;
	float m_fRotate;
	float m_fPitch;
	float m_fZoom;
	float m_fForwardsInput;
	float m_fRightInput;
	float m_fRotateInput;
	float m_fPitchInput;
	float m_fZoomInput;
	// In degrees, when the camera is low and high: up to and from these heights.
	float m_fFieldOfViewLow;
	float m_fFieldOfViewHigh;
	float m_fLowHeight;
	float m_fHighHeight;
	float m_fInverseHeightRange;
	AGeom* m_pGeom;
	float m_fIsFieldOfViewInterpolated; // 0 or 1
	float m_fTerrainOffset;
	float m_fMinDistance;
	float m_fMaxDistance;
	float m_fMinPitch;
	float m_fMaxPitch;
	float m_fDefaultDistance;

private:
	void SetRotationFromDirection(bool isClockwise);
	void SetZoomFromZoomLevel();

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const APrim* const sm_cpCollisionPrim;
	static const float scm_fAccelerationAngle;
	static const float scm_fMaxRotationVelocity;
	static const bool scm_bClipToWorld;
	static const int scm_iNumDirections;
	static const int scm_iNumZoomLevels;
	static const float scm_fMinAlt;
	static const float scm_fMaxAlt;
};

JPOG_ASSERT_SIZE(AWorldCamera, 0x3CC);
