#include "game/APerception.h"

#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_ABSTRACT_CLASS(APerception, TObject)

const TCString APerception::m_aAvailabilityNames[AVAILABILITY_COUNT] = {
    "friend", "food", "water", "mate", "play", "competitor", "aggressor", "toilet", "waste", "satisfaction", "lure"};

APerception::APerception() = default;
APerception::~APerception() = default;

APerception::AvailabilityType TSTDCALL APerception::GetAvailabilityTypeFromName(const TCString& name)
{
	int type = 0;
	while (type < AVAILABILITY_COUNT && !(m_aAvailabilityNames[type] == name))
		++type;
	return static_cast<AvailabilityType>(type);
}

void APerception::ForceRefresh()
{
}

unsigned int APerception::GetHighestUnitUID(AvailabilityType, const AUnit&, Filter)
{
	return 0;
}

unsigned int APerception::GetHighestUnitUID(const AUnit&, Filter)
{
	return 0;
}

unsigned int APerception::GetHighestUnitUID_PosOffset(AvailabilityType, const AUnit&, const TVector3&)
{
	return 0;
}

int APerception::GetAvailabilityCount(AvailabilityType)
{
	return 0;
}

bool APerception::GetHighestAvailabilityPos(AvailabilityType, const AUnit&, TVector3&)
{
	return false;
}

bool APerception::GetClosestWaterHeight(const AUnit&, TVector3&, float)
{
	return false;
}

void APerception::AddUnitToPerception(const AUnit&, const AUnit&, bool)
{
}

void APerception::ExcludeUnitTemporary(const AUnit&, const AUnit&)
{
}

int APerception::GetUnitCount(const AUnit&, Filter)
{
	return 0;
}

bool APerception::Serialise(ASaveData&)
{
	return true;
}

bool APerception::Deserialise(ASaveData&)
{
	return true;
}

void APerception::PrintDebugData()
{
}
