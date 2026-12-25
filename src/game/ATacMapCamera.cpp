#include "game/ATacMapCamera.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ATacMapCamera, AWorldCamera)

const float ATacMapCamera::scm_fPushSpeed = 55.0f;
const float ATacMapCamera::scm_fRotateSpeed = 2.0f;

namespace
{

constexpr float START_DISTANCE = 0.6f; // of the longest

} // namespace

ATacMapCamera::ATacMapCamera()
    : m_fMapMaxDistance(m_fMaxDistance), m_fUpdateModifier(1.0f), m_aiUnused1{}, m_bUnused(false),
      m_bIsZoomingOut(false), m_fZoomTarget(0.0f), m_bHasFinished(false), m_aiUnused2{}
{
	SetPitch(-TMath::PI * 0.5f, true);
	SetDistance(ATacMapCamera::ConstMaxDistance() * START_DISTANCE, true);
	SetFlag(FLAG_LOCK_DEFAULT_PITCH, false);
	SetFlag(FLAG_ABOVE_TERRAIN, false);
}

ATacMapCamera::~ATacMapCamera() = default;

bool ATacMapCamera::OnCreate()
{
	return true;
}

bool ATacMapCamera::OnUpdate(float deltaTime)
{
	// As in the original without AWorldCamera's movements, so the zoom below has no effect.
	ACamera::OnUpdate(deltaTime * m_fUpdateModifier);
	if (m_bIsZoomingOut)
	{
		if (m_fDistance < m_fZoomTarget)
		{
			AWorldCamera::InputZoomOut(m_fUpdateModifier * deltaTime);
		}
		else
		{
			m_bHasFinished = true;
			m_bIsZoomingOut = false;
		}
	}
	return true;
}

void ATacMapCamera::InputPushForwards(float amount)
{
	if (amount == 0.0f)
		return;
	TVector3 focalPoint = GetFocalPoint();
	focalPoint.z = scm_fPushSpeed * amount + focalPoint.z;
	SetFocalPoint(focalPoint, false);
}

// The same as forwards, as in the original.
void ATacMapCamera::InputPushBackwards(float amount)
{
	if (amount == 0.0f)
		return;
	TVector3 focalPoint = GetFocalPoint();
	focalPoint.z = scm_fPushSpeed * amount + focalPoint.z;
	SetFocalPoint(focalPoint, false);
}

void ATacMapCamera::InputPushRight(float amount)
{
	if (amount == 0.0f)
		return;
	TVector3 focalPoint = GetFocalPoint();
	focalPoint.x = scm_fPushSpeed * amount + focalPoint.x;
	SetFocalPoint(focalPoint, false);
}

void ATacMapCamera::InputPushLeft(float amount)
{
	if (amount == 0.0f)
		return;
	TVector3 focalPoint = GetFocalPoint();
	focalPoint.x = -(scm_fPushSpeed * amount) + focalPoint.x;
	SetFocalPoint(focalPoint, false);
}

void ATacMapCamera::InputPushUp(float)
{
}

void ATacMapCamera::InputPushDown(float)
{
}

void ATacMapCamera::InputRotateLeft()
{
}

void ATacMapCamera::InputRotateLeft(float amount)
{
	if (amount != 0.0f)
		RotateVPRight(-amount * scm_fRotateSpeed);
}

void ATacMapCamera::InputRotateRight()
{
}

void ATacMapCamera::InputRotateRight(float amount)
{
	if (amount != 0.0f)
		RotateVPRight(amount * scm_fRotateSpeed);
}

void ATacMapCamera::InputRotateUp()
{
}

void ATacMapCamera::InputRotateUp(float amount)
{
	if (amount != 0.0f)
		RotateVPUp(amount * scm_fRotateSpeed);
}

void ATacMapCamera::InputRotateDown()
{
}

void ATacMapCamera::InputRotateDown(float amount)
{
	if (amount != 0.0f)
		RotateVPUp(-amount * scm_fRotateSpeed);
}

void ATacMapCamera::InputZoomIn()
{
}

void ATacMapCamera::InputZoomOut()
{
}

float ATacMapCamera::ConstMaxDistance() const
{
	return m_fMapMaxDistance;
}

float ATacMapCamera::ConstDefaultPitch() const
{
	return ConstMaxPitch();
}

const ACamera& ATacMapCamera::operator=(const ACamera& other)
{
	AWorldCamera::operator=(other);
	BackupVariables();
	SetFlag(FLAG_LOCK_DEFAULT_PITCH, false);
	SetFlag(FLAG_ABOVE_TERRAIN, false);
	SetPitch(-TMath::PI * 0.5f, true);
	SetDistance(ConstMaxDistance() * START_DISTANCE, true);
	return *this;
}

bool ATacMapCamera::HasFinished()
{
	if (!GetFlag(FLAG_MOVING) && !GetFlag(FLAG_ZOOMING))
	{
		m_bHasFinished = true;
		m_bIsZoomingOut = false;
	}
	return m_bHasFinished;
}

void ATacMapCamera::BackupVariables()
{
}

void ATacMapCamera::ZoomOutTo(float distance)
{
	m_fZoomTarget = distance;
	m_bIsZoomingOut = true;
}

void ATacMapCamera::SetZoomLevel(int)
{
}

int ATacMapCamera::GetZoomLevel()
{
	return 0;
}

void ATacMapCamera::ResetVariables()
{
}

bool ATacMapCamera::IsPitchAtMax()
{
	return false;
}

void ATacMapCamera::SettMaxDistance(float distance)
{
	m_fMapMaxDistance = distance;
}

void ATacMapCamera::Reset()
{
	m_bHasFinished = false;
}

int ATacMapCamera::GetDirection()
{
	return m_iDirection;
}

void ATacMapCamera::SetUpdateModifier(float modifier)
{
	m_fUpdateModifier = modifier;
}
