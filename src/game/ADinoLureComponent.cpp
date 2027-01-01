#include "game/ADinoLureComponent.h"

#include "game/ABuildingParticles.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(ADinoLureComponent, AUnitComponent, 0x10000)
JPOG_DEFINE_CREATE_FUNCTIONS(ADinoLureComponent)

AAccessorTable ADinoLureComponent::sm_oAccessorTable;

namespace
{

constexpr float CHECK_TIME = 7.0f;
constexpr float RADIUS = 100.0f;
constexpr unsigned int MAX_UNITS = 500;
constexpr float NEAR_DISTANCE_SQUARED = 2500.0f;
constexpr float NO_DISTANCE_SQUARED = 250000.0f;
constexpr float DAYS_ON = 10.0f;
constexpr int GAS_SOUND = 0x2CA;
constexpr float GAS_PITCH = 0.5f;

int GetCost()
{
	return AConstants::GetIntConstant(AConstantTypes::AutoLureEmitCost);
}

} // namespace

void ADinoLureComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	using Get = void (ADinoLureComponent::*)(PPropertyValue&);
	using CanModify = void (ADinoLureComponent::*)(bool&, bool&);
	using Modify = void (ADinoLureComponent::*)(const PPropertyValue&);
	const auto add = [](const char* name, Get get, CanModify canModify, Modify modify)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	add("EmitGasSpinner", &ADinoLureComponent::GetEmitState, &ADinoLureComponent::CanChangeEmitState,
	    &ADinoLureComponent::ModifyEmitState);
	add("GasTypeSpinner", &ADinoLureComponent::GetGasState, &ADinoLureComponent::CanChangeGasState,
	    &ADinoLureComponent::ModifyGasState);
	add("DispenseNow", nullptr, &ADinoLureComponent::CanChangeDispenseState, &ADinoLureComponent::ModifyDispenseState);
	add("MonthlyCost", &ADinoLureComponent::GetMonthlyCost, nullptr, nullptr);
}

void ADinoLureComponent::DeinitialiseStatic()
{
}

ADinoLureComponent::ADinoLureComponent() = default;

ADinoLureComponent::~ADinoLureComponent() = default;

void ADinoLureComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AUnitComponent::Initialise(owner, properties);
	GetOwner()->SetLureType(AUnit::LURE_NONE);
}

void ADinoLureComponent::OnPostCreate()
{
	const AParkTime& time = *AParkManager::GetParkTime();
	m_uiLastMonthEmitted = time.GetCalanderMonth();
	m_uiLastEmittedYear = time.GetCalanderYear();
	FindParticleSystem();
}

bool ADinoLureComponent::Serialise(ASaveData& data)
{
	data.PutValue("m_iEmitState", m_iEmitState);
	data.PutValue("m_eLureType", static_cast<int>(m_eLureType));
	data.PutValue("m_uiLastMonthEmitted", m_uiLastMonthEmitted);
	data.PutValue("m_uiLastEmittedYear", m_uiLastEmittedYear);
	data.PutValue("m_bLureIsOn", m_bLureIsOn);
	data.PutValue("m_fDayLastEmitted", m_fDayLastEmitted);
	return true;
}

bool ADinoLureComponent::Deserialise(ASaveData& data)
{
	data.GetValue("m_iEmitState", m_iEmitState);
	int type = 0;
	data.GetValue("m_eLureType", type);
	m_eLureType = static_cast<GasType>(type);
	data.GetValue("m_uiLastMonthEmitted", m_uiLastMonthEmitted);
	data.GetValue("m_uiLastEmittedYear", m_uiLastEmittedYear);
	// Old saved games don't have these.
	m_bLureIsOn = false;
	if (!data.IsASCII() || data.IsLabelValid("m_bLureIsOn"))
		data.GetValue("m_bLureIsOn", m_bLureIsOn);
	m_fDayLastEmitted = AParkManager::GetParkTime()->GetTotalGameDays();
	if (!data.IsASCII() || data.IsLabelValid("m_fDayLastEmitted"))
		data.GetValue("m_fDayLastEmitted", m_fDayLastEmitted);
	return true;
}

// Quirk `lure-gas-saved`: gas that was on when the game was saved can't be seen.
void ADinoLureComponent::PostDeserialiseLink()
{
}

AAccessorTable* ADinoLureComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* ADinoLureComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

void ADinoLureComponent::GetEmitState(PPropertyValue& value)
{
	value = m_iEmitState;
}

void ADinoLureComponent::CanChangeEmitState(bool& canDecrease, bool& canIncrease)
{
	canIncrease = true;
	canDecrease = true;
}

void ADinoLureComponent::ModifyEmitState(const PPropertyValue& value)
{
	const int change = value.GetInteger() > 0 ? 1 : EMIT_STATE_COUNT - 1;
	m_iEmitState = (m_iEmitState + change) % EMIT_STATE_COUNT;
}

void ADinoLureComponent::GetGasState(PPropertyValue& value)
{
	value = static_cast<int>(m_eLureType);
}

void ADinoLureComponent::CanChangeGasState(bool& canDecrease, bool& canIncrease)
{
	canDecrease = m_eLureType == GAS_HERBIVORES;
	canIncrease = m_eLureType == GAS_CARNIVORES;
}

void ADinoLureComponent::ModifyGasState(const PPropertyValue& value)
{
	const bool isForHerbivores = value.GetInteger() > 0;
	if (m_eLureType != (isForHerbivores ? GAS_CARNIVORES : GAS_HERBIVORES))
		return;
	m_eLureType = isForHerbivores ? GAS_HERBIVORES : GAS_CARNIVORES;
	if (m_bLureIsOn)
		TurnOffLure();
}

void ADinoLureComponent::CanChangeDispenseState(bool& canDecrease, bool& canIncrease)
{
	canIncrease = !m_bLureIsOn;
	canDecrease = !m_bLureIsOn;
}

void ADinoLureComponent::ModifyDispenseState(const PPropertyValue&)
{
	EmitGas();
}

void ADinoLureComponent::GetMonthlyCost(PPropertyValue& value)
{
	value = GetCost();
}

void ADinoLureComponent::Command_EmitGas()
{
	const unsigned int month = AParkManager::GetParkTime()->GetCalanderMonth();
	unsigned int months = 0;
	if (CheckMonth(m_uiLastMonthEmitted, month, 1, months))
		EmitGas();
}

void ADinoLureComponent::Command_EmitGasNow()
{
	EmitGas();
}

void ADinoLureComponent::Imp_UpdateControl(float time)
{
	if (static_cast<AUnitBuilding*>(GetOwner())->IsDamagedStopWorking())
	{
		if (m_bLureIsOn)
			TurnOffLure();
		return;
	}
	m_fCheckTime += time;
	if (m_fCheckTime < CHECK_TIME)
		return;

	float nearest;
	float farthest;
	const bool isDinosaurNear = DinosaursInRange(nearest, farthest) && nearest < NEAR_DISTANCE_SQUARED;
	const AParkTime& parkTime = *AParkManager::GetParkTime();
	if (m_iEmitState == EMIT_EACH_MONTH || m_iEmitState == EMIT_EACH_SECOND_MONTH)
	{
		const unsigned int minMonths = m_iEmitState;
		unsigned int months = 0;
		if (CheckMonth(m_uiLastMonthEmitted, parkTime.GetCalanderMonth(), minMonths, months))
			EmitGas();
	}
	else if (m_iEmitState == EMIT_AUTOMATIC && !isDinosaurNear)
	{
		m_fWaitTime += m_fCheckTime;
		if (m_fWaitTime > AConstants::GetFloatConstant(AConstantTypes::AutoLureNoDinosInRangeWaitTime))
		{
			if (!m_bLureIsOn)
				EmitGas();
			m_fWaitTime = 0.0f;
		}
	}
	if (m_bLureIsOn && parkTime.GetTotalGameDays() - m_fDayLastEmitted >= DAYS_ON)
		TurnOffLure();
	m_fCheckTime = 0.0f;
}

void ADinoLureComponent::EmitGas()
{
	const int cost = GetCost();
	if (AParkManager::GetPlayerInfo()->GetPlayerMoney() < cost)
		return;
	FindParticleSystem();
	AUnit& owner = *GetOwner();
	const bool forHerbivores = m_eLureType == GAS_HERBIVORES;
	SetParticlesActive(forHerbivores, !forHerbivores);
	owner.SetLureType(forHerbivores ? AUnit::LURE_HERBIVORES : AUnit::LURE_CARNIVORES);

	const AParkTime& time = *AParkManager::GetParkTime();
	m_uiLastMonthEmitted = time.GetCalanderMonth();
	m_uiLastEmittedYear = time.GetCalanderYear();
	m_fDayLastEmitted = time.GetTotalGameDays();
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const int channel = sounds.PlaySound3D(GAS_SOUND, owner.GetSteer().GetPosition());
	if (channel != -1)
		sounds.SetPitch(channel, GAS_PITCH);
	if (!m_bLureIsOn)
		static_cast<AUnitBuilding&>(owner).GetCommonBuildingComponent()->HaveExpense(cost, APlayerInfo::MONEY_UPKEEP);
	m_bLureIsOn = true;
}

// Quirk `lure-month`: in the same year any later month is enough, as the difference is the wrong way round and
// becomes a huge number. In the next year there is one month too few, so January doesn't count after December.
bool ADinoLureComponent::CheckMonth(const unsigned int& lastMonth, const unsigned int& month,
                                    const unsigned int& minMonths, unsigned int& months)
{
	const unsigned int year = AParkManager::GetParkTime()->GetCalanderYear();
	if (year < m_uiLastEmittedYear)
		return false;
	if (year > m_uiLastEmittedYear + 1)
	{
		months = 11;
		return true;
	}
	months = year == m_uiLastEmittedYear ? lastMonth - month : month - lastMonth + 11;
	return months >= minMonths;
}

bool ADinoLureComponent::DinosaursInRange(float& nearest, float& farthest)
{
	nearest = NO_DISTANCE_SQUARED;
	farthest = 0.0f;
	AUnit& owner = *GetOwner();
	const TVector3 position = owner.GetSteer().GetPosition();
	unsigned int count = 0;
	const AProxUnit* units =
	    AUnitManager::GetUnitManager()->VicinityHashCompare(position, RADIUS, count, false, MAX_UNITS, false, nullptr);
	bool isAnyInRange = false;
	for (unsigned int i = 0; i < count; ++i)
	{
		if (!units[i].m_pUnit->IsDinosaur())
			continue;
		auto& dinosaur = static_cast<AUnitDinosaur&>(*units[i].m_pUnit);
		const float distance = TVector3::DistanceSq(position, dinosaur.GetSteer().GetPosition());
		farthest = std::max(farthest, distance);
		nearest = std::min(nearest, distance);
		if (m_eLureType != (dinosaur.IsCarnivore() ? GAS_CARNIVORES : GAS_HERBIVORES))
			continue;
		isAnyInRange = true;
		if (m_bLureIsOn)
			dinosaur.SetIsNearLure(jpog::GetUnitProxy(owner));
	}
	return isAnyInRange;
}

void ADinoLureComponent::TurnOffLure()
{
	FindParticleSystem();
	GetOwner()->SetLureType(AUnit::LURE_NONE);
	SetParticlesActive(false, false);
	m_bLureIsOn = false;
}

void ADinoLureComponent::SetParticlesActive(bool forHerbivores, bool forCarnivores)
{
	if (m_pHerbivoreParticles != nullptr)
		m_pHerbivoreParticles->SetAestheticEffectActive(forHerbivores);
	if (m_pCarnivoreParticles != nullptr)
		m_pCarnivoreParticles->SetAestheticEffectActive(forCarnivores);
}

void ADinoLureComponent::FindParticleSystem()
{
	m_pCarnivoreParticles = nullptr;
	m_pHerbivoreParticles = nullptr;
	auto& list = static_cast<AUnitBuilding*>(GetOwner())->GetBuildingParticles();
	for (ABuildingParticlesNode* node = list.Begin(); node != list.End(); node = node->Next())
	{
		ABuildingParticles& particles = node->m_oParticles;
		if (!particles.HasSettings() || particles.GetType() != ABuildingParticles::TYPE_SPLASH)
			continue;
		const Toshi::TCString name(particles.GetSettingsName());
		if (name.CompareNoCase("LureGas_Herbivore", -1) == 0)
			m_pHerbivoreParticles = &particles;
		else if (name.CompareNoCase("LureGas_Carnivore", -1) == 0)
			m_pCarnivoreParticles = &particles;
	}
}
