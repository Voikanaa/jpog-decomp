#include "game/AAnimatableObject.h"

#include "game/AAnimBreakpoint.h"
#include "game/AAnimatableObjectCreateData.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationState.h"
#include "game/AAnimationSystem.h"
#include "game/AModel.h"
#include "game/AMoveAnimationSet.h"
#include "game/ANamedAnimation.h"
#include "game/ARandomAnimations.h"
#include "game/UnitLink.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TVector3;

using Model = AModelInstanceData;

namespace
{

enum MoveKinds
{
	MOVE_STATIONARY,
	MOVE_WALK_INJURED,
	MOVE_WALK,
	MOVE_RUN,
};

constexpr int MOVEMENT_RUN = 2; // of OBJECT_MOVEMENT_STATES

void SetFlag(unsigned int& flags, unsigned int flag, bool value)
{
	flags = value ? flags | flag : flags & ~flag;
}

// Null if there are no animations for the state. The original crashes for a model without any animations.
AAnimationState* GetState(const AAnimatableObject& object, OBJECT_ANIM_STATES state)
{
	AAnimatableObjectType* type = object.GetObjectType();
	return type != nullptr ? type->GetState(state) : nullptr;
}

// 0 if there is no such animation.
unsigned int GetID(const AAnimatableObject& object, OBJECT_ANIM_STATES state, const TCString& name)
{
	const AAnimationState* animations = GetState(object, state);
	return animations != nullptr ? animations->GetAnimationID(name) : 0;
}

OBJECT_ANIM_STATES GetStateOf(const AAnimationRef& animation)
{
	return static_cast<OBJECT_ANIM_STATES>(animation.m_pState->GetStateID());
}

// `next` follows the animation when it ends.
void StopWithLink(AAnimationRef& animation, unsigned int next, bool freezesAttached)
{
	animation.m_uiLinkedAnimation = next;
	animation.m_uiFlags |= AAnimationRef::FLAG_STOPPING;
	SetFlag(animation.m_uiFlags, AAnimationRef::FLAG_LINK_FREEZES_ATTACHED, freezesAttached);
}

// For an animation that needs the object to stand still.
void LockStationary(AAnimatableObject& object)
{
	unsigned int& flags = object.GetModelInstance()->m_uiFlags;
	flags = (flags & ~Model::FLAG_STATIONARY) | Model::FLAG_STATIONARY_LOCK;
	object.StopAnimState(OBJECT_ANIM_IDLE);
	object.StopAnimState(OBJECT_ANIM_RUN);
	object.StopAnimState(OBJECT_ANIM_WALK);
	object.StopAnimState(OBJECT_ANIM_TURN);
}

// Plays what follows an animation that has ended: the loop after a start, the end after a loop, or the linked one.
void PlayNext(AAnimatableObject& object, const AAnimationRef& animation, bool wasAdded)
{
	const AAnimationState& state = *animation.m_pState;
	const bool isStopping = (animation.m_uiFlags & AAnimationRef::FLAG_STOPPING) != 0;
	unsigned int next = animation.m_uiLinkedAnimation;
	float loop = 1.0f;
	float blendOut = AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION;
	bool freezesAttached = false;
	if (next != 0)
	{
		freezesAttached = (animation.m_uiFlags & AAnimationRef::FLAG_LINK_FREEZES_ATTACHED) != 0;
	}
	else if ((animation.m_uiFlags & AAnimationRef::FLAG_NO_LINK) != 0)
	{
		return;
	}
	else if (state.IsStart(animation.m_uiID))
	{
		if (wasAdded)
			next = state.GetNextAnimation(animation.m_uiID);
		if (next != 0 && isStopping && !state.HasMultipleEnds())
		{
			next = state.GetNextAnimation(next); // without the loop
		}
		else if (state.HasLoop())
		{
			loop = -1.0f;
			blendOut = 0.0f;
		}
	}
	else if (state.IsLoop(animation.m_uiID) && !state.HasMultipleEnds())
	{
		next = state.GetNextAnimation(animation.m_uiID);
	}
	if (next != 0)
		object.PlayAnimExplicitInstant(
		    GetStateOf(animation), next, AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED, loop,
		    AAnimationRef::DEFAULT_NOTIFY_MODE, AAnimationRef::DEFAULT_ANIM_PRIORITY, 0.0f, blendOut,
		    AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END, freezesAttached);
}

// Calls the breakpoints after the last time up to this one.
void CallBreakpoints(AVisibleUnit& unit, const AAnimationRef& animation, float time)
{
	TNodeList<AAnimBreakpoint>& breakpoints = *animation.m_pBreakpoints;
	for (AAnimBreakpoint* breakpoint = breakpoints.Begin(); breakpoint != breakpoints.End();
	     breakpoint = breakpoint->Next())
	{
		if (breakpoint->GetBPTime() > time)
			break;
		if (breakpoint->GetBPTime() > animation.m_fLastTime)
			breakpoint->ExecuteCallback(unit);
	}
}

// How far the head turns: slower near the target, but the last bit at once.
float GetSeekStep(float value, float target, float speed, float deltaTime)
{
	const float distance = TMath::Abs(target - value);
	const float factor = distance + distance;
	return speed * deltaTime * (factor < 0.01f ? 1.0f : factor);
}

} // namespace

AnimNotifyNode::AnimNotifyNode() : m_uiState(0)
{
}

// The original copies the links of the list too, which breaks it.
AnimNotifyNode& AnimNotifyNode::operator=(const AnimNotifyNode& other)
{
	m_uiState = other.m_uiState;
	return *this;
}

AnimNotifyNode::~AnimNotifyNode() = default;

JPOG_DEFINE_CLASS(AAnimatableObject, TObject)

AMoveAnimationSet AAnimatableObject::sm_oDefaultMoveSet(true);

AAnimatableObject::AAnimatableObject() : m_pRandomAnimations(new ARandomAnimations(*this))
{
	for (int i = 0; i < 3; ++i)
		m_oFreeMoveAnimations.InsertTail(new AAnimRefPtr());
}

AAnimatableObject::~AAnimatableObject()
{
	if (AAnimationSystem* system = GetAnimationSystem())
		system->DeInitialiseModel(m_pModel);
	delete m_pRandomAnimations;
}

AAnimatableObject* AAnimatableObject::LoadAnimatableObject(const TCString& modelName, AFadeDist::Type fadeType,
                                                           bool isCached)
{
	return LoadAnimatableObject(modelName, fadeType, jpog::GetSceneNode(), isCached);
}

AAnimatableObject* AAnimatableObject::LoadAnimatableObject(const TCString& modelName, AFadeDist::Type fadeType,
                                                           Toshi::TResource* parent, bool isCached)
{
	auto* object = new AAnimatableObject();
	AAnimatableObjectCreateData data;
	data.SetModelName(modelName);
	data.SetCached(isCached);
	data.SetFadeType(fadeType);
	object->Create(data, parent);
	object->SetVisible(true);
	return object;
}

bool AAnimatableObject::Create(AAnimatableObjectCreateData& data, Toshi::TResource* parent)
{
	if (AAnimationSystem* system = GetAnimationSystem())
	{
		m_pModel = system->InstantiateNewModel(data, parent);
		SetScaleDirect(data.m_fModelSize);
		m_pObjectType = system->GetAnimationMapping(data.m_sModelName);
	}
	return true;
}

void AAnimatableObject::Update(float deltaTime, AVisibleUnit* unit, const TVector3& position, const TVector3& direction,
                               float turn, float speed, float turnSpeed, float minTurn)
{
	if (m_pModel == nullptr)
		return;
	if ((m_pModel->m_uiFlags & Model::FLAG_POSITION_LOCKED) == 0)
		m_pModel->m_oPosition = position;
	if ((m_pModel->m_uiFlags & Model::FLAG_FACING_LOCKED) == 0)
		m_pModel->m_oDirection = direction;
	if ((m_pModel->m_uiFlags & Model::FLAG_NO_AUTO_MOVE) == 0)
	{
		const float minAngle = minTurn * (TMath::TWO_PI / 180.0f);
		float animationSpeed = 0.0f;
		m_pSpeedAnimation = nullptr;
		SetMovementAnim(deltaTime, speed, animationSpeed, TMath::Abs(turn) > minAngle, turnSpeed);
		SetTurnAnim(deltaTime, turn, animationSpeed);
	}
	else
	{
		m_pMoveAnimation = nullptr;
	}
	SeekUpdate(deltaTime);
	UpdateAnims(deltaTime, unit);
}

void AAnimatableObject::UpdateAnims(float deltaTime, AVisibleUnit* unit)
{
	if (GetAnimationSystem() != nullptr)
		PlayAnims(unit, m_oAnimations, 12);
	m_pRandomAnimations->Update(deltaTime);
}

void AAnimatableObject::PlayAnim(OBJECT_ANIM_STATES state, const TCString& name, bool isLooped, bool isLastPoseLocked)
{
	StopAllUserAnimations(false);
	SetAutoMovementBlending(false);
	const AAnimationRef* animation =
	    PlayAnimExplicit(state, name, AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
	                     isLooped ? -1.0f : AAnimationRef::DEFAULT_ANIM_LOOP, AAnimationRef::DEFAULT_NOTIFY_MODE,
	                     AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	                     AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	                     AAnimationRef::DEFAULT_ANIM_END);
	if (animation != nullptr && isLastPoseLocked)
		SetLockLastPose(state, name, true);
}

void AAnimatableObject::PlayAnim(const ANamedAnimation& animation, bool isLooped, bool isLastPoseLocked)
{
	if (!animation.IsStateValid())
		return;
	const AAnimationRef* played =
	    PlayAnimExplicit(animation.m_eState, animation.m_sName, AAnimationRef::DEFAULT_ANIM_WEIGHT,
	                     AAnimationRef::DEFAULT_ANIM_SPEED, isLooped ? -1.0f : AAnimationRef::DEFAULT_ANIM_LOOP,
	                     AAnimationRef::DEFAULT_NOTIFY_MODE, AAnimationRef::DEFAULT_ANIM_PRIORITY, 0.0f, 0.0f,
	                     AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
	if (played != nullptr && isLastPoseLocked)
		SetLockLastPose(animation.m_eState, animation.m_sName, true);
}

void AAnimatableObject::StopAnim(const ANamedAnimation& animation, const ANamedAnimation& next)
{
	if (animation.IsStateValid())
		StopAnimLinked(animation.m_eState, animation.m_sName, next.m_sName, false);
}

void AAnimatableObject::StopAnimUsingStartAnim(const ANamedAnimation& start, const ANamedAnimation& next)
{
	if (start.IsStateValid())
		StopAnimLinked(start.m_eState, start.GetLoopNameFromStartName(), next.m_sName, false);
}

const AAnimationRef* AAnimatableObject::PlayAnimState(OBJECT_ANIM_STATES state, float weight, float speed, float loop,
                                                      bool notify, float priority, float blendIn, float blendOut,
                                                      float start, float end)
{
	const AAnimationState* animations = GetState(*this, state);
	if (animations == nullptr)
		return nullptr;
	return PlayAnimExplicit(state, animations->GetFirstAnimationID(), weight, speed, loop, notify, priority, blendIn,
	                        blendOut, start, end);
}

const AAnimationRef* AAnimatableObject::PlayAnimExplicit(OBJECT_ANIM_STATES state, const TCString& name, float weight,
                                                         float speed, float loop, bool notify, float priority,
                                                         float blendIn, float blendOut, float start, float end)
{
	return PlayAnimExplicit(state, GetID(*this, state, name), weight, speed, loop, notify, priority, blendIn, blendOut,
	                        start, end);
}

const AAnimationRef* AAnimatableObject::PlayAnimExplicit(OBJECT_ANIM_STATES state, unsigned int id, float weight,
                                                         float speed, float loop, bool notify, float, float blendIn,
                                                         float blendOut, float, float)
{
	AAnimationState* animations = GetState(*this, state);
	if (id == 0 || animations == nullptr) // the original crashes for an ID of a missing state
		return nullptr;
	AAnimationRef* animation = nullptr;
	PushAnim(m_oAnimations, &animation, animations, id, weight, speed, loop, notify, blendIn, blendOut,
	         AAnimationRef::DEFAULT_LINKED_ANIM);
	return animation;
}

const AAnimationRef* AAnimatableObject::PlayAnimExplicitInstant(OBJECT_ANIM_STATES state, unsigned int id, float weight,
                                                                float speed, float loop, bool notify, float,
                                                                float blendIn, float blendOut, float, float,
                                                                bool freezesAttached)
{
	AAnimationState* animations = GetState(*this, state);
	if (id == 0 || animations == nullptr)
		return nullptr;
	AAnimationRef* animation = nullptr;
	const bool isNew = PushAnim(m_oAnimations, &animation, animations, id, weight, speed, loop, notify, blendIn,
	                            blendOut, AAnimationRef::DEFAULT_LINKED_ANIM);
	if (freezesAttached)
		animation->m_uiFlags |= AAnimationRef::FLAG_FREEZE_ATTACHED;
	AAnimationSystem& system = *GetAnimationSystem();
	system.AddAnimationControlled(*animation, m_pModel);
	system.ModifyAnimationParams(*animation, m_pModel);
	if (isNew && animation->m_pState->NeedIdleLock() && (m_pModel->m_uiFlags & Model::FLAG_STATIONARY) != 0)
		LockStationary(*this);
	return animation;
}

const AAnimationRef* AAnimatableObject::PlayAnimLinked(OBJECT_ANIM_STATES state, const TCString& name,
                                                       const TCString& nextName, float weight, float speed, float loop,
                                                       bool notify, float, float blendIn, float blendOut, float, float)
{
	const unsigned int id = GetID(*this, state, name);
	if (id == 0)
		return nullptr;
	AAnimationRef* animation = nullptr;
	PushAnim(m_oAnimations, &animation, GetState(*this, state), id, weight, speed, loop, notify, blendIn, blendOut,
	         GetID(*this, state, nextName));
	return animation;
}

bool AAnimatableObject::FindAnimation(const TCString& fullName, OBJECT_ANIM_STATES& state, unsigned int& id)
{
	TCString name(fullName);
	state = AAnimatableObjectType::FindState(name);
	id = state != OBJECT_ANIM_COUNT ? GetID(*this, state, name) : 0;
	return id != 0;
}

bool AAnimatableObject::GetAnimName(OBJECT_ANIM_STATES state, unsigned int id, TCString& name)
{
	const AAnimationState* animations = GetState(*this, state);
	if (animations == nullptr)
		return false;
	name = animations->GetAnimName(id);
	return true;
}

bool AAnimatableObject::GetAnimationID(OBJECT_ANIM_STATES state, const TCString& name, unsigned int& id)
{
	const AAnimationState* animations = GetState(*this, state);
	if (animations == nullptr)
		return false;
	id = animations->GetAnimationID(name);
	return id != 0;
}

bool AAnimatableObject::GetRandomAnimationID(OBJECT_ANIM_STATES state, const TCString& nameStart, unsigned int& id)
{
	const AAnimationState* animations = GetState(*this, state);
	if (animations == nullptr)
		return false;
	id = animations->GetRandomAnimationID(nameStart);
	return id != 0;
}

bool AAnimatableObject::StopAnimStateLinked(OBJECT_ANIM_STATES state, const TCString& nextName, bool freezesAttached)
{
	AAnimationRef* animation = GetAnimFromList(m_oAnimations, state);
	if (animation == nullptr)
		return false;
	StopWithLink(*animation, GetID(*this, state, nextName), freezesAttached);
	return true;
}

bool AAnimatableObject::StopAnimLinked(OBJECT_ANIM_STATES state, const TCString& name, const TCString& nextName,
                                       bool freezesAttached)
{
	const unsigned int id = GetID(*this, state, name);
	if (id == 0)
		return false;
	if (AAnimationRef* animation = GetAnimFromList(m_oAnimations, id))
		StopWithLink(*animation, GetID(*this, state, nextName), freezesAttached);
	return true;
}

bool AAnimatableObject::StopAnimExplicit(OBJECT_ANIM_STATES state, const TCString& name)
{
	return StopAnimExplicit(state, GetID(*this, state, name));
}

bool AAnimatableObject::StopAnimExplicit(OBJECT_ANIM_STATES state, unsigned int id)
{
	if (id == 0 || GetState(*this, state) == nullptr)
		return false;
	StopAnimExplicit(GetAnimFromList(m_oAnimations, id));
	return true;
}

bool AAnimatableObject::StopAnimExplicitInstant(OBJECT_ANIM_STATES state, const TCString& name)
{
	AAnimationRef* animation = GetAnimFromList(m_oAnimations, GetID(*this, state, name));
	if (animation == nullptr)
		return false;
	animation->m_fBlendOut = 0.0f;
	GetAnimationSystem()->StopAnimation(*animation, m_pModel);
	return true;
}

bool AAnimatableObject::StopAnimState(OBJECT_ANIM_STATES state)
{
	AAnimationRef* animation = GetAnimFromList(m_oAnimations, state);
	if (animation == nullptr)
		return false;
	for (; animation != nullptr; animation = GetNextAnimFromList(m_oAnimations, state, animation))
		animation->m_uiFlags |= AAnimationRef::FLAG_STOPPING;
	return true;
}

bool AAnimatableObject::StopAllUserAnimations(bool withoutBlend)
{
	StopAllUserAnimationsInstant(withoutBlend);
	return true;
}

bool AAnimatableObject::StopAllUserAnimationsInstant(bool withoutBlend)
{
	for (AAnimationRef* animation = m_oAnimations.Begin(); animation != m_oAnimations.End();
	     animation = animation->Next())
	{
		animation->m_uiFlags |= AAnimationRef::FLAG_STOPPING | AAnimationRef::FLAG_NO_LINK;
		animation->m_uiLinkedAnimation = 0;
		if (withoutBlend)
			animation->m_fBlendOut = 0.0f;
		GetAnimationSystem()->StopAnimation(*animation, m_pModel);
	}
	m_pModel->m_uiFlags &= ~(Model::FLAG_SEEKING | Model::FLAG_SEEK_MOVING | Model::FLAG_SEEK_ENDING);
	m_pRandomAnimations->Clear();
	return true;
}

bool AAnimatableObject::SetAutoMovementBlending(bool isOn)
{
	if (isOn)
	{
		m_pModel->m_uiFlags &= ~Model::FLAG_NO_AUTO_MOVE;
	}
	else if (IsAutoMovementBlendOn())
	{
		StopAllUserAnimations(false);
		m_pModel->m_fTurnWeight = 0.0f;
		m_pModel->m_uiFlags |= Model::FLAG_NO_AUTO_MOVE;
	}
	return true;
}

bool AAnimatableObject::SetAutoLinkOff(OBJECT_ANIM_STATES state, const TCString& name, bool isOff)
{
	const unsigned int id = GetID(*this, state, name);
	if (id == 0)
		return false;
	if (AAnimationRef* animation = GetAnimFromList(m_oAnimations, id))
		SetFlag(animation->m_uiFlags, AAnimationRef::FLAG_NO_LINK, isOff);
	return true;
}

bool AAnimatableObject::SetLockLastPose(OBJECT_ANIM_STATES state, const TCString& name, bool isLocked)
{
	const unsigned int id = GetID(*this, state, name);
	AAnimationRef* animation = id != 0 ? GetAnimFromList(m_oAnimations, id) : nullptr;
	if (animation == nullptr)
		return false;
	animation->m_uiFlags |= AAnimationRef::FLAG_LOCK_LAST_POSE;
	return GetAnimationSystem()->LockLastPose(isLocked, animation, m_pModel);
}

bool AAnimatableObject::SetAnimParamsDirect(AAnimationRef* animation, float weight, float speed, float time)
{
	animation->m_fWeight = weight;
	animation->m_fSpeed = speed;
	AAnimationSystem& system = *GetAnimationSystem();
	system.SetAnimTime(m_pModel, *animation, time);
	system.SetAnimationParam(*animation, ANIMATION_PARAM_WEIGHT, m_pModel);
	system.SetAnimationParam(*animation, ANIMATION_PARAM_SPEED, m_pModel);
	return true;
}

float AAnimatableObject::GetAnimTime(OBJECT_ANIM_STATES state, const TCString& name)
{
	const unsigned int id = GetID(*this, state, name);
	AAnimationRef* animation = id != 0 ? GetAnimFromList(m_oAnimations, id) : nullptr;
	return animation != nullptr ? GetAnimationSystem()->GetAnimTime(m_pModel, *animation) : 0.0f;
}

float AAnimatableObject::GetAnimWeight(OBJECT_ANIM_STATES state, const TCString& name)
{
	const unsigned int id = GetID(*this, state, name);
	const AAnimationRef* animation = id != 0 ? GetAnimFromList(m_oAnimations, id) : nullptr;
	return animation != nullptr ? animation->m_fWeight : 0.0f;
}

AnimNotifyNode* AAnimatableObject::GetNotification(unsigned int state)
{
	for (AnimNotifyNode* node = m_oNotifications.Begin(); node != m_oNotifications.End(); node = node->Next())
	{
		if (node->m_uiState == state)
			return node;
	}
	return nullptr;
}

bool AAnimatableObject::RemoveNotification(unsigned int state)
{
	AnimNotifyNode* node = GetNotification(state);
	if (node == nullptr)
		return false;
	m_oNotifications.Remove(node);
	m_oFreeNotifications.InsertTail(node);
	return true;
}

bool AAnimatableObject::SetMoveWalkBack(bool isBack)
{
	SetFlag(m_pModel->m_uiFlags, Model::FLAG_WALK_BACK, isBack);
	m_pMoveAnimation = nullptr;
	return true;
}

bool AAnimatableObject::IsAnimStatePlaying(OBJECT_ANIM_STATES state, bool onlyWithNotification)
{
	const AAnimationRef* animation = GetAnimFromList(m_oAnimations, state);
	return animation != nullptr && (!onlyWithNotification || (animation->m_uiFlags & AAnimationRef::FLAG_NOTIFY) != 0);
}

bool AAnimatableObject::IsAnimExplicitPlaying(OBJECT_ANIM_STATES state, const TCString& name, bool onlyWithNotification)
{
	const unsigned int id = GetID(*this, state, name);
	const AAnimationRef* animation = id != 0 ? GetAnimFromList(m_oAnimations, id) : nullptr;
	return animation != nullptr && (!onlyWithNotification || (animation->m_uiFlags & AAnimationRef::FLAG_NOTIFY) != 0);
}

bool AAnimatableObject::IsAnimLoaded(OBJECT_ANIM_STATES state, const TCString& name)
{
	return GetID(*this, state, name) != 0;
}

bool AAnimatableObject::SeekStartHorzDirectDelta(float delta)
{
	float target = m_pModel->m_fSeekHorizontalTarget + delta;
	if (target < -1.0f)
		target = -1.0f;
	else if (target > 1.0f)
		target = 1.0f;
	return SeekStartHorzDirectTarget(target, m_pModel->m_fSeekSpeed);
}

bool AAnimatableObject::SeekStartVertDirectDelta(float delta)
{
	float target = m_pModel->m_fSeekVerticalTarget + delta;
	if (target < -1.0f)
		target = -1.0f;
	else if (target > 1.0f)
		target = 1.0f;
	return SeekStartVertDirectTarget(target, m_pModel->m_fSeekSpeed);
}

bool AAnimatableObject::SeekStartHorzDirectTarget(float target, float speed)
{
	m_pModel->m_fSeekHorizontalTarget = target;
	m_pModel->m_fSeekSpeed = speed;
	m_pModel->m_uiFlags |= Model::FLAG_SEEKING | Model::FLAG_SEEK_MOVING;
	m_pModel->m_uiFlags &= ~Model::FLAG_SEEK_ENDING;
	return true;
}

bool AAnimatableObject::SeekStartVertDirectTarget(float target, float speed)
{
	m_pModel->m_fSeekVerticalTarget = target;
	m_pModel->m_fSeekSpeed = speed;
	m_pModel->m_uiFlags |= Model::FLAG_SEEKING | Model::FLAG_SEEK_MOVING;
	m_pModel->m_uiFlags &= ~Model::FLAG_SEEK_ENDING;
	return true;
}

bool AAnimatableObject::SeekStart(const TVector3& target, const TVector3& position, const TVector3& direction, bool,
                                  float speed, float maxHorizontal, float maxVertical)
{
	const float horizontalScale = 1.0f / TMath::HALF_PI; // for up to a quarter turn to the sides
	const float verticalScale = 1.0f / (0.5f * TMath::HALF_PI);
	TVector3 toTarget = target - position;
	TVector3 flatToTarget(toTarget.x, 0.0f, toTarget.z);
	flatToTarget.Normalise();
	TVector3 flatDirection(direction.x, 0.0f, direction.z);
	flatDirection.Normalise();
	const float cosine = TVector3::DotProduct(flatDirection, flatToTarget);
	// The cosine can be a bit more than 1, which has no angle (NaN). The comparisons are written so that they treat
	// that as the original's do: it becomes the limit.
	float angle = TMath::ACos(cosine);
	if (!(maxHorizontal >= angle))
		angle = maxHorizontal;
	toTarget.Normalise();

	bool isLeft;
	if (!(cosine >= -0.998f) || TMath::Abs(toTarget.y) > 0.9f)
	{
		// Straight behind, above or below: the side it looks to now.
		isLeft = !(m_pModel->m_fSeekHorizontalTarget >= 0.0f);
	}
	else
	{
		TVector3 cross;
		cross.CrossProduct(flatToTarget, flatDirection);
		isLeft = cross.y >= 0.0f;
	}
	m_pModel->m_fSeekHorizontalTarget = (isLeft ? -angle : angle) * horizontalScale;

	float elevation = TMath::ASin(-toTarget.y);
	if (!(elevation >= -maxVertical))
		elevation = -maxVertical;
	else if (maxVertical < elevation)
		elevation = maxVertical;
	return SeekStartVertDirectTarget(elevation * verticalScale, speed);
}

Toshi::TSkeletonBone* AAnimatableObject::GetBoneByName(const TCString& name)
{
	Toshi::TGFXFileInstanceObject* instance = m_pModel->GetSequence();
	if (instance == nullptr)
		return nullptr;
	return instance->GetModelInstance()->GetSkeletonInstance()->GetSkeleton()->GetBone(name.GetString(0), 0);
}

void AAnimatableObject::SetModelSizeDeltaIncr(float delta, float max)
{
	m_pModel->m_fModelSize += delta;
	if (m_pModel->m_fModelSize > max)
		m_pModel->m_fModelSize = max;
	else if (m_pModel->m_fModelSize < 0.0001f)
		m_pModel->m_fModelSize = 0.0001f;
	SetScaleDirect(m_pModel->m_fModelSize);
}

void AAnimatableObject::SetModelSizeDeltaDecr(float delta, float min)
{
	m_pModel->m_fModelSize -= delta;
	if (m_pModel->m_fModelSize < min)
		m_pModel->m_fModelSize = min;
	SetScaleDirect(m_pModel->m_fModelSize);
}

void AAnimatableObject::SetTranslateDirect(const TVector3& position)
{
	if (m_pModel == nullptr)
		return;
	GetAnimationSystem()->SetTranslateDirect(m_pModel, position);
	m_pModel->m_oPosition = position;
}

void AAnimatableObject::SetQuatDirect(const Toshi::TQuaternion& rotation)
{
	if (m_pModel != nullptr)
		GetAnimationSystem()->SetQuatDirect(m_pModel, rotation);
}

void AAnimatableObject::SetEulerDirect(const TVector3& angles)
{
	if (m_pModel != nullptr)
		GetAnimationSystem()->SetEulerDirect(m_pModel, angles);
}

void AAnimatableObject::SetScaleDirect(const TVector3& scale)
{
	if (m_pModel != nullptr)
		GetAnimationSystem()->SetScaleDirect(m_pModel, scale);
}

void AAnimatableObject::SetFacingDirect(const TVector3& direction)
{
	if (m_pModel == nullptr)
		return;
	GetAnimationSystem()->SetFacingDirect(m_pModel, direction);
	m_pModel->m_oDirection = direction;
}

void AAnimatableObject::GetTranslateDirect(TVector3& position)
{
	if (m_pModel != nullptr)
		GetAnimationSystem()->GetTranslateDirect(m_pModel, position);
}

void AAnimatableObject::GetFacingDirect(TVector3& direction)
{
	if (m_pModel != nullptr)
		GetAnimationSystem()->GetFacingDirect(m_pModel, direction);
}

void AAnimatableObject::SetVisible(bool isVisible)
{
	if (m_pModel != nullptr)
		SetFlag(m_pModel->m_uiFlags, Model::FLAG_VISIBLE, isVisible);
}

void AAnimatableObject::SetRender(bool isRendered, bool isUpdated)
{
	if (m_pModel != nullptr)
		GetAnimationSystem()->SetVisible(m_pModel, isRendered, isUpdated);
}

void AAnimatableObject::AttachToUnit(AAnimatableObject* parent, ALocator* parentLocator, ALocator* locator)
{
	if (AAnimationSystem* system = GetAnimationSystem())
	{
		system->AttachUnit(parent->m_pModel, m_pModel, parentLocator, locator, nullptr);
		m_pModel->m_uiFlags |= Model::FLAG_OWN_TRANSFORM;
	}
}

void AAnimatableObject::SetNoTransformAttachedUnit()
{
	if (AAnimationSystem* system = GetAnimationSystem())
		system->SetNoTransformAttachedUnit(m_pModel);
}

void AAnimatableObject::SetUpdateModel(bool isUpdated)
{
	if (AAnimationSystem* system = GetAnimationSystem())
		system->SetUpdateModel(m_pModel, isUpdated);
}

bool AAnimatableObject::DetachFromUnit(AAnimatableObject* parent)
{
	AAnimationSystem* system = GetAnimationSystem();
	if (system == nullptr || !system->DetachChildUnit(parent != nullptr ? parent->m_pModel : nullptr, m_pModel))
		return false;
	m_pModel->m_uiFlags &= ~Model::FLAG_OWN_TRANSFORM;
	SetScaleDirect(m_pModel->m_fModelSize);
	return true;
}

void AAnimatableObject::RemoveAllAnimBreakpoints()
{
	for (int i = 0; i < OBJECT_ANIM_COUNT; ++i)
	{
		if (AAnimationState* animations = GetState(*this, static_cast<OBJECT_ANIM_STATES>(i)))
			animations->RemoveAllAnimBreakpoints();
	}
}

void AAnimatableObject::ClearAll()
{
	StopAllUserAnimationsInstant(false);
	m_oFreeAnimations.TakeAll(m_oAnimations);
	m_pSpeedAnimation = nullptr;
	m_pMoveAnimation = nullptr;
	RemoveAllNotifications();
	DetachFromUnit(nullptr);
	m_pModel->m_fMoveSpeed = 0.0f;
	m_pModel->m_fTurnWeight = 0.0f;
	// These say where the animation system keeps the model; the original clears them too, and loses its instance.
	m_pModel->m_uiFlags &= Model::FLAG_CACHED | Model::FLAG_HAS_INSTANCE | Model::FLAG_NOT_UPDATED;
	m_pModel->m_uiFlags |= Model::FLAG_VISIBLE | Model::FLAG_STATIONARY;
	m_pModel->m_iSeekState = OBJECT_ANIM_LOOK;
	m_pModel->m_fSeekHorizontal = 0.0f;
	m_pModel->m_fSeekVertical = 0.0f;
	m_pModel->m_fSeekHorizontalTarget = 0.0f;
	m_pModel->m_fSeekVerticalTarget = 0.0f;
	m_pModel->m_fSeekSpeed = 1.0f;
}

bool AAnimatableObject::SetMaterialBlend(signed char stage0, signed char stage1, signed char stage2, signed char stage3)
{
	if (Toshi::TGFXFileInstanceObject* instance = m_pModel->GetSequence())
		instance->SetTextureStages(stage0, stage1, stage2, stage3);
	return true;
}

bool AAnimatableObject::SetMaterialBlendAlpha(unsigned char alpha0, unsigned char alpha1, unsigned char alpha2,
                                              unsigned char alpha3)
{
	if (Toshi::TGFXFileInstanceObject* instance = m_pModel->GetSequence())
		instance->SetTextureAlphas(alpha0, alpha1, alpha2, alpha3);
	return true;
}

bool AAnimatableObject::SetSingleMaterial(int material)
{
	m_pModel->m_iMaterial = static_cast<signed char>(material);
	GetAnimationSystem()->UpdateMaterial(m_pModel);
	return true;
}

void AAnimatableObject::SetMovementAnim(float deltaTime, float speed, float& animationSpeed, bool isTurning,
                                        float turnSpeed)
{
	MoveKinds kind = MOVE_RUN;
	float scale = 1.0f;
	OBJECT_MOVEMENT_STATES movement = static_cast<OBJECT_MOVEMENT_STATES>(1);
	if (speed < 0.0001f && !isTurning)
	{
		kind = MOVE_STATIONARY;
		movement = static_cast<OBJECT_MOVEMENT_STATES>(0);
	}
	else if ((m_pModel->m_uiFlags & Model::FLAG_INJURED) != 0)
	{
		kind = MOVE_WALK_INJURED;
		scale = 0.25f;
	}
	else if ((m_pModel->m_uiFlags & Model::FLAG_WALK) != 0)
	{
		kind = MOVE_WALK;
		scale = 0.5f;
	}
	else
	{
		movement = static_cast<OBJECT_MOVEMENT_STATES>(MOVEMENT_RUN);
	}
	if (movement != m_eMovement)
	{
		m_eMovement = movement;
		m_pModel->m_uiFlags |= Model::FLAG_MOVE_CHANGED;
	}

	float turnTarget = scale * (turnSpeed < 0.25f ? 0.25f : turnSpeed);
	if (turnTarget > 1.0f)
		turnTarget = 1.0f;
	float& current = m_pModel->m_fMoveSpeed;
	if (!isTurning || !(speed < turnSpeed))
		current =
		    current < speed ? TMath::IncrMaxf(current, deltaTime, speed) : TMath::DecrMinf(current, deltaTime, speed);
	else if (current < turnTarget)
		current = TMath::IncrMaxf(current, 0.5f * deltaTime, turnTarget);
	else if (turnTarget < speed)
		current = TMath::IncrMaxf(current, deltaTime, speed);
	else
		current = TMath::DecrMinf(current, 0.5f * deltaTime, turnTarget);

	switch (kind)
	{
	case MOVE_STATIONARY:
		SetStationaryAnim(deltaTime, animationSpeed);
		break;
	case MOVE_WALK_INJURED:
		SetWalkInjuredAnim(deltaTime, animationSpeed);
		break;
	case MOVE_WALK:
		SetWalkAnim(deltaTime, animationSpeed);
		break;
	case MOVE_RUN:
		SetRunAnim(deltaTime, animationSpeed);
		break;
	}
}

void AAnimatableObject::PrintDebugAnimationData()
{
}

bool AAnimatableObject::PushAnim(TNodeList<AAnimationRef>& list, AAnimationRef** animation, AAnimationState* state,
                                 unsigned int id, float weight, float speed, float loop, bool notify, float blendIn,
                                 float blendOut, unsigned int linkedAnimation)
{
	bool continuesLoop = false;
	AAnimationRef* playing;
	if (state->IsStart(id))
	{
		const auto stateID = static_cast<OBJECT_ANIM_STATES>(state->GetStateID());
		playing = GetAnimFromList(list, stateID);
		if (playing != nullptr)
		{
			if (playing->m_pState->IsLoop(playing->m_uiID))
				continuesLoop = true;
			else if (playing->m_pState->IsEnd(playing->m_uiID))
				playing = GetNextAnimFromList(list, stateID, playing);
			else
				playing = nullptr;
		}
	}
	else
	{
		playing = GetAnimFromList(list, id);
	}
	if (playing != nullptr)
	{
		playing->m_fWeight = weight;
		playing->m_fBlendIn = blendIn;
		playing->m_fBlendOut = blendOut;
		playing->m_fSpeed = speed;
		playing->m_fLoop = continuesLoop ? -1.0f : loop;
		playing->m_uiLinkedAnimation = linkedAnimation;
		playing->m_uiFlags &= ~AAnimationRef::FLAG_STOPPING;
		SetFlag(playing->m_uiFlags, AAnimationRef::FLAG_NOTIFY, notify);
		GetAnimationSystem()->IsAnimationPlaying(*playing, m_pModel); // notices when it blends out
		if ((playing->m_uiFlags & AAnimationRef::FLAG_STOPPED) != 0)  // starts again
			playing->m_uiFlags &=
			    ~(AAnimationRef::FLAG_PLAYING | AAnimationRef::FLAG_ADDED | AAnimationRef::FLAG_STOPPED);
		*animation = playing;
		return false;
	}

	AAnimationRef* added = m_oFreeAnimations.Begin();
	if (added == m_oFreeAnimations.End())
		added = new AAnimationRef();
	else
		m_oFreeAnimations.Remove(added);
	added->Set(state, id, weight, speed, loop, notify, AAnimationRef::DEFAULT_ANIM_PRIORITY, blendIn, blendOut,
	           linkedAnimation, AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
	*animation = added;
	m_oAnimations.InsertTail(added); // not into `list`, which is always this one
	return true;
}

int AAnimatableObject::PlayAnims(AVisibleUnit* unit, TNodeList<AAnimationRef>& list, int maxCount)
{
	constexpr unsigned int PLAYING = AAnimationRef::FLAG_PLAYING;
	constexpr unsigned int ADDED = AAnimationRef::FLAG_ADDED;
	AAnimationSystem& system = *GetAnimationSystem();
	int count = 0;
	AAnimationRef* next = nullptr;
	for (AAnimationRef* animation = list.Begin(); count < maxCount && animation != list.End(); animation = next)
	{
		bool hasEnded = false;
		if ((animation->m_uiFlags & AAnimationRef::FLAG_STOPPING) != 0)
		{
			hasEnded = !system.IsAnimationPlaying(*animation, m_pModel);
			if (animation->m_fLoop < 0.0f && !hasEnded)
			{
				animation->m_fSpeed = 1.0f;
				if (animation->m_pState->HasEnd())
				{
					animation->m_fLoop = 1.0f; // finishes the round
				}
				else
				{
					system.ModifyAnimationParams(*animation, m_pModel);
					system.StopAnimation(*animation, m_pModel);
				}
			}
			system.ModifyAnimationParams(*animation, m_pModel);
		}
		else if (animation->m_pState->WillBlend(m_eMovement, m_ePosture, m_eDamage))
		{
			if ((animation->m_uiFlags & PLAYING) != 0)
			{
				hasEnded = !system.IsAnimationPlaying(*animation, m_pModel);
				if (!hasEnded)
					system.ModifyAnimationParams(*animation, m_pModel);
			}
			else
			{
				const bool needsLock = animation->m_pState->NeedIdleLock();
				if (!needsLock || (m_pModel->m_uiFlags & Model::FLAG_STATIONARY) != 0)
				{
					system.AddAnimationControlled(*animation, m_pModel);
					system.ModifyAnimationParams(*animation, m_pModel);
					if (needsLock)
						LockStationary(*this);
				}
				hasEnded = (animation->m_uiFlags & (PLAYING | ADDED)) == ADDED;
			}
		}
		if (unit != nullptr && animation->m_pBreakpoints != nullptr)
			UpdateBreakpoints(*unit, *animation);

		next = animation->Next();
		if (hasEnded)
		{
			const bool wasAdded = (animation->m_uiFlags & ADDED) != 0;
			system.RemoveAnimation(*animation, m_pModel);
			if ((animation->m_uiFlags & AAnimationRef::FLAG_NOTIFY) != 0)
				AddNotification(animation->m_pState->GetStateID());
			if (animation->m_pState->NeedIdleLock())
			{
				m_pModel->m_uiFlags |= Model::FLAG_STATIONARY;
				m_pModel->m_uiFlags &= ~Model::FLAG_STATIONARY_LOCK;
			}
			if ((animation->m_uiFlags & AAnimationRef::FLAG_FREEZE_ATTACHED) != 0)
				SetNoTransformAttachedUnit();
			PlayNext(*this, *animation, wasAdded);
			if (animation->m_pMoveAnimation != nullptr)
			{
				m_oMoveAnimations.Remove(animation->m_pMoveAnimation);
				m_oFreeMoveAnimations.InsertTail(animation->m_pMoveAnimation);
				m_pMoveAnimation = nullptr;
			}
			list.Remove(animation);
			m_oFreeAnimations.InsertTail(animation);
		}
		++count;
	}
	return count;
}

AAnimationRef* AAnimatableObject::GetAnimFromList(TNodeList<AAnimationRef>& list, unsigned int id)
{
	for (AAnimationRef* animation = list.Begin(); animation != list.End(); animation = animation->Next())
	{
		if (animation->m_uiID == id)
			return animation;
	}
	return nullptr;
}

AAnimationRef* AAnimatableObject::GetAnimFromList(TNodeList<AAnimationRef>& list, OBJECT_ANIM_STATES state)
{
	for (AAnimationRef* animation = list.Begin(); animation != list.End(); animation = animation->Next())
	{
		if (GetStateOf(*animation) == state)
			return animation;
	}
	return nullptr;
}

AAnimationRef* AAnimatableObject::GetNextAnimFromList(TNodeList<AAnimationRef>& list, OBJECT_ANIM_STATES state,
                                                      AAnimationRef* animation)
{
	for (animation = animation->Next(); animation != list.End(); animation = animation->Next())
	{
		if (GetStateOf(*animation) == state)
			return animation;
	}
	return nullptr;
}

bool AAnimatableObject::UpdateBreakpoints(AVisibleUnit& unit, AAnimationRef& animation)
{
	const float time = GetAnimationSystem()->GetAnimTime(m_pModel, animation);
	if (animation.m_fLastTime > time) // it has started again
	{
		CallBreakpoints(unit, animation, GetAnimationSystem()->GetAnimMaxTime(m_pModel, animation.m_uiID));
		animation.m_fLastTime = 0.0f;
	}
	CallBreakpoints(unit, animation, time);
	animation.m_fLastTime = time;
	return false;
}

void AAnimatableObject::SetTurnAnim(float deltaTime, float turn, float animationSpeed)
{
	if ((m_pModel->m_uiFlags & Model::FLAG_STATIONARY_LOCK) != 0)
		return;
	float target = 0.0f;
	if (TMath::Abs(turn) > TMath::PI / 180.0f * 15.0f)
	{
		target = turn;
		if (turn > 1.0f)
			target = 1.0f;
		else if (turn < -1.0f)
			target = -1.0f;
	}
	InterpolateTowards(m_pModel->m_fTurnWeight, target, deltaTime);
	float weight = m_pModel->m_fTurnWeight;
	int side = 2;
	if (weight < 0.0f)
	{
		weight = -weight;
		side = 1;
	}
	if (weight > 0.0f)
	{
		const bool isRunning = m_eMovement == static_cast<OBJECT_MOVEMENT_STATES>(MOVEMENT_RUN);
		const TCString* names = isRunning ? m_pMoveSet->m_aTurnRunning : m_pMoveSet->m_aTurnWalking;
		const TCString* otherNames = isRunning ? m_pMoveSet->m_aTurnWalking : m_pMoveSet->m_aTurnRunning;
		const AAnimationRef* played = PlayAnimExplicit(
		    OBJECT_ANIM_TURN, names[side], weight, animationSpeed, -1.0f, AAnimationRef::DEFAULT_NOTIFY_MODE,
		    AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
		    AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
		    AAnimationRef::DEFAULT_ANIM_END);
		if (played == nullptr)
			return;
		AAnimationSystem& system = *GetAnimationSystem();
		auto& animation = const_cast<AAnimationRef&>(*played);
		if (m_pSpeedAnimation != nullptr && system.IsAnimationPlaying(*m_pSpeedAnimation, m_pModel) &&
		    system.IsAnimationPlaying(animation, m_pModel))
			system.SetAnimTime(m_pModel, animation, system.GetAnimTime(m_pModel, *m_pSpeedAnimation));
		StopAnimExplicit(OBJECT_ANIM_TURN, names[side - 1]);
		StopAnimExplicit(OBJECT_ANIM_TURN, otherNames[side]);
		StopAnimExplicit(OBJECT_ANIM_TURN, otherNames[side - 1]);
		m_pModel->m_uiFlags &= ~Model::FLAG_TURN_STOPPED;
		if ((m_pModel->m_uiFlags & Model::FLAG_SEEKING) != 0)
			SeekEnd();
	}
	else if ((m_pModel->m_uiFlags & Model::FLAG_TURN_STOPPED) == 0)
	{
		StopAnimState(OBJECT_ANIM_TURN);
		m_pModel->m_uiFlags |= Model::FLAG_TURN_STOPPED;
	}
}

void AAnimatableObject::SetStationaryAnim(float, float&)
{
	unsigned int& flags = m_pModel->m_uiFlags;
	if ((flags & Model::FLAG_STATIONARY_LOCK) != 0 ||
	    ((flags & Model::FLAG_MOVE_CHANGED) == 0 && m_pMoveAnimation != nullptr))
		return;
	m_pMoveAnimation = nullptr;
	flags = (flags & ~Model::FLAG_MOVE_CHANGED) | Model::FLAG_STATIONARY;
	RemoveMoveAnims();
	const TCString& name =
	    (flags & Model::FLAG_INJURED) != 0 ? m_pMoveSet->m_sStationaryInjured : m_pMoveSet->m_sStationary;
	const AAnimationRef* animation =
	    PlayAnimExplicit(OBJECT_ANIM_IDLE, name, 1.0f, 1.0f, -1.0f, false, AAnimationRef::DEFAULT_ANIM_PRIORITY, 0.3f,
	                     0.3f, AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
	SetMoveAnimPtr(const_cast<AAnimationRef*>(animation));
}

// What the three functions below have in common. `modelSpeed` is the animation's at full speed.
void jpog::PlayMoveAnim(AAnimatableObject& object, OBJECT_ANIM_STATES state, const TCString& name, float modelSpeed,
                        float& animationSpeed)
{
	Model& model = *object.m_pModel;
	if ((model.m_uiFlags & Model::FLAG_STATIONARY_LOCK) != 0)
		return;
	animationSpeed = model.m_fMoveSpeed * modelSpeed;
	if ((model.m_uiFlags & Model::FLAG_MOVE_CHANGED) == 0 && object.m_pMoveAnimation != nullptr)
	{
		object.m_pSpeedAnimation = object.m_pMoveAnimation->m_pAnimation;
		object.m_pSpeedAnimation->m_fSpeed = animationSpeed;
		return;
	}
	object.m_pMoveAnimation = nullptr;
	model.m_uiFlags &= ~(Model::FLAG_MOVE_CHANGED | Model::FLAG_STATIONARY);
	object.RemoveMoveAnims();
	object.m_pSpeedAnimation = const_cast<AAnimationRef*>(
	    object.PlayAnimExplicit(state, name, 1.0f, animationSpeed, -1.0f, false, AAnimationRef::DEFAULT_ANIM_PRIORITY,
	                            0.3f, 0.3f, AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END));
	object.SetMoveAnimPtr(object.m_pSpeedAnimation);
}

void AAnimatableObject::SetRunAnim(float, float& animationSpeed)
{
	jpog::PlayMoveAnim(*this, OBJECT_ANIM_RUN, m_pMoveSet->m_aRun[0], m_pModel->m_fRunAnimSpeed, animationSpeed);
}

void AAnimatableObject::SetWalkAnim(float, float& animationSpeed)
{
	const int isBack = (m_pModel->m_uiFlags & Model::FLAG_WALK_BACK) != 0 ? 1 : 0;
	jpog::PlayMoveAnim(*this, OBJECT_ANIM_WALK, m_pMoveSet->m_aWalk[isBack], m_pModel->m_fWalkAnimSpeed,
	                   animationSpeed);
}

void AAnimatableObject::SetWalkInjuredAnim(float, float& animationSpeed)
{
	const int isBack = (m_pModel->m_uiFlags & Model::FLAG_WALK_BACK) != 0 ? 1 : 0;
	jpog::PlayMoveAnim(*this, OBJECT_ANIM_WALK, m_pMoveSet->m_aWalkInjured[isBack], m_pModel->m_fWalkAnimSpeed,
	                   animationSpeed);
}

// After ClearAll, the list still has animations that may play something else by now; those stop too, as in the
// original.
void AAnimatableObject::RemoveMoveAnims()
{
	for (AAnimRefPtr* move = m_oMoveAnimations.Begin(); move != m_oMoveAnimations.End(); move = move->Next())
	{
		if (move != m_pMoveAnimation && move->m_pAnimation != nullptr)
			move->m_pAnimation->m_uiFlags |= AAnimationRef::FLAG_STOPPING;
	}
}

void AAnimatableObject::SetMoveAnimPtr(AAnimationRef* animation)
{
	if (animation == nullptr)
	{
		m_pMoveAnimation = nullptr;
		return;
	}
	if (animation->m_pMoveAnimation == nullptr)
	{
		AAnimRefPtr* move = m_oFreeMoveAnimations.Begin();
		if (move == m_oFreeMoveAnimations.End())
			move = new AAnimRefPtr();
		else
			m_oFreeMoveAnimations.Remove(move);
		move->m_pAnimation = animation;
		animation->m_pMoveAnimation = move;
		m_oMoveAnimations.InsertTail(move);
	}
	m_pMoveAnimation = animation->m_pMoveAnimation;
}

bool AAnimatableObject::AddNotification(unsigned int state)
{
	if (GetNotification(state) != nullptr)
		return false;
	AnimNotifyNode* node = m_oFreeNotifications.Begin();
	if (node == m_oFreeNotifications.End())
		node = new AnimNotifyNode();
	else
		m_oFreeNotifications.Remove(node);
	node->m_uiState = state;
	m_oNotifications.InsertTail(node);
	return true;
}

void AAnimatableObject::SeekUpdate(float deltaTime)
{
	if ((m_pModel->m_uiFlags & Model::FLAG_SEEK_MOVING) == 0)
		return;
	Model& model = *m_pModel;
	const unsigned int horizontal = InterpolateTowards(
	    model.m_fSeekHorizontal, model.m_fSeekHorizontalTarget,
	    GetSeekStep(model.m_fSeekHorizontal, model.m_fSeekHorizontalTarget, model.m_fSeekSpeed, deltaTime));
	const unsigned int vertical = InterpolateTowards(
	    model.m_fSeekVertical, model.m_fSeekVerticalTarget,
	    GetSeekStep(model.m_fSeekVertical, model.m_fSeekVerticalTarget, model.m_fSeekSpeed, deltaTime));

	const auto state = static_cast<OBJECT_ANIM_STATES>(model.m_iSeekState);
	const auto look = [&](const TCString* names, float value)
	{
		const int side = value < 0.0f ? 1 : 2;
		PlayAnimExplicit(state, names[side], TMath::Abs(value), 1.0f, -1.0f, false, 5.0f,
		                 AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION, AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION,
		                 AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
		StopAnimExplicit(state, names[side - 1]);
	};
	look(m_pMoveSet->m_aTurn, model.m_fSeekHorizontal);
	look(m_pMoveSet->m_aTurnVertical, model.m_fSeekVertical);

	if (horizontal != 0 || vertical != 0)
		return;
	model.m_uiFlags &= ~Model::FLAG_SEEK_MOVING;
	if ((model.m_uiFlags & Model::FLAG_SEEK_ENDING) != 0)
	{
		model.m_uiFlags &= ~(Model::FLAG_SEEKING | Model::FLAG_SEEK_ENDING);
		StopAnimExplicit(state, m_pMoveSet->m_aTurn[1]);
		StopAnimExplicit(state, m_pMoveSet->m_aTurn[2]);
		StopAnimExplicit(state, m_pMoveSet->m_aTurnVertical[1]);
		StopAnimExplicit(state, m_pMoveSet->m_aTurnVertical[2]);
	}
}

unsigned int AAnimatableObject::InterpolateTowards(float& value, float target, float step)
{
	if (value == target)
		return 0;
	const bool isAbove = value > target;
	const float next = isAbove ? value - step : value + step;
	if (isAbove ? next < target : next > target)
	{
		value = target;
		return 0;
	}
	value = next;
	return next < 0.0f ? 1 : 2;
}

void AAnimatableObject::SetAdjustedMoveSpeed(float, float, float, bool, float)
{
}

void AAnimatableObject::PrintAnimationsList(TNodeList<AAnimationRef>&, int&, int, const char*)
{
}

void AAnimatableObject::ChangeMoveAnimationSet(const AMoveAnimationSet* set)
{
	if (set == nullptr)
		set = &sm_oDefaultMoveSet;
	if (set == m_pMoveSet)
		return;
	StopAllUserAnimations(false);
	m_pMoveSet = set;
}

bool AAnimatableObject::AddAnimBreakpoint(OBJECT_ANIM_STATES state, const TCString& name, AAnimBreakpoint* breakpoint)
{
	AAnimationState* animations = GetState(*this, state);
	return animations != nullptr && animations->AddAnimBreakpoint(name, breakpoint);
}

bool AAnimatableObject::IsAttached() const
{
	return (m_pModel->m_uiFlags & Model::FLAG_OWN_TRANSFORM) != 0;
}

const TVector3& AAnimatableObject::GetRootNodeRotOffset()
{
	return GetAnimationSystem()->GetRootNodeRotOffset(m_pModel->m_pInstanceNode->m_pModel);
}

const TVector3& AAnimatableObject::GetRootNodeOffset()
{
	return GetAnimationSystem()->GetRootNodeOffset(m_pModel->m_pInstanceNode->m_pModel);
}

const TVector3& AAnimatableObject::GetFacing()
{
	return m_pModel->m_oDirection;
}

void AAnimatableObject::SetScaleDirect(float scale)
{
	SetScaleDirect(TVector3(scale, scale, scale));
}

float AAnimatableObject::GetModelSize()
{
	return m_pModel->m_fModelSize;
}

void AAnimatableObject::SetModelSize(float size)
{
	if (m_pModel == nullptr)
		return;
	m_pModel->m_fModelSize = size;
	SetScaleDirect(size);
}

void AAnimatableObject::UpdateAllBones()
{
	GetAnimationSystem()->UpdateAllBones(m_pModel);
}

ALocatorSet* AAnimatableObject::GetLocatorSet()
{
	return m_pModel->m_pLocators;
}

float AAnimatableObject::GetSeekSpeed()
{
	return m_pModel->m_fSeekSpeed;
}

bool AAnimatableObject::SetSeekSpeed(float speed)
{
	m_pModel->m_fSeekSpeed = speed;
	return true;
}

bool AAnimatableObject::SeekEnd()
{
	m_pModel->m_fSeekHorizontalTarget = 0.0f;
	m_pModel->m_fSeekVerticalTarget = 0.0f;
	m_pModel->m_uiFlags |= Model::FLAG_SEEKING | Model::FLAG_SEEK_MOVING | Model::FLAG_SEEK_ENDING;
	return true;
}

bool AAnimatableObject::SeekSetAnim(OBJECT_ANIM_STATES state)
{
	m_pModel->m_iSeekState = state;
	return true;
}

bool AAnimatableObject::IsMoveModeRun()
{
	return m_pModel != nullptr && (m_pModel->m_uiFlags & Model::FLAG_WALK) == 0;
}

bool AAnimatableObject::IsMoveInjured()
{
	return m_pModel != nullptr && (m_pModel->m_uiFlags & Model::FLAG_INJURED) != 0;
}

bool AAnimatableObject::IsStationaryLockActive()
{
	return m_pModel != nullptr && (m_pModel->m_uiFlags & Model::FLAG_STATIONARY_LOCK) != 0;
}

bool AAnimatableObject::IsFacingLocked()
{
	return (m_pModel->m_uiFlags & Model::FLAG_FACING_LOCKED) != 0;
}

bool AAnimatableObject::SetTranslateLock(bool isLocked)
{
	SetFlag(m_pModel->m_uiFlags, Model::FLAG_POSITION_LOCKED, isLocked);
	return true;
}

bool jpog::IsModelRendered(const AAnimatableObject& object)
{
	return object.m_pModel && (object.m_pModel->m_uiFlags & Model::FLAG_RENDER) != 0;
}

AModelInstanceData* jpog::GetModel(AAnimatableObject& object)
{
	return object.m_pModel;
}

bool AAnimatableObject::SetFacingLock(bool isLocked)
{
	SetFlag(m_pModel->m_uiFlags, Model::FLAG_FACING_LOCKED, isLocked);
	return true;
}

bool AAnimatableObject::SetMoveInjured(bool isInjured)
{
	SetFlag(m_pModel->m_uiFlags, Model::FLAG_INJURED, isInjured);
	return true;
}

bool AAnimatableObject::SetMoveMode(bool isRunning)
{
	SetFlag(m_pModel->m_uiFlags, Model::FLAG_WALK, !isRunning);
	return true;
}

void AAnimatableObject::SetRunAnimSpeed(float speed)
{
	m_pModel->m_fRunAnimSpeed = speed;
}

void AAnimatableObject::SetWalkAnimSpeed(float speed)
{
	m_pModel->m_fWalkAnimSpeed = speed;
}

bool AAnimatableObject::RemoveAllNotifications()
{
	m_oFreeNotifications.TakeAll(m_oNotifications);
	return true;
}

bool AAnimatableObject::GetNotificationAuto(unsigned int state)
{
	return RemoveNotification(state);
}

AnimNotifyNode* AAnimatableObject::GetFirstNotification()
{
	return m_oNotifications.Begin() != m_oNotifications.End() ? m_oNotifications.Begin() : nullptr;
}

float AAnimatableObject::GetAnimLength(AAnimationRef* animation)
{
	return GetAnimationSystem()->GetAnimMaxTime(m_pModel, *animation);
}

bool AAnimatableObject::GetLastLockedPose(TCString& name)
{
	return GetAnimationSystem()->GetLastLockedPose(m_pModel, name);
}

bool AAnimatableObject::IsAutoMovementBlendOn()
{
	return (m_pModel->m_uiFlags & Model::FLAG_NO_AUTO_MOVE) == 0;
}

bool AAnimatableObject::StopAnimExplicit(AAnimationRef* animation)
{
	if (animation == nullptr)
		return false;
	animation->m_uiFlags |= AAnimationRef::FLAG_STOPPING;
	return true;
}

void AAnimatableObject::StopAnimState(const ANamedAnimation& animation)
{
	if (animation.IsStateValid())
		StopAnimState(animation.m_eState);
}

void AAnimatableObject::StopAnim(const ANamedAnimation& animation)
{
	if (animation.IsStateValid())
		StopAnimExplicit(animation.m_eState, animation.m_sName);
}

bool AAnimatableObject::IsAnimStatePlaying(const ANamedAnimation& animation)
{
	return animation.IsStateValid() && IsAnimStatePlaying(animation.m_eState, false);
}

bool AAnimatableObject::IsAnimPlaying(const ANamedAnimation& animation)
{
	return animation.IsStateValid() && IsAnimExplicitPlaying(animation.m_eState, animation.m_sName, false);
}

void AAnimatableObject::SetAutoBlend(bool isOn)
{
	if (!isOn)
		StopAllUserAnimations(false);
	SetAutoMovementBlending(isOn);
}

AAnimationSystem* AAnimatableObject::GetAnimationSystem()
{
	return jpog::GetAnimationSystem();
}

AAttachedTransform& AAnimatableObject::AttachedTransform()
{
	return m_pModel->m_oAttachedTransform;
}

bool AAnimatableObject::IsRender()
{
	return m_pModel != nullptr && (m_pModel->m_uiFlags & Model::FLAG_RENDER) != 0;
}

bool AAnimatableObject::IsVisible()
{
	return m_pModel != nullptr && (m_pModel->m_uiFlags & Model::FLAG_VISIBLE) != 0;
}

void AAnimatableObject::SetModelInstancePos(const TVector3& position)
{
	m_pModel->m_oPosition = position;
}

const TVector3& AAnimatableObject::GetModelInstancePos()
{
	return m_pModel->m_oPosition;
}

const TVector3& AAnimatableObject::GetModelInstanceDir()
{
	return m_pModel->m_oDirection;
}

AModelInstanceData* AAnimatableObject::GetModelInstance()
{
	return m_pModel;
}

AAnimatableObjectType* AAnimatableObject::GetObjectType() const
{
	return m_pObjectType;
}

ARandomAnimations& AAnimatableObject::GetRandAnimController()
{
	return *m_pRandomAnimations;
}

float AAnimatableObject::GetRunAnimSpeed()
{
	return m_pModel->m_fRunAnimSpeed;
}

float AAnimatableObject::GetWalkAnimSpeed()
{
	return m_pModel->m_fWalkAnimSpeed;
}
