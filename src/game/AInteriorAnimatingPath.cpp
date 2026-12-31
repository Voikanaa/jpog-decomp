#include "game/AInteriorAnimatingPath.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimationRef.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSkeleton.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;
using Data = AInteriorAnimatingPathData;
using Item = AInteriorAnimatingPathData::AAnimationItem;

JPOG_DEFINE_CLASS(AInteriorAnimatingPath, AInteriorSpecialPath)

namespace
{

constexpr float END_TIME_RATIO = 0.25f; // see Data::m_fTimeRatio, for the turn at the end

AAnimatableObject& GetObject(AUnit& unit)
{
	return *static_cast<AVisibleUnit&>(unit).GetAnimatableObject();
}

} // namespace

AInteriorAnimatingPath::AInteriorAnimatingPath() = default;

AInteriorAnimatingPath::~AInteriorAnimatingPath()
{
	while (!m_oAnimations.IsEmpty())
	{
		AAnimationItemRef* animation = m_oAnimations.Begin().Get();
		m_oAnimations.Remove(animation);
		delete animation;
	}
}

void AInteriorAnimatingPath::Create(AUnitBuilding& building, AInteriorPathData* data)
{
	AInteriorSpecialPath::Create(building, data);
	m_iFacing = AUnitBuilding::ConvertVectorToFacing(building.GetSteer().GetFacingDir()) - 1;
	if (m_iFacing < 0)
		m_iFacing = 3;
}

bool AInteriorAnimatingPath::IsPathExitUnlocked(AUnit& unit, AUserData& user)
{
	if (!AInteriorSpecialPath::IsPathExitUnlocked(unit, user))
		return false;
	if (m_eHeadState == USER_ANIMATES)
		m_eHeadState = USER_FINISHES;
	return m_eHeadState == USER_WALKS || m_eHeadState == USER_IS_READY;
}

void AInteriorAnimatingPath::UnitEnteredPath(AUnit& unit, AUserData& user)
{
	AInteriorSpecialPath::UnitEnteredPath(unit, user);
	SetUserState(user, USER_WALKS);
	Data& data = GetAnimatingData();
	if (data.m_pSequence == nullptr)
		CheckForPlayingAnimation(unit, user, data.m_oEntireAnimations, data.m_fEntireChance);
}

void AInteriorAnimatingPath::UnitExitedPath(AUnit& unit, AUserData& user)
{
	AInteriorSpecialPath::UnitExitedPath(unit, user);
	if (GetAnimatingData().m_pSequence != nullptr)
		return;
	AAnimationItemRef* animation = FindAnimationItemRef(unit);
	if (animation == nullptr || (animation->m_pItem->m_uiFlags & Item::ANIMATION_GOES_ON) != 0)
		return;
	StopAnimPlaying(unit, animation);
	GetObject(unit).SetAutoMovementBlending(true);
}

void AInteriorAnimatingPath::UnitEnqueue(AUnit&, AUserData&)
{
}

void AInteriorAnimatingPath::UnitDequeue(AUnit&, AUserData&)
{
}

void AInteriorAnimatingPath::GetUserPosition(AUnitBuilding& building, AUnit& unit, AUserData& user, TVector3& position,
                                             TVector3& direction)
{
	user.IncreaseSpecialTime(jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta());
	while (UpdateUserState(unit, user))
	{
	}
	const bool isHead = IsUserAtQueueHead(unit);
	Data& data = GetAnimatingData();
	const auto mustTell = [&](float delay)
	{
		if (user.GetSpecialTime() < delay || (data.m_iAnimatingFlags & Data::ANIMATING_MESSAGE_SENT) != 0)
			return false;
		data.m_iAnimatingFlags |= Data::ANIMATING_MESSAGE_SENT;
		return true;
	};
	switch (GetUserState(user))
	{
	case USER_WALKS:
		GetPathPosition(building, user.GetTime(), position, direction, &unit, nullptr);
		break;
	case USER_TURNS:
		SetTurnTranslate(true, isHead, building, user.GetTime(), user.GetSpecialTime(), position, direction);
		break;
	case USER_ANIMATES:
		if (mustTell(data.m_fStartMessageDelay))
		{
			if (AUnitComponent* component = GetComponent())
				component->UnitPathAnimationStart(unit, data.m_iCode);
		}
		break;
	case USER_FINISHES:
		if (mustTell(data.m_fEndMessageDelay))
		{
			if (AUnitComponent* component = GetComponent())
				component->UnitPathAnimationEnd(unit, data.m_iCode);
		}
		break;
	case USER_TURNS_BACK:
		SetTurnTranslate(false, isHead, building, user.GetTime(), user.GetSpecialTime(), position, direction);
		break;
	case USER_IS_READY:
		break;
	}
}

AUnitComponent::AUserAestheticState AInteriorAnimatingPath::GetAestheticState(AUnit& unit)
{
	AUnitComponent* component = GetComponent();
	return component ? component->GetUserAestheticState(unit, GetAnimatingData().m_iCode)
	                 : AUnitComponent::AESTHETIC_NORMAL;
}

void AInteriorAnimatingPath::CheckForPlayingAnimation(AUnit& unit, AUserData& user, Toshi::TQList<Item>& animations,
                                                      float chance)
{
	if (chance < 0.0f || animations.IsEmpty() || chance < jpog::GetGameRandom().GetFloat())
		return;
	Item* item = ChooseAnimationItem(animations, GetAestheticState(unit));
	if (item == nullptr || item->m_eState == OBJECT_ANIM_COUNT)
		return;
	user.SetFlag(AUserData::FLAG_ANIMATED);
	const float loop = (item->m_uiFlags & Item::ANIMATION_LOOPS) != 0 ? -1.0f : 1.0f;
	AAnimatableObject& object = GetObject(unit);
	object.StopAllUserAnimations(false);
	object.SetAutoMovementBlending(false);
	object.PlayAnimExplicit(item->m_eState, item->m_sStart.GetCString(), AAnimationRef::DEFAULT_ANIM_WEIGHT,
	                        AAnimationRef::DEFAULT_ANIM_SPEED, loop, AAnimationRef::DEFAULT_NOTIFY_MODE,
	                        AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	                        AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	                        AAnimationRef::DEFAULT_ANIM_END);
	auto* animation = new AAnimationItemRef();
	animation->m_pItem = item;
	animation->m_pUnit = jpog::GetUnitProxy(unit);
	m_oAnimations.PushBack(animation);
}

bool AInteriorAnimatingPath::StopAnimPlaying(AUnit& unit, AAnimationItemRef* animation)
{
	if (animation == nullptr)
		animation = FindAnimationItemRef(unit);
	if (animation == nullptr)
		return false;
	const Item& item = *animation->m_pItem;
	const TCString& end = item.m_asEnd[GetAestheticState(unit)].GetCString();
	if (end.IsEmpty())
		GetObject(unit).StopAnimState(item.m_eState);
	else
		GetObject(unit).StopAnimStateLinked(item.m_eState, end, false);
	return true;
}

bool AInteriorAnimatingPath::CheckIfAnimPlaying(AUnit& unit)
{
	AAnimationItemRef* animation = FindAnimationItemRef(unit);
	if (animation == nullptr)
		return false;
	if (GetObject(unit).IsAnimStatePlaying(animation->m_pItem->m_eState, false))
		return true;
	m_oAnimations.Remove(animation);
	delete animation;
	GetObject(unit).SetAutoMovementBlending(true);
	return false;
}

AInteriorAnimatingPath::AAnimationItemRef* AInteriorAnimatingPath::FindAnimationItemRef(AUnit& unit)
{
	for (auto animation = m_oAnimations.Begin(); animation != m_oAnimations.End(); ++animation)
	{
		if (animation->m_pUnit && animation->m_pUnit->GetUnit() == &unit)
			return animation.Get();
	}
	return nullptr;
}

Item* AInteriorAnimatingPath::ChooseAnimationItem(Toshi::TQList<Item>& animations,
                                                  AUnitComponent::AUserAestheticState state)
{
	const auto isFor = [&](const Item& item) { return (item.m_uiFlags & (1 << state)) != 0; };
	int sum = 0;
	for (auto item = animations.Begin(); item != animations.End(); ++item)
		sum += isFor(*item) ? item->m_iWeight : 0;
	if (sum == 0)
		return nullptr;
	const int chosen = jpog::GetGameRandom().GetInt(1, sum + 1);
	sum = 0;
	for (auto item = animations.Begin(); item != animations.End(); ++item)
	{
		if (!isFor(*item))
			continue;
		sum += item->m_iWeight;
		if (sum >= chosen)
			return item.Get();
	}
	return nullptr;
}

void AInteriorAnimatingPath::SetTurnTranslate(bool isStart, bool isHead, AUnitBuilding& building, float time,
                                              float stateTime, TVector3& position, TVector3& direction)
{
	const Data& data = GetAnimatingData();
	const float turnRate = isHead ? data.m_fHeadTurnRate : data.m_fQueuedTurnRate;
	TVector3 pathPosition;
	TVector3 pathDirection;
	GetPathPosition(building, time, pathPosition, pathDirection, nullptr, nullptr);
	const float timeLeft = -time + data.m_pSequence->GetLength();
	const auto getShare = [&](float wait, float seconds)
	{
		if (stateTime < wait)
			return 0.0f;
		const float share = (-wait + stateTime) / seconds;
		return share < 1.0f ? share : 1.0f;
	};
	float share = 0.0f;
	const TVector3* from = nullptr;
	const TVector3* to = nullptr;
	if (isStart)
	{
		share = data.m_fStartDelay <= TMath::FLOATEPSILON ? 1.0f
		                                                  : getShare(data.m_fTimeRatio * timeLeft, data.m_fStartDelay);
		from = &pathDirection;
		to = &data.m_avStartFacing[m_iFacing];
	}
	else
	{
		const float wait = END_TIME_RATIO * timeLeft;
		share = data.m_fEndDelay <= TMath::FLOATEPSILON ? 0.0f : 1.0f - getShare(wait, -wait + data.m_fEndDelay);
		from = &data.m_avFinishFacing[m_iFacing];
		to = &data.m_avEndFacing[m_iFacing];
	}
	if ((data.m_iAnimatingFlags & Data::ANIMATING_TURNS) != 0)
	{
		TVector3 axis;
		axis.CrossProduct(*to, TVector3::VEC_POSY);
		TMath::GetAxisChangeLimit3D(*from, *to, axis, share * TMath::PI * turnRate * 0.5f, direction);
	}
	position = pathPosition + data.m_avStartFacing[m_iFacing] * (share * data.m_fUserEndSnapDist);
}

void AInteriorAnimatingPath::SetUserState(AUserData& user, UserState state)
{
	user.SetSpecialState(state);
	user.SetSpecialTime(0.0f);
	GetAnimatingData().m_iAnimatingFlags &= ~Data::ANIMATING_MESSAGE_SENT;
}

AInteriorAnimatingPath::UserState AInteriorAnimatingPath::GetUserState(AUserData& user)
{
	return static_cast<UserState>(user.GetSpecialState());
}

bool AInteriorAnimatingPath::UpdateUserState(AUnit& unit, AUserData& user)
{
	const bool isHead = IsUserAtQueueHead(unit);
	const bool isQueued = user.GetFlag(AUserData::FLAG_QUEUED);
	const UserState state = GetUserState(user);
	Data& data = GetAnimatingData();
	const bool isComponentTold = (data.m_iAnimatingFlags & Data::ANIMATING_MESSAGE_SENT) != 0;
	switch (state)
	{
	case USER_WALKS:
		if (isQueued)
			SetUserState(user, USER_TURNS);
		break;
	case USER_TURNS:
		if (user.GetSpecialTime() <
		    (-user.GetTime() + data.m_pSequence->GetLength()) * data.m_fTimeRatio + data.m_fStartDelay)
			break;
		SetUserState(user, USER_ANIMATES);
		if (isHead)
			CheckForPlayingAnimation(unit, user, data.m_oHeadAnimations, data.m_fHeadChance);
		else if (isQueued)
			CheckForPlayingAnimation(unit, user, data.m_oQueuedAnimations, data.m_fQueuedChance);
		else
			CheckForPlayingAnimation(unit, user, data.m_oEntireAnimations, data.m_fEntireChance);
		break;
	case USER_ANIMATES:
		if (m_eHeadState < USER_FINISHES)
			break;
		if (AUnitComponent* component = isComponentTold ? nullptr : GetComponent())
			component->UnitPathAnimationStart(unit, data.m_iCode);
		SetUserState(user, USER_FINISHES);
		StopAnimPlaying(unit, nullptr);
		break;
	case USER_FINISHES:
		if (CheckIfAnimPlaying(unit) || (!isHead && m_eHeadState == USER_FINISHES))
			break;
		if (AUnitComponent* component = isComponentTold ? nullptr : GetComponent())
			component->UnitPathAnimationEnd(unit, data.m_iCode);
		SetUserState(user, USER_TURNS_BACK);
		break;
	case USER_TURNS_BACK:
		if (user.GetSpecialTime() >= data.m_fStartDelay) // not the one of the end
			SetUserState(user, USER_IS_READY);
		break;
	case USER_IS_READY:
		if (!isQueued)
			SetUserState(user, USER_WALKS);
		break;
	}
	if (IsUserAtQueueHead(unit))
		m_eHeadState = GetUserState(user);
	return GetUserState(user) != state;
}
