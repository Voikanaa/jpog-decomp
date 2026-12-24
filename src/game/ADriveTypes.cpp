#include "game/ADriveTypes.h"

#include "game/APerception.h"
#include "game/ASaveData.h"
#include "game/AUnit.h"
#include "game/ActiveUnitInfo.h"
#include "game/GameKernel.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/time/THPTimer.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

// The variables of a unit (AActiveUnit::GetVar); our names, after those in saved games.
enum Variable : unsigned int
{
	VAR_FOOD_ENERGY,
	VAR_WATER,
	VAR_WASTE,
	VAR_SLEEPINESS,
	VAR_SEDATE,
	VAR_USABLE_ENERGY,
	VAR_SOCIALISE,
	VAR_STRESS,
	VAR_SICKNESS,
	VAR_TERRITORY,
	VAR_HUNT = 12
};

float GetAvailability(const AActiveUnit& unit, APerception::AvailabilityType type)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	APerception* perception = info.GetPerception();
	return perception == nullptr ? 0.0f : perception->GetHighestAvailability(type, info.GetUnit());
}

} // namespace

JPOG_DEFINE_CLASS(ACommandDrive, ADrive)
JPOG_DEFINE_CLASS(ACommunicateDrive, ADrive)
JPOG_DEFINE_CLASS(ADeadDrive, ADrive)
JPOG_DEFINE_CLASS(ADefecateDrive, ADrive)
JPOG_DEFINE_CLASS(ADefendDrive, ADrive)
JPOG_DEFINE_CLASS(ADefTerritoryDrive, ADrive)
JPOG_DEFINE_CLASS(ADirectiveDrive, ADrive)
JPOG_DEFINE_CLASS(AExhaustionDrive, ADrive)
JPOG_DEFINE_CLASS(AFleeDrive, ADrive)
JPOG_DEFINE_CLASS(AFlockDrive, ADrive)
JPOG_DEFINE_CLASS(AHungerDrive, ADrive)
JPOG_DEFINE_CLASS(AHurtDrive, ADrive)
JPOG_DEFINE_CLASS(ALeaveParkDrive, ADrive)
JPOG_DEFINE_CLASS(ALureDrive, ADrive)
JPOG_DEFINE_CLASS(AMateDrive, ADrive)
JPOG_DEFINE_CLASS_WITH_VERSION(AMusterDrive, ADrive, 0x10002)
JPOG_DEFINE_CLASS(APlayDrive, ADrive)
JPOG_DEFINE_CLASS(ASedateDrive, ADrive)
JPOG_DEFINE_CLASS(ASickDrive, ADrive)
JPOG_DEFINE_CLASS(ASleepDrive, ADrive)
JPOG_DEFINE_CLASS(AStressDrive, ADrive)
JPOG_DEFINE_CLASS(ATerritoryDrive, ADrive)
JPOG_DEFINE_CLASS(AThirstDrive, ADrive)

ACommandDrive::ACommandDrive()
{
	m_uiType = 19;
	m_fN = 0.9f;
	m_fA = 0.3f;
}

ACommandDrive::~ACommandDrive() = default;

float ACommandDrive::Need(const AActiveUnit& unit)
{
	return jpog::GetActiveUnitInfo(unit).IsCommandListEmpty() ? 0.0f : 1.0f;
}

float ACommandDrive::Avail(const AActiveUnit&)
{
	return 0.0f;
}

ACommunicateDrive::ACommunicateDrive()
{
	m_uiType = 14;
	m_fN = 0.9f;
	m_fA = 0.1f;
}

ACommunicateDrive::~ACommunicateDrive() = default;

float ACommunicateDrive::Need(const AActiveUnit&)
{
	return 0.0f;
}

float ACommunicateDrive::Avail(const AActiveUnit& unit)
{
	return GetAvailability(unit, APerception::AVAILABILITY_FRIEND);
}

ADeadDrive::ADeadDrive()
{
	m_uiType = 2;
	m_fN = 0.0f;
	m_fA = 1.0f;
}

ADeadDrive::~ADeadDrive() = default;

float ADeadDrive::Need(const AActiveUnit&)
{
	return 2.0f;
}

float ADeadDrive::Avail(const AActiveUnit& unit)
{
	return jpog::GetActiveUnitInfo(unit).IsUnitDead() ? 1.0f : 0.0f;
}

ADefecateDrive::ADefecateDrive()
{
	m_uiType = 7;
	m_fN = 0.8f;
	m_fA = 0.1f;
}

ADefecateDrive::~ADefecateDrive() = default;

float ADefecateDrive::Need(const AActiveUnit& unit)
{
	return jpog::GetActiveUnitInfo(unit).GetVar(VAR_WASTE);
}

float ADefecateDrive::Avail(const AActiveUnit&)
{
	return 1.0f;
}

ADefendDrive::ADefendDrive()
{
	m_uiType = 12;
	m_fN = 0.0f;
	m_fA = 1.0f;
}

ADefendDrive::~ADefendDrive() = default;

float ADefendDrive::Need(const AActiveUnit&)
{
	return 0.0f;
}

float ADefendDrive::Avail(const AActiveUnit&)
{
	return 0.0f;
}

ADefTerritoryDrive::ADefTerritoryDrive() : m_fLastCheck(jpog::GetGameKernel()->GetSystemTimer()->GetCurrent())
{
	m_uiType = 23;
	m_fN = 0.9f;
	m_fA = 0.3f;
}

ADefTerritoryDrive::~ADefTerritoryDrive() = default;

float ADefTerritoryDrive::Need(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	if (!info.IsTerritorialDefense())
		return 0.0f;
	const float now = jpog::GetGameKernel()->GetSystemTimer()->GetCurrent();
	if (!(now - m_fLastCheck > 20.0f))
		return info.IsTerritoryUpdateNeeded() || info.IsDefendTerritory() ? 1.0f : 0.0f;
	m_fLastCheck = now;
	if (info.IsUpdateNeededByTerritory())
	{
		info.SetTerritoryUpdateNeeded(true);
		return 1.0f;
	}
	APerception* perception = info.GetPerception();
	return perception != nullptr && // not checked in the original
	               perception->GetHighestUnitUID_PosOffset(APerception::AVAILABILITY_COMPETITOR, info.GetUnit(),
	                                                       info.GetTerritoryCentre()) != 0
	           ? 1.0f
	           : 0.0f;
}

float ADefTerritoryDrive::Avail(const AActiveUnit&)
{
	return 0.0f;
}

ADirectiveDrive::ADirectiveDrive()
{
	m_uiType = 18;
	m_fN = 0.9f;
	m_fA = 0.3f;
}

ADirectiveDrive::~ADirectiveDrive() = default;

float ADirectiveDrive::Need(const AActiveUnit&)
{
	return 0.0f;
}

float ADirectiveDrive::Avail(const AActiveUnit&)
{
	return 0.0f;
}

AExhaustionDrive::AExhaustionDrive()
{
	m_uiType = 9;
	m_fN = 0.95f;
	m_fA = 0.01f;
}

AExhaustionDrive::~AExhaustionDrive() = default;

float AExhaustionDrive::Need(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	if (info.HasSteerEffectInternal() || info.IsMachineLocked())
		return 0.0f;
	return 1.0f - info.GetVar(VAR_USABLE_ENERGY);
}

float AExhaustionDrive::Avail(const AActiveUnit&)
{
	return 1.0f;
}

AFleeDrive::AFleeDrive()
{
	m_uiType = 11;
	m_fN = 0.0f;
	m_fA = 1.0f;
}

AFleeDrive::~AFleeDrive() = default;

float AFleeDrive::Need(const AActiveUnit&)
{
	return 1.0f;
}

float AFleeDrive::Avail(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	APerception* perception = info.GetPerception();
	if (perception == nullptr)
		return 0.0f;
	AUnit* aggressor = nullptr;
	const float danger = perception->GetDanger(APerception::AVAILABILITY_AGGRESSOR, info.GetUnit(), &aggressor);
	if (aggressor == nullptr || !info.IsDinosaur() || !aggressor->IsVehicle())
		return danger;
	// Strong carnivores that have rivals, and others that aren't stressed, don't flee from vehicles.
	if (info.IsCarnivore())
	{
		if (info.GetTrait(6) > 5.0f &&
		    perception->GetDanger(APerception::AVAILABILITY_COMPETITOR, info.GetUnit(), nullptr) > 0.1f)
			return 0.0f;
	}
	else if (!(info.GetVar(VAR_STRESS) >= 0.7f))
	{
		return 0.0f;
	}
	return danger;
}

AFlockDrive::AFlockDrive()
{
	m_uiType = 1;
	m_fN = 0.9f;
	m_fA = 0.3f;
}

AFlockDrive::~AFlockDrive() = default;

float AFlockDrive::Need(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	jpog::ActiveUnitInfo::Flock flock;
	if (!info.GetFlock(flock) || info.IsEnraged())
		return 0.0f;
	if (info.IsFlockAlpha())
	{
		if (!flock.needsFood)
			return 0.0f;
		m_uiType = 5;
		return 1.0f;
	}
	float radius = flock.radius;
	if (!info.WantFlockImpulse())
		radius *= 4.5f;
	if (!(radius * radius >= (flock.centreMass - info.GetPosition()).MagnitudeSq()))
	{
		m_uiType = 20;
		return 1.0f;
	}
	if (!info.IsGroupHunt() || (flock.alphaDrive != 5 && flock.alphaDrive != 25))
		return 0.0f;
	m_uiType = flock.alphaDrive;
	return 1.0f;
}

float AFlockDrive::Avail(const AActiveUnit&)
{
	return 0.0f;
}

AHungerDrive::AHungerDrive()
{
	m_uiType = 5;
	m_fN = 0.9f;
	m_fA = 0.05f;
}

AHungerDrive::~AHungerDrive() = default;

float AHungerDrive::Need(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	float need = 1.0f - info.GetVar(VAR_FOOD_ENERGY);
	if (info.IsDinosaur() && info.IsCarnivore() && !(info.GetVar(VAR_HUNT) >= info.GetTrait(49)))
		need = 1.0f;
	if (need > 0.75f && GetAvailability(unit, APerception::AVAILABILITY_FOOD) > 0.0f)
		need = 1.01f;
	return need;
}

float AHungerDrive::Avail(const AActiveUnit& unit)
{
	return GetAvailability(unit, APerception::AVAILABILITY_FOOD);
}

AHurtDrive::AHurtDrive()
{
	m_uiType = 22;
	m_fN = 0.9f;
	m_fA = 0.3f;
}

AHurtDrive::~AHurtDrive() = default;

float AHurtDrive::Need(const AActiveUnit& unit)
{
	return jpog::GetActiveUnitInfo(unit).IsHurt() ? 1.0f : 0.0f;
}

float AHurtDrive::Avail(const AActiveUnit&)
{
	return 0.0f;
}

ALeaveParkDrive::ALeaveParkDrive()
{
	m_uiType = 0;
	m_fN = 0.9f;
	m_fA = 0.05f;
}

ALeaveParkDrive::~ALeaveParkDrive() = default;

float ALeaveParkDrive::Need(const AActiveUnit&)
{
	return 0.0f;
}

float ALeaveParkDrive::Avail(const AActiveUnit&)
{
	return 0.0f;
}

ALureDrive::ALureDrive() : m_fAvailability(0.0f)
{
	m_uiType = 21;
	m_fN = 0.0f;
	m_fA = 0.2f;
}

ALureDrive::~ALureDrive() = default;

float ALureDrive::Need(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	if (info.GetPerception() == nullptr)
		return 0.0f;
	m_fAvailability = GetAvailability(unit, APerception::AVAILABILITY_LURE);
	return m_fAvailability;
}

float ALureDrive::Avail(const AActiveUnit&)
{
	return m_fAvailability;
}

AMateDrive::AMateDrive()
{
	m_uiType = 15;
	m_fN = 0.9f;
	m_fA = 0.3f;
}

AMateDrive::~AMateDrive() = default;

float AMateDrive::Need(const AActiveUnit&)
{
	return 0.0f;
}

float AMateDrive::Avail(const AActiveUnit& unit)
{
	return GetAvailability(unit, APerception::AVAILABILITY_MATE);
}

AMusterDrive::AMusterDrive()
{
	m_uiType = 24;
	m_fN = 0.0f;
	m_fA = 1.0f;
}

AMusterDrive::~AMusterDrive() = default;

float AMusterDrive::Need(const AActiveUnit&)
{
	return 1.0f;
}

float AMusterDrive::Avail(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	return info.GetPerception() != nullptr && info.HasMusterTarget() ? 1.0f : 0.0f;
}

bool AMusterDrive::Deserialise(ASaveData& data)
{
	if (data.GetClassVersionMinor(GetClass()) >= 2)
		return ADrive::Deserialise(data);
	// Older saves don't have this drive.
	m_uiType = 24;
	m_oValue = {6, 0.0f};
	m_fLastValue = 0.0f;
	return true;
}

APlayDrive::APlayDrive()
{
	m_uiType = 13;
	m_fN = 0.0f;
	m_fA = 1.0f;
}

APlayDrive::~APlayDrive() = default;

float APlayDrive::Need(const AActiveUnit&)
{
	return 1.0f;
}

float APlayDrive::Avail(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	if (GetAvailability(unit, APerception::AVAILABILITY_PLAY) > 0.1f && !info.IsUnitDead())
		return info.GetVar(VAR_SOCIALISE);
	return 0.0f;
}

ASedateDrive::ASedateDrive()
{
	m_uiType = 4;
	m_fN = 1.0f;
	m_fA = 0.1f;
}

ASedateDrive::~ASedateDrive() = default;

float ASedateDrive::Need(const AActiveUnit& unit)
{
	return jpog::GetActiveUnitInfo(unit).GetVar(VAR_SEDATE) > 0.0f ? 1.0f : 0.0f;
}

float ASedateDrive::Avail(const AActiveUnit&)
{
	return 1.0f;
}

ASickDrive::ASickDrive()
{
	m_uiType = 17;
	m_fN = 0.9f;
	m_fA = 0.1f;
}

ASickDrive::~ASickDrive() = default;

float ASickDrive::Need(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	return info.IsSick() ? info.GetVar(VAR_SICKNESS) : 0.0f;
}

float ASickDrive::Avail(const AActiveUnit&)
{
	return 1.0f;
}

ASleepDrive::ASleepDrive()
{
	m_uiType = 8;
	m_fN = 1.0f;
	m_fA = 0.1f;
}

ASleepDrive::~ASleepDrive() = default;

float ASleepDrive::Need(const AActiveUnit& unit)
{
	return jpog::GetActiveUnitInfo(unit).GetVar(VAR_SLEEPINESS);
}

float ASleepDrive::Avail(const AActiveUnit&)
{
	return 1.0f;
}

AStressDrive::AStressDrive()
{
	m_uiType = 16;
	m_fN = 0.9f;
	m_fA = 0.3f;
}

AStressDrive::~AStressDrive() = default;

float AStressDrive::Need(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	return info.IsStressed() ? 1.0f : info.GetVar(VAR_STRESS);
}

float AStressDrive::Avail(const AActiveUnit&)
{
	return 1.0f;
}

ATerritoryDrive::ATerritoryDrive()
{
	m_uiType = 10;
	m_fN = 0.0f;
	m_fA = 1.0f;
}

ATerritoryDrive::~ATerritoryDrive() = default;

float ATerritoryDrive::Need(const AActiveUnit&)
{
	return 1.0f;
}

float ATerritoryDrive::Avail(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	APerception* perception = info.GetPerception();
	if (info.IsTerritorialLocked() || info.IsTerritoryScriptRunning())
		return 1.0f;
	if (!info.IsTerritoryAllowed() || !info.IsTerritorial() || info.IsSick() || perception == nullptr ||
	    !info.HasTerritory())
		return 0.0f;
	const unsigned int id = perception->GetHighestUnitUID(APerception::AVAILABILITY_COMPETITOR, info.GetUnit());
	const jpog::ActiveUnitInfo* rival = id == 0 ? nullptr : jpog::FindDinosaur(id);
	if (rival == nullptr || rival->IsTerritorialLocked() || !(rival->GetVar(VAR_TERRITORY) > 0.5f))
		return 0.0f;
	const float value = perception->GetDanger(APerception::AVAILABILITY_COMPETITOR, info.GetUnit(), nullptr) *
	                    info.GetVar(VAR_TERRITORY);
	return value > 0.7f ? value : 0.0f;
}

AThirstDrive::AThirstDrive()
{
	m_uiType = 6;
	m_fN = 0.9f;
	m_fA = 0.3f;
}

AThirstDrive::~AThirstDrive() = default;

float AThirstDrive::Need(const AActiveUnit& unit)
{
	const jpog::ActiveUnitInfo& info = jpog::GetActiveUnitInfo(unit);
	const float need = 1.0f - info.GetVar(VAR_WATER);
	TVector3 position;
	APerception* perception = info.GetPerception();
	if (need > 0.8f && perception != nullptr && // the original doesn't check this
	    perception->GetHighestAvailabilityPos(APerception::AVAILABILITY_WATER, info.GetUnit(), position))
		return 1.01f;
	return need;
}

float AThirstDrive::Avail(const AActiveUnit& unit)
{
	return GetAvailability(unit, APerception::AVAILABILITY_WATER);
}
