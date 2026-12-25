#include "game/AHelipadEntranceComponent.h"

#include "game/ADoorAnimation.h"
#include "game/ASaveData.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitHelicopter.h"
#include "game/AUnitManager.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AHelipadEntranceComponent, AParkEntranceComponent)

namespace
{

ADoorAnimation& GetMainDoor(AUnit& building, int animation)
{
	return static_cast<ADoorAnimation&>(static_cast<AUnitBuilding&>(building).GetBuildingAnimation(animation));
}

} // namespace

AHelipadEntranceComponent::AHelipadEntranceComponent() : m_iMainDoorAnimation(-1)
{
}

AHelipadEntranceComponent::~AHelipadEntranceComponent()
{
	if (AUnitHelicopter* helicopter = GetLastHelicopter())
		helicopter->OrdersBroken();
}

void AHelipadEntranceComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AParkEntranceComponent::Initialise(owner, properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_iMainDoorAnimation, "MainDoorAnim", properties);
	const AParkManager::ParkState state = AParkManager::GetParkManager()->GetParkState();
	SetMainDoorsRepeat(state != AParkManager::PARK_CLOSED && state != AParkManager::PARK_CLOSING);
}

bool AHelipadEntranceComponent::Serialise(ASaveData& data)
{
	AParkEntranceComponent::Serialise(data);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pLastHelicopter);
	return true;
}

bool AHelipadEntranceComponent::Deserialise(ASaveData& data)
{
	AParkEntranceComponent::Deserialise(data);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pLastHelicopter);
	return true;
}

void AHelipadEntranceComponent::UpdateParkState(AParkManager::ParkState state)
{
	if (state == AParkManager::PARK_CLOSING || state == AParkManager::PARK_OPEN ||
	    state == AParkManager::PARK_EMERGENCY)
		SetMainDoors(state != AParkManager::PARK_CLOSING);
	if (state == AParkManager::PARK_OPEN)
		return;
	if (AUnitHelicopter* helicopter = GetLastHelicopter())
	{
		helicopter->OrdersBroken();
		CancelArrival();
	}
	m_pLastHelicopter = nullptr;
}

void AHelipadEntranceComponent::StartArrival()
{
	AUnit* unit = AUnitManager::GetUnitManager()->CreateUnit("viscopt", TVector3::VEC_ZERO, TVector3::VEC_ZERO);
	if (!unit) // the original doesn't expect that
		return;
	auto& helicopter = static_cast<AUnitHelicopter&>(*unit);
	m_pLastHelicopter = jpog::GetUnitProxy(helicopter);
	helicopter.SetDepot(GetOwner());
	helicopter.CmdIncomingVisitors();
}

void AHelipadEntranceComponent::StartDeparture()
{
	m_pLastHelicopter = nullptr;
	HaveDeparted();
}

AUnitHelicopter* AHelipadEntranceComponent::GetLastHelicopter()
{
	return m_pLastHelicopter ? static_cast<AUnitHelicopter*>(m_pLastHelicopter->GetUnit()) : nullptr;
}

void AHelipadEntranceComponent::SetMainDoors(bool isOpen)
{
	if (m_iMainDoorAnimation == -1)
		return;
	ADoorAnimation& door = GetMainDoor(*GetOwner(), m_iMainDoorAnimation);
	if (isOpen)
		door.ForceDoorOpen();
	else
		door.ForceDoorClosed();
}

void AHelipadEntranceComponent::SetMainDoorsRepeat(bool isOpen)
{
	if (m_iMainDoorAnimation == -1)
		return;
	ADoorAnimation& door = GetMainDoor(*GetOwner(), m_iMainDoorAnimation);
	if (isOpen)
		door.ForceDoorOpenRepeat();
	else
		door.ForceDoorClosedRepeat();
}
