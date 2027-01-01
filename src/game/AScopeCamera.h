#pragma once

#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "game/AWorldCamera.h"
#include "toshi/kernel/containers/TManagedPtr.h"

namespace Toshi
{
class TCString;
}

// The view along a gun or a camera with a cursor to aim with, for the mini games (SimJP.exe). Its base position and
// facing can come from a unit; the player looks around from there.
class AScopeCamera : public AWorldCamera
{
public:
	AScopeCamera();
	~AScopeCamera() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnUpdate(float deltaTime) override;

	void InputPushForwards(float amount) override;
	void InputPushBackwards(float amount) override;
	void InputPushRight(float amount) override;
	void InputPushLeft(float amount) override;

	float ConstMaxDistance() const override;
	float ConstMinDistance() const override;
	bool ConstClipToWorld() const override;
	float ConstMinPitch() const override;
	float ConstMaxPitch() const override; // wherever it is during a recoil
	float ConstDefaultDistance() const override;
	float ConstMinAltitude() const override;
	float ConstMaxAltitude() const override;

	const ACamera& operator=(const ACamera& other) override;
	int GetTargetSelectionType() const override;
	void GetTargetRay(Toshi::TVector3& origin, Toshi::TVector3& direction) const override;
	const Toshi::TVector2& GetAimCursorInScreenCoords() const override;

	// Looks in this direction, as far as the bounds allow it.
	virtual void SetFacing(const Toshi::TVector3& direction);
	virtual void GetBaseTargetRay(Toshi::TVector3& origin, Toshi::TVector3& direction) const; // without the recoil

	// How far it can turn from the base, in radians; a horizontal angle that isn't positive is for all around.
	void SetVertBoundAngleDown(float angle);
	void SetVertBoundAngleUp(float angle);
	void SetHorizBoundAngle(float angle);

	void SnapFacingToAimCursor();
	void SetAimToPos(const Toshi::TVector3& position);
	void SnapFacingToBaseFacing();

	// Follows the unit, or only takes its place now.
	void AttachToUnit(AUnit* unit, const Toshi::TCString& locator, bool isFollowed, bool isFacingReset);
	void AttachToUnit(AUnit* unit, int locator, bool isFollowed, bool isFacingReset);
	void StopAttachToUnit();
	void SetBaseFacing(const Toshi::TVector3& direction);
	void SetBasePosition(const Toshi::TVector3& position);

	// Moves the cursor, and the view at the borders; `isView` is for only the view.
	void MoveAim(float x, float y, bool isView);
	void MoveViewFree(float x, float y);
	void LockAimCursor(bool isLocked); // in the middle
	bool IsAimCursorLocked() const;

	void Recoil(float pitch, float time);
	void SetZoomEffect(float zoom);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetCameraFlags() override;
	void UpdateAttachPosition();
	void UpdateFacing();
	void UpdatePosition();
	void ClampCameraFacingToBounds(bool& isYawClamped, bool& isPitchClamped);
	void ClampCameraFacingToBounds();
	void HandleAutoBorderScroll(float deltaTime); // not used
	void SetAimToCentre();

	// Our names. Of the screen of the GUI:
	Toshi::TVector2 m_oAimMin;
	Toshi::TVector2 m_oAimMax;
	Toshi::TVector2 m_oAimCursor;
	float m_fYaw; // from the base
	float m_fPitchOffset;
	Toshi::TVector2 m_oScrollBorder;
	Toshi::TVector3 m_oBasePosition;
	Toshi::TVector3 m_oBaseFacing;
	float m_fMaxYaw;
	float m_fMaxPitchUp;
	float m_fMaxPitchDown;
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
	int m_iLocator; // -1 for the unit's place
	float m_fRecoilPitch;
	float m_fRecoilDuration;
	float m_fRecoilTime; // that is left; -1 for none
	Toshi::TVector2 m_oScrollSpeed;
	Toshi::TVector2 m_oUnused;
	Toshi::TVector2 m_oUnusedScale;
	float m_fUnused;
};

JPOG_ASSERT_SIZE(AScopeCamera, 0x448);
