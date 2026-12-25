#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AGameState.h"
#include "toshi/kernel/math/TVector3.h"

// A state in which the player moves the camera (SimJP.exe): with the keys, with the mouse while a modifier key is down,
// with a controller's sticks, or with the pointer at the edges of the screen.
class AScrollingState : public AGameState
{
public:
	AScrollingState();
	~AScrollingState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;

	// All are allowed at first.
	void SetAllowRotate(bool isAllowed);
	void SetAllowZoom(bool isAllowed);
	void SetAllowTranslate(bool isAllowed);
	// Keeps the camera's focal point near a place when the player moves it.
	void LockToCenter(const Toshi::TVector3& center, float radius);
	void DisableLockToCenter();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void ClampCameraFocal();

	bool m_bAllowTranslate = true;
	bool m_bAllowZoom = true;
	bool m_bAllowRotate = true;
	Toshi::TVector3 m_vCenter;
	float m_fRadius;
	bool m_bLockedToCenter = false;
	int m_iUnused = 0; // our name; the original never sets it
};

JPOG_ASSERT_SIZE(AScrollingState, 0x64);
