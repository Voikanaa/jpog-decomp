#include "game/AWorldCamera.h"

#include "game/AConstants.h"
#include "game/AGeom.h"
#include "game/AGeomResults.h"
#include "game/AParkManager.h"
#include "game/APrimShapes.h"
#include "game/AUnit.h"
#include "game/AUnitManager.h"
#include "game/AWallManager.h"
#include "game/GameKernel.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/time/THPTimer.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AWorldCamera, ACamera)

namespace
{

const APrimSphere g_oCollisionSphere(2.0f);

float GetConstant(AConstantTypes::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

void AddContacts(TVector3& offset, const AGeomIntersectResult& result)
{
	for (int i = 0; i < result.GetContactCount(); ++i)
		offset.Add(result.GetContact(i).normal * result.GetContact(i).depth);
}

} // namespace

void jpog::ClipToTerrain(TVector3& position)
{
	const Toshi::THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	TMath::Clip(position.x, 0.0f, static_cast<float>(static_cast<int>(field.GetFieldSizeX()) - 1));
	TMath::Clip(position.z, 0.0f, static_cast<float>(static_cast<int>(field.GetFieldSizeZ()) - 1));
}

const APrim* const AWorldCamera::sm_cpCollisionPrim = &g_oCollisionSphere;
const float AWorldCamera::scm_fAccelerationAngle = TMath::PI / 12.0f;
const float AWorldCamera::scm_fMaxRotationVelocity = TMath::PI * 1.5f;
const float AWorldCamera::scm_fMinPushSpeed = 50.0f;
const float AWorldCamera::scm_fMaxPushSpeed = 100.0f;
const float AWorldCamera::scm_fMinRotateSpeed = 2.0f;
const float AWorldCamera::scm_fMaxRotateSpeed = 2.0f;
const float AWorldCamera::scm_fZoomSpeed = 35.0f;
const float AWorldCamera::scm_fAutoZoomHeightDiffBuffer = 4.0f; // unused
const float AWorldCamera::scm_fCollideDeflectSpeed = 2.0f;
const float AWorldCamera::scm_fDampening = 0.6f;
const float AWorldCamera::scm_fOMDampening = -scm_fDampening + 1.0f;
const bool AWorldCamera::scm_bClipToWorld = true;
const int AWorldCamera::scm_iNumDirections = 4;
const int AWorldCamera::scm_iNumZoomLevels = 3;
const float AWorldCamera::scm_fMinAlt = -9.0f;
const float AWorldCamera::scm_fMaxAlt = -82.0f;

AWorldCamera::AWorldCamera()
    : m_fForwards(0.0f), m_fRight(0.0f), m_fRotate(0.0f), m_fPitch(0.0f), m_fZoom(0.0f), m_fForwardsInput(0.0f),
      m_fRightInput(0.0f), m_fRotateInput(0.0f), m_fPitchInput(0.0f), m_fZoomInput(0.0f),
      m_fFieldOfViewLow(GetConstant(AConstantTypes::WorldCamFOVWhenLow)),
      m_fFieldOfViewHigh(GetConstant(AConstantTypes::WorldCamFOVWhenHigh)),
      m_fLowHeight(-GetConstant(AConstantTypes::WorldCamMinFOVHeight)),
      m_fHighHeight(-GetConstant(AConstantTypes::WorldCamMaxFOVHeight)),
      m_fInverseHeightRange(1.0f / (-m_fLowHeight + m_fHighHeight)), m_pGeom(nullptr),
      m_fIsFieldOfViewInterpolated(1.0f), m_fTerrainOffset(GetConstant(AConstantTypes::WorldCamTerrainOffset)),
      m_fMinDistance(GetConstant(AConstantTypes::WorldCamMinDistance)),
      m_fMaxDistance(GetConstant(AConstantTypes::WorldCamMaxDistance)),
      m_fMinPitch(TMath::PI / 180.0f * GetConstant(AConstantTypes::WorldCamMinPitch)),
      m_fMaxPitch(TMath::PI / 180.0f * GetConstant(AConstantTypes::WorldCamMaxPitch)),
      m_fDefaultDistance(GetConstant(AConstantTypes::WorldCamMinDistance))
{
	SetFocalPoint(START_POSITION, false);
	SetPitch(m_fMinPitch, false);
	SetDistance(m_fMaxDistance, false);
	AWorldCamera::SetCameraFlags();
	m_pGeom = new AGeom(sm_cpCollisionPrim, ATransform(Toshi::TMatrix44::IDENTITY));
}

AWorldCamera::~AWorldCamera()
{
	delete m_pGeom;
}

bool AWorldCamera::OnCreate()
{
	return true;
}

bool AWorldCamera::OnUpdate(float deltaTime)
{
	if (GetFlag(FLAG_ROTATING) || GetFlag(FLAG_MOVING))
	{
		// Keeps the camera above the ground on its way.
		TVector3 position;
		TQuaternion::RotateVector(position, GetDesiredOrientation(), TQuaternion::VEC3_ZERO_ROTATION);
		position.x = position.x * -m_fDistance + GetFocalPoint().x;
		position.z = position.z * -m_fDistance + GetFocalPoint().z;
		position.y = position.y * -m_fDistance + GetFocalPoint().y;
		SetFlag(FLAG_PUSHED_UP, false);
		const float offset = -GetTerrainOffset(position) + position.y;
		TVector3& focalPoint = GetFlag(FLAG_ROTATING) ? m_oDestinationFocalPoint : m_oFocalPoint;
		focalPoint.y += offset;
		ClipFocalPoint(focalPoint);
		m_afEuler[0] = ConstDefaultPitch();
		m_oDestinationOrientation.SetFromEulerYX(m_afEuler);
	}

	m_fForwards = m_fForwardsInput * scm_fOMDampening + m_fForwards * scm_fDampening;
	m_fRight = m_fRightInput * scm_fOMDampening + m_fRight * scm_fDampening;
	m_fRotate = m_fRotateInput * scm_fOMDampening + m_fRotate * scm_fDampening;
	m_fPitch = m_fPitchInput * scm_fOMDampening + m_fPitch * scm_fDampening;
	m_fZoom = m_fZoomInput * scm_fOMDampening + m_fZoom * scm_fDampening;
	if (m_fForwards != 0.0f)
		MoveForwardsHorizontal(m_fForwards);
	if (m_fRight != 0.0f)
		MoveRightHorizontal(m_fRight);
	if (m_fRotate != 0.0f)
		RotateVPRight(m_fRotate);
	if (m_fPitch != 0.0f)
		RotateVPUp(m_fPitch);
	if (std::fabs(m_fZoom) > 0.001f)
		IncreaseDistance(m_fZoom);
	m_fForwardsInput = 0.0f;
	m_fRightInput = 0.0f;
	m_fRotateInput = 0.0f;
	m_fPitchInput = 0.0f;
	m_fZoomInput = 0.0f;

	const bool result = ACamera::OnUpdate(deltaTime);
	if (!GetFlag(FLAG_AUTO_FIELD_OF_VIEW))
	{
		m_fIsFieldOfViewInterpolated = 1.0f;
		return result;
	}

	const float height = GetPosition().y; // negative
	float angle;
	if (m_fLowHeight <= height)
		angle = m_fFieldOfViewLow;
	else if (height <= m_fHighHeight)
		angle = m_fFieldOfViewHigh;
	else
		angle = TMath::LERP(m_fFieldOfViewLow, m_fFieldOfViewHigh, (height + -m_fLowHeight) * m_fInverseHeightRange);
	const float fieldOfView = angle * (TMath::PI / 180.0f);
	if (m_fIsFieldOfViewInterpolated == 0.0f)
	{
		SetFieldOfView(fieldOfView);
		return result;
	}
	const float old = m_fFieldOfView;
	SetFieldOfView(TMath::LERP(old, fieldOfView, 2.0f * deltaTime));
	if (std::fabs(-fieldOfView + old) < 0.001f)
		m_fIsFieldOfViewInterpolated = 0.0f;
	return result;
}

void AWorldCamera::InputPushForwards(float amount)
{
	if (amount != 0.0f)
		m_fForwardsInput = ConstPushSpeed() * amount;
}

void AWorldCamera::InputPushBackwards(float amount)
{
	if (amount != 0.0f)
		m_fForwardsInput = ConstPushSpeed() * -amount;
}

void AWorldCamera::InputPushRight(float amount)
{
	if (amount != 0.0f)
		m_fRightInput = ConstPushSpeed() * amount;
}

void AWorldCamera::InputPushLeft(float amount)
{
	if (amount != 0.0f)
		m_fRightInput = ConstPushSpeed() * -amount;
}

void AWorldCamera::InputPushUp(float)
{
}

void AWorldCamera::InputPushDown(float)
{
}

void AWorldCamera::InputRotateLeft()
{
	m_iDirection = m_iDirection > 0 ? m_iDirection - 1 : scm_iNumDirections - 1;
	SetRotationFromDirection(false);
}

void AWorldCamera::InputRotateLeft(float amount)
{
	if (amount != 0.0f)
		m_fRotateInput = GetRotateSpeed() * -amount;
}

void AWorldCamera::InputRotateRight()
{
	m_iDirection = m_iDirection + 1 < scm_iNumDirections ? m_iDirection + 1 : 0;
	SetRotationFromDirection(true);
}

void AWorldCamera::InputRotateRight(float amount)
{
	if (amount != 0.0f)
		m_fRotateInput = GetRotateSpeed() * amount;
}

void AWorldCamera::InputRotateUp()
{
}

void AWorldCamera::InputRotateUp(float amount)
{
	if (amount != 0.0f)
		m_fPitchInput = amount * 2.0f;
}

void AWorldCamera::InputRotateDown()
{
}

void AWorldCamera::InputRotateDown(float amount)
{
	if (amount != 0.0f)
		m_fPitchInput = -amount * 2.0f;
}

void AWorldCamera::InputZoomIn()
{
	m_iZoomLevel = m_iZoomLevel > 0 ? m_iZoomLevel - 1 : 0;
	SetZoomFromZoomLevel();
}

void AWorldCamera::InputZoomIn(float amount)
{
	InputZoomOut(-amount);
}

void AWorldCamera::InputZoomOut()
{
	m_iZoomLevel = m_iZoomLevel + 1 < scm_iNumZoomLevels ? m_iZoomLevel + 1 : scm_iNumZoomLevels - 1;
	SetZoomFromZoomLevel();
}

// Slower near the ends.
void AWorldCamera::InputZoomOut(float amount)
{
	constexpr float NEAR_MIN = 10.0f;
	constexpr float NEAR_MAX = 15.0f;
	if (amount == 0.0f)
		return;
	const bool isOut = amount > 0.0f;
	const float range = isOut ? NEAR_MAX : NEAR_MIN;
	const float rest = isOut ? -GetDistance() + ConstMaxDistance() : -ConstMinDistance() + GetDistance();
	if (rest < range)
	{
		const float part = rest * (1.0f / range);
		amount = part * part * amount;
	}
	m_fZoomInput = amount * scm_fZoomSpeed + m_fZoomInput;
}

float AWorldCamera::ConstMaxDistance() const
{
	return m_fMaxDistance;
}

float AWorldCamera::ConstMinDistance() const
{
	const float height = -GetFocalPoint().y;
	return m_fMinDistance >= height ? m_fMinDistance : height;
}

bool AWorldCamera::ConstClipToWorld() const
{
	return scm_bClipToWorld;
}

float AWorldCamera::ConstMinPitch() const
{
	return m_fMinPitch;
}

float AWorldCamera::ConstMaxPitch() const
{
	const float part = (-ConstMinDistance() + GetDistance()) / (-ConstMinDistance() + ConstMaxDistance());
	const float range = -ConstMinPitch() + m_fMaxPitch;
	return m_fMaxPitch + -(range * (part * part));
}

float AWorldCamera::ConstDefaultDistance() const
{
	return m_fDefaultDistance;
}

float AWorldCamera::ConstDefaultPitch() const
{
	return ConstMaxPitch();
}

float AWorldCamera::ConstRotationAccelerationAngle() const
{
	return scm_fAccelerationAngle;
}

float AWorldCamera::ConstRotationMaxVelocity() const
{
	return scm_fMaxRotationVelocity;
}

float AWorldCamera::ConstTerrainOffset() const
{
	return m_fTerrainOffset;
}

float AWorldCamera::ConstMinAltitude() const
{
	return scm_fMinAlt;
}

float AWorldCamera::ConstMaxAltitude() const
{
	return scm_fMaxAlt;
}

const ACamera& AWorldCamera::operator=(const ACamera& other)
{
	ACamera::operator=(other);
	SetCameraFlags();
	SetFieldOfView(other.GetFieldOfView());
	TMath::Clip(m_fDestinationDistance, ConstMinDistance(), ConstMaxDistance());
	return *this;
}

const TVector3& AWorldCamera::GetPosition() const
{
	if (GetFlag(FLAG_POSITION_OUTDATED))
	{
		ACamera::GetPosition();
		if (GetFlag(FLAG_ABOVE_TERRAIN))
			m_oPosition.y = GetTerrainOffset(m_oPosition);
	}
	return m_oPosition;
}

void AWorldCamera::ClipFocalPoint(TVector3& position)
{
	static float s_fHeight = 0.0f; // of all cameras, as in the original
	jpog::ClipToTerrain(position);
	if (GetFlag(FLAG_COLLIDE))
	{
		position.y = START_POSITION.y;
		const TVector3 offset = GetCollisionOffset();
		float part = jpog::GetGameKernel()->GetSystemTimer()->GetDelta() * scm_fCollideDeflectSpeed;
		TMath::Clip(part, 0.0f, 1.0f);
		position.Add(offset);
		position.y = (-part + 1.0f) * s_fHeight + position.y * part;
		s_fHeight = position.y;
	}
	SetFlag(FLAG_POSITION_OUTDATED, true);
}

float AWorldCamera::ConstPushSpeed() const
{
	const float part = (-ConstMinDistance() + GetDistance()) / (-ConstMinDistance() + ConstMaxDistance());
	return scm_fMinPushSpeed + part * (-scm_fMinPushSpeed + scm_fMaxPushSpeed);
}

void AWorldCamera::SetCameraFlags()
{
	SetFlag(FLAG_LOCK_DEFAULT_PITCH, true);
	SetFlag(FLAG_ABOVE_TERRAIN, true);
	SetFlag(FLAG_14, true);
	SetFlag(FLAG_18, true);
	SetFlag(FLAG_COLLIDE, true);
	SetFlag(FLAG_IGNORE_TERRAIN, false);
	SetFlag(FLAG_AUTO_FIELD_OF_VIEW, true);
	TVector3 focalPoint = GetFocalPoint();
	focalPoint.y = GetTerrainOffset(focalPoint);
	SetFocalPoint(focalPoint, true);
	SetFlag(FLAG_ABOVE_TERRAIN, true);
}

float AWorldCamera::GetRotateSpeed() const
{
	const float part = (-ConstMinDistance() + GetDistance()) / (-ConstMinDistance() + ConstMaxDistance());
	return TMath::LERP(scm_fMinRotateSpeed, scm_fMaxRotateSpeed, part);
}

void AWorldCamera::SetInterpFovDirect(bool isInterpolated)
{
	m_fIsFieldOfViewInterpolated = isInterpolated ? 1.0f : 0.0f;
}

int AWorldCamera::GetDirection()
{
	return m_iDirection;
}

float AWorldCamera::GetTerrainOffset(const TVector3& position) const
{
	if (GetFlag(FLAG_IGNORE_TERRAIN))
		return position.y;
	constexpr float MARGIN = 0.1f;
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const Toshi::THeightField& field = *terrain.GetHeightField();
	float x = position.x;
	float z = position.z;
	TMath::Clip(x, MARGIN, static_cast<float>(field.GetFieldSizeX()) + -MARGIN);
	TMath::Clip(z, MARGIN, static_cast<float>(field.GetFieldSizeZ()) + -MARGIN);
	float height = -terrain.GetLODHeight(x, z);
	if (height > -0.5f)
		height = 0.5f; // as in the original
	const float limit = ConstTerrainOffset() + height;
	if (position.y > limit)
	{
		m_iFlags |= 1u << FLAG_PUSHED_UP;
		return limit;
	}
	return position.y;
}

TVector3 AWorldCamera::GetCollisionOffset()
{
	TVector3 offset = TVector3::VEC_ZERO;
	if (GetFlag(FLAG_MOVING))
		return offset;
	constexpr float RANGE = 50.0f;
	constexpr unsigned int MAX_UNITS = 10;
	unsigned int count;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    GetPosition(), RANGE, count, false, MAX_UNITS, false, CanCollideWithCamera);
	m_pGeom->SetTranslate(GetPosition());
	m_pGeom->UpdateGeom();

	// The first building that it touches, and all fences.
	AGeomIntersectResult result;
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit& unit = *units[i].m_pUnit;
		if (unit.IsHashExclude() || !unit.IsBuilding())
			continue;
		if (unit.GetCollisionGeom()->FindIntersect(m_pGeom, result))
		{
			AddContacts(offset, result);
			break;
		}
	}
	result.RemoveContacts();
	const AGeom* fences = AParkManager::GetWallManager()->GetCollisionGeom();
	if (fences != nullptr && fences->FindIntersect(m_pGeom, result))
		AddContacts(offset, result);
	return offset;
}

void AWorldCamera::SetRotationFromDirection(bool isClockwise)
{
	const float angle = 2.0f * TMath::PI * static_cast<float>(m_iDirection) / static_cast<float>(scm_iNumDirections);
	SetRotation(-TMath::PI + angle, true, isClockwise);
}

void AWorldCamera::SetZoomFromZoomLevel()
{
	const float range = -ConstMinDistance() + ConstMaxDistance();
	const float part = static_cast<float>(m_iZoomLevel) / static_cast<float>(scm_iNumZoomLevels - 1);
	SetDistance(ConstMinDistance() + range * (part * part), true);
}

bool AWorldCamera::CanCollideWithCamera(AUnit* unit)
{
	return unit != nullptr && unit->IsBuilding();
}

// As in the original a level that is too high becomes 3, one more than the highest.
void AWorldCamera::SetZoomLevel(int level)
{
	m_iZoomLevel = level >= scm_iNumZoomLevels ? scm_iNumZoomLevels : level < 0 ? 0 : level;
	SetZoomFromZoomLevel();
}

int AWorldCamera::GetZoomLevel()
{
	return m_iZoomLevel;
}
