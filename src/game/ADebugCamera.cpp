#include "game/ADebugCamera.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADebugCamera, ACamera)

const float ADebugCamera::scm_fAccelerationAngle = TMath::PI / 8.0f;
const float ADebugCamera::PUSH_SPEED = 20.0f;
const float ADebugCamera::ROTATE_SPEED = 1.0f;
const float ADebugCamera::ZOOM_SPEED = 10.0f;
const float ADebugCamera::scm_fMaxRotationVelocity = 1.5f;

namespace
{

// `speed` on the ground, and more above it.
float GetPushSpeed(const ACamera& camera, float speed)
{
	constexpr float MIN_SPEED = 3.0f;
	const float result = -camera.GetFocalPoint().y + speed;
	return result >= MIN_SPEED ? result : MIN_SPEED;
}

} // namespace

ADebugCamera::ADebugCamera()
{
	SetDefaultValues();
	ADebugCamera::SetCameraFlags();
}

ADebugCamera::ADebugCamera(const ADebugCamera& other) = default;

ADebugCamera::~ADebugCamera() = default;

bool ADebugCamera::OnCreate()
{
	return true;
}

void ADebugCamera::InputPushForwards(float amount)
{
	MoveForwardsHorizontal(GetPushSpeed(*this, PUSH_SPEED) * amount);
}

void ADebugCamera::InputPushBackwards(float amount)
{
	MoveForwardsHorizontal(GetPushSpeed(*this, PUSH_SPEED) * -amount);
}

void ADebugCamera::InputPushRight(float amount)
{
	MoveRightHorizontal(GetPushSpeed(*this, PUSH_SPEED) * amount);
}

void ADebugCamera::InputPushLeft(float amount)
{
	MoveRightHorizontal(GetPushSpeed(*this, PUSH_SPEED) * -amount);
}

void ADebugCamera::InputPushUp(float amount)
{
	MoveUp((-GetFocalPoint().y + PUSH_SPEED) *
	       amount); // Quirk `debug-camera-speed`: without the lowest speed, as in the original
}

void ADebugCamera::InputPushDown(float amount)
{
	MoveUp(GetPushSpeed(*this, PUSH_SPEED) * -amount);
}

void ADebugCamera::InputRotateLeft(float amount)
{
	RotateVPRight(-amount * ROTATE_SPEED);
}

void ADebugCamera::InputRotateRight(float amount)
{
	RotateVPRight(amount * ROTATE_SPEED);
}

void ADebugCamera::InputRotateUp(float amount)
{
	RotateVPUp(amount * ROTATE_SPEED);
}

void ADebugCamera::InputRotateDown(float amount)
{
	RotateVPUp(-amount * ROTATE_SPEED);
}

void ADebugCamera::InputZoomIn(float amount)
{
	IncreaseDistance(-amount * ZOOM_SPEED);
}

void ADebugCamera::InputZoomOut(float amount)
{
	IncreaseDistance(amount * ZOOM_SPEED);
}

float ADebugCamera::ConstMaxDistance() const
{
	return 300.0f;
}

float ADebugCamera::ConstMinDistance() const
{
	return 50.0f;
}

bool ADebugCamera::ConstClipToWorld() const
{
	return false;
}

float ADebugCamera::ConstMinPitch() const
{
	return -TMath::PI * 0.5f + 0.2f;
}

float ADebugCamera::ConstMaxPitch() const
{
	return -TMath::PI * 0.1f;
}

float ADebugCamera::ConstDefaultDistance() const
{
	return ConstMinDistance();
}

float ADebugCamera::ConstDefaultPitch() const
{
	return -TMath::PI / 6.0f;
}

float ADebugCamera::ConstRotationAccelerationAngle() const
{
	return scm_fAccelerationAngle;
}

float ADebugCamera::ConstRotationMaxVelocity() const
{
	return scm_fMaxRotationVelocity;
}

float ADebugCamera::ConstTerrainOffset() const
{
	return -4.0f;
}

float ADebugCamera::ConstMinAltitude() const
{
	return -100.0f;
}

float ADebugCamera::ConstMaxAltitude() const
{
	return -30.0f;
}

const ACamera& ADebugCamera::operator=(const ACamera&)
{
	SetCameraFlags();
	return *this;
}

ADebugCamera& ADebugCamera::operator=(const ADebugCamera& other)
{
	ACamera::operator=(other);
	return *this;
}

void ADebugCamera::SetCameraFlags()
{
	SetFlag(FLAG_LOCK_DEFAULT_PITCH, false);
}
