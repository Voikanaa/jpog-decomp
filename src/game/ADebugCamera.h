#pragma once

#include "game/ACamera.h"

// A camera for the game's developers (SimJP.exe): it goes where it wants.
class ADebugCamera : public ACamera
{
public:
	ADebugCamera();
	ADebugCamera(const ADebugCamera& other);
	~ADebugCamera() override;

	Toshi::TClass& GetClass() const override;

	bool OnCreate() override;
	// Faster from further above.
	void InputPushForwards(float amount) override;
	void InputPushBackwards(float amount) override;
	void InputPushRight(float amount) override;
	void InputPushLeft(float amount) override;
	void InputPushUp(float amount) override;
	void InputPushDown(float amount) override;
	using ACamera::InputRotateLeft;
	void InputRotateLeft(float amount) override;
	using ACamera::InputRotateRight;
	void InputRotateRight(float amount) override;
	using ACamera::InputRotateUp;
	void InputRotateUp(float amount) override;
	using ACamera::InputRotateDown;
	void InputRotateDown(float amount) override;
	using ACamera::InputZoomIn;
	void InputZoomIn(float amount) override;
	using ACamera::InputZoomOut;
	void InputZoomOut(float amount) override;

	float ConstMaxDistance() const override;
	float ConstMinDistance() const override;
	bool ConstClipToWorld() const override;
	float ConstMinPitch() const override;
	float ConstMaxPitch() const override;
	float ConstDefaultDistance() const override;
	float ConstDefaultPitch() const override;
	float ConstRotationAccelerationAngle() const override;
	float ConstRotationMaxVelocity() const override;
	float ConstTerrainOffset() const override;
	float ConstMinAltitude() const override;
	float ConstMaxAltitude() const override;

	const ACamera& operator=(const ACamera& other) override; // stays where it is
	ADebugCamera& operator=(const ADebugCamera& other);

	static Toshi::TClass m_sClass;

protected:
	virtual void SetCameraFlags();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const float scm_fAccelerationAngle;
	static const float PUSH_SPEED;
	static const float ROTATE_SPEED;
	static const float ZOOM_SPEED;
	static const float scm_fMaxRotationVelocity;
};

JPOG_ASSERT_SIZE(ADebugCamera, 0x370);
