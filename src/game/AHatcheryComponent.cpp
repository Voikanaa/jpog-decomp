#include "game/AHatcheryComponent.h"

#include "game/AAnimatableObject.h"
#include "game/AAuxAestheticComponent.h"
#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/ADiseaseManager.h"
#include "game/ADoorAnimation.h"
#include "game/AInteriorNetworkNames.h"
#include "game/ALocale.h"
#include "game/AMessagePopupState.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ATreeManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AHatcheryComponent, AUnitComponent, 0x30000)
JPOG_DEFINE_CREATE_FUNCTIONS(AHatcheryComponent)

AAccessorTable AHatcheryComponent::sm_oAccessorTable;

namespace
{

AUnitBuilding& GetBuilding(AHatcheryComponent& hatchery)
{
	return static_cast<AUnitBuilding&>(*hatchery.GetOwner());
}

constexpr int NO_TYPE = -1;
constexpr int NO_ANIMATION = -1;
constexpr int NO_ITEM = -1;
constexpr int MAX_DEMANDED = 5;
constexpr int FOR_EVER = -1; // demanded
constexpr float MIN_SCALE = 0.01f;
constexpr int TEXT_SORRY = 0x801;
constexpr int TEXT_TOO_EXPENSIVE = 0x802;
constexpr int SOUND_TOO_EXPENSIVE = 0x21E;
constexpr int SOUND_CARNIVORE = 0x28;
constexpr int SOUND_HERBIVORE = 0x5C;
constexpr int EVENT_PARK_FULL = 0x2B;
constexpr int EVENT_CARNIVORE_HATCHED = 0x31;
constexpr int EVENT_HERBIVORE_HATCHED = 0x32;

// The classes of dinosaurs.
constexpr auto SMALL_HERBIVORE = static_cast<ADinoConstants::DinoClass>(0);
constexpr auto LARGE_HERBIVORE = static_cast<ADinoConstants::DinoClass>(1);
constexpr auto SMALL_CARNIVORE = static_cast<ADinoConstants::DinoClass>(2);
constexpr auto LARGE_CARNIVORE = static_cast<ADinoConstants::DinoClass>(3);

enum Path : int
{
	PATH_SPAWN,
	PATH_AUX_END // of the animals that are fed
};

ADinoList& GetSpecies()
{
	return *AParkManager::GetDNAManager()->GetDinoList();
}

float GetTime()
{
	return AParkManager::GetParkTime()->GetTotalParkTime();
}

bool IsCarnivore(ADinoConstants::DinoClass dinoClass)
{
	return dinoClass == SMALL_CARNIVORE || dinoClass == LARGE_CARNIVORE;
}

bool IsLarge(ADinoConstants::DinoClass dinoClass)
{
	return dinoClass == LARGE_HERBIVORE || dinoClass == LARGE_CARNIVORE;
}

// Moves the trees in front of it.
TVector3 ShakeTrees(ASteer& steer, float strength, float radius)
{
	TVector3 position;
	steer.GetPosition(position);
	AParkManager::GetTreeManager()->ApplyAnimation(static_cast<unsigned int>(static_cast<int>(position.x)),
	                                               static_cast<unsigned int>(static_cast<int>(position.z)),
	                                               ATreeManager::TREEANIMATION_UNIT, strength, steer.GetPosition(),
	                                               steer.GetFacingDir(), radius);
	return position;
}

} // namespace

void AHatcheryComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	using Get = void (AHatcheryComponent::*)(PPropertyValue&);
	using Set = void (AHatcheryComponent::*)(const PPropertyValue&);
	using CanModify = void (AHatcheryComponent::*)(bool&, bool&);
	const auto add = [](const char* name, Get get, Set set, CanModify canModify, Set modify)
	{
		sm_oAccessorTable.AddAccessor(
		    name, static_cast<AAccessor::GetMethod>(get), static_cast<AAccessor::SetMethod>(set),
		    static_cast<AAccessor::CanModifyMethod>(canModify), static_cast<AAccessor::SetMethod>(modify));
	};
	using This = AHatcheryComponent;
	add("Category", &This::GetCurrentDinoClass, nullptr, &This::CanModifyCurrentDinoClass,
	    &This::ModifyCurrentDinoClass);
	add("Species", &This::GetCurrentDinoType, nullptr, &This::CanModifyCurrentDinoType, &This::ModifyCurrentDinoType);
	add("Number", &This::GetCurrentDinoNumber, &This::SetCurrentDinoNumber, &This::CanModifyCurrentDinoNumber,
	    &This::ModifyCurrentDinoNumber);
	add("NotifyMode", &This::GetNotifyMode, nullptr, &This::CanModifyNotifyMode, &This::ModifyNotifyMode);
	add("Progress", &This::GetProgress, nullptr, nullptr, nullptr);
	add("Activate", &This::GetActivateToggle, &This::SetActivateToggle, &This::CanModifyActivateToggle, nullptr);
	add("JPIGrowthAccelerator", nullptr, &This::SetGrowthAccelerator, nullptr, nullptr);
	add("HatcheryLethalGene", nullptr, &This::SetLethalGene, nullptr, nullptr);
	add("HatcheryVaccination", nullptr, &This::SetVaccinationUpgrade, nullptr, nullptr);
	add("JPISuperSequencer", nullptr, nullptr, nullptr, nullptr);
}

void AHatcheryComponent::DeinitialiseStatic()
{
}

AHatcheryComponent::AHatcheryComponent()
    : AUnitComponent(true), m_bVaccinates(false), m_eCurrentDinoClass(SMALL_HERBIVORE), m_iCurrentDinoType(NO_TYPE),
      m_iNumberDemanded(0), m_eNotifyMode(NOTIFY_NEVER), m_fNextReleaseTime(TMath::MAXFLOAT),
      m_iCarnAuxPlayItem(NO_ITEM), m_iHerbAuxPlayItem(NO_ITEM), m_fLastAuxPlayTime(0.0f), m_fAuxPlayTimePeriod(1.0f),
      m_iTopGrateAnim(NO_ANIMATION), m_iMainDoorAnim(NO_ANIMATION), m_iDinoCostPaid(0), m_iDinoCostTotal(0),
      m_fCostHitTime(0.0f), m_iBatchLeft(0), m_fBatchTime(0.0f), m_fGrowTime(0.0f), m_bGrowthAccelerator(false),
      m_bEnableDinoProduction(true), m_bDinoPopControlEnabled(false), m_bHasDinoType(false), m_fIncubationMult(1.0f),
      m_iNumDinoTypes(GetSpecies().GetNumDinoTypes()), m_aiPopControl(10, 0),
      m_aPopulations(new Population[static_cast<std::size_t>(m_iNumDinoTypes)])
{
	m_aiPopControl.Resize(m_iNumDinoTypes);
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		m_aiPopControl.Push(0);
}

AHatcheryComponent::~AHatcheryComponent()
{
	RefundDinoCost(m_iDinoCostPaid);
	m_iDinoCostPaid = 0;
}

void AHatcheryComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AUnitComponent::Initialise(owner, properties);
	const auto read = [&](auto& value, const char* name)
	{ AUnitFactoryUnitType::GetUnitAttribute(value, name, properties); };
	read(m_iCarnAuxPlayItem, "CarnAuxPlayItem");
	read(m_iHerbAuxPlayItem, "HerbAuxPlayItem");
	read(m_fAuxPlayTimePeriod, "AuxPlayTimePeriod");
	read(m_iTopGrateAnim, "TopGrateAnim");
	read(m_iMainDoorAnim, "MainDoorAnim");
	m_iCurrentDinoType = GetNextDinoType(NO_TYPE);
}

bool AHatcheryComponent::Serialise(ASaveData& data)
{
	data.PutValue("CurrentDinoClass", static_cast<int>(m_eCurrentDinoClass));
	data.PutValue("CurrentDinoType", m_iCurrentDinoType);
	data.PutValue("NumberDemanded", m_iNumberDemanded);
	data.PutValue("NotifyMode", static_cast<int>(m_eNotifyMode));
	data.PutValue("NextReleaseTime", m_fNextReleaseTime);
	data.PutValue("LastAuxPlayTime", m_fLastAuxPlayTime);
	data.PutValue("DinoCostPaid", m_iDinoCostPaid);
	data.PutValue("DinoCostTotal", m_iDinoCostTotal);
	data.PutValue("CostHitTime", m_fCostHitTime);
	data.PutValue("BatchLeft", m_iBatchLeft);
	data.PutValue("BatchTime", m_fBatchTime);
	data.PutValue("GrowTime", m_fGrowTime);
	data.PutValue("IncubationMult", m_fIncubationMult);
	data.PutValue("EnableDinoProduction", m_bEnableDinoProduction);
	data.PutValue("DinoPopControlEnabled", m_bDinoPopControlEnabled);
	data.PutValue("NumDinoTypes", m_iNumDinoTypes);
	data.StartSubSection("DinoPopControl");
	for (int i = 0; i < m_iNumDinoTypes; ++i)
	{
		data.PutValue("DinoName", GetSpecies().GetDinoInfo(i)->GetTypeName());
		data.PutValue("Count", m_aiPopControl[i]);
	}
	data.EndSubSection("DinoPopControl");
	if (m_bDinoPopControlEnabled)
	{
		data.StartSubSection("CurrDinoPopList");
		for (int i = 0; i < m_iNumDinoTypes; ++i)
		{
			Population& population = m_aPopulations[static_cast<std::size_t>(i)];
			data.PutValue("DinoName", GetSpecies().GetDinoInfo(i)->GetTypeName());
			data.PutValue("Count", population.GetNumElements());
			for (int j = 0; j < population.GetNumElements(); ++j)
				AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, population[j]);
		}
		data.EndSubSection("CurrDinoPopList");
	}
	return true;
}

bool AHatcheryComponent::Deserialise(ASaveData& data)
{
	int value = 0;
	data.GetValue("CurrentDinoClass", value);
	m_eCurrentDinoClass = static_cast<ADinoConstants::DinoClass>(value);
	data.GetValue("CurrentDinoType", m_iCurrentDinoType);
	data.GetValue("NumberDemanded", m_iNumberDemanded);
	data.GetValue("NotifyMode", value);
	m_eNotifyMode = static_cast<NotifyMode>(value);
	data.GetValue("NextReleaseTime", m_fNextReleaseTime);
	data.GetValue("LastAuxPlayTime", m_fLastAuxPlayTime);
	data.GetValue("DinoCostPaid", m_iDinoCostPaid);
	data.GetValue("DinoCostTotal", m_iDinoCostTotal);
	data.GetValue("CostHitTime", m_fCostHitTime);
	data.GetValue("BatchLeft", m_iBatchLeft);
	data.GetValue("BatchTime", m_fBatchTime);
	data.GetValue("GrowTime", m_fGrowTime);
	const int version = data.GetClassVersionMajor(m_sClass);
	m_fIncubationMult = 1.0f;
	if (version >= 3)
		data.GetValue("IncubationMult", m_fIncubationMult);
	if (version < 2)
		return true;

	data.GetValue("EnableDinoProduction", m_bEnableDinoProduction);
	data.GetValue("DinoPopControlEnabled", m_bDinoPopControlEnabled);
	int numSaved = m_iNumDinoTypes;
	data.GetValue("NumDinoTypes", numSaved);
	// The original also takes more than it has room for.
	m_iNumDinoTypes = std::min(numSaved, m_aiPopControl.GetNumElements());
	TPCString name;
	data.StartSubSection("DinoPopControl");
	for (int i = 0; i < numSaved; ++i)
	{
		data.GetValue("DinoName", name);
		const int type = GetSpecies().FindDinosaur(name);
		if (type == NO_TYPE)
			return false;
		data.GetValue("Count", m_aiPopControl[type]);
	}
	data.EndSubSection("DinoPopControl");
	if (m_bDinoPopControlEnabled)
	{
		data.StartSubSection("CurrDinoPopList");
		for (int i = 0; i < numSaved; ++i)
		{
			data.GetValue("DinoName", name);
			const int type = GetSpecies().FindDinosaur(name);
			if (type == NO_TYPE)
				return false;
			int count = 0;
			data.GetValue("Count", count);
			Population& population = m_aPopulations[static_cast<std::size_t>(type)];
			population.Clear();
			for (int j = 0; j < count; ++j)
			{
				TManagedPtr<AUnitProxy> proxy;
				AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, proxy);
				population.Push(proxy);
			}
		}
		data.EndSubSection("CurrDinoPopList");
	}
	return true;
}

int AHatcheryComponent::GetPathCodeForName(const TPCString& name)
{
	return name.GetCString().CompareNoCase("auxend", -1) == 0 ? PATH_AUX_END : PATH_SPAWN;
}

bool AHatcheryComponent::IsPathEntryUnlocked(const AUnit& unit, int path)
{
	if (path != PATH_SPAWN)
		return true;
	float scale = 1.0f;
	const float time = GetTime();
	const bool isGrown = m_fGrowTime <= time;
	if (!isGrown)
	{
		float left = (m_fGrowTime - time) / AConstants::GetFloatConstant(AConstantTypes::DinoGrowPeriod);
		TMath::Clip(left, 0.0f, 1.0f);
		scale = 1.0f - left;
	}
	static_cast<const AVisibleUnit&>(unit).GetAnimatableObject()->SetScaleDirect(std::max(scale, MIN_SCALE));
	return isGrown;
}

bool AHatcheryComponent::IsPathExitUnlocked(const AUnit&, int)
{
	return true;
}

void AHatcheryComponent::UnitEnteredPath(AUnit&, int path)
{
	if (path == PATH_SPAWN)
		ShakeTrees(GetOwner()->GetSteer(), 3.0f, 3.0f);
}

void AHatcheryComponent::UnitExitedPath(AUnit& unit, int path)
{
	if (path == PATH_SPAWN)
		ForceOpenDoors(false, static_cast<AUnitDinosaur&>(unit).GetDinoInfo());
	else if (path == PATH_AUX_END)
	{
		// Eaten
		const ADinoInfo* dinosaur = GetCurrentDinoInfo();
		if (dinosaur == nullptr || m_iNumberDemanded == 0)
			return;
		const TVector3 position = ShakeTrees(GetOwner()->GetSteer(), 100.0f, 9.0f);
		ASoundManager::GetInstance()->PlaySound3D(
		    IsCarnivore(dinosaur->GetDinoClass()) ? SOUND_CARNIVORE : SOUND_HERBIVORE, position);
	}
}

AAccessorTable* AHatcheryComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

// The first time it also looks in the other classes.
void AHatcheryComponent::RefreshDinoType()
{
	if (m_iCurrentDinoType != NO_TYPE && !GetCurrentDinoInfo()->CanCreateDino())
		m_iCurrentDinoType = NO_TYPE;
	if (m_iCurrentDinoType == NO_TYPE)
	{
		m_iCurrentDinoType = GetNextDinoType(NO_TYPE);
		if (!m_bHasDinoType && m_iCurrentDinoType == NO_TYPE)
		{
			const ADinoConstants::DinoClass oldClass = m_eCurrentDinoClass;
			for (int i = 0; i < ADinoConstants::DINO_CLASS_COUNT; ++i)
			{
				m_eCurrentDinoClass = static_cast<ADinoConstants::DinoClass>(i);
				ResetDinoSettings();
				if (m_iCurrentDinoType != NO_TYPE)
					return;
			}
			m_eCurrentDinoClass = oldClass;
		}
	}
	m_bHasDinoType = true;
}

const ADinoInfo* AHatcheryComponent::GetCurrentDinoInfo() const
{
	return m_iCurrentDinoType != NO_TYPE ? GetSpecies().GetDinoInfo(m_iCurrentDinoType) : nullptr;
}

int AHatcheryComponent::GetCurrentDinoType() const
{
	return m_iCurrentDinoType;
}

bool AHatcheryComponent::IsValidCurrentDinoType() const
{
	return IsValidDinoType(m_iCurrentDinoType);
}

int AHatcheryComponent::GetMaxDinoTypes() const
{
	return m_iNumDinoTypes;
}

int AHatcheryComponent::GetNumberDemanded() const
{
	return m_iNumberDemanded;
}

bool AHatcheryComponent::GetGrowthAcceleratorActive()
{
	return m_bGrowthAccelerator;
}

bool AHatcheryComponent::IsDinoProductionEnabled() const
{
	return m_bEnableDinoProduction;
}

void AHatcheryComponent::SetDinoProductionEnabled(bool isEnabled)
{
	m_bEnableDinoProduction = isEnabled;
	if (!isEnabled)
		ResetDinoSettings();
}

void AHatcheryComponent::SetIncubationMult(float factor)
{
	m_fIncubationMult = factor;
}

void AHatcheryComponent::SetDinoPopControlEnabled(bool isEnabled)
{
	m_bDinoPopControlEnabled = isEnabled;
	if (isEnabled)
		m_eNotifyMode = NOTIFY_NEVER;
	else
		ResetDinoPopLists();
	ResetDinoSettings();
}

void AHatcheryComponent::SetPopControlledType(int type, int count)
{
	m_aiPopControl[type] = count;
}

void AHatcheryComponent::GetCurrentDinoClass(PPropertyValue& value)
{
	value = static_cast<int>(m_eCurrentDinoClass);
}

void AHatcheryComponent::CanModifyCurrentDinoClass(bool& canDecrease, bool& canIncrease)
{
	const bool isIdle =
	    !m_bDinoPopControlEnabled && m_bEnableDinoProduction && m_iBatchLeft <= 0 && m_iNumberDemanded == 0;
	canDecrease = isIdle && m_eCurrentDinoClass > 0;
	canIncrease = isIdle && m_eCurrentDinoClass < ADinoConstants::DINO_CLASS_COUNT - 1;
}

void AHatcheryComponent::ModifyCurrentDinoClass(const PPropertyValue& value)
{
	const int change = value.GetInteger() >= 0 ? 1 : -1;
	m_eCurrentDinoClass = static_cast<ADinoConstants::DinoClass>(
	    std::clamp(m_eCurrentDinoClass + change, 0, ADinoConstants::DINO_CLASS_COUNT - 1));
	ResetDinoSettings();
}

void AHatcheryComponent::GetCurrentDinoType(PPropertyValue& value)
{
	const ADinoInfo* dinosaur = GetCurrentDinoInfo();
	value = dinosaur != nullptr ? dinosaur->GetScreenName() : TLString();
}

void AHatcheryComponent::CanModifyCurrentDinoType(bool& canDecrease, bool& canIncrease)
{
	const bool isIdle =
	    !m_bDinoPopControlEnabled && m_bEnableDinoProduction && m_iBatchLeft <= 0 && m_iNumberDemanded == 0;
	canDecrease = isIdle && GetPreviousDinoType(m_iCurrentDinoType) != m_iCurrentDinoType;
	canIncrease = isIdle && GetNextDinoType(m_iCurrentDinoType) != m_iCurrentDinoType;
}

void AHatcheryComponent::ModifyCurrentDinoType(const PPropertyValue& value)
{
	const int oldType = m_iCurrentDinoType;
	m_iCurrentDinoType = value.GetInteger() >= 0 ? GetNextDinoType(oldType) : GetPreviousDinoType(oldType);
	if (m_iCurrentDinoType != oldType)
		ResetDinoSettings();
}

void AHatcheryComponent::GetCurrentDinoNumber(PPropertyValue& value)
{
	value = m_iNumberDemanded;
}

void AHatcheryComponent::SetCurrentDinoNumber(const PPropertyValue& value)
{
	if (GetBuilding(*this).IsDamagedStopWorking())
	{
		ChangeNumberDemanded(0, true, true);
		ResetDinoSettings();
		AUnitBuilding::TriggerDamagedStopWorkingPopup();
		return;
	}
	if (m_bDinoPopControlEnabled || !m_bEnableDinoProduction || !IsValidDinoType(m_iCurrentDinoType))
		return;
	const int count =
	    value.IsType(PPropertyValue::TYPE_FLOAT) ? TMath::CeilToInt(value.GetFloat()) : value.GetInteger();
	if (count == m_iNumberDemanded || count < 0 || count > MAX_DEMANDED)
		return;
	const int oldNumber = m_iNumberDemanded;
	ChangeNumberDemanded(count, true, true);
	if (oldNumber == 0 || count == 0)
		ResetDinoTime(true);
}

void AHatcheryComponent::CanModifyCurrentDinoNumber(bool& canDecrease, bool& canIncrease)
{
	const bool isPossible = !m_bDinoPopControlEnabled && m_bEnableDinoProduction && IsValidDinoType(m_iCurrentDinoType);
	canDecrease = isPossible && m_iNumberDemanded != 0;
	canIncrease = isPossible && m_iNumberDemanded != MAX_DEMANDED;
}

void AHatcheryComponent::ModifyCurrentDinoNumber(const PPropertyValue& value)
{
	if (GetBuilding(*this).IsDamagedStopWorking())
	{
		ChangeNumberDemanded(0, true, true);
		ResetDinoSettings();
		AUnitBuilding::TriggerDamagedStopWorkingPopup();
		return;
	}
	const int oldNumber = m_iNumberDemanded;
	if (value.GetInteger() >= 0)
	{
		if (oldNumber >= 0 && oldNumber < MAX_DEMANDED)
			ChangeNumberDemanded(oldNumber + 1, true, true);
		if (oldNumber == 0)
			ResetDinoTime(true);
		return;
	}
	if (oldNumber > 0)
		ChangeNumberDemanded(oldNumber - 1, true, true);
	else if (oldNumber == FOR_EVER)
		ChangeNumberDemanded(MAX_DEMANDED, true, true);
	if (oldNumber == 1)
		ResetDinoTime(true);
}

void AHatcheryComponent::GetNotifyMode(PPropertyValue& value)
{
	value = static_cast<int>(m_eNotifyMode);
}

void AHatcheryComponent::CanModifyNotifyMode(bool& canDecrease, bool& canIncrease)
{
	const bool isPossible = m_bDinoPopControlEnabled && m_bEnableDinoProduction;
	canDecrease = isPossible && m_eNotifyMode != NOTIFY_NEVER;
	canIncrease = isPossible && m_eNotifyMode != NOTIFY_HATCHED;
}

void AHatcheryComponent::ModifyNotifyMode(const PPropertyValue& value)
{
	m_eNotifyMode = value.GetInteger() >= 0 ? NOTIFY_HATCHED : NOTIFY_NEVER;
}

void AHatcheryComponent::GetProgress(PPropertyValue& value)
{
	value = GetProgress();
}

void AHatcheryComponent::GetActivateToggle(PPropertyValue& value)
{
	value.SetBoolean(m_bDinoPopControlEnabled || (m_bEnableDinoProduction && m_iNumberDemanded > 0));
}

void AHatcheryComponent::SetActivateToggle(const PPropertyValue& value)
{
	if (!m_bEnableDinoProduction || m_bDinoPopControlEnabled)
		return;
	ChangeNumberDemanded(value.GetBoolean() ? 1 : 0, true, true);
	ResetDinoTime(true);
}

void AHatcheryComponent::CanModifyActivateToggle(bool& canDecrease, bool& canIncrease)
{
	canIncrease = m_bEnableDinoProduction;
	canDecrease = m_bEnableDinoProduction;
}

// What is left of the time changes too.
void AHatcheryComponent::SetGrowthAccelerator(const PPropertyValue& value)
{
	const bool isActive = value.GetBoolean();
	const ADinoInfo* dinosaur = GetCurrentDinoInfo();
	if (m_bGrowthAccelerator != isActive && dinosaur != nullptr)
	{
		const float oldPeriod = dinosaur->GetIncubationPeriod(m_bGrowthAccelerator) * m_fIncubationMult;
		const float newPeriod = dinosaur->GetIncubationPeriod(isActive) * m_fIncubationMult;
		const float time = GetTime();
		const float left = m_fNextReleaseTime - time;
		float newLeft = 0.0f;
		if (oldPeriod >= TMath::FLOATEPSILON)
			newLeft = static_cast<float>(static_cast<double>(newPeriod) / static_cast<double>(oldPeriod) *
			                             static_cast<double>(left));
		m_fNextReleaseTime = time + newLeft;
	}
	m_bGrowthAccelerator = isActive;
}

void AHatcheryComponent::SetLethalGene(const PPropertyValue&)
{
}

void AHatcheryComponent::SetVaccinationUpgrade(const PPropertyValue& value)
{
	m_bVaccinates = value.GetBoolean();
}

void AHatcheryComponent::Imp_UpdateControl(float)
{
	if (m_bDinoPopControlEnabled)
		UpdateDinoPopList();
	if (!m_bEnableDinoProduction || AParkManager::GetParkManager()->IsTimeCritical())
		return;
	const float time = GetTime();
	if (m_iBatchLeft > 0 && time >= m_fBatchTime)
		ReleaseDinosaur();
	if (time >= m_fNextReleaseTime)
	{
		if (m_iNumberDemanded != 0)
			ReleaseDinosaurBatch();
		return;
	}
	if (m_iNumberDemanded == 0)
	{
		if (m_bDinoPopControlEnabled && m_iBatchLeft == 0)
			InitNextPopControlDino();
		return;
	}
	if (GetBuilding(*this).IsDamagedStopWorking())
		ResetDinoSettings();
	else if (time >= m_fLastAuxPlayTime + m_fAuxPlayTimePeriod && m_fNextReleaseTime > time + m_fAuxPlayTimePeriod &&
	         m_iBatchLeft == 0)
		PlayFeedingAnimation();
}

bool AHatcheryComponent::TimsIsValidDinoType(int type) const
{
	return type >= 0 && type < GetSpecies().GetNumDinoTypes() && GetSpecies().GetDinoInfo(type)->CanCreateDino();
}

bool AHatcheryComponent::IsValidDinoType(int type) const
{
	return TimsIsValidDinoType(type) &&
	       (m_bDinoPopControlEnabled || GetSpecies().GetDinoInfo(type)->GetDinoClass() == m_eCurrentDinoClass);
}

int AHatcheryComponent::GetNextDinoType(int type) const
{
	for (int i = type + 1; i < GetSpecies().GetNumDinoTypes(); ++i)
		if (IsValidDinoType(i))
			return i;
	return type;
}

int AHatcheryComponent::GetPreviousDinoType(int type) const
{
	for (int i = type - 1; i >= 0; --i)
		if (IsValidDinoType(i))
			return i;
	return type;
}

void AHatcheryComponent::ReleaseDinosaurBatch()
{
	if (m_iNumberDemanded != FOR_EVER)
		--m_iNumberDemanded;
	m_fLastAuxPlayTime = GetTime();
	ResetDinoTime(false);
	m_iBatchLeft = m_bDinoPopControlEnabled ? NumPopControlDinosRequired(m_iCurrentDinoType) : 1;
	if (m_iBatchLeft != 0)
		ReleaseDinosaur();
}

void AHatcheryComponent::ReleaseDinosaur()
{
	AUnitBuilding* building = &GetBuilding(*this);
	if (GetSpecies().AtMaximumDinoCapacity())
	{
		building->SendBuildingEvent(EVENT_PARK_FULL);
		ResetDinoSettings();
		return;
	}
	const float time = GetTime();
	if (time < m_fGrowTime)
		return; // the last one is still inside
	if (--m_iBatchLeft > 0)
		m_fBatchTime = time + AConstants::GetFloatConstant(AConstantTypes::DinoBatchReleasePeriod);
	m_fGrowTime = time + AConstants::GetFloatConstant(AConstantTypes::DinoGrowPeriod);
	m_fLastAuxPlayTime = time;
	const ADinoInfo* info = GetCurrentDinoInfo();
	ForceOpenDoors(true, info);
	auto* dinosaur = static_cast<AUnitDinosaur*>(GetSpecies().SpawnNewDinosaur(m_iCurrentDinoType));
	building->UnitEnterBuildingNetwork(*dinosaur, AInteriorNetworkNames::NETWORK_SPECIAL, 0);
	if (m_bVaccinates)
	{
		const ADiseaseManager* diseases = AUnitManager::GetUnitManager()->GetDiseaseManager();
		for (unsigned int i = 0; i < DISEASE_COUNT; ++i)
			if (diseases->IsVaccineFound(static_cast<DISEASE_TYPES>(i)))
				dinosaur->Vaccinate(i);
	}
	if (m_bDinoPopControlEnabled)
		m_aPopulations[static_cast<std::size_t>(m_iCurrentDinoType)].Push(jpog::GetUnitProxy(*dinosaur));
	if (m_eNotifyMode == NOTIFY_HATCHED && m_iBatchLeft == 0)
		AParkManager::GetParkEventSystem()->AddUnitEvent(
		    IsCarnivore(m_eCurrentDinoClass) ? EVENT_CARNIVORE_HATCHED : EVENT_HERBIVORE_HATCHED,
		    jpog::GetUnitProxy(*dinosaur), PPropertyValue(info->GetScreenName()),
		    PPropertyValue(building->GetUnitCountIdentifier()));
}

float AHatcheryComponent::GetProgress()
{
	if (m_iCurrentDinoType < 0 || m_iNumberDemanded == 0)
		return 0.0f;
	const float period = GetCurrentDinoInfo()->GetIncubationPeriod(m_bGrowthAccelerator) * m_fIncubationMult;
	const float left = m_fNextReleaseTime - GetTime();
	if (left < 0.0f)
		return 1.0f;
	if (period < TMath::FLOATEPSILON)
		return 0.0f;
	return std::max(static_cast<float>(1.0 - static_cast<double>(left) / static_cast<double>(period)), 0.0f);
}

void AHatcheryComponent::ResetDinoSettings()
{
	if (!IsValidDinoType(m_iCurrentDinoType))
		m_iCurrentDinoType = GetNextDinoType(NO_TYPE);
	RefundDinoCost(m_iDinoCostPaid);
	m_iDinoCostPaid = 0;
	m_fNextReleaseTime = TMath::MAXFLOAT;
	m_iNumberDemanded = 0;
	m_fCostHitTime = 0.0f;
	m_iDinoCostTotal = 0;
	m_iBatchLeft = 0;
	ResetDinoTime(false);
}

// Quirk `hatchery-refund`: what was paid for those that have hatched counts until none are left, so stopping earlier
// refunds it too.
void AHatcheryComponent::ResetDinoTime(bool isAnnounced)
{
	if (!IsValidDinoType(m_iCurrentDinoType) || m_iNumberDemanded == 0)
	{
		m_fNextReleaseTime = TMath::MAXFLOAT;
		m_iDinoCostPaid = 0;
		m_iDinoCostTotal = 0;
		m_fCostHitTime = 0.0f;
		return;
	}
	const ADinoInfo* dinosaur = GetCurrentDinoInfo();
	const float period = dinosaur->GetIncubationPeriod(m_bGrowthAccelerator) * m_fIncubationMult;
	m_fNextReleaseTime = period + GetTime();
	m_iDinoCostTotal = dinosaur->GetProductionCost(false);
	if (isAnnounced)
		ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(1),
		                                        static_cast<ASoundManager::VOICETYPE>(6));
	PlayFeedingAnimation();
}

void AHatcheryComponent::PlayFeedingAnimation()
{
	const float time = GetTime();
	if (m_bDinoPopControlEnabled || time < m_fLastAuxPlayTime + m_fAuxPlayTimePeriod)
		return;
	m_fLastAuxPlayTime = time;
	const int item = IsCarnivore(m_eCurrentDinoClass) ? m_iCarnAuxPlayItem : m_iHerbAuxPlayItem;
	if (item == NO_ITEM)
		return;
	if (AUnitComponent* component = GetBuilding(*this).GetComponent(AAuxAestheticComponent::m_sClass))
		static_cast<AAuxAestheticComponent*>(component)->PlayItem(item);
}

void AHatcheryComponent::ForceOpenDoors(bool isOpen, const ADinoInfo* dinosaur)
{
	const auto move = [&](int animation)
	{
		if (animation == NO_ANIMATION)
			return;
		auto& door = static_cast<ADoorAnimation&>(GetBuilding(*this).GetBuildingAnimation(animation));
		if (isOpen)
			door.RequestDoorOpen();
		else
			door.StopRequestingDoorOpen();
	};
	if (IsLarge(dinosaur->GetDinoClass()))
		move(m_iTopGrateAnim);
	move(m_iMainDoorAnim);
}

void AHatcheryComponent::InitNextPopControlDino()
{
	for (int i = 0; i < m_iNumDinoTypes; ++i)
	{
		if (!IsValidDinoType(i) || NumPopControlDinosRequired(i) <= 0)
			continue;
		m_iCurrentDinoType = i;
		m_eCurrentDinoClass = GetSpecies().GetDinoInfo(i)->GetDinoClass();
		m_iNumberDemanded = 1;
		ResetDinoTime(false);
		return;
	}
}

void AHatcheryComponent::ResetDinoPopLists()
{
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		m_aPopulations[static_cast<std::size_t>(i)].Resize(0);
}

int AHatcheryComponent::NumPopControlDinosRequired(int type)
{
	return std::max(m_aiPopControl[type] - m_aPopulations[static_cast<std::size_t>(type)].GetNumElements(), 0);
}

// Forgets the dead. Quirk `hatchery-dead`: the last one takes the place of a dead one, but is itself only looked at the
// next time.
void AHatcheryComponent::UpdateDinoPopList()
{
	for (int type = 0; type < m_iNumDinoTypes; ++type)
	{
		Population& population = m_aPopulations[static_cast<std::size_t>(type)];
		for (int i = 0; i < population.GetNumElements(); ++i)
		{
			AUnit* dinosaur = AUnit::GetUnitFromProxy(population[i]);
			if (dinosaur != nullptr && !dinosaur->IsUnitDead())
				continue;
			TManagedPtr<AUnitProxy>& last = population[population.GetNumElements() - 1];
			if (&population[i] != &last)
				population[i] = last;
			last = nullptr;
			population.Pop();
		}
	}
}

// If there isn't enough money, as many as it is enough for.
void AHatcheryComponent::ChangeNumberDemanded(int count, bool isPaid, bool showsWarning)
{
	if (count == m_iNumberDemanded)
		return;
	const ADinoInfo* dinosaur = GetCurrentDinoInfo();
	if (isPaid && dinosaur != nullptr) // the original doesn't look whether there is a species
	{
		const int price = dinosaur->GetProductionCost(false);
		int cost = (count - m_iNumberDemanded) * price;
		if (cost <= 0)
		{
			RefundDinoCost(-cost);
			m_iDinoCostPaid = std::max(m_iDinoCostPaid + cost, 0);
		}
		else
		{
			APlayerInfo* player = AParkManager::GetPlayerInfo();
			const int money = player->GetPlayerMoney();
			if (cost > money)
			{
				if (showsWarning)
				{
					ASoundManager::GetInstance()->PlaySound(SOUND_TOO_EXPENSIVE);
					jpog::GetRootStateController().GetCurrentGameState().TransferControl(new AMessagePopupState(
					    TSystem::GetLocale()->Get(TEXT_SORRY), ALocale::FormatTags(TEXT_TOO_EXPENSIVE), true,
					    AGUICommands::COMMAND_OK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
					    AGUICommands::COMMAND_NONE, false, 60.0f));
				}
				if (price > money)
					return;
				const int affordable = money / price;
				count = m_iNumberDemanded + affordable;
				cost = affordable * price;
			}
			player->HaveCost(cost, APlayerInfo::MONEY_DINOSAURS);
			m_iDinoCostPaid += cost;
		}
	}
	m_iNumberDemanded = count;
}

void AHatcheryComponent::RefundDinoCost(int amount)
{
	AParkManager::GetPlayerInfo()->HaveCost(-amount, APlayerInfo::MONEY_DINOSAURS);
}

void AHatcheryComponent::DinoCostHit()
{
}

void AHatcheryComponent::CancelDinoProductionRebate()
{
}
