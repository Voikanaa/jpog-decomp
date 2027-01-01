// What visitors do and think: their states, panic, the way back to the roads, rescue and orders.

#include "game/AAnimatableObject.h"
#include "game/AAttachmentObject.h"
#include "game/AConstants.h"
#include "game/ACreatureSteer.h"
#include "game/AFeatureInfo.h"
#include "game/AModalDialogState.h"
#include "game/AMoveAnimationSet.h"
#include "game/AParkEventSystem.h"
#include "game/AParkGuestbookDialog.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ARangerControllerList.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ARootStateController.h"
#include "game/AServiceTarget.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ASteerInteraction.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AVisitorAllTypes.h"
#include "game/AVisitorInterface.h"
#include "game/AWeatherManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"

using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector3;

namespace
{

using Types = AConstantTypes;

float Constant(Types::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

float GetTime()
{
	return AParkManager::GetParkTime()->GetTotalParkTime();
}

void CancelInteraction(ASteer& steer)
{
	if (steer.GetCurrentSteerInteraction())
		steer.CancelSteerInteraction();
}

// Whether other units have to go around it while it waits for the rangers.
void SetNoAvoidance(ASteer& steer, bool isOff)
{
	if (steer.IsExactly(ACreatureSteer::m_sClass))
		static_cast<ACreatureSteer&>(steer).SetNoAvoidanceSteer(isOff);
}

} // namespace

void AVisitorInterface::StaticUpdate(float time)
{
	if (sm_fOneSecondCount > 1.0f)
		sm_fOneSecondCount -= 1.0f;
	sm_fOneSecondCount += time;
	const float drivePeriod = Constant(Types::VisDriveUpdatePeriod);
	if (sm_fDriveUpdateTime >= drivePeriod)
		sm_fDriveUpdateTime -= drivePeriod;
	sm_fDriveUpdateTime += time;
	sm_iUmbrellaUpCount = 0;
	const float umbrellaPeriod = Constant(Types::VisUmbrellaCheckPeriod);
	if (sm_fUmbrellaTimeCount >= umbrellaPeriod)
		sm_fUmbrellaTimeCount -= umbrellaPeriod;
	sm_fUmbrellaTimeCount += time;
	sm_iCloseCrowdScore = 0;
	sm_iFarCrowdScore = 0;
}

void AVisitorInterface::LeaveInGameState()
{
	for (int& channel : sm_aiCrowdChannels)
	{
		if (channel != -1)
		{
			jpog::StopSound(channel);
			channel = -1;
		}
	}
}

float AVisitorInterface::GetCrowdNoiseScore()
{
	const float score = (static_cast<float>(sm_iFarCrowdScore) * Constant(Types::CrowdNoiseFarWeight) +
	                     static_cast<float>(sm_iCloseCrowdScore)) /
	                    Constant(Types::CrowdNoiseTotalWeight);
	return score > 1.0f ? 1.0f : score;
}

void AVisitorInterface::DinoSlaughtered(AUnitDinosaur* dinosaur)
{
	const float radius = Constant(Types::VisSlaughterNormalAffectRadiusSq);
	const bool isCarnivore = dinosaur->IsCarnivore();
	const bool isEnraged = dinosaur->IsEnraged();
	const bool hasKilled = dinosaur->GetKillCount() > 0;
	bool isShocking = false; // to all who don't come to see violence, wherever they are
	if (isCarnivore)
	{
		if (hasKilled || isEnraged)
			return;
	}
	else
	{
		if (isEnraged && hasKilled)
			return;
		if (!isEnraged && !hasKilled)
		{
			AParkManager::GetParkInfo()->HaveHadHerbivoreSlaughter();
			isShocking = true;
		}
	}
	const TVector3 position = dinosaur->GetSteer().GetPosition();
	auto& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsVisitor() || unit->IsUnitDead())
			continue;
		auto* visitor = static_cast<AVisitorInterface*>(unit);
		const auto type = visitor->GetVisitorTypeInfo().GetExperienceType();
		if (isShocking)
		{
			if (type == AVisitorTypeInfo::EXPERIENCE_VIOLENT)
				continue;
		}
		else
		{
			TVector3 offset = visitor->GetSteer().GetPosition();
			offset.Subtract(position);
			if (offset.MagnitudeSq() >= radius || type != AVisitorTypeInfo::EXPERIENCE_NONVIOLENT)
				continue;
		}
		visitor->ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK_DINOSLAUGHTER);
		visitor->SetVisitorDrive(DRIVE_SATISFACTION, 0.0f, AVisitorData::VTHOUGHTS_NONE);
	}
}

void AVisitorInterface::Imp_UpdateControl(float time)
{
	ASteer* steer = GetSteerPointer();
	TVector3 offset = steer->GetPosition();
	offset.Subtract(jpog::GetCameraPosition());
	const float cameraDistance = offset.MagnitudeSq();
	if (cameraDistance <= Constant(Types::CrowdNoiseCloseDistSq))
		++sm_iCloseCrowdScore;
	else if (cameraDistance < Constant(Types::CrowdNoiseFarDistSq))
		++sm_iFarCrowdScore;

	if (m_fSteerInteractionCheckTime > Constant(Types::VisSteerInteractionCheckPeriod))
		m_fSteerInteractionCheckTime = 0.0f;
	m_fSteerInteractionCheckTime += time;
	const float now = GetTime();
	Toshi::TRandom& random = jpog::GetGameRandom();

	if (m_iState != AVisitorData::VSTATE_NORMAL)
	{
		const auto hasPassed = [this, now](Types::eFloatConstants period)
		{
			const float end = m_fStateTime + Constant(period);
			return now > end;
		};
		switch (m_iState)
		{
		case AVisitorData::VSTATE_WAITINGTODIE:
			if (hasPassed(Types::VisWaitingToDieTimeout))
				UndoChooseUnitToDie();
			break;
		case AVisitorData::VSTATE_OFFROAD_WAITING:
			if (hasPassed(Types::VisOffRoadWaitingTimeout) &&
			    random.GetFloat() <= Constant(Types::VisOffRoadWaitingLostChance))
			{
				ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_LOST);
				SwitchToOffRoadSteering(true);
			}
			break;
		case AVisitorData::VSTATE_OFFROAD_LOST:
			if (hasPassed(Types::VisOffRoadLostTimeout) && !steer->GetCurrentSteerInteraction() &&
			    random.GetFloat() <= Constant(Types::VisOffRoadLostSickChance))
			{
				ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_SICK);
				SetToAutoWalkMode(SETMODE_DESIRED);
			}
			break;
		case AVisitorData::VSTATE_OFFROAD_SICK:
			if (hasPassed(Types::VisOffRoadSickTimeout) &&
			    random.GetFloat() <= Constant(Types::VisOffRoadSickDeathChance))
				HurtUnit(DAMAGE_INFINITE, static_cast<UnitHurtType>(7), nullptr);
			break;
		case AVisitorData::VSTATE_WANT_LEAVEPARK_SICK:
			if (hasPassed(Types::VisOnRoadSickTimeout) &&
			    random.GetFloat() <= Constant(Types::VisOffRoadSickDeathChance))
				HurtUnit(DAMAGE_INFINITE, static_cast<UnitHurtType>(7), nullptr);
			break;
		case AVisitorData::VSTATE_WANT_LEAVEPARK:
		case AVisitorData::VSTATE_WANT_LEAVEPARK_UNHAPPY:
		case AVisitorData::VSTATE_WANT_LEAVEPARK_DINOSLAUGHTER:
		case AVisitorData::VSTATE_WANT_LEAVEPARK_LOWCASH:
		case AVisitorData::VSTATE_CLOSING_LEAVEPARK:
			if (!IsOffRoad() && hasPassed(Types::VisOnRoadWantLeaveTimeout))
				ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK_SICK);
			break;
		default:
			break;
		}
		if (m_iState == AVisitorData::VSTATE_DEAD)
		{
			if (hasPassed(Types::VisCorpseTimeout))
				UnitExitPark();
			return;
		}
		if (IsOffRoad() && sm_fOneSecondCount > 1.0f)
		{
			if (m_uiStateCount < AConstants::GetIntConstant(Types::VisLookForRoadPeriod))
				++m_uiStateCount;
			else
			{
				m_uiStateCount = 0;
				TryToFindRoad();
			}
		}
		if (IsInPanicState() && m_iState != AVisitorData::VSTATE_EMERGENCYMODE_PANIC &&
		    m_afDrives[DRIVE_SECURITY] >= Constant(Types::VisSecStopPanic) && !GetCurrentlyInsideBuilding())
			StopPanic();
	}

	const bool isInside = GetCurrentlyInsideBuilding() != nullptr;
	if (!IsOffRoad() && m_iState != AVisitorData::VSTATE_WAITINGTODIE && !isInside && !GetSteer().GetCurrentRoadPoint())
	{
		// The road is gone.
		GetSteer().SetSpeed(0.0f);
		if (IsInPanicState())
			ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_PANIC);
		else
		{
			ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_WAITING);
			m_uiStateCount = static_cast<unsigned char>(AConstants::GetIntConstant(Types::VisLookForRoadPeriod) / 2);
		}
	}

	m_fDinoCheckTime -= time;
	if (m_fDinoCheckTime < 0.0f)
	{
		m_fDinoCheckTime =
		    random.GetFloat() * Constant(Types::VisDinoCheckPeriodRange) + Constant(Types::VisDinoCheckPeriodBase);
		if (isInside || !CheckForDinosaurs())
			PlayWaitRescueWave();
	}
	if (sm_fOneSecondCount > 1.0f && m_uiIgnoreDinoTime < 255 && !isInside)
		++m_uiIgnoreDinoTime;

	if (!GetCurrentlyInsideBuilding() && sm_fUmbrellaTimeCount > Constant(Types::VisUmbrellaCheckPeriod) &&
	    sm_iUmbrellaUpCount < AConstants::GetIntConstant(Types::VisUmbrellaMaxUpPerFrame) && !IsUnitWaitingToDie() &&
	    !IsUnitDead() && !IsInPanicState() &&
	    AParkManager::GetParkManager()->GetParkState() != AParkManager::PARK_EMERGENCY)
	{
		const AAttachmentObject::State state = m_pAttachment->GetState();
		const auto weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
		if (weather == AWeatherManager::WEATHER_LIGHT_RAIN || weather == AWeatherManager::WEATHER_HEAVY_RAIN)
		{
			if (state == AAttachmentObject::STATE_HIDDEN)
			{
				if (GetVisitorFlag(VISITOR_HAS_UMBRELLA))
				{
					AddUmbrellaAttachment();
					++sm_iUmbrellaUpCount;
				}
			}
			else if (!HasUmbrellaAttachment() && state == AAttachmentObject::STATE_SHOWN)
				RemoveAttachment(0);
		}
		else if (HasUmbrellaAttachment())
		{
			if (state == AAttachmentObject::STATE_SHOWN)
			{
				RemoveAttachment(0);
				++sm_iUmbrellaUpCount;
			}
		}
		else
		{
			const SouvenirType souvenir = GetSouvenirType();
			if (souvenir != SOUVENIR_NONE && state == AAttachmentObject::STATE_HIDDEN)
				AddSouvenirAttachment(souvenir);
		}
	}

	if (sm_fDriveUpdateTime >= Constant(Types::VisDriveUpdatePeriod))
	{
		UpdateDrives(sm_fDriveUpdateTime);
		if (m_afDrives[DRIVE_SECURITY] < Constant(Types::VisSecStartPanic) && !IsInPanicState() &&
		    m_iState != AVisitorData::VSTATE_DEAD && !IsOffRoad() && !GetCurrentlyInsideBuilding())
			MakePanic(nullptr);
	}

	if (GetSteer().HasArrived())
	{
		if (m_iState == AVisitorData::VSTATE_OFFROAD_PANIC)
		{
			if (random.GetFloat() < Constant(Types::VisStopOffRoadPanicEarlyChance) ||
			    GetSteer().IsA(sm_rDinoSteerClass))
				StopPanic();
		}
		else if (m_iState != AVisitorData::VSTATE_WAITINGTODIE && !IsOffRoad() && !GetCurrentlyInsideBuilding())
			m_oBehaviour.Update(time, *this, GetSteer());
	}

	if (m_uiIcon != 0)
	{
		const float end = m_fIconTime + Constant(Types::VisIconDisplayPeriod);
		if (now > end)
		{
			SetVisitorFlag(VISITOR_NEW_ICON, false);
			m_fIconTime = 0.0f;
		}
	}
	if (m_iThought != AVisitorData::VTHOUGHTS_NONE)
	{
		const float end = m_fThoughtTime + Constant(Types::VisStateThoughtMaxTime);
		if (now > end)
			ChangeThought(AVisitorData::VTHOUGHTS_NONE);
		UpdateStateThoughtIcon(AVisitorData::VTHOUGHTS_NONE);
	}
	m_pAttachment->Update(time);
	AVisibleUnit::Imp_UpdateControl(time);
}

void AVisitorInterface::ChangeVisitorState(AVisitorData::VisitorStates state)
{
	if (GetCurrentState() == state)
		return;
	if (GetVisitorFlag(VISITOR_NEEDS_RESCUE))
	{
		switch (state)
		{
		case AVisitorData::VSTATE_OFFROAD_WAITING:
		case AVisitorData::VSTATE_OFFROAD_WAITRESCUE:
		case AVisitorData::VSTATE_OFFROAD_BEINGRESCUED:
		case AVisitorData::VSTATE_OFFROAD_RESCUED:
			break;
		case AVisitorData::VSTATE_OFFROAD_PANIC:
		case AVisitorData::VSTATE_OFFROAD_LOST:
		case AVisitorData::VSTATE_OFFROAD_SICK:
			BreakWaitRescue(false);
			break;
		default:
			BreakWaitRescue(true);
			break;
		}
	}
	const int oldIndex = ConvertStateThoughtToIndex(GetCurrentState(), GetCurrentThought());
	m_iState = static_cast<signed char>(state);
	m_uiMessageStyle = static_cast<unsigned char>(jpog::GetGameRandom().GetInt(0, 30));
	if (m_iState != AVisitorData::VSTATE_NORMAL)
	{
		m_iThought = AVisitorData::VTHOUGHTS_NONE;
		m_fThoughtTime = GetTime();
	}
	const int newIndex = ConvertStateThoughtToIndex(GetCurrentState(), GetCurrentThought());
	AParkManager::GetParkInfo()->VisitorChangedThought(oldIndex, newIndex, *this);
	m_fStateTime = GetTime();
	m_uiStateCount = 0;
	UpdateStateThoughtIcon(AVisitorData::VTHOUGHTS_NONE);
	const AVisitorStateThoughtData& data = AVisitorData::sm_caVisitorStateData[m_iState];
	PlayVisitorSound(IsVisitorMale() ? data.m_iMaleSound : data.m_iFemaleSound);
}

void AVisitorInterface::ChangeThought(AVisitorData::VisitorThoughts thought)
{
	if (GetCurrentThought() != thought)
	{
		m_uiMessageStyle = static_cast<unsigned char>(jpog::GetGameRandom().GetInt(0, 30));
		const int oldIndex = ConvertStateThoughtToIndex(GetCurrentState(), GetCurrentThought());
		m_iThought = static_cast<signed char>(thought);
		const int newIndex = ConvertStateThoughtToIndex(GetCurrentState(), GetCurrentThought());
		AParkManager::GetParkInfo()->VisitorChangedThought(oldIndex, newIndex, *this);
	}
	m_fThoughtTime = m_iThought == AVisitorData::VTHOUGHTS_NONE ? 0.0f : GetTime();
}

void AVisitorInterface::UpdateStateThoughtIcon(AVisitorData::VisitorThoughts thought)
{
	const float now = GetTime();
	auto next = AVisitorData::VTHOUGHTS_NONE;
	bool hasChanged = false;
	int icon = 0;
	if (m_iState != AVisitorData::VSTATE_NORMAL)
	{
		icon = AVisitorData::sm_caVisitorStateData[m_iState].m_iIcon;
		hasChanged = true;
	}
	else
	{
		const float end = m_fThoughtTime + Constant(Types::VisStateThoughtMinTime);
		if (now > end)
		{
			next = GetDriveStateThought(GetPriorityThought(GetCurrentThought(), thought));
			icon = AVisitorData::sm_caVisitorThoughtData[next].m_iIcon;
		}
	}

	const float end = m_fThoughtTime + Constant(Types::VisStateThoughtMaxTime);
	if (next != GetCurrentThought() && (next != AVisitorData::VTHOUGHTS_NONE || now > end))
	{
		hasChanged = true;
		ChangeThought(next);
		AParkInfo* info = AParkManager::GetParkInfo();
		const float density = info->GetParkDensity();
		const float startDensity = Constant(Types::VisStartParkDensityForCrowdedMail);
		Toshi::TRandom& random = jpog::GetGameRandom();
		if (m_iThought == AVisitorData::VTHOUGHTS_ANGRY_TOOEXPENSIVE)
		{
			if (random.GetFloat() < Constant(Types::VisMaxChanceOfExpensiveMail))
				info->CauseMessage(AParkInfo::MESSAGE_THOUGHT_17);
		}
		else if (m_iThought == AVisitorData::VTHOUGHTS_ANGRY_TOOFULL && density > startDensity)
		{
			const float chance =
			    (density + -startDensity) * Constant(Types::VisMaxChanceOfCrowdedMail) / (-startDensity + 1.0f);
			if (random.GetFloat() < chance)
				info->CauseMessage(AParkInfo::MESSAGE_CROWDED);
		}
		const AVisitorStateThoughtData& data = AVisitorData::sm_caVisitorThoughtData[m_iThought];
		PlayVisitorSound(IsVisitorMale() ? data.m_iMaleSound : data.m_iFemaleSound);
	}
	if (hasChanged && icon != m_uiIcon)
	{
		m_uiIcon = static_cast<unsigned char>(icon);
		m_fIconTime = now;
		SetVisitorFlag(VISITOR_NEW_ICON, true);
	}
}

AVisitorData::VisitorThoughts AVisitorInterface::GetPriorityThought(AVisitorData::VisitorThoughts first,
                                                                    AVisitorData::VisitorThoughts second)
{
	const AVisitorStateThoughtData* data = AVisitorData::sm_caVisitorThoughtData;
	return data[second].m_iPriority < data[first].m_iPriority ? first : second;
}

AVisitorData::VisitorThoughts AVisitorInterface::GetDriveStateThought(AVisitorData::VisitorThoughts thought)
{
	const auto check = [this, &thought](bool isTrue, AVisitorData::VisitorThoughts other)
	{
		if (isTrue)
			thought = GetPriorityThought(thought, other);
	};
	const float satisfaction = m_afDrives[DRIVE_SATISFACTION];
	check(satisfaction >= Constant(Types::VisHighSatThreshold), AVisitorData::VTHOUGHTS_HIGH_SAT);
	check(satisfaction <= Constant(Types::VisLowSatThreshold), AVisitorData::VTHOUGHTS_LOW_SAT);
	check(m_afDrives[DRIVE_SECURITY] <= Constant(Types::VisLowSecThreshold), AVisitorData::VTHOUGHTS_LOW_SEC);
	check(m_afDrives[DRIVE_HUNGER] >= Constant(Types::VisHighHungerBadThreshold), AVisitorData::VTHOUGHTS_HIGH_HUNGER);
	check(m_afDrives[DRIVE_WASTE] >= Constant(Types::VisHighWasteBadThreshold), AVisitorData::VTHOUGHTS_HIGH_WASTE);
	check(m_afDrives[DRIVE_FATIGUE] >= Constant(Types::VisHighFatigueBadThreshold),
	      AVisitorData::VTHOUGHTS_HIGH_FATIGUE);
	check(m_afDrives[DRIVE_DINO_EXPERIENCE] >= 0.85f, AVisitorData::VTHOUGHTS_HIGH_DINOEXP);
	check(satisfaction >= 0.8f, AVisitorData::VTHOUGHTS_MEDHIGH_SAT);
	check(satisfaction <= 0.2f, AVisitorData::VTHOUGHTS_MEDLOW_SAT);
	return thought;
}

void AVisitorInterface::PlayVisitorSound(int sound)
{
	if (sound != -1)
		ASoundManager::GetInstance()->PlaySound3D(sound, GetSteer().GetPosition(), 0, 1.0f);
}

bool AVisitorInterface::IsInPanicState()
{
	return m_iState == AVisitorData::VSTATE_PANIC || m_iState == AVisitorData::VSTATE_OFFROAD_PANIC ||
	       m_iState == AVisitorData::VSTATE_EMERGENCYMODE_PANIC;
}

bool AVisitorInterface::IsOffRoad()
{
	return m_iState >= AVisitorData::VSTATE_OFFROAD_WAITING && m_iState <= AVisitorData::VSTATE_OFFROAD_SICK;
}

bool AVisitorInterface::DoesVisitorWantToLeavePark()
{
	switch (m_iState)
	{
	case AVisitorData::VSTATE_WANT_LEAVEPARK:
	case AVisitorData::VSTATE_WANT_LEAVEPARK_UNHAPPY:
	case AVisitorData::VSTATE_WANT_LEAVEPARK_DINOSLAUGHTER:
	case AVisitorData::VSTATE_WANT_LEAVEPARK_LOWCASH:
	case AVisitorData::VSTATE_CLOSING_LEAVEPARK:
	case AVisitorData::VSTATE_WANT_LEAVEPARK_SICK:
		return true;
	default:
		return false;
	}
}

bool AVisitorInterface::DoesVisitorWantSafety()
{
	return IsInPanicState();
}

bool AVisitorInterface::ConsiderLeavingPark()
{
	if (m_iState == AVisitorData::VSTATE_NORMAL)
	{
		const float maxDuration = Constant(Types::VisMaxDurationInPark);
		const float duration = (Constant(Types::VisMaxDurationInParkFullParkRating) - maxDuration) *
		                           AParkManager::GetParkInfo()->GetCurrentESAT() +
		                       maxDuration;
		const float end = duration + m_fEntryTime;
		if (GetVisitorFlag(VISITOR_MUST_LEAVE))
			ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK);
		else if (m_afDrives[DRIVE_SATISFACTION] <= 0.01f)
			ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK_UNHAPPY);
		else if (GetTime() >= end)
			ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK);
		else if (m_afDrives[DRIVE_SECURITY] <= 0.01f)
			ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK_UNHAPPY);
		else if (m_afDrives[DRIVE_FATIGUE] >= 0.95f)
			ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK);
		else if (m_iThought == AVisitorData::VTHOUGHTS_NOTENOUGHMONEY &&
		         jpog::GetGameRandom().GetFloat() < Constant(Types::VisNotEnoughMoneyThoughtLeaveChance))
			ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK_LOWCASH);
		else if (m_uiCash < 10)
			ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK_LOWCASH);
	}
	return DoesVisitorWantToLeavePark();
}

void AVisitorInterface::ForceLeavePark()
{
	if (m_iState != AVisitorData::VSTATE_DEAD && !DoesVisitorWantToLeavePark())
		ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK);
}

void AVisitorInterface::OnParkClosingChange(bool isClosing)
{
	if (!isClosing)
	{
		if (m_iState == AVisitorData::VSTATE_CLOSING_LEAVEPARK)
			ChangeVisitorState(AVisitorData::VSTATE_NORMAL);
	}
	else if (!DoesVisitorWantToLeavePark() && !IsInPanicState() && m_iState != AVisitorData::VSTATE_DEAD &&
	         m_iState != AVisitorData::VSTATE_WAITINGTODIE && !IsOffRoad())
		ChangeVisitorState(AVisitorData::VSTATE_CLOSING_LEAVEPARK);
}

void AVisitorInterface::OnParkEmergencyModeChange(bool isEmergency)
{
	if (!isEmergency)
	{
		if (m_iState == AVisitorData::VSTATE_EMERGENCYMODE_PANIC)
			StopPanic();
	}
	else if (!IsInPanicState() && m_iState != AVisitorData::VSTATE_DEAD &&
	         m_iState != AVisitorData::VSTATE_WAITINGTODIE && !IsOffRoad())
	{
		ChangeVisitorState(AVisitorData::VSTATE_EMERGENCYMODE_PANIC);
		if (!GetCurrentlyInsideBuilding())
			MakeEmergencyPanic();
	}
}

void AVisitorInterface::MakeEmergencyPanic()
{
	if (HasAttachment())
		BreakOffAttachment();
	CancelInteraction(GetSteer());
	SetToAutoRunMode(SETMODE_DESIRED);
}

void AVisitorInterface::MakePanic(AUnit* cause)
{
	switch (m_iState)
	{
	case AVisitorData::VSTATE_WAITINGTODIE:
	case AVisitorData::VSTATE_DEAD:
	case AVisitorData::VSTATE_OFFROAD_RESCUED:
	case AVisitorData::VSTATE_OFFROAD_BEINGRESCUED:
	case AVisitorData::VSTATE_OFFROAD_PANIC:
		return;
	default:
		break;
	}
	SetVisitorDrive(DRIVE_SECURITY, 0.0f, AVisitorData::VTHOUGHTS_NONE);
	bool leavesRoad = false;
	if (sm_iDinoSteeringCount < sm_ciHighDinoSteeringCount && cause &&
	    jpog::GetGameRandom().GetFloat() < Constant(Types::VisCloseDinoBreakFromRoadChance))
	{
		const TVector3 offset = cause->GetSteer().GetPosition() - GetSteer().GetPosition();
		leavesRoad = offset.MagnitudeSq() < Constant(Types::VisCloseDinoBreakFromRoadDistSq);
	}
	if (IsOffRoad() || leavesRoad)
	{
		SwitchToOffRoadSteering(false);
		ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_PANIC);
	}
	else
		ChangeVisitorState(AVisitorData::VSTATE_PANIC);
	if (HasAttachment())
		BreakOffAttachment();
	CancelInteraction(GetSteer());
	SetToAutoRunMode(SETMODE_DESIRED);
	if (cause && !GetVisitorTypeInfo().IsSpecial())
	{
		GetSteer().Command_SetAvoidUnit(*cause, 100.0f, false);
		if (cause->IsDinosaur())
		{
			m_oDinoExperience.UpdateDinoTypeAsSeen(static_cast<AUnitDinosaur*>(cause)->GetDinoIndex());
			SetVisitorDrive(DRIVE_DINO_EXPERIENCE,
			                m_oDinoExperience.GetDinosaurExperience(*GetDinoExperienceModifiers()),
			                AVisitorData::VTHOUGHTS_NONE);
		}
	}
	AParkManager::GetParkInfo()->ChangeSecurity(-0.02f); // quirk `visitor-security`: which makes it 0
}

void AVisitorInterface::StopPanic()
{
	if (m_iState == AVisitorData::VSTATE_PANIC || m_iState == AVisitorData::VSTATE_EMERGENCYMODE_PANIC)
		ChangeVisitorState(AVisitorData::VSTATE_NORMAL);
	else if (m_iState == AVisitorData::VSTATE_OFFROAD_PANIC)
	{
		const bool needsRescue = GetVisitorFlag(VISITOR_NEEDS_RESCUE);
		ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_LOST);
		if (GetSteer().IsA(sm_rDinoSteerClass))
		{
			if (!needsRescue && sm_iDinoSteeringCount <= sm_ciHighDinoSteeringCount &&
			    jpog::GetGameRandom().GetFloat() >= Constant(Types::VisEndOffroadPanicStopDeadChance))
				GetSteer().Command_WanderPathfindingSpecific();
			else
			{
				if (sm_iDinoSteeringCount > 0)
					--sm_iDinoSteeringCount;
				SwitchSteeringClass(sm_rRoadSteerClass);
			}
		}
		if (needsRescue)
			SetWaitToBeRescued(true, true, true);
	}
	else
		return;
	CancelInteraction(GetSteer());
	SetToAutoWalkMode(SETMODE_DESIRED);
	if (m_afDrives[DRIVE_SECURITY] < 0.01f)
		SetVisitorDrive(DRIVE_SECURITY, 0.01f, AVisitorData::VTHOUGHTS_NONE);
}

bool AVisitorInterface::IsUnitDead() const
{
	return m_iState == AVisitorData::VSTATE_DEAD;
}

bool AVisitorInterface::IsUnitWaitingToDie() const
{
	return m_iState == AVisitorData::VSTATE_WAITINGTODIE;
}

bool AVisitorInterface::ChooseUnitToDie(AUnit* killer)
{
	if (m_iState == AVisitorData::VSTATE_DEAD || m_iState == AVisitorData::VSTATE_OFFROAD_BEINGRESCUED ||
	    m_iState == AVisitorData::VSTATE_OFFROAD_RESCUED)
		return false;
	ChangeVisitorState(AVisitorData::VSTATE_WAITINGTODIE);
	m_fStateTime = GetTime();
	if (killer)
	{
		TVector3 direction = killer->GetSteer().GetPosition();
		direction.Subtract(GetSteer().GetPosition());
		direction.Normalise();
		GetSteer().SetFacing(direction);
	}
	GetSteer().SetSpeed(0.0f);
	AAnimatableObject* object = GetAnimatableObject();
	object->StopAllUserAnimations(false);
	object->PlayAnimState(static_cast<OBJECT_ANIM_STATES>(0x21), 1.0f, 1.0f, -1.0f, AAnimationRef::DEFAULT_NOTIFY_MODE,
	                      AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	                      AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	                      AAnimationRef::DEFAULT_ANIM_END);
	SetMovement(false);
	SetNoAvoidance(GetSteer(), false);
	return true;
}

void AVisitorInterface::UndoChooseUnitToDie()
{
	GetAnimatableObject()->StopAnimState(static_cast<OBJECT_ANIM_STATES>(0x21));
	SetMovement(true);
	SetNoAvoidance(GetSteer(), false);
	ChangeVisitorState(AVisitorData::VSTATE_PANIC);
	MakePanic(nullptr);
}

void AVisitorInterface::HurtUnit(float, UnitHurtType type, AUnit* attacker)
{
	if (m_iState == AVisitorData::VSTATE_DEAD || m_iState == AVisitorData::VSTATE_OFFROAD_BEINGRESCUED ||
	    m_iState == AVisitorData::VSTATE_OFFROAD_RESCUED || GetCurrentlyInsideBuilding())
		return;
	ASteer& steer = GetSteer();
	steer.Command_DisconnectFromRoadNetwork();
	ChangeVisitorState(AVisitorData::VSTATE_DEAD);
	for (float& drive : m_afDrives)
		drive = 0.0f;
	steer.SetSpeed(0.0f);
	AAnimatableObject* object = GetAnimatableObject();
	object->StopAllUserAnimations(false);
	object->SetAutoBlend(false);
	if (m_pAttachment)
		BreakOffAttachment();
	if (type != 1) // a dinosaur's bite plays its own animation
	{
		if (attacker)
		{
			TVector3 direction = attacker->GetSteer().GetPosition();
			direction.Subtract(steer.GetPosition());
			direction.Normalise();
			steer.SetFacing(direction);
			MakePanicRegion(this, 32.0f);
		}
		object->PlayAnim(type == 7 || type == 0 ? sm_oFallBackAnim : sm_oHitBackAnim, false, true);
	}
	SetMovement(false);

	AParkInfo* info = AParkManager::GetParkInfo();
	const float now = GetTime();
	if (info->CanHaveVisitorFatalityMailTime(now))
	{
		info->SetVisitorFatalityMailTime(now);
		int event = 15;
		switch (static_cast<int>(type))
		{
		case 9:
			event = 13;
			break;
		case 8:
			event = 14;
			break;
		case 7:
			event = 12;
			break;
		case 1:
		case 2:
			if (attacker)
				event = 11;
			break;
		default:
			break;
		}
		AParkEventSystem* events = AParkManager::GetParkEventSystem();
		if (event == 11)
		{
			PPropertyValue name;
			name = attacker->GetScreenName();
			events->AddLocationEvent(event, steer.GetPosition(), name);
		}
		else
			events->AddLocationEvent(event, steer.GetPosition());
	}
	info->VisitorLeavingPark(*this, ConvertStateThoughtToIndex(GetCurrentState(), GetCurrentThought()));
}

void AVisitorInterface::UnitHasEnteredBuilding(AUnit&)
{
	if (m_pAttachment->GetState() == AAttachmentObject::STATE_SHOWN)
		RemoveAttachment(1);
}

void AVisitorInterface::UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason)
{
	AUnit::UnitHasExitedBuilding(building, reason);
	if (m_iState == AVisitorData::VSTATE_EMERGENCYMODE_PANIC)
		MakeEmergencyPanic();
	else if (m_iState == AVisitorData::VSTATE_PANIC)
		MakePanic(nullptr);
	else if (m_uiNumAestheticBoosts != 0 &&
	         jpog::GetGameRandom().GetFloat() < Constant(Types::VisChanceDropAesBoostCountAtBld))
		--m_uiNumAestheticBoosts;
}

void AVisitorInterface::SwitchToOffRoadSteering(bool isWandering)
{
	if (GetSteer().IsA(sm_rDinoSteerClass))
		return;
	GetSteer().Command_DisconnectFromRoadNetwork();
	if (sm_iDinoSteeringCount < sm_ciMaxDinoSteeringCount)
	{
		SwitchSteeringClass(sm_rDinoSteerClass);
		++sm_iDinoSteeringCount;
		if (isWandering)
			GetSteer().Command_WanderPathfindingSpecific();
	}
}

void AVisitorInterface::MoveVisitorToTerrain(Toshi::TVector2& position, bool)
{
	TVector3 ground = position.GetVector3XZ();
	jpog::PutOnGround(ground);
	GetSteer().SetPosition(ground);
	SwitchToOffRoadSteering(true);
	GetSteer().SetSpeed(0.0f);
	GetAnimatableObject()->StopAllUserAnimations(false);
	ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_WAITING);
}

void AVisitorInterface::SnapToNearestRoad()
{
	if (GetSteer().IsA(sm_rDinoSteerClass))
	{
		if (sm_iDinoSteeringCount > 0)
			--sm_iDinoSteeringCount;
		SwitchSteeringClass(sm_rRoadSteerClass);
	}
	ASteer& steer = GetSteer();
	if (!steer.IsA(sm_rRoadSteerClass) || steer.GetCurrentRoadPoint())
		return;
	if (ARoadPoint* point = ARoadNetwork::GetRoadNetwork()->GetClosestRoadPoint(steer.GetPosition(), 80.0f))
	{
		TVector3 position(static_cast<float>(point->GetPosition().m_sX), 0.0f,
		                  static_cast<float>(point->GetPosition().m_sZ));
		jpog::PutOnGround(position);
		steer.SetPosition(position);
		steer.Command_ConnectToRoadNetwork(*point);
	}
	if (IsOffRoad())
		ChangeVisitorState(AVisitorData::VSTATE_NORMAL);
}

void AVisitorInterface::TryToFindRoad()
{
	if (m_iState == AVisitorData::VSTATE_OFFROAD_RESCUED || m_iState == AVisitorData::VSTATE_OFFROAD_BEINGRESCUED ||
	    GetSteer().GetCurrentSteerInteraction())
		return;
	ARoadPoint* point = ARoadNetwork::GetRoadNetwork()->GetClosestRoadPoint(GetSteer().GetPosition(), 16.0f);
	if (!point)
		return;
	if (!GetSteer().IsA(sm_rRoadSteerClass))
	{
		if (GetSteer().IsA(sm_rDinoSteerClass) && sm_iDinoSteeringCount > 0)
			--sm_iDinoSteeringCount;
		SwitchSteeringClass(sm_rRoadSteerClass); // which finds the road itself
	}
	else if (!GetSteer().GetCurrentRoadPoint())
		GetSteer().Command_ConnectToRoadNetwork(*point);
	if (GetVisitorFlag(VISITOR_STOPS_ANIMATION))
		GetAnimatableObject()->StopAnimState(static_cast<OBJECT_ANIM_STATES>(4));

	bool isWalking = true;
	if (m_iState == AVisitorData::VSTATE_OFFROAD_PANIC || m_afDrives[DRIVE_SECURITY] < 0.05f)
	{
		isWalking = false;
		ChangeVisitorState(AVisitorData::VSTATE_PANIC);
	}
	else if (m_iState == AVisitorData::VSTATE_OFFROAD_SICK)
		ChangeVisitorState(AVisitorData::VSTATE_WANT_LEAVEPARK_SICK);
	else
	{
		if (m_iState == AVisitorData::VSTATE_OFFROAD_WAITRESCUE)
			AParkManager::GetParkManager()->GetRangerControllerList()->RemoveServiceTarget(this);
		if (AParkManager::GetParkManager()->IsEmergencyMode())
		{
			isWalking = false;
			ChangeVisitorState(AVisitorData::VSTATE_EMERGENCYMODE_PANIC);
		}
		else
			ChangeVisitorState(AVisitorData::VSTATE_NORMAL);
	}
	if (isWalking)
		SetToAutoWalkMode(SETMODE_DESIRED);
	else
		SetToAutoRunMode(SETMODE_DESIRED);
}

float AVisitorInterface::GetAutoWalkSpeedModifier()
{
	float modifier = 1.0f;
	if (m_iState == AVisitorData::VSTATE_OFFROAD_SICK)
		modifier = Constant(Types::VisSpeedModOffRoadSick);
	else if (m_iState == AVisitorData::VSTATE_WANT_LEAVEPARK_SICK)
		modifier = Constant(Types::VisSpeedModOnRoadSick);
	else if (IsOffRoad())
		modifier = Constant(Types::VisSpeedModOffRoadLost);
	return (jpog::GetGameRandom().GetFloat2() * Constant(Types::VisSpeedModWalkVariation) + 1.0f) * modifier;
}

float AVisitorInterface::GetAutoRunSpeedModifier()
{
	float modifier = 1.0f;
	if (IsOffRoad())
	{
		modifier = Constant(m_iState == AVisitorData::VSTATE_OFFROAD_SICK ? Types::VisSpeedModOffRoadSick
		                                                                  : Types::VisSpeedModOffRoadLost);
	}
	return (jpog::GetGameRandom().GetFloat2() * Constant(Types::VisSpeedModWalkVariation) + 1.0f) * modifier;
}

bool AVisitorInterface::CanCheckForSteerInteraction()
{
	return m_fSteerInteractionCheckTime > Constant(Types::VisSteerInteractionCheckPeriod) &&
	       m_iState == AVisitorData::VSTATE_NORMAL;
}

void AVisitorInterface::HaveAssignedSteerInteraction()
{
	m_fSteerInteractionCheckTime = -Constant(Types::VisSteerInteractionWaitPeriod);
}

bool AVisitorInterface::CanBeRescued()
{
	return !GetCurrentlyInsideBuilding() && m_iState != AVisitorData::VSTATE_OFFROAD_BEINGRESCUED &&
	       m_iState != AVisitorData::VSTATE_OFFROAD_RESCUED && m_iState != AVisitorData::VSTATE_WAITINGTODIE &&
	       m_iState != AVisitorData::VSTATE_DEAD;
}

void AVisitorInterface::SetWaitToBeRescued(bool isWaiting, bool isForced, bool addTarget)
{
	const bool needsRescue = GetVisitorFlag(VISITOR_NEEDS_RESCUE);
	if (!isWaiting)
	{
		if (needsRescue)
			BreakWaitRescue(true);
		return;
	}
	if (isForced ? m_iState == AVisitorData::VSTATE_OFFROAD_WAITRESCUE : needsRescue)
		return;
	ASteer& steer = GetSteer();
	steer.Command_StandStill();
	SetNoAvoidance(steer, true);
	steer.SetSpeed(0.0f);
	ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_WAITRESCUE);
	SetVisitorFlag(VISITOR_NEEDS_RESCUE, true);
	GetAnimatableObject()->ChangeMoveAnimationSet(sm_poWaitRescueAnims);
	if (addTarget)
	{
		auto* target = new AServiceTarget(this, static_cast<AServiceTarget::TargetType>(9),
		                                  AConstants::GetIntConstant(Types::RangerUserRescuePriority), 0);
		AParkManager::GetParkManager()->GetRangerControllerList()->AddServiceTarget(target);
	}
}

void AVisitorInterface::BreakWaitRescue(bool isOver)
{
	SetMovement(true);
	GetAnimatableObject()->ChangeMoveAnimationSet(nullptr);
	SetNoAvoidance(GetSteer(), false);
	if (isOver)
	{
		SetVisitorFlag(VISITOR_NEEDS_RESCUE, false);
		AParkManager::GetParkManager()->GetRangerControllerList()->RemoveServiceTarget(this);
	}
}

void AVisitorInterface::PlayWaitRescueWave()
{
	if (m_iState != AVisitorData::VSTATE_OFFROAD_WAITRESCUE)
		return;
	static const ANamedAnimation s_oWave("noblnd_wave_lp");
	GetAnimatableObject()->PlayAnim(s_oWave, false, false);
}

bool AVisitorInterface::IsWaitingToBeRescued()
{
	return m_iState == AVisitorData::VSTATE_OFFROAD_WAITRESCUE;
}

bool AVisitorInterface::SetBeingRescued()
{
	const bool canBeRescued = CanBeRescued();
	if (canBeRescued)
	{
		SetWaitToBeRescued(true, true, false);
		ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_BEINGRESCUED);
	}
	return canBeRescued;
}

bool AVisitorInterface::IsBeingRescued()
{
	return m_iState == AVisitorData::VSTATE_OFFROAD_BEINGRESCUED;
}

bool AVisitorInterface::SetRescued()
{
	ChangeVisitorState(AVisitorData::VSTATE_OFFROAD_RESCUED);
	return true;
}

bool AVisitorInterface::HasBeenRescued()
{
	return m_iState == AVisitorData::VSTATE_OFFROAD_RESCUED;
}

AUnitOrders* AVisitorInterface::GetOrders()
{
	return StaticGetOrders();
}

AUnitOrders* AVisitorInterface::StaticGetOrders()
{
	if (!ms_poUnitOrders)
	{
		ms_poUnitOrders = new AUnitOrders(*AUnit::StaticGetOrders());
		InsertOrders();
	}
	return ms_poUnitOrders;
}

void AVisitorInterface::InsertOrders()
{
	const auto add = [](int type, const char* name, int label, int hint, bool (AVisitorInterface::*isAllowed)(),
	                    bool (AVisitorInterface::*execute)())
	{
		AUnitOrder::Hack functions = {static_cast<AUnitOrder::Hack::Function>(isAllowed),
		                              static_cast<AUnitOrder::Hack::Function>(execute)};
		ms_poUnitOrders->AddOrder(static_cast<AUnitOrder::Type>(type), TSystem::GetCStringPool()->Get(name),
		                          TSystem::GetLocale()->Get(label), TSystem::GetLocale()->Get(hint), functions);
	};
	add(0x22, "Order_Rescue", 0x2C2C, 0x2C2D, &AVisitorInterface::IsOrderAllowed_Rescue,
	    &AVisitorInterface::ExecuteOrder_Rescue);
	add(0x42, "Order_Rescue", 0x2C2C, 0x2C2D, &AVisitorInterface::IsOrderAllowed_Rescue,
	    &AVisitorInterface::ExecuteOrder_Rescue);
	add(0x23, "Order_Guestbook", 0x2C02, 0x2C03, &AVisitorInterface::IsOrderAllowed_Guestbook,
	    &AVisitorInterface::ExecuteOrder_Guestbook);
	add(0x43, "Order_Guestbook", 0x2C02, 0x2C03, &AVisitorInterface::IsOrderAllowed_Guestbook,
	    &AVisitorInterface::ExecuteOrder_Guestbook);
	add(0x20, "Order_Passport", 0x2C0A, 0x2C0B, &AVisitorInterface::IsOrderAllowed_Passport,
	    &AVisitorInterface::ExecuteOrder_Passport);
}

bool AVisitorInterface::IsOrderAllowed_Guestbook()
{
	return true;
}

bool AVisitorInterface::ExecuteOrder_Guestbook()
{
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(
	    new AModalDialogState(&AParkGuestbookDialog::m_sClass));
	return true;
}

bool AVisitorInterface::IsOrderAllowed_Passport()
{
	return true;
}

bool AVisitorInterface::ExecuteOrder_Passport()
{
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(new AUnitInfoState(m_pProxy));
	return true;
}

bool AVisitorInterface::IsOrderAllowed_Rescue()
{
	ARangerControllerList* rangers = AParkManager::GetParkManager()->GetRangerControllerList();
	if (rangers->GetNumControllers() <= 0 || !rangers->HaveUpgrade(ARangerControllerList::UPGRADE_AUTO_PILOT))
		return false;
	switch (m_iState)
	{
	case AVisitorData::VSTATE_OFFROAD_WAITING:
	case AVisitorData::VSTATE_OFFROAD_LOST:
	case AVisitorData::VSTATE_OFFROAD_SICK:
	case AVisitorData::VSTATE_OFFROAD_PANIC:
		return jpog::GetFeatureInfo().IsFeatureAllowed(sm_pAutoRescueFeature);
	default:
		return false;
	}
}

bool AVisitorInterface::ExecuteOrder_Rescue()
{
	if (IsOrderAllowed_Rescue())
		SetWaitToBeRescued(true, true, true);
	return true;
}

bool AVisitorInterface::IsOrderAllowed_DinoCard()
{
	return true;
}

bool AVisitorInterface::ExecuteOrder_DinoCard()
{
	return true;
}

bool AVisitorInterface::IsOrderAllowed_DebugKill()
{
	return true;
}

bool AVisitorInterface::ExecuteOrder_DebugKill()
{
	if (!GetCurrentlyInsideBuilding())
		HurtUnit(DAMAGE_INFINITE, static_cast<UnitHurtType>(0), nullptr);
	return true;
}

bool AVisitorInterface::IsOrderAllowed_DebugScare()
{
	return true;
}

bool AVisitorInterface::ExecuteOrder_DebugScare()
{
	if (!GetCurrentlyInsideBuilding())
		MakePanic(nullptr);
	return true;
}

bool AVisitorInterface::IsOrderAllowed_DebugMakeHappy()
{
	return true;
}

bool AVisitorInterface::ExecuteOrder_DebugMakeHappy()
{
	StopPanic();
	SetVisitorDrive(DRIVE_SATISFACTION, 1.0f, AVisitorData::VTHOUGHTS_NONE);
	SetVisitorDrive(DRIVE_SECURITY, 1.0f, AVisitorData::VTHOUGHTS_NONE);
	SetVisitorDrive(DRIVE_WASTE, 0.5f, AVisitorData::VTHOUGHTS_NONE);
	SetVisitorDrive(DRIVE_FATIGUE, 0.5f, AVisitorData::VTHOUGHTS_NONE);
	SetVisitorDrive(DRIVE_HUNGER, 0.5f, AVisitorData::VTHOUGHTS_NONE);
	return true;
}

bool AVisitorInterface::IsOrderAllowed_DebugMakeSad()
{
	return true;
}

bool AVisitorInterface::ExecuteOrder_DebugMakeSad()
{
	SetVisitorDrive(DRIVE_SATISFACTION, 0.0f, AVisitorData::VTHOUGHTS_NONE);
	return true;
}

bool AVisitorInterface::IsOrderAllowed_DebugIncreaseDrives()
{
	return true;
}

bool AVisitorInterface::ExecuteOrder_DebugIncreaseDrives()
{
	SetVisitorDrive(DRIVE_WASTE, 0.9f, AVisitorData::VTHOUGHTS_NONE);
	SetVisitorDrive(DRIVE_FATIGUE, 0.9f, AVisitorData::VTHOUGHTS_NONE);
	SetVisitorDrive(DRIVE_HUNGER, 0.9f, AVisitorData::VTHOUGHTS_NONE);
	return true;
}
