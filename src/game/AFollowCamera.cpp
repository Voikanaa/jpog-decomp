#include "game/AFollowCamera.h"

#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/AUnit.h"
#include "game/AUnitSelection.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AFollowCamera, AWorldCamera)

namespace
{

constexpr unsigned int TRAIT_CAMERA_DISTANCE = 9;

AUnit* GetSelectedUnit()
{
	return AParkManager::GetUnitSelection()->GetSelectedUnit();
}

// An angle of Constant.ini.
float GetAngle(AConstantTypes::eFloatConstants constant)
{
	return TMath::PI / 180.0f * AConstants::GetFloatConstant(constant);
}

float GetRotationOf(const TVector3& facing)
{
	TVector2 direction(facing.x, facing.z);
	direction.Normalise();
	const float y = TVector2::DotProduct(TVector2::VEC_POSY, direction);
	const float x = TVector2::CrossProduct(direction, TVector2::VEC_POSY);
	return static_cast<float>(std::atan2(static_cast<double>(x), static_cast<double>(y)));
}

} // namespace

AFollowCamera::AFollowCamera()
    : m_iUnitID(0), m_fPitchAngle(0.0f), m_fForwardsOffset(0.0f), m_fMinLockRotation(0.0f), m_fMaxLockRotation(0.0f),
      m_fMaxLockPitch(0.0f), m_fMinLockPitch(0.0f), m_bHasTurned(false), m_bIsHorizLocked(false),
      m_bIsVertLocked(false), m_bIsLockOffset(false), m_fLockOffset(0.0f)
{
	SetDefaultValues();
	SetFlag(FLAG_7, true);
	SetFlag(FLAG_12, false);
	const float minPitch = GetAngle(AConstantTypes::FollowCamMinPitch);
	const float maxPitch = GetAngle(AConstantTypes::FollowCamMaxPitch);
	m_fPitchAngle = minPitch + (-minPitch + maxPitch) * 0.25f;
}

AFollowCamera::~AFollowCamera() = default;

bool AFollowCamera::OnUpdate(float deltaTime)
{
	AUnit* unit = GetSelectedUnit();
	if (unit == nullptr)
		return AWorldCamera::OnUpdate(deltaTime);

	TVector3 target;
	AUnitSelection::GetExactUnitPosition(unit, target);
	target.Add(unit->GetSteer().GetFacingDir() * m_fForwardsOffset);
	if (unit->GetUID() != m_iUnitID)
	{
		SetFocalPoint(target, true);
		SetFollowDistance();
	}
	else if (GetFlag(FLAG_MOVING))
	{
		constexpr float MAX_POSITION = 1000.0f;
		TMath::Clip(target.x, 0.0f, MAX_POSITION);
		TMath::Clip(target.z, 0.0f, MAX_POSITION);
		m_oDestinationFocalPoint = target;
	}
	else
	{
		SetFocalPoint(target, false);
	}

	// Rises slowly over the ground.
	TVector3 position;
	TQuaternion::RotateVector(position, GetDesiredOrientation(), TQuaternion::VEC3_ZERO_ROTATION);
	position.x = position.x * -m_fDistance + GetFocalPoint().x;
	position.z = position.z * -m_fDistance + GetFocalPoint().z;
	position.y = position.y * -m_fDistance + GetFocalPoint().y;
	m_fPitchAngle = -((-GetTerrainOffset(position) + position.y) * deltaTime * 0.15f) + m_fPitchAngle;
	m_iUnitID = unit->GetUID();

	if (m_bIsHorizLocked)
	{
		float rotation = GetRotationOf(unit->GetSteer().GetFacingDir());
		if (!m_bHasTurned)
			SetRotation(rotation, true, false);
		m_bHasTurned = true;
		const float current = GetRotation();
		if (m_bIsLockOffset)
			rotation = m_fLockOffset + rotation;
		float difference = TMath::GetAngleDifference(current, rotation);
		bool isOutside = true;
		if (difference < m_fMinLockRotation)
			difference = m_fMinLockRotation;
		else if (difference > m_fMaxLockRotation)
			difference = m_fMaxLockRotation;
		else
			isOutside = false;
		const float nearest = -difference + rotation;
		if (GetFlag(FLAG_SMOOTH_LOCK))
			SetRotation(TMath::LERP(nearest, rotation, 0.2f), false, false);
		else if (isOutside)
			SetRotation(nearest, false, false);
	}

	if (m_bIsVertLocked)
	{
		m_fPitchAngle = (m_fMaxLockPitch + m_fMinLockPitch) / 2.0f;
		const float height = unit->GetSteer().GetPosition().y;
		SetAltitude(static_cast<float>(std::sin(static_cast<double>(GetPitch()))) * GetDistance() + height, false);
	}
	return AWorldCamera::OnUpdate(deltaTime);
}

void AFollowCamera::SetFollowDistance()
{
	if (GetSelectedUnit() == nullptr)
		return;
	float distance = GetDesiredDist();
	TMath::Clip(distance, ConstMinDistance(), ConstMaxDistance());
	SetDistance(distance, true);
}

void AFollowCamera::InputPushForwards(float amount)
{
	InputPushBackwards(-amount);
}

// Slower near the ends.
void AFollowCamera::InputPushBackwards(float amount)
{
	static float s_fPitchSpeed = 0.0f; // of all cameras, as in the original
	const float range = TMath::PI / 180.0f * 30.0f;
	const float minPitch = GetAngle(AConstantTypes::FollowCamMinPitch);
	const float maxPitch = GetAngle(AConstantTypes::FollowCamMaxPitch);
	const float rest = amount > 0.0f ? -m_fPitchAngle + maxPitch : -minPitch + m_fPitchAngle;
	if (rest < range)
	{
		const float part = rest * (1.0f / range);
		amount = amount * (part * part);
	}
	s_fPitchSpeed = amount * 2.0f * scm_fOMDampening + s_fPitchSpeed * scm_fDampening;
	m_fPitchAngle += s_fPitchSpeed;
	TMath::Clip(m_fPitchAngle, minPitch, maxPitch);
	if (GetFlag(FLAG_ROTATING))
	{
		m_afEuler[0] = m_fPitchAngle;
		m_oDestinationOrientation.SetFromEulerYX(m_afEuler);
	}
}

void AFollowCamera::InputPushRight(float amount)
{
	InputPushLeft(-amount);
}

void AFollowCamera::InputPushLeft(float amount)
{
	if (m_bIsLockOffset)
		m_fLockOffset = amount + m_fLockOffset;
	AWorldCamera::InputRotateLeft(amount);
}

void AFollowCamera::InputPushUp(float)
{
}

void AFollowCamera::InputPushDown(float)
{
}

void AFollowCamera::InputRotateLeft(float amount)
{
	InputRotateRight(-amount);
}

void AFollowCamera::InputRotateRight(float amount)
{
	if (m_bIsLockOffset)
		m_fLockOffset = amount + m_fLockOffset;
	AWorldCamera::InputRotateRight(amount);
}

void AFollowCamera::InputZoomIn(float amount)
{
	InputZoomOut(-amount);
}

// Slower near the ends.
void AFollowCamera::InputZoomOut(float amount)
{
	constexpr float NEAR_MIN = 9.0f;
	constexpr float NEAR_MAX = 13.0f;
	const bool isOut = amount > 0.0f;
	const float range = isOut ? NEAR_MAX : NEAR_MIN;
	const float rest = isOut ? -GetDistance() + ConstMaxDistance() : -ConstMinDistance() + GetDistance();
	if (rest < range)
	{
		const float part = rest * (1.0f / range);
		amount = part * part * amount;
	}
	m_fZoomInput = amount * scm_fZoomSpeed;
}

float AFollowCamera::ConstMaxDistance() const
{
	return ConstMinDistance() + AConstants::GetFloatConstant(AConstantTypes::FollowCamMaxDistanceOffset);
}

float AFollowCamera::ConstMinDistance() const
{
	const AUnit* unit = GetSelectedUnit();
	return unit != nullptr ? unit->GetTrait(TRAIT_CAMERA_DISTANCE) : AWorldCamera::ConstMinDistance();
}

float AFollowCamera::ConstMinPitch() const
{
	return m_bIsVertLocked ? -TMath::PI / 2.0f : m_fMinPitch;
}

float AFollowCamera::ConstMaxPitch() const
{
	return m_bIsVertLocked ? 0.0f : m_fPitchAngle;
}

float AFollowCamera::ConstDefaultPitch() const
{
	return m_fPitchAngle;
}

float AFollowCamera::ConstMinAltitude() const
{
	const AUnit* unit = GetSelectedUnit();
	return unit != nullptr ? -unit->GetTrait(TRAIT_CAMERA_DISTANCE) + 2.0f : -9.0f;
}

const ACamera& AFollowCamera::operator=(const ACamera& other)
{
	AWorldCamera::operator=(other);
	SetFlag(FLAG_12, false);
	SetFlag(FLAG_NO_ZOOM_OUT, false);
	SetDistance(GetDesiredDist(), true);
	return *this;
}

// Unlike AWorldCamera's, it can be in buildings.
void AFollowCamera::ClipFocalPoint(TVector3& position)
{
	jpog::ClipToTerrain(position);
}

void AFollowCamera::SetForwardsOffsetHack(float offset)
{
	m_fForwardsOffset = offset;
}

void AFollowCamera::RotationLockAsOffset(bool isOffset)
{
	m_bIsLockOffset = isOffset;
	m_fLockOffset = 0.0f;
}

void AFollowCamera::LockHorizAngle(float min, float max, bool isSmooth)
{
	SetFlag(FLAG_SMOOTH_LOCK, isSmooth);
	m_bIsHorizLocked = true;
	m_fMinLockRotation = min;
	m_fMaxLockRotation = max;
}

void AFollowCamera::LockVertAngle(float max, float min)
{
	SetFlag(FLAG_7, false);
	m_bIsVertLocked = true;
	m_fMaxLockPitch = max;
	m_fMinLockPitch = min;
}

void AFollowCamera::UnlockHorizAngle()
{
	m_bIsHorizLocked = false;
	SetFlag(FLAG_SMOOTH_LOCK, false);
}

void AFollowCamera::UnlockVertAngle()
{
	m_bIsVertLocked = false;
}

float AFollowCamera::GetDesiredDist() const
{
	return ConstMaxDistance();
}

float AFollowCamera::GetVertMaxLockAngle()
{
	return m_fMaxLockPitch;
}

float AFollowCamera::GetVertMinLockAngle()
{
	return m_fMaxLockPitch;
}

void AFollowCamera::CalcCameraParameters(AUnit* unit, float rotation, float pitch, TVector3& position,
                                         TQuaternion& orientation, float forwards, float distance)
{
	const TVector3 facing = unit->GetSteer().GetFacingDir();
	orientation.SetFromEulerRollPitchYaw(pitch, GetRotationOf(facing) + rotation, 0.0f);
	TVector3 direction;
	TQuaternion::RotateVector(direction, orientation, TQuaternion::VEC3_ZERO_ROTATION);
	direction.Multiply(unit->GetTrait(TRAIT_CAMERA_DISTANCE) +
	                   AConstants::GetFloatConstant(AConstantTypes::FollowCamMaxDistanceOffset) + distance);
	position = unit->GetSteer().GetPosition() + facing * forwards - direction;
}
