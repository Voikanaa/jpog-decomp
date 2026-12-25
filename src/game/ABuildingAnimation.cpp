#include "game/ABuildingAnimation.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimationRef.h"
#include "game/ALocator.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLightingNode;
using Toshi::TObject;
using Toshi::TPCString;

JPOG_DEFINE_CLASS(ABuildingAnimation, TObject)

ABuildingAnimation::ABuildingAnimation() = default;

ABuildingAnimation::~ABuildingAnimation() = default;

ABuildingAnimation* ABuildingAnimation::CreateBuildingAnimation(AUnitBuilding& building, int index,
                                                                const PProperties* properties)
{
	if (!properties)
		return nullptr;
	TPCString type;
	AUnitFactoryUnitType::GetUnitAttribute(type, "Type", properties);
	const TClass* animationClass = TClass::Find(type.GetCString().GetString(0), &m_sClass);
	if (!animationClass)
		return nullptr;
	auto* animation = static_cast<ABuildingAnimation*>(animationClass->CreateObject());
	animation->m_pBuilding = jpog::GetUnitProxy(building);
	animation->Create(building, index, properties);
	return animation;
}

bool ABuildingAnimation::DoesSerialise()
{
	return false;
}

bool ABuildingAnimation::Serialise(ASaveData&)
{
	return true;
}

bool ABuildingAnimation::Deserialise(ASaveData&)
{
	return true;
}

void ABuildingAnimation::Update(float)
{
}

bool ABuildingAnimation::DoesMatchAnimationName(const TCString&)
{
	return false;
}

void ABuildingAnimation::Play()
{
}

void ABuildingAnimation::Stop()
{
}

int ABuildingAnimation::GetPathCodeForName(TPCString&)
{
	return 0;
}

bool ABuildingAnimation::CanPathUserEnter(AUnit&, int)
{
	return true;
}

bool ABuildingAnimation::CanPathUserExit(AUnit&, int)
{
	return true;
}

void ABuildingAnimation::PathUserEnter(AUnit&, int)
{
}

void ABuildingAnimation::PathUserExit(AUnit&, int)
{
}

void ABuildingAnimation::SetLightingNode(TLightingNode*)
{
}

void ABuildingAnimation::OnRenderChange(bool)
{
}

ALocator* ABuildingAnimation::GetLocator()
{
	return GetOwnerBuilding().GetAnimatableObject()->GetLocatorSet()->GetLocator(GetLocatorID());
}

void ABuildingAnimation::Create(AUnitBuilding& building, int, const PProperties* properties)
{
	TPCString name;
	if (!AUnitFactoryUnitType::GetUnitAttribute(name, "Locator", properties))
		return;
	if (ALocator* locator = building.GetAnimatableObject()->GetLocatorSet()->GetLocator(name.GetCString()))
		m_iLocator = locator->GetID();
}

int ABuildingAnimation::GetLocatorID()
{
	return m_iLocator;
}

void ABuildingAnimation::PlayAnimation(const TPCString& name, bool isLooped, bool isLastPoseLocked)
{
	using Animation = AAnimationRef;
	AAnimatableObject* object = GetOwnerBuilding().GetAnimatableObject();
	const AAnimationRef* animation = object->PlayAnimExplicit(
	    OBJECT_ANIM_BLD, name.GetCString(), Animation::DEFAULT_ANIM_WEIGHT, Animation::DEFAULT_ANIM_SPEED,
	    isLooped ? -1.0f : 1.0f, Animation::DEFAULT_NOTIFY_MODE, Animation::DEFAULT_ANIM_PRIORITY, 0.0f, 0.0f,
	    Animation::DEFAULT_ANIM_START, Animation::DEFAULT_ANIM_END);
	if (animation && isLastPoseLocked)
		object->SetLockLastPose(OBJECT_ANIM_BLD, name.GetCString(), true);
}

void ABuildingAnimation::PlayAnimationInstant(const TPCString& name)
{
	using Animation = AAnimationRef;
	AAnimatableObject* object = GetOwnerBuilding().GetAnimatableObject();
	unsigned int id = 0;
	if (!object->GetAnimationID(OBJECT_ANIM_BLD, name.GetCString(), id))
		return;
	auto* animation = const_cast<AAnimationRef*>(object->PlayAnimExplicitInstant(
	    OBJECT_ANIM_BLD, id, Animation::DEFAULT_ANIM_WEIGHT, Animation::DEFAULT_ANIM_SPEED,
	    Animation::DEFAULT_ANIM_LOOP, Animation::DEFAULT_NOTIFY_MODE, Animation::DEFAULT_ANIM_PRIORITY,
	    Animation::DEFAULT_ANIM_BLENDIN_DURATION, Animation::DEFAULT_ANIM_BLENDOUT_DURATION,
	    Animation::DEFAULT_ANIM_START, Animation::DEFAULT_ANIM_END, 0));
	if (!animation)
		return;
	object->SetLockLastPose(OBJECT_ANIM_BLD, name.GetCString(), true);
	object->SetAnimParamsDirect(animation, 1.0f, 1.0f, object->GetAnimLength(animation));
}

bool ABuildingAnimation::IsAnimationPlaying(const TPCString& name) const
{
	return GetOwnerBuilding().GetAnimatableObject()->IsAnimExplicitPlaying(OBJECT_ANIM_BLD, name.GetCString(), false);
}

void ABuildingAnimation::StopAnimation(const TPCString& name)
{
	GetOwnerBuilding().GetAnimatableObject()->StopAnimExplicit(OBJECT_ANIM_BLD, name.GetCString());
}

const AUnitBuilding& ABuildingAnimation::GetOwnerBuilding() const
{
	return static_cast<const AUnitBuilding&>(*m_pBuilding->GetUnit());
}

AUnitBuilding& ABuildingAnimation::GetOwnerBuilding()
{
	return static_cast<AUnitBuilding&>(*m_pBuilding->GetUnit());
}
