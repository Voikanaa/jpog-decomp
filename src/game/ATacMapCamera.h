#pragma once

#include "game/AWorldCamera.h"

// Looks straight down for the map (SimJP.exe).
class ATacMapCamera : public AWorldCamera
{
public:
	ATacMapCamera();
	~ATacMapCamera() override;

	Toshi::TClass& GetClass() const override;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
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
	using AWorldCamera::InputZoomIn;
	void InputZoomIn() override;
	using AWorldCamera::InputZoomOut;
	void InputZoomOut() override;

	float ConstMaxDistance() const override;
	float ConstDefaultPitch() const override;

	const ACamera& operator=(const ACamera& other) override;

	bool HasFinished(); // whether it has arrived
	void Reset();
	void ZoomOutTo(float distance);
	void SettMaxDistance(float distance); // the original's name
	void SetUpdateModifier(float modifier);
	int GetDirection();
	// These do nothing.
	void SetZoomLevel(int level);
	int GetZoomLevel();
	void ResetVariables();
	bool IsPitchAtMax();

	static Toshi::TClass m_sClass;

protected:
	static const float scm_fPushSpeed;
	static const float scm_fRotateSpeed;

private:
	void BackupVariables(); // nothing

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fMapMaxDistance;
	float m_fUpdateModifier;
	int m_aiUnused1[2];
	bool m_bUnused;
	bool m_bIsZoomingOut;
	float m_fZoomTarget;
	bool m_bHasFinished;
	int m_aiUnused2[18];
};

JPOG_ASSERT_SIZE(ATacMapCamera, 0x430);
