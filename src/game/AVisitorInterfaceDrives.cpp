// What visitors need and feel, what they think of buildings and dinosaurs, and what they carry.

#include "game/AAnimatableObject.h"
#include "game/AAttachmentObject.h"
#include "game/ACommonBuildingComponent.h"
#include "game/ACommonBuildingData.h"
#include "game/AConstants.h"
#include "game/AEnclosureAnalyser.h"
#include "game/AExperienceModifiers.h"
#include "game/AHQualities.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/ARoadSegment.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ASteerInteraction.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AVisComponent.h"
#include "game/AVisitorAllTypes.h"
#include "game/AVisitorInterface.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

using Types = AConstantTypes;

float Constant(Types::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

float GetRandom()
{
	return jpog::GetGameRandom().GetFloat();
}

bool IsRaining()
{
	const auto weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	return weather == AWeatherManager::WEATHER_LIGHT_RAIN || weather == AWeatherManager::WEATHER_HEAVY_RAIN;
}

} // namespace

float AVisitorInterface::GetVisitorDrive(VisitorDrive drive) const
{
	return m_afDrives[drive];
}

float AVisitorInterface::GetVisitorDriveThresholded(VisitorDrive drive, float threshold) const
{
	return m_afDrives[drive] >= threshold ? m_afDrives[drive] : 0.0f;
}

void AVisitorInterface::SetVisitorDrive(VisitorDrive drive, float value, AVisitorData::VisitorThoughts thought)
{
	m_afDrives[drive] = value;
	UpdateStateThoughtIcon(thought);
}

void AVisitorInterface::ChangeVisitorDrive(VisitorDrive drive, float change, AVisitorData::VisitorThoughts thought)
{
	if (drive == DRIVE_SATISFACTION && change > 0.0f)
	{
		// Who has paid much is harder to please.
		const auto maxFee = static_cast<float>(AParkManager::GetPlayerInfo()->GetMaxEntryFee());
		const float factor = -(static_cast<float>(m_uiEntryFee) * (-0.25f + 1.0f) / maxFee) + 1.0f;
		change *= factor;
	}
	const float value = change + m_afDrives[drive];
	m_afDrives[drive] = value > 1.0f ? 1.0f : value < 0.0f ? 0.0f : value;
	UpdateStateThoughtIcon(thought);
}

bool AVisitorInterface::IsAnyDriveVeryHigh() const
{
	return m_afDrives[DRIVE_HUNGER] > Constant(Types::VisHighHungerThreshold) ||
	       m_afDrives[DRIVE_WASTE] > Constant(Types::VisHighWasteThreshold) ||
	       m_afDrives[DRIVE_FATIGUE] > Constant(Types::VisHighFatigueThreshold);
}

void AVisitorInterface::ApplyAestheticBoost(float amount)
{
	if (m_uiNumAestheticBoosts >= 8)
		return;
	++m_uiNumAestheticBoosts;
	const float share = 1.0f / static_cast<float>(m_uiNumAestheticBoosts);
	ChangeVisitorDrive(DRIVE_SATISFACTION, amount * share, AVisitorData::VTHOUGHTS_NONE);
}

void AVisitorInterface::UpdateDrives(float time)
{
	if (GetCurrentlyInsideBuilding() || GetVisitorFlag(VISITOR_NO_DRIVES))
	{
		const float change = Constant(Types::VisInBuildingDFatigue) * time;
		ChangeVisitorDrive(DRIVE_FATIGUE, change, AVisitorData::VTHOUGHTS_NONE);
		return;
	}

	const auto add = [this, time](VisitorDrive drive, Types::eFloatConstants rate)
	{ m_afDrives[drive] += Constant(rate) * time; };
	const auto think = [this](AVisitorData::VisitorThoughts& thought, AVisitorData::VisitorThoughts other)
	{ thought = GetPriorityThought(thought, other); };
	auto thought = AVisitorData::VTHOUGHTS_NONE;

	add(DRIVE_HUNGER, Types::VisNormalDHunger);
	add(DRIVE_WASTE, Types::VisNormalDWaste);
	add(DRIVE_FATIGUE, Types::VisNormalDFatigue);
	add(DRIVE_SATISFACTION, Types::VisNormalDSat);
	m_afDrives[DRIVE_SECURITY] += AParkManager::GetParkInfo()->GetAverageSec() * time * Constant(Types::VisNormalDSec);

	const auto weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	if (weather == AWeatherManager::WEATHER_LIGHT_RAIN || weather == AWeatherManager::WEATHER_HEAVY_RAIN)
	{
		const bool isLight = weather == AWeatherManager::WEATHER_LIGHT_RAIN;
		if (!GetVisitorFlag(VISITOR_HAS_UMBRELLA))
		{
			add(DRIVE_SATISFACTION, isLight ? Types::VisWeatherLRainDSat : Types::VisWeatherHRainDSat);
			if (m_afDrives[DRIVE_SATISFACTION] <= Constant(Types::VisRainMaximumSatForThought) &&
			    GetRandom() < Constant(isLight ? Types::VisLightRainThoughtChance : Types::VisHeavyRainThoughtChance))
				think(thought, AVisitorData::VTHOUGHTS_RAIN);
		}
	}
	else if (weather == AWeatherManager::WEATHER_HEAT)
		add(DRIVE_SATISFACTION, Types::VisWeatherHeatDSat);

	const bool isOffRoad = IsOffRoad();
	const bool isPanicking = IsInPanicState();
	if (isOffRoad || isPanicking)
	{
		add(DRIVE_FATIGUE, !isOffRoad    ? Types::VisPanicDFatigue
		                   : isPanicking ? Types::VisOffRoadPanicDFatigue
		                                 : Types::VisOffRoadDFatigue);
	}

	const float timeInPark = AParkManager::GetParkTime()->GetTotalParkTime() - m_fEntryTime;
	if (!isOffRoad && timeInPark > Constant(Types::VisCrowdedRoadStartTime))
	{
		if (const ARoadSegment* segment = GetSteer().GetCurrentRoadSegment())
		{
			const float crowd = segment->GetOtherUsersRatio();
			m_afDrives[DRIVE_SATISFACTION] += time * crowd * Constant(Types::VisCrowdedRoadDSat);
			if (crowd > Constant(Types::VisCrowdedRoadThoughtLevel) &&
			    GetRandom() < Constant(Types::VisCrowdedRoadThoughtChance))
				think(thought, AVisitorData::VTHOUGHTS_ANGRY_TOOFULL);
		}
	}
	if (timeInPark > Constant(Types::VisVeryLowDExpEffectStartTime))
	{
		if (m_afDrives[DRIVE_DINO_EXPERIENCE] <= Constant(Types::VisVeryLowDExpEffectLevel))
			add(DRIVE_SATISFACTION, Types::VisVeryLowDExpSatDrop);
		else if (m_afDrives[DRIVE_DINO_EXPERIENCE] <= Constant(Types::VisLowDExpEffectLevel))
			add(DRIVE_SATISFACTION, Types::VisLowDExpSatDrop);
		if (GetRandom() < Constant(Types::VisLowDExpThoughtChance))
		{
			think(thought, sm_caThoughtForExpQualityComment[m_oDinoExperience.GetCommentForDinoExp(
			                   *GetDinoExperienceModifiers())]);
		}
	}

	// The further above the threshold, the worse; below the low one it is good.
	const auto affectSatisfaction =
	    [this, time, &add](VisitorDrive drive, Types::eFloatConstants badThreshold, Types::eFloatConstants badRate,
	                       Types::eFloatConstants lowThreshold, Types::eFloatConstants lowRate)
	{
		const float negative = -Constant(badThreshold);
		const float excess = negative + m_afDrives[drive];
		if (excess > 0.0f)
			m_afDrives[DRIVE_SATISFACTION] += excess * (Constant(badRate) * time) / (negative + 1.0f);
		else if (m_afDrives[drive] <= Constant(lowThreshold))
		{
			add(DRIVE_SATISFACTION, lowRate);
			return true;
		}
		return false;
	};
	if (affectSatisfaction(DRIVE_HUNGER, Types::VisHighHungerBadThreshold, Types::VisHighHungerDSat,
	                       Types::VisLowHungerThreshold, Types::VisLowHungerDSat))
		add(DRIVE_WASTE, Types::VisLowHungerDWaste);
	affectSatisfaction(DRIVE_WASTE, Types::VisHighWasteBadThreshold, Types::VisHighWasteDSat,
	                   Types::VisLowWasteThreshold, Types::VisLowWasteDSat);
	affectSatisfaction(DRIVE_FATIGUE, Types::VisHighFatigueBadThreshold, Types::VisHighFatigueDSat,
	                   Types::VisLowFatigueThreshold, Types::VisLowFatigueDSat);
	if (m_afDrives[DRIVE_SECURITY] >= Constant(Types::VisHighSecThreshold))
		add(DRIVE_SATISFACTION, Types::VisHighSecDSat);
	else if (m_afDrives[DRIVE_SECURITY] <= Constant(Types::VisLowSecThreshold))
		add(DRIVE_SATISFACTION, Types::VisLowSecDSat);

	for (float& drive : m_afDrives)
		drive = drive > 1.0f ? 1.0f : drive < 0.0f ? 0.0f : drive;
	UpdateStateThoughtIcon(thought);
}

void AVisitorInterface::VisitorSeenNewDinoEffect()
{
	if (m_afDrives[DRIVE_SATISFACTION] >= 0.5f)
		ASoundManager::GetInstance()->PlaySound3D(IsVisitorMale() ? 0xCB : 0xB6, GetSteer().GetPosition(), 0, 1.0f);
}

bool AVisitorInterface::CheckForDinosaurs()
{
	if (GetCurrentlyInsideBuilding())
		return false;
	const bool isPanicking = IsInPanicState();
	const TVector3 position = GetSteer().GetPosition();
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    position, 25.0f, count, false, 30, false, &AUnitBuilding::MatchIsNotBuilding);

	AUnitDinosaur* dinosaur = nullptr; // the first carnivore, or else the last one
	bool isCarnivore = false;
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (unit->IsDinosaur() && static_cast<AUnitDinosaur*>(unit)->IsProperDinosaur())
		{
			auto* other = static_cast<AUnitDinosaur*>(unit);
			if (other->IsUnitDead() || IsLineToUnitObstructed(*other))
				continue;
			dinosaur = other;
			isCarnivore = other->IsCarnivore();
			if (isCarnivore)
				break;
		}
		else if (unit->IsVisitor() && !unit->IsDying() && !unit->GetCurrentlyInsideBuilding())
		{
			// Panic and calm spread.
			auto* visitor = static_cast<AVisitorInterface*>(unit);
			const bool isDead = visitor->IsUnitDead();
			if ((visitor->IsInPanicState() || isDead) == isPanicking)
				continue;
			const float security = isDead ? 0.0f : visitor->m_afDrives[DRIVE_SECURITY];
			const float difference = security - m_afDrives[DRIVE_SECURITY];
			const float rise = Constant(Types::VisSecTransmitRiseRate) * difference;
			const float fall = Constant(Types::VisSecTransmitFallRate) * difference;
			const bool isRising = difference >= 0.0f;
			m_afDrives[DRIVE_SECURITY] += isRising ? rise : fall;
			UpdateStateThoughtIcon(AVisitorData::VTHOUGHTS_INC_SEC);
			if (!isDead)
			{
				visitor->m_afDrives[DRIVE_SECURITY] = security - (isRising ? fall : rise);
				visitor->UpdateStateThoughtIcon(AVisitorData::VTHOUGHTS_DEC_SEC);
			}
		}
	}

	if (!dinosaur || m_iState == AVisitorData::VSTATE_WAITINGTODIE ||
	    m_iState == AVisitorData::VSTATE_OFFROAD_BEINGRESCUED || m_iState == AVisitorData::VSTATE_OFFROAD_RESCUED ||
	    m_iState == AVisitorData::VSTATE_DEAD)
		return dinosaur != nullptr;
	if (isCarnivore)
		MakePanic(dinosaur);
	else
	{
		ASteer& steer = GetSteer();
		const TVector3 offset = dinosaur->GetSteer().GetPosition() - position;
		const bool isWatching = m_iThought == AVisitorData::VTHOUGHTS_SEE_DINO_FRIENDLY;
		const bool hasSeen = m_oDinoExperience.HaveSeenDinoType(dinosaur->GetDinoIndex());
		const bool looksAgain = GetRandom() < 0.1f;
		if (!isWatching || hasSeen || looksAgain)
		{
			if (!isWatching)
				UpdateStateThoughtIcon(AVisitorData::VTHOUGHTS_SEE_DINO_FRIENDLY);
			if (!HasAttachment() && !IsInPanicState() && steer.DoesSupportSteerInteraction() &&
			    !steer.GetCurrentSteerInteraction() && m_afDrives[DRIVE_SATISFACTION] >= 0.2f &&
			    m_afDrives[DRIVE_SECURITY] >= 0.1f && !IsAnyDriveVeryHigh() && !DoesVisitorWantToLeavePark() &&
			    GetRandom() < (GetAnimatableObject()->IsRender() ? 0.8f : 0.05f))
			{
				// Stops and points at it.
				TVector3 direction = offset;
				direction.Normalise();
				const float delay = GetRandom() * Constant(Types::VisFriendlyDinoPointEndDelayVar) +
				                    Constant(Types::VisFriendlyDinoPointEndDelayBase);
				auto* interaction =
				    new ASingleAnimInteraction(nullptr, &steer, sm_oIdlePointAnim, 0.0f, direction, delay);
				if (!steer.AssignSteerInteraction(interaction))
					delete interaction;
			}
		}
		ChangeVisitorDrive(DRIVE_SECURITY, -Constant(Types::VisFriendlyDinoSecDrop), AVisitorData::VTHOUGHTS_NONE);
		if (offset.MagnitudeSq() < Constant(Types::VisFriendlyDinoCloseWalkAwayDistSq))
			steer.Command_SetAvoidUnit(*dinosaur, Constant(Types::VisFriendlyDinoCloseWalkAwayTargetDist), false);
	}
	m_oDinoExperience.UpdateDinoTypeAsSeen(dinosaur->GetDinoIndex());
	SetVisitorDrive(DRIVE_DINO_EXPERIENCE, m_oDinoExperience.GetDinosaurExperience(*GetDinoExperienceModifiers()),
	                AVisitorData::VTHOUGHTS_NONE);
	return true;
}

bool AVisitorInterface::IsIgnoringDinoAttractions() const
{
	return m_uiIgnoreDinoTime < AConstants::GetIntConstant(Types::VisDinoAttractionIgnoreTime) || IsAnyDriveVeryHigh();
}

float AVisitorInterface::GetWantToVisitDinosaurWeight() const
{
	if (IsIgnoringDinoAttractions())
		return 0.0f;
	const int time = m_uiIgnoreDinoTime;
	const int ignoreTime = AConstants::GetIntConstant(Types::VisDinoAttractionIgnoreTime);
	const int normalTime = AConstants::GetIntConstant(Types::VisDinoAttractionNormalTime);
	const float weight = Constant(Types::VisBehavDinoExpPathWeight);
	if (time < normalTime)
	{
		const int half = (normalTime - ignoreTime) / 2;
		if (time - ignoreTime >= half)
			return weight;
		return static_cast<float>(time - ignoreTime) / static_cast<float>(half) * weight;
	}
	if (time < AConstants::GetIntConstant(Types::VisDinoAttractionHighTime))
		return Constant(Types::VisDinoAttractionHighWeight) * weight;
	return Constant(Types::VisDinoAttractionVeryHighWeight) * weight;
}

int AVisitorInterface::GetDinoAttractionStartLevel()
{
	return jpog::GetGameRandom().GetInt(AConstants::GetIntConstant(Types::VisDinoAttractionStartMin),
	                                    AConstants::GetIntConstant(Types::VisDinoAttractionStartMax) + 1);
}

float AVisitorInterface::GetShortTimeInParkModifier()
{
	const float time = AParkManager::GetParkTime()->GetTotalParkTime() - m_fEntryTime;
	const float min = Constant(Types::VisMinDurationInPark);
	const float twice = min + min;
	if (time > twice)
		return 1.0f;
	return time < min ? 0.0f : (time - min) / min;
}

void AVisitorInterface::IncreaseWanderRandomCount(int amount)
{
	int count = m_uiWanderRandomCount + amount;
	const int max = AConstants::GetIntConstant(Types::VisWanderCountMaximum);
	if (count >= max)
		count = max;
	m_uiWanderRandomCount = static_cast<unsigned char>(count);
	if (m_uiWanderRandomCount >= AConstants::GetIntConstant(Types::VisWanderCountTriggerStart))
		SetVisitorFlag(VISITOR_WANDERS_RANDOMLY, true);
}

void AVisitorInterface::DecrementWanderRandomCount()
{
	if (m_uiWanderRandomCount == 0)
		return;
	--m_uiWanderRandomCount;
	if (m_uiWanderRandomCount <= AConstants::GetIntConstant(Types::VisWanderCountTriggerStop))
		SetVisitorFlag(VISITOR_WANDERS_RANDOMLY, false);
}

float AVisitorInterface::ConsiderBuildingAttraction(AVisComponent& component)
{
	float best = -1.0f;
	int bestIndex = 0;
	const int count = component.GetNumAttractionTypes();
	for (int i = 0; i < count; ++i)
	{
		float rating = 0.0f;
		float effect = 0.0f;
		auto thought = AVisitorData::VTHOUGHTS_NONE;
		CalculateBuildingRatings(component, rating, effect, thought, i, true);
		if (rating > best)
		{
			best = rating;
			bestIndex = i;
		}
	}
	m_iAttraction = static_cast<signed char>(bestIndex);
	return best;
}

void AVisitorInterface::VisitorRejectsBuildingAttraction(AVisComponent& component)
{
	float rating = 0.0f;
	float effect = 0.0f;
	auto thought = AVisitorData::VTHOUGHTS_NONE;
	CalculateBuildingRatings(component, rating, effect, thought, m_iAttraction, false);
	BuildingAffectVisitorSat(effect, 0.0f);
	UpdateStateThoughtIcon(thought);
	if (component.GetVisitorAttractionType(m_iAttraction) == ATTRACTION_DINOSAURS)
		m_uiIgnoreDinoTime = static_cast<unsigned char>(GetDinoAttractionStartLevel());
}

void AVisitorInterface::VisitorAcceptsBuildingAttraction(AVisComponent& component, float effect)
{
	float rating = 0.0f;
	float dislike = 0.0f;
	auto thought = AVisitorData::VTHOUGHTS_NONE;
	CalculateBuildingRatings(component, rating, dislike, thought, m_iAttraction, false);
	BuildingAffectVisitorSat(dislike, effect);
	if (thought != AVisitorData::VTHOUGHTS_NODESIRE)
		UpdateStateThoughtIcon(thought);
}

float AVisitorInterface::VisitorAcceptsDriveBuildingAttraction(AVisComponent& component, VisitorDrive drive,
                                                               float effect)
{
	float rating = 0.0f;
	float dislike = 0.0f;
	auto thought = AVisitorData::VTHOUGHTS_NONE;
	CalculateBuildingRatings(component, rating, dislike, thought, m_iAttraction, false);
	const float need = m_afDrives[drive];
	const float goodBuilding = Constant(Types::VisGoodBuildingIncSat);
	const float metDrives = Constant(Types::VisMetDrivesIncSat);
	const float increase = component.GetServiceQuality() * goodBuilding + metDrives * need;
	const float change = BuildingAffectVisitorSat(dislike, increase * effect);
	const float half = (goodBuilding + metDrives) / 2.0f;
	if (change > half)
		thought = AVisitorData::VTHOUGHTS_HAPPY_NEEDSATISFIED;
	else if (thought == AVisitorData::VTHOUGHTS_NODESIRE)
		thought = AVisitorData::VTHOUGHTS_NONE;
	SetVisitorDrive(drive, 0.0f, thought);
	if (drive == DRIVE_HUNGER)
	{
		const float waste = Constant(Types::VisDHungerDWaste) * need;
		ChangeVisitorDrive(DRIVE_WASTE, waste, thought);
	}
	return change;
}

void AVisitorInterface::VisitorVisitedDinoAttractionBuilding(AVisComponent& component)
{
	m_uiLastAttractionBuilding = component.GetOwner()->GetUID();
	m_uiIgnoreDinoTime = 0;
}

float AVisitorInterface::BuildingAffectVisitorSat(float dislike, float effect)
{
	IncreaseWanderRandomCount(
	    static_cast<int>(static_cast<float>(AConstants::GetIntConstant(Types::VisWanderCountIncreaseStep)) * dislike));
	const float change = effect - (0.05f + effect) * dislike;
	ChangeVisitorDrive(DRIVE_SATISFACTION, change, AVisitorData::VTHOUGHTS_NONE);
	return change;
}

void AVisitorInterface::CalculateBuildingRatings(AVisComponent& component, float& rating, float& effect,
                                                 AVisitorData::VisitorThoughts& thought, int attraction, bool checkFull)
{
	const int fee = component.GetVisitorFee();
	const float serviceQuality = component.GetServiceQuality();
	auto& building = static_cast<AUnitBuilding&>(*component.GetOwner());
	const bool isFull = building.IsBuildingComponentFull(component);
	const float population = building.GetBuildingComponentPopulationRatio(component);
	ACommonBuildingComponent* common = building.GetCommonBuildingComponent();
	const auto* data = static_cast<const ACommonBuildingData*>(common->GetUnitStaticData());
	float quality = (-(population * data->GetCrowdingEffect()) + 1.0f) * serviceQuality;

	const VisitorAttractionTypes type = component.GetVisitorAttractionType(attraction);
	float need = 0.0f;
	CalculateNeedForAttractionType(component, type, need, quality);
	const int expectedFee = static_cast<int>(static_cast<float>(component.GetBaseExpectedFee()) * quality);
	const float highNeed = TMath::Pow(need, 8.0f);
	const auto feeScale = static_cast<float>(expectedFee + 1);
	const int maxFee = static_cast<int>((need + need + (highNeed + highNeed)) * feeScale);

	// How cheap it is.
	float ratio = 1.0f;
	if (fee != 0)
		ratio = static_cast<float>(maxFee - fee) / static_cast<float>(fee);
	rating = ratio < 1.0f ? ratio : 1.0f;
	if (need < Constant(Types::VisBehavNotHighDrive))
	{
		rating = need / Constant(Types::VisBehavNotHighDrive) * rating;
		if (type < ATTRACTION_DINOSAURS && need < Constant(Types::VisBehavLowDrive))
			rating = 0.0f;
		if (population > Constant(Types::VisBehavAnnoyPop))
			rating = (-population + 1.0f) / (-Constant(Types::VisBehavAnnoyPop) + 1.0f) * rating;
	}
	const float cleanliness = common->GetCleanliness();
	if (cleanliness < Constant(Types::VisCleanlinessNoticeLevel) && rating > 0.0f)
	{
		const float factor = (-Constant(Types::VisCleanlinessScoreModifier) + 1.0f) * cleanliness /
		                     Constant(Types::VisCleanlinessNoticeLevel);
		rating = factor * rating;
	}

	thought = AVisitorData::VTHOUGHTS_NONE;
	const auto refuse = [&](float reason, AVisitorData::VisitorThoughts why)
	{
		rating = -1.0f;
		effect = reason;
		thought = why;
	};
	if (!component.DoAcceptVisitor(*this))
		return refuse(0.0f, AVisitorData::VTHOUGHTS_NONE);
	if (rating > 0.0f && static_cast<unsigned int>(fee) > m_uiCash)
		return refuse(need, AVisitorData::VTHOUGHTS_NOTENOUGHMONEY);
	if (rating > 0.0f && checkFull && isFull)
		return refuse(need, AVisitorData::VTHOUGHTS_ANGRY_TOOFULL);
	if (building.IsBuildingClosed())
		return refuse(need, AVisitorData::VTHOUGHTS_NONE);

	effect = static_cast<float>(fee - expectedFee) / feeScale;
	effect = effect < 1.0f ? effect : 1.0f;
	effect = effect > 0.0f ? effect : 0.0f;
	if (effect > 0.1f && need > 0.1f)
		thought = AVisitorData::VTHOUGHTS_ANGRY_TOOEXPENSIVE;
	else if (need <= 0.2f)
		GetRandom(); // the original does nothing with it
	else if (population > Constant(Types::VisCrowdedBuildingThoughtLevel))
	{
		if (GetRandom() < Constant(Types::VisCrowdedBuildingThoughtLevel))
			thought = AVisitorData::VTHOUGHTS_ANGRY_TOOFULL;
		effect = need * population;
	}
	else if (cleanliness < Constant(Types::VisCleanlinessNoticeLevel))
	{
		thought = AVisitorData::VTHOUGHTS_ANGRY_TOODIRTY;
		effect = (-cleanliness + 1.0f) * need;
	}
}

void AVisitorInterface::CalculateNeedForAttractionType(AVisComponent& component, VisitorAttractionTypes type,
                                                       float& need, float& quality)
{
	need = 0.0f;
	switch (type)
	{
	case ATTRACTION_FOOD:
		need = m_afDrives[DRIVE_HUNGER];
		return;
	case ATTRACTION_WASTE:
		need = m_afDrives[DRIVE_WASTE];
		return;
	case ATTRACTION_REST:
		need = m_afDrives[DRIVE_FATIGUE];
		return;
	case ATTRACTION_SATISFACTION:
		need = m_afDrives[DRIVE_SATISFACTION];
		return;
	case ATTRACTION_SOUVENIRS:
		need = GetVisitorSouvenirDesire();
		return;
	case ATTRACTION_DINOSAURS:
		break;
	default:
		return;
	}

	if (IsIgnoringDinoAttractions())
		return;
	if (component.GetOwner()->GetUID() == m_uiLastAttractionBuilding &&
	    GetRandom() < Constant(Types::VisChanceOfIgnoringRepeatAttraction))
		return;
	float highest = m_afDrives[DRIVE_HUNGER];
	if (highest < m_afDrives[DRIVE_WASTE])
		highest = m_afDrives[DRIVE_WASTE];
	if (highest < m_afDrives[DRIVE_FATIGUE])
		highest = m_afDrives[DRIVE_FATIGUE];

	float score = 0.0f;
	float match = 0.0f; // with what the visitor comes to see
	if (AEnclosureAnalyser* analyser = component.GetEnclosureAnalyser())
	{
		score = analyser->GetExperienceScore();
		const AExperienceModifiers& modifiers = *GetDinoExperienceModifiers();
		float sum = 0.0f;
		for (int i = 0; i < AQualities::QUALITY_COUNT; ++i)
		{
			const float modifier = modifiers.GetValue(i);
			match = analyser->GetCurrentQualities().GetValueCapped(i) * modifier + match;
			sum += modifier;
		}
		match = match / sum;
	}
	const float qualityEffect = Constant(Types::VisDinoQualityAffectOnQuality);
	quality = (qualityEffect * score + (-qualityEffect + 1.0f)) * quality;

	const float otherWeight = Constant(Types::VisDinoNeedOtherDriveWeight);
	const float experienceWeight = Constant(Types::VisDinoNeedCurrentDExpWeight);
	const float matchWeight = Constant(Types::VisDinoQualityAffectOnNeed);
	float want = 1.0f + -(highest * otherWeight) + -(m_afDrives[DRIVE_DINO_EXPERIENCE] * experienceWeight) +
	             -((1.0f + -match) * matchWeight) + GetWantToVisitDinosaurWeight();
	TMath::Clip(want, 0.0f, 1.0f);
	need = Constant(Types::VisDinoNeedRange) * want + Constant(Types::VisDinoNeedMinimum);
}

bool AVisitorInterface::DoesHaveUmbrella()
{
	return GetVisitorFlag(VISITOR_HAS_UMBRELLA);
}

void AVisitorInterface::SetHasUmbrella(bool isSet)
{
	SetVisitorFlag(VISITOR_HAS_UMBRELLA, isSet);
}

bool AVisitorInterface::IsRainingAndNeedUmbrella()
{
	return !GetVisitorFlag(VISITOR_HAS_UMBRELLA) && IsRaining();
}

AVisitorInterface::SouvenirType AVisitorInterface::GetSouvenirType()
{
	SouvenirType souvenirs[3] = {};
	int count = 0;
	if (GetVisitorFlag(VISITOR_HAS_TOY))
		souvenirs[count++] = SOUVENIR_TOY;
	if (GetVisitorFlag(VISITOR_HAS_BAG))
		souvenirs[count++] = SOUVENIR_BAG;
	if (GetVisitorFlag(VISITOR_HAS_BALLOON))
		souvenirs[count++] = SOUVENIR_BALLOON;
	return count == 0 ? SOUVENIR_NONE : souvenirs[jpog::GetGameRandom().GetInt(count)];
}

void AVisitorInterface::BuySouvenirType(SouvenirType type, bool isShown)
{
	if (type == SOUVENIR_BALLOON)
		SetVisitorFlag(VISITOR_HAS_BALLOON, true);
	else if (type == SOUVENIR_TOY)
		SetVisitorFlag(VISITOR_HAS_TOY, true);
	else if (type == SOUVENIR_BAG)
		SetVisitorFlag(VISITOR_HAS_BAG, true);
	if (isShown)
		AddSouvenirAttachment(type);
}

float AVisitorInterface::GetVisitorSouvenirDesire()
{
	if (IsRainingAndNeedUmbrella())
		return 1.0f; // the shops sell them too
	if (GetSouvenirType() != SOUVENIR_NONE)
		return 0.0f;
	const float minSatisfaction = -Constant(Types::VisSouvenirBehavMinSat);
	float satisfaction = (m_afDrives[DRIVE_SATISFACTION] + minSatisfaction) / (minSatisfaction + 1.0f);
	if (!(satisfaction > 0.0f))
		satisfaction = 0.0f;
	float money = static_cast<float>(m_uiCash) / Constant(Types::VisSouvenirBehavHighMoney);
	if (!(money < 1.0f))
		money = 1.0f;
	return Constant(Types::VisSouvenirBehavOverall) * money * satisfaction;
}

bool AVisitorInterface::HasAttachment()
{
	return m_pAttachment->GetState() != AAttachmentObject::STATE_HIDDEN;
}

void AVisitorInterface::AddAttachment(int type, int animation)
{
	if (AParkManager::GetParkManager()->IsTimeCritical())
		return;
	m_pAttachment->SetType(sm_poAllTypes->GetAttachmentTypeData(type));
	m_pAttachment->Show(animation, false);
}

void AVisitorInterface::AddUmbrellaAttachment()
{
	AddAttachment(GetVisitorTypeInfo().GetExperienceType(), 0);
}

void AVisitorInterface::AddSouvenirAttachment(SouvenirType type)
{
	AddAttachment(type == SOUVENIR_NONE ? 0 : type + 3, 0);
}

void AVisitorInterface::RemoveAttachment(int animation)
{
	m_pAttachment->Hide(animation, false);
}

void AVisitorInterface::BreakOffAttachment()
{
	m_pAttachment->Hide(0, true);
}

int AVisitorInterface::GetCurrentAttachmentType()
{
	if (m_pAttachment->GetState() != AAttachmentObject::STATE_HIDDEN)
	{
		const AAttachmentObjectTypeData* type = m_pAttachment->GetType();
		for (int i = 0; i < 7; ++i)
		{
			if (sm_poAllTypes->GetAttachmentTypeData(i) == type)
				return i;
		}
	}
	return 7;
}

bool AVisitorInterface::HasUmbrellaAttachment()
{
	return GetCurrentAttachmentType() < 4;
}
