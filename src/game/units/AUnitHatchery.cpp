#include "game/units/AUnitHatchery.h"

#include "game/AAnimatableObject.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AHatcheryComponent.h"
#include "game/ALocator.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnitManager.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(AUnitHatchery, AUnitBuilding, 0x20000)
JPOG_DEFINE_CLASS(AUnitHatcheryPowerBox, AUnitBuilding)

const TCString AUnitHatchery::ms_coPowerBoxLocatorName("bld_loc4");
const TCString AUnitHatchery::ms_coPowerBoxUnitName("hatchpwr");

AUnitHatchery::AUnitHatchery() = default;
AUnitHatchery::~AUnitHatchery() = default;

bool AUnitHatchery::IsSerialiseable()
{
	return true;
}

bool AUnitHatchery::Serialise(ASaveData& data)
{
	AUnitBuilding::Serialise(data);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pPowerBox);
	return true;
}

bool AUnitHatchery::Deserialise(ASaveData& data)
{
	constexpr int VERSION_WITH_POWER_BOX = 2;
	AUnitBuilding::Deserialise(data);
	if (data.GetClassVersionMajor(m_sClass) >= VERSION_WITH_POWER_BOX)
		AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pPowerBox);
	else
		CreatePowerBoxUnit();
	return true;
}

bool AUnitHatchery::OnCreate()
{
	AUnitBuilding::OnCreate();
	return true;
}

void AUnitHatchery::OnPostCreate()
{
	AVisibleUnit::OnPostCreate();
	CreatePowerBoxUnit();
}

void AUnitHatchery::OnDestroy()
{
	AUnitBuilding::OnDestroy();
}

void AUnitHatchery::CreatePowerBoxUnit()
{
	TVector3 position;
	GetAnimatableObject()->GetLocatorSet()->GetLocator(ms_coPowerBoxLocatorName)->GetTranslate(position);
	AUnit* box = AUnitManager::GetUnitManager()->CreateUnit(ms_coPowerBoxUnitName, position, m_pSteer->GetFacingDir());
	m_pPowerBox = jpog::GetUnitProxy(*box);
	LinkBuildings(*this, static_cast<AUnitBuilding&>(*box));
}

void AUnitHatchery::InitUIFlags(bool)
{
}

AUnitHatcheryPowerBox::AUnitHatcheryPowerBox() = default;
AUnitHatcheryPowerBox::~AUnitHatcheryPowerBox() = default;

bool AUnitHatcheryPowerBox::IsSerialiseable()
{
	return true;
}

void AUnitHatcheryPowerBox::HurtUnit(float amount, UnitHurtType type, AUnit* attacker)
{
	constexpr auto HURT_BY_BULLET = static_cast<UnitHurtType>(3);
	constexpr int SOUND_HIT = 0x2C4; // our name
	constexpr float PITCH = 5.0f;
	if (type != HURT_BY_BULLET)
		return;
	AUnitBuilding::HurtUnit(amount, type, attacker);
	ASoundManager* sounds = ASoundManager::GetInstance();
	sounds->SetPitch(sounds->PlaySound3D(SOUND_HIT, m_pSteer->GetPosition(), 0, 1.0f), PITCH);
	if (static_cast<float>(GetCommonBuildingComponent()->GetHealth()) >= Toshi::TMath::FLOATEPSILON)
		return;
	AUnitBuilding* hatchery = GetMasterBuilding();
	static_cast<AHatcheryComponent*>(hatchery->GetComponentExactly(AHatcheryComponent::m_sClass))
	    ->SetDinoProductionEnabled(false);
}
