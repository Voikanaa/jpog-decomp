#pragma once

#include "game/AWorldCamera.h"

namespace Toshi
{
class TQuaternion;
} // namespace Toshi

// Follows the selected unit (SimJP.exe).
class AFollowCamera : public AWorldCamera
{
public:
	AFollowCamera();
	~AFollowCamera() override;

	Toshi::TClass& GetClass() const override;

	bool OnUpdate(float deltaTime) override;
	void SetFollowDistance() override;

	// Pushing to the front and back turns the camera up and down; to the sides around the unit.
	void InputPushForwards(float amount) override;
	void InputPushBackwards(float amount) override;
	void InputPushRight(float amount) override;
	void InputPushLeft(float amount) override;
	void InputPushUp(float amount) override;
	void InputPushDown(float amount) override;
	using AWorldCamera::InputRotateLeft;
	void InputRotateLeft(float amount) override;
	using AWorldCamera::InputRotateRight;
	void InputRotateRight(float amount) override;
	using AWorldCamera::InputZoomIn;
	void InputZoomIn(float amount) override;
	using AWorldCamera::InputZoomOut;
	void InputZoomOut(float amount) override;

	float ConstMaxDistance() const override;
	float ConstMinDistance() const override; // from the unit's traits
	float ConstMinPitch() const override;
	float ConstMaxPitch() const override;
	float ConstDefaultPitch() const override;

	const ACamera& operator=(const ACamera& other) override;

	virtual void SetForwardsOffsetHack(float offset); // looks this far in front of the unit
	virtual void RotationLockAsOffset(bool isOffset); // the player's turns stay when the unit turns
	// Keeps the camera behind the unit, between two angles.
	virtual void LockHorizAngle(float min, float max, bool isSmooth);
	virtual void LockVertAngle(float max, float min);
	virtual void UnlockHorizAngle();
	virtual void UnlockVertAngle();
	virtual float GetDesiredDist() const;

	float GetVertMaxLockAngle();
	float GetVertMinLockAngle(); // the same, as in the original
	// Where a camera behind the unit is.
	static void TSTDCALL CalcCameraParameters(AUnit* unit, float rotation, float pitch, Toshi::TVector3& position,
	                                          Toshi::TQuaternion& orientation, float forwards, float distance);

	static Toshi::TClass m_sClass;

protected:
	float ConstMinAltitude() const override;
	void ClipFocalPoint(Toshi::TVector3& position) override;

	unsigned int m_iUnitID; // that it follows
	float m_fPitchAngle;
	float m_fForwardsOffset;
	float m_fMinLockRotation;
	float m_fMaxLockRotation;
	float m_fMaxLockPitch;
	float m_fMinLockPitch;
	bool m_bHasTurned; // behind the unit
	bool m_bIsHorizLocked;
	bool m_bIsVertLocked;
	bool m_bIsLockOffset;
	float m_fLockOffset;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AFollowCamera, 0x3F0);
