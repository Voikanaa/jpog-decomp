// The functions that the state machines call to play animations.

#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationRef.h"
#include "game/ARandomAnimations.h"
#include "game/AUnitBehaviour.h"

using Toshi::TCString;

namespace
{

OBJECT_ANIM_STATES GetState(const AParams& params)
{
	return jpog::FindAnimState(params.GetParam(0).GetString());
}

const TCString& GetName(const AParams& params)
{
	return params.GetParam(1).GetString();
}

// How often to play it, or how long.
float GetLoop(const AParams& params)
{
	const float loop = params.GetParam(2).GetFloat();
	return loop < 0.0f ? -1.0f : loop;
}

bool Play(AAnimatableObject& object, OBJECT_ANIM_STATES state, const TCString& name, float speed, float loop,
          bool notify, float blendOut)
{
	return object.PlayAnimExplicit(state, name, AAnimationRef::DEFAULT_ANIM_WEIGHT, speed, loop, notify,
	                               AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	                               blendOut, AAnimationRef::DEFAULT_ANIM_START,
	                               AAnimationRef::DEFAULT_ANIM_END) != nullptr;
}

bool PlayState(AAnimatableObject& object, OBJECT_ANIM_STATES state, float speed, float loop, bool notify)
{
	return object.PlayAnimState(state, AAnimationRef::DEFAULT_ANIM_WEIGHT, speed, loop, notify,
	                            AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	                            AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	                            AAnimationRef::DEFAULT_ANIM_END) != nullptr;
}

bool PlayInstant(AAnimatableObject& object, OBJECT_ANIM_STATES state, unsigned int id, bool notify)
{
	return object.PlayAnimExplicitInstant(
	           state, id, AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
	           AAnimationRef::DEFAULT_ANIM_LOOP, notify, AAnimationRef::DEFAULT_ANIM_PRIORITY, 0.0f,
	           AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	           AAnimationRef::DEFAULT_ANIM_END, false) != nullptr;
}

AAnimatableObject* GetObject(AUnit* unit)
{
	return unit && unit->IsA(AVisibleUnit::m_sClass) ? static_cast<AVisibleUnit*>(unit)->GetAnimatableObject()
	                                                 : nullptr;
}

AActiveUnit* ToActiveUnit(AUnit* unit)
{
	return unit && unit->IsActiveUnit() ? static_cast<AActiveUnit*>(unit) : nullptr;
}

// The parameter is the index of the text in the values that were passed to the machine.
const TCString& GetPassedString(AUnitBehaviour& behaviour, const AParam& index)
{
	return behaviour.GetPassedParams().GetParam(index.GetInt32()).GetString();
}

} // namespace

AParam AActiveUnit::PlayAnimState(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && PlayState(*object, GetState(params), AAnimationRef::DEFAULT_ANIM_SPEED,
	                           AAnimationRef::DEFAULT_ANIM_LOOP, params.GetParam(1).GetBool());
}

AParam AActiveUnit::PlayAnimStateLooping(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	const float speed = params.NumParams() > 3 ? params.GetParam(3).GetFloat() : AAnimationRef::DEFAULT_ANIM_SPEED;
	return PlayState(*object, GetState(params), speed, GetLoop(params), params.GetParam(1).GetBool());
}

AParam AActiveUnit::PlayAnimLooping(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	const float loop = params.GetParam(3).GetFloat();
	return Play(*object, GetState(params), GetName(params), params.GetParam(4).GetFloat(), loop < 0.0f ? -1.0f : loop,
	            params.GetParam(2).GetBool(), AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION);
}

AParam AActiveUnit::PlayAnim(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	const float blendOut =
	    params.NumParams() == 4 ? params.GetParam(3).GetFloat() : AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION;
	return Play(*object, GetState(params), GetName(params), AAnimationRef::DEFAULT_ANIM_SPEED,
	            AAnimationRef::DEFAULT_ANIM_LOOP, params.GetParam(2).GetBool(), blendOut);
}

AParam AActiveUnit::PlayAnimInstant(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	const OBJECT_ANIM_STATES state = GetState(params);
	unsigned int id;
	return object->GetAnimationID(state, GetName(params), id) &&
	       PlayInstant(*object, state, id, params.GetParam(2).GetBool());
}

AParam AActiveUnit::PlayAnimInstantRandom(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	const OBJECT_ANIM_STATES state = GetState(params);
	unsigned int id;
	return object->GetRandomAnimationID(state, GetName(params), id) &&
	       PlayInstant(*object, state, id, params.GetParam(2).GetBool());
}

AParam AActiveUnit::PlayAnimSpeed(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && Play(*object, GetState(params), GetName(params), params.GetParam(3).GetFloat(),
	                      AAnimationRef::DEFAULT_ANIM_LOOP, params.GetParam(2).GetBool(),
	                      AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION);
}

AParam AActiveUnit::PlayAnimLinked(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	return object->PlayAnimLinked(GetState(params), GetName(params), params.GetParam(2).GetString(),
	                              AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
	                              AAnimationRef::DEFAULT_ANIM_LOOP, params.GetParam(3).GetBool(),
	                              AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	                              AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	                              AAnimationRef::DEFAULT_ANIM_END) != nullptr;
}

AParam AActiveUnit::AnimStateFinished(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return !object || object->GetNotificationAuto(GetState(params));
}

AParam AActiveUnit::AddRandomAnimation(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	object->GetRandAnimController().AddAnimation(GetName(params), GetState(params), params.GetParam(2).GetFloat(),
	                                             params.GetParam(3).GetFloat());
	return true;
}

AParam AActiveUnit::IsAnimStatePlaying(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	const bool onlyWithNotification = params.NumParams() == 2 && params.GetParam(1).GetBool();
	return object && object->IsAnimStatePlaying(GetState(params), onlyWithNotification);
}

AParam AActiveUnit::IsAnimPlaying(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	const bool onlyWithNotification = params.NumParams() == 3 && params.GetParam(2).GetBool();
	return object && object->IsAnimExplicitPlaying(GetState(params), GetName(params), onlyWithNotification);
}

AParam AActiveUnit::IsAnimPlayingTarget(const AParams& params)
{
	AAnimatableObject* object = GetObject(GetTargetedUnit());
	const bool onlyWithNotification = params.NumParams() == 3 && params.GetParam(2).GetBool();
	return object && object->IsAnimExplicitPlaying(GetState(params), GetName(params), onlyWithNotification);
}

AParam AActiveUnit::IsAnimLoaded(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->IsAnimLoaded(GetState(params), GetName(params));
}

AParam AActiveUnit::IsRandomAnimLoaded(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	unsigned int id;
	return object && object->GetRandomAnimationID(GetState(params), GetName(params), id);
}

AParam AActiveUnit::StopAnimState(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->StopAnimState(GetState(params));
}

AParam AActiveUnit::StopAnim(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->StopAnimExplicit(GetState(params), GetName(params));
}

AParam AActiveUnit::StopAnimInstant(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->StopAnimExplicitInstant(GetState(params), GetName(params));
}

AParam AActiveUnit::StopAnimLinked(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->StopAnimLinked(GetState(params), GetName(params), params.GetParam(2).GetString(),
	                                        params.GetParam(3).GetBool());
}

AParam AActiveUnit::IsIdleLocked(const AParams&)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->IsStationaryLockActive();
}

AParam AActiveUnit::SetRunMode(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	const bool canRun = !object->IsMoveInjured() && (m_uiFlags & FLAG_CANNOT_RUN) == 0;
	return object->SetMoveMode(canRun && params.GetParam(0).GetBool());
}

AParam AActiveUnit::SetWalkBackMode(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	const bool isBack = params.GetParam(0).GetBool();
	if (isBack)
		object->SetMoveMode(false);
	object->SetFacingLock(isBack);
	return object->SetMoveWalkBack(isBack);
}

AParam AActiveUnit::SetSick(const AParams& params)
{
	return SetSick(params.GetParam(0).GetBool());
}

AParam AActiveUnit::SetAutoMovementBlend(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->SetAutoMovementBlending(params.GetParam(0).GetBool());
}

AParam AActiveUnit::StopAllUserAnimations(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->StopAllUserAnimations(params.NumParams() == 1 && params.GetParam(0).GetBool());
}

AParam AActiveUnit::SetAutoLinkAnimOff(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->SetAutoLinkOff(GetState(params), GetName(params), params.GetParam(2).GetBool());
}

AParam AActiveUnit::SetAutoLinkAnimOffTarget(const AParams& params)
{
	AAnimatableObject* object = GetObject(GetTargetedUnit());
	return object && object->SetAutoLinkOff(GetState(params), GetName(params), params.GetParam(2).GetBool());
}

AParam AActiveUnit::SetLockLastPose(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->SetLockLastPose(GetState(params), GetName(params), params.GetParam(2).GetBool());
}

AParam AActiveUnit::SetLockLastPoseTarget(const AParams& params)
{
	AAnimatableObject* object = GetObject(GetTargetedUnit()); // the original crashes without a target
	return object && object->SetLockLastPose(GetState(params), GetName(params), params.GetParam(2).GetBool());
}

AParam AActiveUnit::PlayAnimParam(const AParams& params)
{
	const float blendOut =
	    params.NumParams() == 4 ? params.GetParam(3).GetFloat() : AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION;
	return Play(*GetAnimatableObject(), jpog::FindAnimState(GetPassedString(*m_pBehaviour, params.GetParam(0))),
	            GetPassedString(*m_pBehaviour, params.GetParam(1)), AAnimationRef::DEFAULT_ANIM_SPEED,
	            AAnimationRef::DEFAULT_ANIM_LOOP, params.GetParam(2).GetBool(), blendOut);
}

AParam AActiveUnit::PlayAnimParamTarget(const AParams& params)
{
	AActiveUnit* target = ToActiveUnit(GetTargetedUnit());
	return target ? target->PlayAnimParam(params) : AParam(false);
}

AParam AActiveUnit::SetLockLastPoseParam(const AParams& params)
{
	return GetAnimatableObject()->SetLockLastPose(
	    jpog::FindAnimState(GetPassedString(*m_pBehaviour, params.GetParam(0))),
	    GetPassedString(*m_pBehaviour, params.GetParam(1)), params.GetParam(2).GetBool());
}

AParam AActiveUnit::IsAnimPlayingParam(const AParams& params)
{
	return GetAnimatableObject()->IsAnimExplicitPlaying(
	    jpog::FindAnimState(GetPassedString(*m_pBehaviour, params.GetParam(0))),
	    GetPassedString(*m_pBehaviour, params.GetParam(1)), params.GetParam(2).GetBool());
}

AParam AActiveUnit::IsAnimLoadedParam(const AParams& params)
{
	return GetAnimatableObject()->IsAnimLoaded(jpog::FindAnimState(GetPassedString(*m_pBehaviour, params.GetParam(0))),
	                                           GetPassedString(*m_pBehaviour, params.GetParam(1)));
}

AParam AActiveUnit::StopAnimInstantParam(const AParams& params)
{
	return GetAnimatableObject()->StopAnimExplicitInstant(
	    jpog::FindAnimState(GetPassedString(*m_pBehaviour, params.GetParam(0))),
	    GetPassedString(*m_pBehaviour, params.GetParam(1)));
}

AParam AActiveUnit::PlayAnimTarget(const AParams& params)
{
	AAnimatableObject* object = GetObject(GetTargetedUnit());
	return object && Play(*object, GetState(params), GetName(params), AAnimationRef::DEFAULT_ANIM_SPEED,
	                      AAnimationRef::DEFAULT_ANIM_LOOP, params.GetParam(2).GetBool(),
	                      AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION);
}

AParam AActiveUnit::PlayAnimLoopingTarget(const AParams& params)
{
	AActiveUnit* target = ToActiveUnit(GetTargetedUnit());
	return target ? target->PlayAnimLooping(params) : AParam(false);
}

AParam AActiveUnit::PlayAnimLinkedTarget(const AParams& params)
{
	AActiveUnit* target = ToActiveUnit(GetTargetedUnit());
	return target ? target->PlayAnimLinked(params) : AParam(false);
}

AParam AActiveUnit::StopAnimTarget(const AParams& params)
{
	AActiveUnit* target = ToActiveUnit(GetTargetedUnit());
	return target ? target->StopAnim(params) : AParam(false);
}

AParam AActiveUnit::StopAnimStateTarget(const AParams& params)
{
	AActiveUnit* target = ToActiveUnit(GetTargetedUnit());
	return target ? target->StopAnimState(params) : AParam(false);
}

AParam AActiveUnit::StopAnimLinkedTarget(const AParams& params)
{
	AAnimatableObject* object = GetObject(GetTargetedUnit());
	return object && object->StopAnimLinked(GetState(params), GetName(params), params.GetParam(2).GetString(),
	                                        params.GetParam(3).GetBool());
}
