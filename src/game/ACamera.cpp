#include "game/ACamera.h"

#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AVibrationManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TTask;
using Toshi::TVector2;
using Toshi::TVector3;
using Toshi::TVector4;

JPOG_DEFINE_NO_STATICS(ACamera)
JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(ACamera, TTask, 0x10001)

TObject* ACamera::CreateObject()
{
	return nullptr;
}

TObject* ACamera::CreateObjectInPlace(void*)
{
	return nullptr;
}

const TVector3 ACamera::START_POSITION(500.0f, -7.0f, 500.0f);
const float ACamera::DEFAULT_FIELDOFVIEW = TMath::PI / 180.0f * 45.0f;
const float ACamera::FOCALPOINT_INTERP_TIME = 0.8f;
const float ACamera::DISTANCE_INTERP_TIME = 0.4f;
const float ACamera::ALTITUDE_INTERP_TIME = 0.4f;
const float ACamera::OO_PROJCENTRE_TIME = 1.6666666f;
const float ACamera::ORIENTATION_INTERP_TIME = 0.6f;

namespace
{

// The part of a shake that arrives at a distance.
float GetAttenuation(float distanceSquared, float rangeSquared)
{
	return -(distanceSquared / rangeSquared) + 1.0f;
}

} // namespace

ACamera::ACamera()
    : m_fDistance(0.0f), m_oDestinationFocalPoint(TVector3::VEC_ZERO), m_fDestinationDistance(0.0f),
      m_afEulerShake{0.0f, 0.0f, 0.0f}, m_iZoomLevel(1), m_iDirection(0), m_oPosition(TVector3::VEC_ZERO), m_iFlags(0),
      m_oDesiredOrientation(TQuaternion::IDENTITY), m_oActualOrientation(TQuaternion::IDENTITY),
      m_oDestinationOrientation(TQuaternion::IDENTITY), m_oStartOrientation(TQuaternion::IDENTITY),
      m_fOrientationInterp(0.0f), m_oDesiredPosition(TVector3::VEC_ZERO), m_oActualPosition(TVector3::VEC_ZERO),
      m_fDesiredProjectionCentreX(0.5f), m_fActualProjectionCentreX(0.5f), m_fDesiredProjectionCentreY(0.5f),
      m_fActualProjectionCentreY(0.5f), m_fDestinationProjectionCentreX(0.5f), m_fDestinationProjectionCentreY(0.5f),
      m_fStartProjectionCentreX(0.5f), m_fStartProjectionCentreY(0.5f), m_fProjectionCentreInterp(0.0f),
      m_oFocalPoint(START_POSITION), m_aiUnused{0, 0, 0}, m_oStartFocalPoint(TVector3::VEC_ZERO),
      m_afEuler{0.0f, 0.0f, 0.0f}, m_afStartEuler{0.0f, 0.0f, 0.0f}, m_fStartDistance(0.0f), m_fStartAltitude(0.0f),
      m_fFocalPointInterp(0.0f), m_fDistanceInterp(0.0f), m_fRotationInterp(0.0f), m_fPitchInterp(0.0f),
      m_fRotationVelocity(0.0f), m_fFieldOfView(DEFAULT_FIELDOFVIEW), m_iUnused(0), m_iNumShakes(0)
{
	SetFlag(FLAG_EULER_OUTDATED, true);
	SetFlag(FLAG_SHAKE, true);
	SetFlag(FLAG_POSITION_OUTDATED, true);
	SetFlag(FLAG_AUTO_FIELD_OF_VIEW, true);
}

// As in the original this can't work, because `operator=` calls pure virtual functions. Nothing copies cameras.
ACamera::ACamera(const ACamera& other) : TTask()
{
	ACamera::operator=(other);
}

ACamera::~ACamera() = default;

bool ACamera::OnCreate()
{
	return false;
}

bool ACamera::OnUpdate(float deltaTime)
{
	UpdateShake(deltaTime);
	if (GetFlag(FLAG_MOVING))
		InterpolateFocalPoint(deltaTime);
	if (GetFlag(FLAG_ROTATING))
	{
		SetFlag(FLAG_POSITION_OUTDATED, true);
		m_fOrientationInterp += deltaTime / ORIENTATION_INTERP_TIME;
		if (m_fOrientationInterp >= 1.0f)
		{
			SetFlag(FLAG_ROTATING, false);
			m_oDesiredOrientation = m_oDestinationOrientation;
		}
		else
		{
			m_oDesiredOrientation.Lerp(m_oStartOrientation, m_oDestinationOrientation,
			                           TMath::Gain075(m_fOrientationInterp));
		}
	}
	if (!GetFlag(FLAG_ZOOMING) && !GetFlag(FLAG_ROTATING) && GetFlag(FLAG_LOCK_DEFAULT_PITCH))
	{
		SetFlag(FLAG_POSITION_OUTDATED, true);
		m_afEuler[0] = ConstDefaultPitch();
		m_oDesiredOrientation.SetFromEulerYX(m_afEuler);
	}
	if (GetFlag(FLAG_ZOOMING))
	{
		InterpolateDistance(deltaTime);
		TMath::Clip(m_fDestinationDistance, ConstMinDistance(), ConstMaxDistance());
	}
	if (GetFlag(FLAG_CENTRE_MOVING))
		InterpolateProjectionCentre(deltaTime);
	if (!GetFlag(FLAG_MOVING))
		ClipFocalPoint(m_oFocalPoint);

	const TVector3 position = GetPosition();
	TMatrix44 matrix;
	matrix.SetFromQuaternion(GetOrientation());
	const TVector3 forward = matrix.AsBasisVector3(2);
	TVector3 up = matrix.AsBasisVector3(1);
	up.Negate();
	ASoundManager::GetInstance()->SetListenerPosition(position);
	ASoundManager::GetInstance()->SetListenerOrientation(forward, up);
	AVibrationManager::GetVibrationManager()->SetFeelerPosition(TVector4(position.x, position.y, position.z, 1.0f));
	return TTask::OnUpdate(deltaTime);
}

void ACamera::GotoMaxHeight()
{
	const float distance = TMath::LERP(ConstMinDistance(), ConstMaxDistance(), 0.7f);
	const float pitch = TMath::LERP(ConstMinPitch(), ConstMaxPitch(), 0.7f);
	if (GetDistance() < distance || GetPitch() < pitch)
	{
		SetDistance(distance, true);
		SetPitch(pitch, true);
	}
}

void ACamera::CopyFromPrevious(ACamera& camera)
{
	*this = camera;
}

AUnit* ACamera::GetFollowUnit()
{
	return nullptr;
}

void ACamera::SetFollowDistance()
{
}

void ACamera::StopAllInterpolations()
{
	if (GetFlag(FLAG_MOVING))
	{
		m_oFocalPoint = m_oDestinationFocalPoint;
		SetFlag(FLAG_MOVING, false);
	}
	if (GetFlag(FLAG_ZOOMING))
	{
		m_fDistance = m_fDestinationDistance;
		SetFlag(FLAG_ZOOMING, false);
	}
	if (GetFlag(FLAG_ROTATING))
	{
		m_oDesiredOrientation = m_oDestinationOrientation;
		SetFlag(FLAG_ROTATING, false);
	}
	if (GetFlag(FLAG_CENTRE_MOVING))
	{
		m_fDesiredProjectionCentreX = m_fDestinationProjectionCentreX;
		m_fActualProjectionCentreX = m_fDestinationProjectionCentreX;
		m_fDesiredProjectionCentreY = m_fDestinationProjectionCentreY;
		m_fActualProjectionCentreY = m_fDestinationProjectionCentreY;
		SetFlag(FLAG_CENTRE_MOVING, false);
	}
}

// Subclasses do these.
void ACamera::InputPushForwards(float)
{
}
void ACamera::InputPushBackwards(float)
{
}
void ACamera::InputPushRight(float)
{
}
void ACamera::InputPushLeft(float)
{
}
void ACamera::InputPushUp(float)
{
}
void ACamera::InputPushDown(float)
{
}
void ACamera::InputRotateLeft(float)
{
}
void ACamera::InputRotateLeft()
{
}
void ACamera::InputRotateRight(float)
{
}
void ACamera::InputRotateRight()
{
}
void ACamera::InputRotateUp(float)
{
}
void ACamera::InputRotateUp()
{
}
void ACamera::InputRotateDown(float)
{
}
void ACamera::InputRotateDown()
{
}
void ACamera::InputZoomIn(float)
{
}
void ACamera::InputZoomIn()
{
}
void ACamera::InputZoomOut(float)
{
}
void ACamera::InputZoomOut()
{
}

void ACamera::InputShake(const AShakeData& shake)
{
	AddShake(shake, false);
}

// If there are too many, the shake replaces the one that is felt least, unless that is the new one.
void ACamera::AddShake(const AShakeData& shake, bool isDecaySpeed)
{
	int index = m_iNumShakes;
	if (m_iNumShakes < MAX_SHAKES)
	{
		++m_iNumShakes;
	}
	else
	{
		index = -1;
		const TVector3 position = GetPosition();
		const auto getEffect = [&position](const AShakeData& other)
		{
			TVector3 offset = other.position;
			offset.Subtract(position);
			const float distanceSquared = offset.MagnitudeSq();
			const float rangeSquared = other.range * other.range;
			return distanceSquared < rangeSquared ? GetAttenuation(distanceSquared, rangeSquared) * other.strength
			                                      : -rangeSquared;
		};
		float smallest = getEffect(shake);
		for (int i = 0; i < m_iNumShakes; ++i)
		{
			if (smallest > getEffect(m_aShakes[i]))
			{
				// As in the original this isn't its effect, so a later one can win that is felt more.
				smallest = m_aShakes[i].strength;
				index = i;
			}
		}
		if (index == -1)
			return;
	}

	m_aShakes[index] = shake;
	if (isDecaySpeed)
		return;
	constexpr float SHORTEST_DECAY = 0.005f;
	m_aShakes[index].decay = shake.strength / (shake.decay > 0.0f ? shake.decay : SHORTEST_DECAY);
}

void ACamera::UpdateShake(float deltaTime)
{
	if (!GetFlag(FLAG_SHAKE) || m_iNumShakes <= 0)
	{
		m_afEulerShake[0] = 0.0f;
		m_afEulerShake[1] = 0.0f;
		m_afEulerShake[2] = 0.0f;
		return;
	}

	const TVector3 position = GetPosition();
	float strength = 0.0f;
	for (int i = 0; i < m_iNumShakes; ++i)
	{
		AShakeData& shake = m_aShakes[i];
		shake.duration += -deltaTime;
		if (shake.duration < 0.0f)
		{
			shake.strength = -(shake.decay * deltaTime) + shake.strength;
			if (shake.strength < 0.0f)
			{
				// As in the original this ends the loop, so the others aren't felt in this update, and the last one
				// stays forever.
				if (i < m_iNumShakes - 1)
				{
					shake = m_aShakes[m_iNumShakes - 1];
					--m_iNumShakes;
				}
				break;
			}
		}
		TVector3 offset = shake.position;
		offset.Subtract(position);
		const float distanceSquared = offset.MagnitudeSq();
		const float rangeSquared = shake.range * shake.range;
		if (distanceSquared < rangeSquared)
			strength = GetAttenuation(distanceSquared, rangeSquared) * shake.strength + strength;
	}

	constexpr float ANGLE = 0.05f;
	m_afEulerShake[1] = jpog::GetGameRandom().GetFloat() * strength * ANGLE;
	m_afEulerShake[0] = jpog::GetGameRandom().GetFloat() * strength * ANGLE;
}

const ACamera& ACamera::operator=(const ACamera& other)
{
	m_iDirection = other.m_iDirection;
	m_iZoomLevel = other.m_iZoomLevel;
	m_oDestinationFocalPoint = other.m_oDestinationFocalPoint;
	m_iFlags = other.m_iFlags;
	m_oFocalPoint = other.m_oFocalPoint;
	m_oStartFocalPoint = other.m_oFocalPoint;
	m_fDistance = other.m_fDistance;
	m_fStartDistance = other.m_fDistance;
	m_fDestinationProjectionCentreX = other.m_fDestinationProjectionCentreX;
	m_fDestinationProjectionCentreY = other.m_fDestinationProjectionCentreY;
	m_fStartProjectionCentreX = other.m_fStartProjectionCentreX;
	m_fStartProjectionCentreY = other.m_fStartProjectionCentreY;
	m_fActualProjectionCentreX = other.m_fActualProjectionCentreX;
	m_fActualProjectionCentreY = other.m_fActualProjectionCentreY;
	for (int i = 0; i < other.m_iNumShakes; ++i)
		m_aShakes[i] = other.m_aShakes[i];
	m_iNumShakes = other.m_iNumShakes;
	for (int i = 0; i < 3; ++i)
	{
		m_afEuler[i] = other.m_afEuler[i];
		m_afEulerShake[i] = other.m_afEulerShake[i];
	}
	m_oDesiredOrientation.SetFromEulerYX(m_afEuler);
	SetRotation(other.m_afEuler[1], true, true);
	SetPitch(ConstDefaultPitch(), true);
	m_oStartOrientation = other.m_oDesiredOrientation;
	m_oDesiredOrientation.SetFromEulerYX(m_afEuler);
	SetDistance(other.m_fDistance, true);
	SetFlag(FLAG_EULER_OUTDATED, true);
	return *this;
}

const TVector3& ACamera::GetPosition() const
{
	if (GetFlag(FLAG_POSITION_OUTDATED))
	{
		TQuaternion::RotateVector(m_oPosition, GetDesiredOrientation(), TQuaternion::VEC3_ZERO_ROTATION);
		m_oPosition.x = m_oPosition.x * -m_fDistance + m_oFocalPoint.x;
		m_oPosition.y = m_oPosition.y * -m_fDistance + m_oFocalPoint.y;
		m_oPosition.z = m_oPosition.z * -m_fDistance + m_oFocalPoint.z;
		m_iFlags &= ~(1u << FLAG_POSITION_OUTDATED | 1u << FLAG_PUSHED_UP);
	}
	return m_oPosition;
}

const TQuaternion& ACamera::GetOrientation() const
{
	TVector3 direction;
	TQuaternion::RotateVector(direction, m_oDesiredOrientation, TQuaternion::VEC3_ZERO_ROTATION);
	const float angles[3] = {
	    TMath::ASin(-direction.y) + m_afEulerShake[0],
	    static_cast<float>(std::atan2(static_cast<double>(direction.x), static_cast<double>(direction.z))) +
	        m_afEulerShake[1],
	    0.0f + m_afEulerShake[2]};
	m_oActualOrientation.SetFromEulerYX(angles);
	return m_oActualOrientation;
}

int ACamera::GetTargetSelectionType() const
{
	return 0;
}

void ACamera::GetTargetPosition(TVector3& position) const
{
	position = m_oDestinationFocalPoint;
}

void ACamera::GetTargetRay(TVector3& origin, TVector3& direction) const
{
	origin = GetPosition();
	TQuaternion::RotateVector(direction, GetOrientation(), TQuaternion::VEC3_ZERO_ROTATION);
}

const TVector2& ACamera::GetAimCursorInScreenCoords() const
{
	return TVector2::VEC_ZERO;
}

bool ACamera::Serialise(ASaveData& data)
{
	data.PutValue("Distance", m_fDistance);
	data.PutValue("DestinationFocalPoint", m_oDestinationFocalPoint);
	data.PutValue("DestinationDistance", m_fDestinationDistance);
	data.PutValue("EulerShake", m_afEulerShake, 3);
	data.PutValue("ZoomLevel", m_iZoomLevel);
	data.PutValue("Direction", m_iDirection);
	data.PutValue("Flags", m_iFlags);
	data.PutValue("DesiredOrientation", m_oDesiredOrientation);
	data.PutValue("ActualOrientation", m_oActualOrientation);
	data.PutValue("DesiredPosition", m_oDesiredPosition);
	data.PutValue("ActualPosition", m_oActualPosition);
	data.PutValue("DesiredProjectionCentreX", m_fDesiredProjectionCentreX);
	data.PutValue("DesiredProjectionCentreY", m_fDesiredProjectionCentreY);
	data.PutValue("ActualProjectionCentreX", m_fActualProjectionCentreX);
	data.PutValue("ActualProjectionCentreY", m_fActualProjectionCentreY);
	data.PutValue("FocalPoint", m_oFocalPoint);
	data.PutValue("StartFocalPoint", m_oStartFocalPoint);
	data.PutValue("Euler", m_afEuler, 3);
	data.PutValue("StartEuler", m_afStartEuler, 3);
	data.PutValue("StartDistance", m_fStartDistance);
	data.PutValue("StartAltitude", m_fStartAltitude);
	data.PutValue("FocalPointInterp", m_fFocalPointInterp);
	data.PutValue("DistanceInterp", m_fDistanceInterp);
	data.PutValue("RotationInterp", m_fRotationInterp);
	data.PutValue("PitchInterp", m_fPitchInterp);
	data.PutValue("RotationVelocity", m_fRotationVelocity);
	data.PutValue("FieldOfView", m_fFieldOfView);
	return true;
}

bool ACamera::Deserialise(ASaveData& data)
{
	data.GetValue("Distance", m_fDistance);
	data.GetValue("DestinationFocalPoint", m_oDestinationFocalPoint);
	data.GetValue("DestinationDistance", m_fDestinationDistance);
	data.GetValue("EulerShake", m_afEulerShake, 3);
	data.GetValue("ZoomLevel", m_iZoomLevel);
	data.GetValue("Direction", m_iDirection);
	data.GetValue("Flags", m_iFlags);
	data.GetValue("DesiredOrientation", m_oDesiredOrientation);
	data.GetValue("ActualOrientation", m_oActualOrientation);
	data.GetValue("DesiredPosition", m_oDesiredPosition);
	data.GetValue("ActualPosition", m_oActualPosition);
	data.GetValue("DesiredProjectionCentreX", m_fDesiredProjectionCentreX);
	data.GetValue("DesiredProjectionCentreY", m_fDesiredProjectionCentreY);
	data.GetValue("ActualProjectionCentreX", m_fActualProjectionCentreX);
	data.GetValue("ActualProjectionCentreY", m_fActualProjectionCentreY);
	data.GetValue("FocalPoint", m_oFocalPoint);
	data.GetValue("StartFocalPoint", m_oStartFocalPoint);
	data.GetValue("Euler", m_afEuler, 3);
	data.GetValue("StartEuler", m_afStartEuler, 3);
	data.GetValue("StartDistance", m_fStartDistance);
	data.GetValue("StartAltitude", m_fStartAltitude);
	data.GetValue("FocalPointInterp", m_fFocalPointInterp);
	data.GetValue("DistanceInterp", m_fDistanceInterp);
	data.GetValue("RotationInterp", m_fRotationInterp);
	data.GetValue("PitchInterp", m_fPitchInterp);
	if (data.GetClassVersionMajor(m_sClass) == 1 && data.GetClassVersionMinor(m_sClass) == 0)
	{
		float altitudeInterp;
		data.GetValue("AltitudeInterp", altitudeInterp);
	}
	data.GetValue("RotationVelocity", m_fRotationVelocity);
	data.GetValue("FieldOfView", m_fFieldOfView);
	return true;
}

void ACamera::ClipFocalPoint(TVector3&)
{
}

void ACamera::SetRotationDirect(float rotation)
{
	m_afEuler[1] = rotation;
}

void ACamera::SetPitchDirect(float pitch)
{
	m_afEuler[0] = pitch;
}

void ACamera::SetFPAboveTerrain(bool isAbove)
{
	SetFlag(FLAG_ABOVE_TERRAIN, isAbove);
}

void ACamera::SetLockDefaultPitch(bool isLocked)
{
	SetFlag(FLAG_LOCK_DEFAULT_PITCH, isLocked);
}

float ACamera::GetFieldOfView() const
{
	return m_fFieldOfView;
}

void ACamera::SetFocalPoint(const TVector3& position, bool isSmooth)
{
	SetFlag(FLAG_POSITION_OUTDATED, true);
	if (isSmooth)
	{
		m_oDestinationFocalPoint = position;
		m_oStartFocalPoint = m_oFocalPoint;
		m_fFocalPointInterp = 0.0f;
		SetFlag(FLAG_MOVING, true);
	}
	else if (GetFlag(FLAG_MOVING))
	{
		m_oDestinationFocalPoint.Lerp(m_oDestinationFocalPoint, position, -m_fFocalPointInterp + 1.0f);
	}
	else
	{
		m_oDestinationFocalPoint = position;
		m_oFocalPoint = position;
	}
}

void ACamera::SetProjectionCentre(float x, float y, bool isSmooth)
{
	if (isSmooth)
	{
		m_fDestinationProjectionCentreX = x;
		m_fDestinationProjectionCentreY = y;
		m_fStartProjectionCentreX = m_fActualProjectionCentreX;
		m_fStartProjectionCentreY = m_fActualProjectionCentreY;
		m_fProjectionCentreInterp = 0.0f;
	}
	else
	{
		m_fActualProjectionCentreX = x;
		m_fActualProjectionCentreY = y;
	}
	SetFlag(FLAG_CENTRE_MOVING, isSmooth);
}

float ACamera::GetRotation()
{
	if (GetFlag(FLAG_EULER_OUTDATED))
	{
		m_oDesiredOrientation.GetEulerXYZ(m_afEuler);
		TMath::NormaliseAngle(m_afEuler[1]);
		SetFlag(FLAG_EULER_OUTDATED, false);
	}
	return m_afEuler[1];
}

// Quirk `camera-pitch-sign`: as in the original, a pitch that comes from the orientation has the wrong sign.
float ACamera::GetPitch()
{
	if (GetFlag(FLAG_EULER_OUTDATED))
	{
		m_oDesiredOrientation.GetEulerXYZ(m_afEuler);
		SetFlag(FLAG_EULER_OUTDATED, false);
	}
	return m_afEuler[0];
}

void ACamera::SetRotation(float rotation, bool isSmooth, bool isClockwise)
{
	SetFlag(FLAG_POSITION_OUTDATED, true);
	if (!isSmooth)
	{
		m_afEuler[1] = rotation;
		TMath::NormaliseAngle(m_afEuler[1]);
		m_oDesiredOrientation.SetFromEulerYX(m_afEuler);
		return;
	}
	if (isClockwise != GetFlag(FLAG_5))
		SetFlag(FLAG_4, true); // nothing uses it
	m_afEuler[1] = rotation;
	m_oStartOrientation = m_oDesiredOrientation;
	m_oDestinationOrientation.SetFromEulerYX(m_afEuler);
	SetFlag(FLAG_ROTATING, true);
	m_fOrientationInterp = 0.0f;
}

void ACamera::SetDistance(float distance, bool isSmooth)
{
	SetFlag(FLAG_POSITION_OUTDATED, true);
	TMath::Clip(distance, ConstMinDistance(), ConstMaxDistance());
	if (GetFlag(FLAG_NO_ZOOM_OUT) && m_fDistance <= distance)
		return;
	if (isSmooth)
	{
		m_fDestinationDistance = distance;
		m_fStartDistance = m_fDistance;
		m_fDistanceInterp = 0.0f;
	}
	else
	{
		m_fDistance = distance;
	}
	SetFlag(FLAG_ZOOMING, isSmooth);
}

void ACamera::SetAltitude(float altitude, bool)
{
	// The original also only does this.
	TMath::Clip(altitude, ConstMaxAltitude(), ConstMinAltitude());
}

void ACamera::SetPitch(float pitch, bool isSmooth)
{
	SetFlag(FLAG_POSITION_OUTDATED, true);
	m_afEuler[0] = pitch;
	if (isSmooth)
	{
		m_oDestinationOrientation.SetFromEulerYX(m_afEuler);
		m_oStartOrientation = m_oDesiredOrientation;
		m_fPitchInterp = 0.0f;
		m_fOrientationInterp = 0.0f;
		SetFlag(FLAG_ROTATING, true);
	}
	else
	{
		TMath::Clip(m_afEuler[0], ConstMinPitch(), ConstMaxPitch());
		m_oDesiredOrientation.SetFromEulerYX(m_afEuler);
	}
}

void ACamera::SetFacing(const TVector3& direction)
{
	SetFlag(FLAG_POSITION_OUTDATED, true);
	m_afEuler[0] = TMath::ASin(-direction.y);
	m_afEuler[1] = static_cast<float>(std::atan2(static_cast<double>(direction.x), static_cast<double>(direction.z)));
	m_afEuler[2] = 0.0f;
	m_oDesiredOrientation.SetFromEulerRollPitchYaw(m_afEuler[0], m_afEuler[1], 0.0f);
	m_oActualOrientation = m_oDesiredOrientation;
	m_oStartOrientation = m_oDesiredOrientation;
	m_oDestinationOrientation = m_oDesiredOrientation;
	SetFlag(FLAG_ROTATING, false);
}

void ACamera::SetFacing(const TQuaternion& orientation)
{
	SetFlag(FLAG_POSITION_OUTDATED, true);
	m_oDesiredOrientation = orientation;
	m_oActualOrientation = m_oDesiredOrientation;
	m_oStartOrientation = m_oDesiredOrientation;
	m_oDestinationOrientation = m_oDesiredOrientation;
	SetFlag(FLAG_EULER_OUTDATED, true);
}

void ACamera::GetGuiScreenSize(TVector2& size)
{
	size = jpog::GetGUIScreenSize();
}

void ACamera::GetRenderScreenSize(TVector2& size)
{
	size = jpog::GetRenderScreenSize();
}

void ACamera::ConvertGuiScreenToRenderScreen(const TVector2& gui, TVector2& render)
{
	TVector2 guiSize;
	GetGuiScreenSize(guiSize);
	TVector2 renderSize;
	GetRenderScreenSize(renderSize);
	render = gui;
	render.Divide(guiSize);
	render.Multiply(renderSize);
	TMath::Clip(render.x, 0.0f, renderSize.x);
	TMath::Clip(render.y, 0.0f, renderSize.y);
}

void ACamera::ConvertRenderScreenToGuiScreen(const TVector2& render, TVector2& gui)
{
	TVector2 guiSize;
	GetGuiScreenSize(guiSize);
	TVector2 renderSize;
	GetRenderScreenSize(renderSize);
	gui = render;
	gui.Divide(renderSize);
	gui.Multiply(guiSize);
	TMath::Clip(gui.x, 0.0f, guiSize.x);
	TMath::Clip(gui.y, 0.0f, guiSize.y);
}

void ACamera::MoveForwardsHorizontal(float amount)
{
	TVector3 offset;
	GetHorizontalForward(offset);
	offset.Multiply(amount);
	if (GetFlag(FLAG_MOVING))
	{
		m_oDestinationFocalPoint.Add(offset);
	}
	else
	{
		offset.Add(m_oFocalPoint);
		SetFocalPoint(offset, false);
	}
}

void ACamera::MoveRightHorizontal(float amount)
{
	TVector3 offset;
	GetHorizontalRight(offset);
	offset.Multiply(amount);
	if (GetFlag(FLAG_MOVING))
	{
		m_oDestinationFocalPoint.Add(offset);
	}
	else
	{
		offset.Add(m_oFocalPoint);
		SetFocalPoint(offset, false);
	}
}

void ACamera::MoveUp(float amount)
{
	SetFocalPoint(TVector3(m_oFocalPoint.x, -amount + m_oFocalPoint.y, m_oFocalPoint.z), false);
}

void ACamera::SetDefaultValues()
{
	m_fDistance = ConstDefaultDistance();
	SetRotation(0.0f, false, false);
	SetPitch(ConstDefaultPitch(), false);
}

void ACamera::SetFlag(FLAGS flag, bool isSet)
{
	if (isSet)
		m_iFlags |= 1u << flag;
	else
		m_iFlags &= ~(1u << flag);
}

void ACamera::InterpolateFocalPoint(float deltaTime)
{
	SetFlag(FLAG_POSITION_OUTDATED, true);
	const float interp = deltaTime / FOCALPOINT_INTERP_TIME + m_fFocalPointInterp;
	if (interp < 1.0f)
	{
		m_fFocalPointInterp = interp;
		m_oFocalPoint.Lerp(m_oStartFocalPoint, m_oDestinationFocalPoint, TMath::Gain075(interp));
	}
	else
	{
		m_oFocalPoint = m_oDestinationFocalPoint;
		m_fFocalPointInterp = 0.0f;
		SetFlag(FLAG_MOVING, false);
	}
}

void ACamera::InterpolateDistance(float deltaTime)
{
	SetFlag(FLAG_POSITION_OUTDATED, true);
	const float interp = deltaTime / DISTANCE_INTERP_TIME + m_fDistanceInterp;
	if (interp < 1.0f)
	{
		m_fDistanceInterp = interp;
		m_fDistance = TMath::LERP(m_fStartDistance, m_fDestinationDistance, TMath::Gain075(interp));
	}
	else
	{
		m_fDistance = m_fDestinationDistance;
		m_fDistanceInterp = 0.0f;
		SetFlag(FLAG_ZOOMING, false);
	}
}

void ACamera::InterpolateProjectionCentre(float deltaTime)
{
	const float interp = deltaTime * OO_PROJCENTRE_TIME + m_fProjectionCentreInterp;
	if (interp < 1.0f)
	{
		m_fProjectionCentreInterp = interp;
		const float gain = TMath::Gain075(interp);
		m_fActualProjectionCentreX = TMath::LERP(m_fStartProjectionCentreX, m_fDestinationProjectionCentreX, gain);
		m_fActualProjectionCentreY = TMath::LERP(m_fStartProjectionCentreY, m_fDestinationProjectionCentreY, gain);
	}
	else
	{
		m_fActualProjectionCentreX = m_fDestinationProjectionCentreX;
		m_fActualProjectionCentreY = m_fDestinationProjectionCentreY;
		m_fProjectionCentreInterp = 0.0f;
		SetFlag(FLAG_CENTRE_MOVING, false);
	}
}

float ACamera::GetPitchToPosition(const TVector3& position, const TVector3& from) const
{
	TVector3 direction = from - position;
	direction.Normalise();
	TVector3 facing;
	TQuaternion::RotateVector(facing, m_oDesiredOrientation, TQuaternion::VEC3_ZERO_ROTATION);
	facing.Normalise();
	const double angle = std::acos(static_cast<double>(TVector3::DotProduct(direction, facing)));
	const float pitch = static_cast<float>(static_cast<double>(ConstMinPitch()) + angle);
	const float maxPitch = ConstMaxPitch();
	return pitch <= maxPitch ? pitch : maxPitch;
}

const TVector3& ACamera::GetDesiredPosition() const
{
	TQuaternion::RotateVector(m_oDesiredPosition, m_oDesiredOrientation, TQuaternion::VEC3_ZERO_ROTATION);
	m_oDesiredPosition.Negate();
	m_oDesiredPosition.Multiply(m_fDistance);
	m_oDesiredPosition.Add(m_oFocalPoint);
	return m_oDesiredPosition;
}

const TQuaternion& ACamera::GetDesiredOrientation() const
{
	return m_oDesiredOrientation;
}

void ACamera::IncreaseDistance(float amount)
{
	SetDistance(m_fDistance + amount, false);
}

void ACamera::RotateVPUp(float angle)
{
	SetPitch(m_afEuler[0] + angle, false);
}

void ACamera::RotateVPRight(float angle)
{
	SetRotation(m_afEuler[1] + angle, false, false);
}

bool ACamera::GetFlag(FLAGS flag) const
{
	return (m_iFlags & 1u << flag) != 0;
}

void ACamera::SetIgnoreTerrain(bool isIgnored)
{
	SetFlag(FLAG_IGNORE_TERRAIN, isIgnored);
}

float ACamera::GetWideScreenMarginInGuiCoords() const
{
	if (!GetFlag(FLAG_WIDE_SCREEN))
		return 0.0f;
	TVector2 size;
	GetGuiScreenSize(size);
	return size.y / 10.0f;
}

float ACamera::GetWideScreenMargin() const
{
	if (!GetFlag(FLAG_WIDE_SCREEN))
		return 0.0f;
	TVector2 size;
	GetRenderScreenSize(size);
	return size.y / 10.0f;
}

void ACamera::SetWideScreenMode(bool isWideScreen)
{
	SetFlag(FLAG_WIDE_SCREEN, isWideScreen);
}

void ACamera::SetAutoFieldOfView(bool isAuto)
{
	SetFlag(FLAG_AUTO_FIELD_OF_VIEW, isAuto);
}

void ACamera::SetFieldOfViewDegrees(float angle)
{
	m_fFieldOfView = TMath::PI / 180.0f * angle;
}

void ACamera::SetFieldOfView(float angle)
{
	m_fFieldOfView = angle;
}

void ACamera::GetFacing(TQuaternion& orientation)
{
	orientation = m_oDesiredOrientation;
}

void ACamera::GetFacing(TVector3& direction) const
{
	TQuaternion::RotateVector(direction, GetDesiredOrientation(), TQuaternion::VEC3_ZERO_ROTATION);
}

void ACamera::GetHorizontalRight(TVector3& direction) const
{
	TVector3 forward;
	GetHorizontalForward(forward);
	direction.CrossProduct(forward, TVector3::VEC_NEGY);
}

void ACamera::GetHorizontalForward(TVector3& direction) const
{
	TQuaternion::RotateVector(direction, GetDesiredOrientation(), TQuaternion::VEC3_ZERO_ROTATION);
	direction.y = 0.0f;
	direction.Normalise();
}

float ACamera::GetDistance() const
{
	return m_fDistance;
}

float ACamera::GetProjectionCentreY() const
{
	return m_fActualProjectionCentreY;
}

float ACamera::GetProjectionCentreX() const
{
	return m_fActualProjectionCentreX;
}

const TVector3& ACamera::GetFocalPoint() const
{
	return m_oFocalPoint;
}
