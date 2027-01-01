#include "game/units/AUnitInvisBeacon.h"

#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitNNPerception.h"
#include "game/AUnitTraits.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AUnitInvisBeacon, AUnit)

AUnitInvisBeacon::AUnitInvisBeacon() = default;

AUnitInvisBeacon::~AUnitInvisBeacon()
{
	delete m_pNNPerception;
	m_pNNPerception = nullptr;
}

bool AUnitInvisBeacon::OnCreate()
{
	const bool isCreated = AUnit::OnCreate();
	m_fTimeLeft = m_afTraits[TRAIT_HEALTH];
	m_pNNPerception = new AUnitNNPerception;
	m_pNNPerception->Create(m_pTypeInfo->GetName(), false);
	InitialLoadSteeringObject(GetSteerClass());
	return isCreated;
}

bool AUnitInvisBeacon::InitialLoadSteeringObject(const TClass& type)
{
	m_pSteer = static_cast<ASteer*>(type.CreateObject());
	if (m_pSteer->Create(TVector3::VEC_ZERO, *this, GetSimLOD()))
		return true;
	delete m_pSteer;
	m_pSteer = nullptr;
	return false;
}

void AUnitInvisBeacon::OnDestroy()
{
	constexpr unsigned int FLAGS_UPDATED = 0x1C0; // our name: what its manager updates, and whether others notice it
	m_uiFlags &= ~FLAGS_UPDATED;
	AUnit::OnDestroy();
}

void AUnitInvisBeacon::Imp_UpdateControl(float time)
{
	if (m_fTimeLeft > 0.0f)
		m_fTimeLeft = Toshi::TMath::DecrMinf(m_fTimeLeft, time, 0.0f);
	else
		m_pUnitManager->DestroyUnit(this);
}

bool AUnitInvisBeacon::Imp_UpdateMovement(float)
{
	return true;
}

void AUnitInvisBeacon::DeleteComponents()
{
}

void AUnitInvisBeacon::SetSimLOD(AUnitLOD)
{
}

AUnit::AUnitLOD AUnitInvisBeacon::GetSimLOD() const
{
	return static_cast<AUnitLOD>(2);
}

unsigned char AUnitInvisBeacon::GetCurrentDrive() const
{
	return 0;
}

bool AUnitInvisBeacon::DoesSatisfyDrive(unsigned char) const
{
	return false;
}

bool AUnitInvisBeacon::DoesSatisfyAnyDrives(unsigned char) const
{
	return false;
}

void AUnitInvisBeacon::SetUnitHashRef(AUnitHashRef* ref)
{
	m_pHashRef = ref;
}

AUnitHashRef* AUnitInvisBeacon::GetUnitHashRef() const
{
	return m_pHashRef;
}

void AUnitInvisBeacon::SetHashTimeStamp(unsigned int time)
{
	m_uiHashTimeStamp = time;
}

JPOG_CONST_RESULT unsigned int AUnitInvisBeacon::GetHashTimeStamp() const
{
	return m_uiHashTimeStamp;
}

AUnitNNPerception* AUnitInvisBeacon::GetNNPerception() const
{
	return m_pNNPerception;
}

bool AUnitInvisBeacon::IsHashExclude() const
{
	constexpr unsigned int FLAG_HASH_EXCLUDE = 0x10;
	return (m_uiFlags & FLAG_HASH_EXCLUDE) != 0;
}

AUnit::AUnitHashException AUnitInvisBeacon::SetHashException(AUnitHashException exception)
{
	const AUnitHashException previous = m_eHashException;
	m_eHashException = exception;
	return previous;
}

bool AUnitInvisBeacon::IsHashException() const
{
	return m_eHashException != static_cast<AUnitHashException>(0);
}

bool AUnitInvisBeacon::IsUnitDead() const
{
	return false;
}

bool AUnitInvisBeacon::IsSerialiseable()
{
	return false;
}
