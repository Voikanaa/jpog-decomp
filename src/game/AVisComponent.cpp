#include "game/AVisComponent.h"

#include "game/ABuildingCamState.h"
#include "game/ACommonBuildingComponent.h"
#include "game/ADefaultState.h"
#include "game/AHQualities.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AVisData.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;

namespace
{

constexpr int DEFAULT_NAME = 3; // of the four names

} // namespace

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AVisComponent, AUnitComponent, 0x10000)

AAccessorTable AVisComponent::sm_oAccessorTable;

TObject* AVisComponent::CreateObject()
{
	return nullptr;
}

TObject* AVisComponent::CreateObjectInPlace(void*)
{
	return nullptr;
}

void AVisComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	const auto add = [](const char* name, void (AVisComponent::*get)(PPropertyValue&),
	                    void (AVisComponent::*canModify)(bool&, bool&) = nullptr,
	                    void(AVisComponent::* modify)(const PPropertyValue&) = nullptr)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	add("PerUseCost", &AVisComponent::GetPerUseCost);
	add("PerUseFee", &AVisComponent::GetPerUseFee, &AVisComponent::CanModifyPerUseFee, &AVisComponent::ModifyPerUseFee);
	add("VisCapacity", &AVisComponent::GetVisitorCapacity);
	add("VisPopulation", &AVisComponent::GetVisitorPopulation);
	add("AttractionName", &AVisComponent::GetAttractionName, &AVisComponent::CanModifyAttractionName,
	    &AVisComponent::ModifyAttractionName);
	add("View", nullptr, nullptr, &AVisComponent::EnterCamera);
}

void AVisComponent::DeinitialiseStatic()
{
}

AVisComponent::AVisComponent()
    : AUnitComponent(true), m_iVisitorCapacity(0), m_iPopulation(0), m_iVisitorCost(0), m_iVisitorFee(0),
      m_iAttractionName(-1)
{
}

AVisComponent::~AVisComponent() = default;

const TClass* AVisComponent::GetStaticDataClass()
{
	return &AVisData::m_sClass;
}

void AVisComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AUnitComponent::Initialise(owner, properties);
	int isNamed = 0;
	if (AUnitFactoryUnitType::GetUnitAttribute(isNamed, "NamedAttraction", properties) && isNamed > 0)
	{
		GetVisData()->InitialiseNames(owner);
		m_iAttractionName = DEFAULT_NAME;
	}
	m_iVisitorCapacity = GetVisData()->GetInitialVisitorCapacity();
	m_iVisitorFee = GetVisData()->GetInitialVisitorFee();
}

bool AVisComponent::Serialise(ASaveData& data)
{
	data.PutValue("VisitorCapacity", m_iVisitorCapacity);
	data.PutValue("VisitorCost", m_iVisitorCost);
	data.PutValue("VisitorFee", m_iVisitorFee);
	data.PutValue("AttractionName", m_iAttractionName);
	return true;
}

bool AVisComponent::Deserialise(ASaveData& data)
{
	data.GetValue("VisitorCapacity", m_iVisitorCapacity);
	data.GetValue("VisitorCost", m_iVisitorCost);
	data.GetValue("VisitorFee", m_iVisitorFee);
	data.GetValue("AttractionName", m_iAttractionName);
	m_iPopulation = 0;
	if (const AHQualities* qualities = GetDinoHabitatQualities())
		const_cast<AHQualities*>(qualities)->SetSpecialisedQuality(m_iAttractionName);
	return true;
}

int AVisComponent::GetPopulation() const
{
	return m_iPopulation;
}

int AVisComponent::GetCapacity() const
{
	return m_iVisitorCapacity;
}

AAccessorTable* AVisComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AVisComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

bool AVisComponent::DoesSatisfyPrimaryDrive() const
{
	return true;
}

float AVisComponent::GetVisitorNeedManual() const
{
	return 0.0f;
}

int AVisComponent::GetBaseExpectedFee() const
{
	return GetVisData()->GetExpectedVisitorFee();
}

float AVisComponent::GetServiceQuality() const
{
	return GetVisData()->GetBaseQuality();
}

const AHQualities* AVisComponent::GetDinoHabitatQualities() const
{
	return nullptr;
}

bool AVisComponent::DoAcceptVisitor(AVisitorInterface&)
{
	return true;
}

int AVisComponent::GetNumAttractionTypes() const
{
	return 1;
}

AVisitorInterface::VisitorAttractionTypes AVisComponent::GetVisitorAttractionType(int)
{
	return static_cast<AVisitorInterface::VisitorAttractionTypes>(GetPrimaryVisitorDrive());
}

AEnclosureAnalyser* AVisComponent::GetEnclosureAnalyser()
{
	return nullptr;
}

ACommonBuildingComponent* AVisComponent::GetCommonBuildingComponent()
{
	return GetOwnerBuilding()->GetCommonBuildingComponent();
}

const AVisData* AVisComponent::GetVisData() const
{
	return static_cast<const AVisData*>(GetUnitStaticData());
}

AVisData* AVisComponent::GetVisData()
{
	return static_cast<AVisData*>(GetUnitStaticData());
}

int AVisComponent::GetVisitorFee() const
{
	return m_iVisitorFee;
}

int AVisComponent::GetAttractionNameIndex()
{
	return m_iAttractionName;
}

void AVisComponent::GetVisitorPopulation(PPropertyValue& value)
{
	value = m_iPopulation;
}

void AVisComponent::GetVisitorCapacity(PPropertyValue& value)
{
	value = m_iVisitorCapacity;
}

void AVisComponent::GetPerUseFee(PPropertyValue& value)
{
	value = m_iVisitorFee;
}

void AVisComponent::CanModifyPerUseFee(bool& canDecrease, bool& canIncrease)
{
	canDecrease = m_iVisitorFee > GetVisData()->GetMinVisitorFee();
	canIncrease = m_iVisitorFee < GetVisData()->GetMaxVisitorFee();
}

void AVisComponent::ModifyPerUseFee(const PPropertyValue& value)
{
	if (value.GetInteger() < 0)
		m_iVisitorFee = std::max(m_iVisitorFee - GetVisData()->GetVisitorFeeStep(), GetVisData()->GetMinVisitorFee());
	else
		m_iVisitorFee = std::min(m_iVisitorFee + GetVisData()->GetVisitorFeeStep(), GetVisData()->GetMaxVisitorFee());
}

void AVisComponent::GetPerUseCost(PPropertyValue& value)
{
	value = m_iVisitorCost;
}

void AVisComponent::GetAttractionName(PPropertyValue& value)
{
	value = GetVisData()->GetAttractionName(m_iAttractionName);
}

void AVisComponent::CanModifyAttractionName(bool& canDecrease, bool& canIncrease)
{
	// The default name comes first.
	canDecrease = m_iAttractionName != DEFAULT_NAME;
	canIncrease = m_iAttractionName != DEFAULT_NAME - 1;
}

void AVisComponent::ModifyAttractionName(const PPropertyValue& value)
{
	if (value.GetInteger() < 0)
		m_iAttractionName = m_iAttractionName == 0 ? DEFAULT_NAME : m_iAttractionName - 1;
	else
		m_iAttractionName = m_iAttractionName == DEFAULT_NAME ? 0 : m_iAttractionName + 1;
	if (const AHQualities* qualities = GetDinoHabitatQualities())
		const_cast<AHQualities*>(qualities)->SetSpecialisedQuality(m_iAttractionName);
}

void AVisComponent::EnterCamera(const PPropertyValue&)
{
	ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(7),
	                                        static_cast<ASoundManager::VOICETYPE>(6));
	ARootStateController& states = jpog::GetRootStateController();
	auto* state = new ABuildingCamState(GetOwner());
	states.ReturnToState(ADefaultState::m_sClass);
	states.GetCurrentGameState().TransferControl(state);
}

void AVisComponent::Imp_UpdateControl(float time)
{
	const float rate = GetVisData()->GetDegTimeRate();
	if (rate > TMath::FLOATEPSILON)
		GetCommonBuildingComponent()->AddDirtiness(time * rate);
}

AUnitBuilding* AVisComponent::GetOwnerBuilding() const
{
	return static_cast<AUnitBuilding*>(const_cast<AUnit*>(GetOwner()));
}

void AVisComponent::ChargeFee(AVisitorInterface& visitor)
{
	GetCommonBuildingComponent()->ObtainProfitFromVisitor(static_cast<int>(visitor.GetExpectedPayment()),
	                                                      m_iVisitorCost, visitor);
}

void AVisComponent::AddVisitorDirtiness()
{
	GetCommonBuildingComponent()->AddDirtiness(GetVisData()->GetDegVisitorRate());
}

float AVisComponent::CalculateTemptationValue() const
{
	constexpr float FEE_WEIGHT = 0.5f;

	const float quality = GetServiceQuality();
	float ratio = static_cast<float>(m_iVisitorFee) / (static_cast<float>(GetBaseExpectedFee()) * quality);
	TMath::Clip(ratio, 0.0f, 2.0f);
	return (1.0f - ratio / 2.0f) * FEE_WEIGHT + (1.0f - FEE_WEIGHT);
}
