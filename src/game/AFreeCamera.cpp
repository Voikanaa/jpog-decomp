#include "game/AFreeCamera.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AFreeCamera, AWorldCamera)

const float AFreeCamera::scm_fFreeMinPitch = -TMath::PI;
const float AFreeCamera::scm_fFreeMaxPitch = TMath::PI;
const float AFreeCamera::scm_fFreeMinDistance = 0.0f;
const float AFreeCamera::scm_fFreeMaxDistance = 1.1f;
const float AFreeCamera::scm_fFreeMinAlt = -0.0f;
const float AFreeCamera::scm_fFreeMaxAlt = -82.0f;

namespace
{

constexpr float PUSH_SPEED = 100.0f;
constexpr float ROTATE_SPEED = 2.0f;

} // namespace

AFreeCamera::AFreeCamera() : m_bIsHeightLocked(false)
{
	SetDefaultValues();
	SetFlag(FLAG_LOCK_DEFAULT_PITCH, false);
	SetFlag(FLAG_7, false);
	SetFlag(FLAG_12, false);
	SetFlag(FLAG_NO_ZOOM_OUT, false);
	SetFlag(FLAG_COLLIDE, false);
}

AFreeCamera::~AFreeCamera() = default;

bool AFreeCamera::OnCreate()
{
	return true;
}

void AFreeCamera::InputPushForwards(float amount)
{
	if (m_bIsHeightLocked)
	{
		MoveForwardsHorizontal(PUSH_SPEED * amount);
		return;
	}
	TVector3 direction;
	TQuaternion::RotateVector(direction, GetDesiredOrientation(), TQuaternion::VEC3_ZERO_ROTATION);
	TVector3 focalPoint = GetFocalPoint();
	focalPoint.Add(direction * (PUSH_SPEED * amount));
	SetFocalPoint(focalPoint, false);
}

void AFreeCamera::InputPushBackwards(float amount)
{
	if (m_bIsHeightLocked)
		MoveForwardsHorizontal(-amount * PUSH_SPEED);
	else
		InputPushForwards(-amount);
}

void AFreeCamera::InputPushRight(float amount)
{
	MoveRightHorizontal(amount * PUSH_SPEED);
}

void AFreeCamera::InputPushLeft(float amount)
{
	MoveRightHorizontal(-amount * PUSH_SPEED);
}

void AFreeCamera::InputPushUp(float)
{
}

void AFreeCamera::InputPushDown(float)
{
}

void AFreeCamera::InputRotateLeft()
{
	InputRotateLeft(1.0f);
}

void AFreeCamera::InputRotateLeft(float amount)
{
	RotateVPRight(-amount * ROTATE_SPEED);
}

void AFreeCamera::InputRotateRight()
{
	InputRotateRight(1.0f);
}

void AFreeCamera::InputRotateRight(float amount)
{
	RotateVPRight(amount * ROTATE_SPEED);
}

void AFreeCamera::InputRotateUp()
{
	InputRotateUp(1.0f);
}

void AFreeCamera::InputRotateUp(float amount)
{
	RotateVPUp(amount * ROTATE_SPEED);
}

void AFreeCamera::InputRotateDown()
{
	InputRotateDown(1.0f);
}

void AFreeCamera::InputRotateDown(float amount)
{
	RotateVPUp(-amount * ROTATE_SPEED);
}

void AFreeCamera::InputZoomIn()
{
	InputZoomIn(1.0f);
}

void AFreeCamera::InputZoomIn(float amount)
{
	InputRotateDown(amount);
}

void AFreeCamera::InputZoomOut()
{
	InputZoomOut(1.0f);
}

void AFreeCamera::InputZoomOut(float amount)
{
	InputRotateUp(amount);
}

float AFreeCamera::ConstMaxDistance() const
{
	return scm_fFreeMaxDistance;
}

float AFreeCamera::ConstMinDistance() const
{
	return scm_fFreeMinDistance;
}

float AFreeCamera::ConstMinPitch() const
{
	return scm_fFreeMinPitch;
}

float AFreeCamera::ConstMaxPitch() const
{
	return scm_fFreeMaxPitch;
}

float AFreeCamera::ConstDefaultDistance() const
{
	return scm_fFreeMaxPitch; // as in the original
}

float AFreeCamera::ConstMinAltitude() const
{
	return scm_fFreeMinAlt;
}

float AFreeCamera::ConstMaxAltitude() const
{
	return scm_fFreeMaxAlt;
}

const ACamera& AFreeCamera::operator=(const ACamera& other)
{
	AWorldCamera::operator=(other);
	SetFlag(FLAG_ROTATING, false);
	SetFlag(FLAG_LOCK_DEFAULT_PITCH, false);
	SetFlag(FLAG_ZOOMING, false);
	SetFlag(FLAG_MOVING, false);
	SetFlag(FLAG_7, false);
	SetFlag(FLAG_12, false);
	SetFlag(FLAG_NO_ZOOM_OUT, false);
	SetFlag(FLAG_COLLIDE, false);
	return *this;
}

const TQuaternion& AFreeCamera::GetOrientation() const
{
	return m_oDesiredOrientation;
}

void AFreeCamera::SetFacing(const TVector3& direction)
{
	ACamera::SetFacing(direction);
}

void AFreeCamera::SetLockHeight(bool isLocked)
{
	m_bIsHeightLocked = isLocked;
}
