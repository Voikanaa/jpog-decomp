#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

class ASaveData;
class AUnit;

// A camera (SimJP.exe): it looks at a focal point from a distance, and moves there smoothly. As everywhere in the game,
// up is a negative y.
class ACamera : public Toshi::TTask
{
public:
	enum FLAGS : int // our names
	{
		// What is still moving to its destination.
		FLAG_MOVING = 0,
		FLAG_ZOOMING = 1,
		FLAG_ROTATING = 2,
		FLAG_CENTRE_MOVING = 3,
		FLAG_4 = 4,
		FLAG_5 = 5,
		FLAG_LOCK_DEFAULT_PITCH = 6,
		FLAG_7 = 7,
		FLAG_ABOVE_TERRAIN = 8,
		FLAG_PUSHED_UP = 9, // by the terrain
		FLAG_SHAKE = 10,
		FLAG_IGNORE_TERRAIN = 11,
		FLAG_12 = 12,
		FLAG_NO_ZOOM_OUT = 13,
		FLAG_14 = 14,
		FLAG_EULER_OUTDATED = 15,    // the angles, which follow from the orientation
		FLAG_POSITION_OUTDATED = 16, // which follows from the focal point
		FLAG_AIM_LOCKED = 17,        // of AScopeCamera
		FLAG_18 = 18,
		FLAG_WIDE_SCREEN = 19,
		FLAG_SMOOTH_LOCK = 20, // of AFollowCamera
		FLAG_COLLIDE = 21,     // the focal point stays out of buildings and fences
		FLAG_AUTO_FIELD_OF_VIEW = 22
	};

	// Something that shakes the camera, such as a dinosaur's steps. The names are ours.
	struct AShakeData
	{
		Toshi::TVector3 position;
		float range;
		float strength;
		float duration; // seconds
		float decay;    // after that; each second. In AddShake's parameter, how long that takes.
	};

	ACamera();
	~ACamera() override;

	Toshi::TClass& GetClass() const override;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	virtual void GotoMaxHeight();
	virtual void CopyFromPrevious(ACamera& camera);
	virtual AUnit* GetFollowUnit(); // null
	virtual void SetFollowDistance();
	virtual void StopAllInterpolations(); // goes to all destinations

	virtual void InputPushForwards(float amount);
	virtual void InputPushBackwards(float amount);
	virtual void InputPushRight(float amount);
	virtual void InputPushLeft(float amount);
	virtual void InputPushUp(float amount);
	virtual void InputPushDown(float amount);
	virtual void InputRotateLeft(float amount);
	virtual void InputRotateLeft();
	virtual void InputRotateRight(float amount);
	virtual void InputRotateRight();
	virtual void InputRotateUp(float amount);
	virtual void InputRotateUp();
	virtual void InputRotateDown(float amount);
	virtual void InputRotateDown();
	virtual void InputZoomIn(float amount);
	virtual void InputZoomIn();
	virtual void InputZoomOut(float amount);
	virtual void InputZoomOut();
	virtual void InputShake(const AShakeData& shake);
	virtual void AddShake(const AShakeData& shake, bool isDecaySpeed); // the decay is a speed already
	virtual void UpdateShake(float deltaTime);

	virtual float ConstMaxDistance() const = 0;
	virtual float ConstMinDistance() const = 0;
	virtual bool ConstClipToWorld() const = 0;
	virtual float ConstMinPitch() const = 0;
	virtual float ConstMaxPitch() const = 0;
	virtual float ConstDefaultDistance() const = 0;
	virtual float ConstDefaultPitch() const = 0;
	virtual float ConstRotationAccelerationAngle() const = 0;
	virtual float ConstRotationMaxVelocity() const = 0;
	virtual float ConstTerrainOffset() const = 0;
	virtual float ConstMinAltitude() const = 0;
	virtual float ConstMaxAltitude() const = 0;

	// Takes over where the other camera is, and moves on from there.
	virtual const ACamera& operator=(const ACamera& other);
	virtual const Toshi::TVector3& GetPosition() const;
	virtual const Toshi::TQuaternion& GetOrientation() const; // with the shaking
	virtual int GetTargetSelectionType() const;
	virtual void GetTargetPosition(Toshi::TVector3& position) const;
	virtual void GetTargetRay(Toshi::TVector3& origin, Toshi::TVector3& direction) const;
	virtual const Toshi::TVector2& GetAimCursorInScreenCoords() const;
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	void SetIgnoreTerrain(bool isIgnored);
	void SetWideScreenMode(bool isWideScreen);
	void SetAutoFieldOfView(bool isAuto);
	void EnableShaking(bool isEnabled) { SetFlag(FLAG_SHAKE, isEnabled); } // our names, also the next
	void StopMoving() { SetFlag(FLAG_MOVING, false); }                     // of the focal point
	float GetFieldOfView() const;
	void SetFieldOfView(float angle);
	void SetFieldOfViewDegrees(float angle);

	// With `isSmooth` the camera moves there.
	void SetFocalPoint(const Toshi::TVector3& position, bool isSmooth);
	void SetProjectionCentre(float x, float y, bool isSmooth); // (0.5, 0.5) is the middle of the screen
	void SetRotation(float rotation, bool isSmooth, bool isClockwise);
	void SetDistance(float distance, bool isSmooth);
	void SetAltitude(float altitude, bool isSmooth); // does nothing
	void SetPitch(float pitch, bool isSmooth);
	void SetFacing(const Toshi::TVector3& direction);
	void SetFacing(const Toshi::TQuaternion& orientation);
	float GetRotation();
	float GetPitch();
	float GetDistance() const;
	float GetProjectionCentreX() const;
	float GetProjectionCentreY() const;
	const Toshi::TVector3& GetFocalPoint() const;
	void GetFacing(Toshi::TQuaternion& orientation);
	void GetFacing(Toshi::TVector3& direction) const;
	void GetHorizontalRight(Toshi::TVector3& direction) const;
	void GetHorizontalForward(Toshi::TVector3& direction) const;

	// The black bars in cutscenes: a tenth of the screen's height, or 0.
	float GetWideScreenMargin() const;
	float GetWideScreenMarginInGuiCoords() const;
	static void TSTDCALL GetGuiScreenSize(Toshi::TVector2& size);
	static void TSTDCALL GetRenderScreenSize(Toshi::TVector2& size);
	static void TSTDCALL ConvertGuiScreenToRenderScreen(const Toshi::TVector2& gui, Toshi::TVector2& render);
	static void TSTDCALL ConvertRenderScreenToGuiScreen(const Toshi::TVector2& render, Toshi::TVector2& gui);

	static const Toshi::TVector3 START_POSITION;
	static const float DEFAULT_FIELDOFVIEW;
	static const float FOCALPOINT_INTERP_TIME;
	static const float DISTANCE_INTERP_TIME;
	static const float ALTITUDE_INTERP_TIME;
	static const float OO_PROJCENTRE_TIME; // one over it
	static const float ORIENTATION_INTERP_TIME;

	static Toshi::TClass m_sClass;

protected:
	ACamera(const ACamera& other);

	virtual void ClipFocalPoint(Toshi::TVector3& position);

	void SetFlag(FLAGS flag, bool isSet);
	bool GetFlag(FLAGS flag) const;
	void SetFPAboveTerrain(bool isAbove);
	void SetLockDefaultPitch(bool isLocked);
	void SetDefaultValues();
	void SetRotationDirect(float rotation);
	void SetPitchDirect(float pitch);
	void MoveForwardsHorizontal(float amount);
	void MoveRightHorizontal(float amount);
	void MoveUp(float amount);
	void IncreaseDistance(float amount);
	void RotateVPUp(float angle);
	void RotateVPRight(float angle);
	void InterpolateFocalPoint(float deltaTime);
	void InterpolateDistance(float deltaTime);
	void InterpolateProjectionCentre(float deltaTime);
	// The pitch for seeing a place from `from`, as far as the camera can.
	float GetPitchToPosition(const Toshi::TVector3& position, const Toshi::TVector3& from) const;
	const Toshi::TVector3& GetDesiredPosition() const; // without the terrain
	const Toshi::TQuaternion& GetDesiredOrientation() const;

	static constexpr int MAX_SHAKES = 20;

	float m_fDistance; // from the focal point
	Toshi::TVector3 m_oDestinationFocalPoint;
	float m_fDestinationDistance;
	float m_afEulerShake[3];
	int m_iZoomLevel;
	int m_iDirection;
	mutable Toshi::TVector3 m_oPosition; // see GetPosition
	mutable unsigned int m_iFlags;
	Toshi::TQuaternion m_oDesiredOrientation; // without the shaking
	mutable Toshi::TQuaternion m_oActualOrientation;
	Toshi::TQuaternion m_oDestinationOrientation;
	Toshi::TQuaternion m_oStartOrientation;
	float m_fOrientationInterp;
	mutable Toshi::TVector3 m_oDesiredPosition;
	Toshi::TVector3 m_oActualPosition; // unused
	float m_fDesiredProjectionCentreX; // unused
	float m_fActualProjectionCentreX;
	float m_fDesiredProjectionCentreY; // unused
	float m_fActualProjectionCentreY;
	float m_fDestinationProjectionCentreX;
	float m_fDestinationProjectionCentreY;
	float m_fStartProjectionCentreX;
	float m_fStartProjectionCentreY;
	float m_fProjectionCentreInterp;
	Toshi::TVector3 m_oFocalPoint;
	int m_aiUnused[3];
	Toshi::TVector3 m_oStartFocalPoint;
	float m_afEuler[3]; // pitch, rotation and roll
	float m_afStartEuler[3];
	float m_fStartDistance;
	float m_fStartAltitude;
	// How much of each movement is done, from 0 to 1.
	float m_fFocalPointInterp;
	float m_fDistanceInterp;
	float m_fRotationInterp;
	float m_fPitchInterp;
	float m_fRotationVelocity;
	float m_fFieldOfView;
	int m_iUnused;
	AShakeData m_aShakes[MAX_SHAKES];
	int m_iNumShakes;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(ACamera, 0x370);
