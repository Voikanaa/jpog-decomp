#pragma once

#include "game/AWorldCamera.h"

// A camera that flies in the direction it looks at (SimJP.exe), such as the one of an air balloon.
class AFreeCamera : public AWorldCamera
{
public:
	AFreeCamera();
	~AFreeCamera() override;

	Toshi::TClass& GetClass() const override;

	bool OnCreate() override;
	void InputPushForwards(float amount) override;
	void InputPushBackwards(float amount) override;
	void InputPushRight(float amount) override;
	void InputPushLeft(float amount) override;
	void InputPushUp(float amount) override;
	void InputPushDown(float amount) override;
	void InputRotateLeft(float amount) override;
	void InputRotateLeft() override;
	void InputRotateRight(float amount) override;
	void InputRotateRight() override;
	void InputRotateUp(float amount) override;
	void InputRotateUp() override;
	void InputRotateDown(float amount) override;
	void InputRotateDown() override;
	void InputZoomIn(float amount) override; // turns down
	void InputZoomIn() override;
	void InputZoomOut(float amount) override; // turns up
	void InputZoomOut() override;

	float ConstMaxDistance() const override;
	float ConstMinDistance() const override;
	float ConstMinPitch() const override;
	float ConstMaxPitch() const override;
	float ConstDefaultDistance() const override;

	const ACamera& operator=(const ACamera& other) override;
	const Toshi::TQuaternion& GetOrientation() const override; // without the shaking
	using AWorldCamera::SetFacing;
	virtual void SetFacing(const Toshi::TVector3& direction);

	void SetLockHeight(bool isLocked);

	static Toshi::TClass m_sClass;

protected:
	float ConstMinAltitude() const override;
	float ConstMaxAltitude() const override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const float scm_fFreeMinPitch;
	static const float scm_fFreeMaxPitch;
	static const float scm_fFreeMinDistance;
	static const float scm_fFreeMaxDistance;
	static const float scm_fFreeMinAlt;
	static const float scm_fFreeMaxAlt;

	bool m_bIsHeightLocked;
};

JPOG_ASSERT_SIZE(AFreeCamera, 0x3D0);
