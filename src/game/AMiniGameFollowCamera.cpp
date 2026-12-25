#include "game/AMiniGameFollowCamera.h"

#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/AUnit.h"
#include "game/AUnitSelection.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <limits>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AMiniGameFollowCamera, AFollowCamera)

AMiniGameFollowCamera::AMiniGameFollowCamera() : m_fExtraDistance(0.0f)
{
	SetFlag(FLAG_AUTO_FIELD_OF_VIEW, false);
}

AMiniGameFollowCamera::~AMiniGameFollowCamera() = default;

bool AMiniGameFollowCamera::OnUpdate(float deltaTime)
{
	const bool result = AFollowCamera::OnUpdate(deltaTime);
	SetFieldOfView(TMath::LERP(m_fFieldOfView, DEFAULT_FIELDOFVIEW, 2.0f * deltaTime));
	return result;
}

float AMiniGameFollowCamera::ConstMaxDistance() const
{
	return std::numeric_limits<float>::max();
}

float AMiniGameFollowCamera::ConstMinDistance() const
{
	return 0.0f;
}

float AMiniGameFollowCamera::ConstMinPitch() const
{
	return TMath::PI;
}

float AMiniGameFollowCamera::ConstMaxPitch() const
{
	return -TMath::PI;
}

float AMiniGameFollowCamera::ConstDefaultPitch() const
{
	return AFollowCamera::ConstDefaultPitch();
}

float AMiniGameFollowCamera::ConstMinAltitude() const
{
	return -9.0f;
}

float AMiniGameFollowCamera::ConstMaxAltitude() const
{
	return -9.0f;
}

const ACamera& AMiniGameFollowCamera::operator=(const ACamera& other)
{
	AFollowCamera::operator=(other);
	SetFlag(FLAG_AUTO_FIELD_OF_VIEW, false);
	SetDistance(GetDesiredDist(), true);
	return *this;
}

float AMiniGameFollowCamera::GetDesiredDist() const
{
	constexpr unsigned int TRAIT_CAMERA_DISTANCE = 9;
	const AUnit* unit = AParkManager::GetUnitSelection()->GetSelectedUnit();
	const float distance = unit != nullptr ? unit->GetTrait(TRAIT_CAMERA_DISTANCE) : AWorldCamera::ConstMinDistance();
	return distance + AConstants::GetFloatConstant(AConstantTypes::FollowCamMaxDistanceOffset) + m_fExtraDistance;
}

void AMiniGameFollowCamera::ClearInterpolateFlag()
{
	SetFlag(FLAG_MOVING, false);
	const AUnit* unit = AParkManager::GetUnitSelection()->GetSelectedUnit();
	if (unit != nullptr)
		m_iUnitID = unit->GetUID();
}

void AMiniGameFollowCamera::SetExtraDist(float distance)
{
	m_fExtraDistance = distance;
}
