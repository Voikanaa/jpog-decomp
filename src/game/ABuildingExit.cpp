#include "game/ABuildingExit.h"

#include "game/AInteriorNetwork.h"
#include "game/ARoadPoint.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector3;

namespace
{

struct ExitFlagName
{
	const char* name;
	int flags;
};

constexpr ExitFlagName TYPES[] = {
    {"ArrowUp", ABuildingExit::EXIT_MARKER | ABuildingExit::EXIT_ARROW_UP},
    {"ArrowLeft", ABuildingExit::EXIT_MARKER | ABuildingExit::EXIT_ARROW_LEFT},
    {"ArrowDown", ABuildingExit::EXIT_MARKER | ABuildingExit::EXIT_ARROW_DOWN},
    {"ArrowRight", ABuildingExit::EXIT_MARKER | ABuildingExit::EXIT_ARROW_RIGHT},
    {"Interior", ABuildingExit::EXIT_INTERIOR},
    {"SafariStart", ABuildingExit::EXIT_SAFARI_START},
    {"SafariEnd", ABuildingExit::EXIT_SAFARI_END},
    {"SafariRest", ABuildingExit::EXIT_SAFARI_REST},
};

} // namespace

JPOG_DEFINE_CLASS(ABuildingExit, TObject)

ABuildingExit::ABuildingExit() : m_oPosition(TVector3::VEC_ZERO), m_oDirection(TVector3::VEC_ZERO)
{
}

ABuildingExit::~ABuildingExit()
{
	m_oLinks.DeleteAll();
}

void ABuildingExit::Create(AUnitBuilding&, int, const PProperties* properties)
{
	if (!properties)
		return;
	m_iFlags = 0;
	AUnitFactoryUnitType::GetUnitAttribute(m_iFlags, "Flags", properties);
	TPCString type;
	AUnitFactoryUnitType::GetUnitAttribute(type, "Type", properties);
	AddTypeFlags(type, m_iFlags);
	TPCString options;
	AUnitFactoryUnitType::GetUnitAttribute(options, "OptionalFlags", properties);
	AddOptionalFlags(options, m_iFlags);
	int value = 0;
	AUnitFactoryUnitType::GetUnitAttribute(value, "SnapToStart", properties);
	if (value > 0)
		m_iFlags |= EXIT_SNAP_TO_START;
	if (m_iFlags & (EXIT_INTERIOR | EXIT_MARKER))
		return;
	// As in the original, one that isn't given is the same as the one before.
	AUnitFactoryUnitType::GetUnitAttribute(value, "PosX", properties);
	m_iRoadX = value;
	AUnitFactoryUnitType::GetUnitAttribute(value, "PosY", properties);
	m_iRoadY = value;
}

void ABuildingExit::AddTypeFlags(TPCString& type, int& flags)
{
	for (const ExitFlagName& exitType : TYPES)
	{
		if (type.GetCString().CompareNoCase(exitType.name, -1) == 0)
			flags |= exitType.flags;
	}
}

void ABuildingExit::AddOptionalFlags(TPCString& name, int& flags)
{
	if (name.GetCString().CompareNoCase("Blocking", -1) == 0)
		flags |= EXIT_BLOCKING;
}

void ABuildingExit::AddInteriorLink(AInteriorLink* link)
{
	m_oLinks.InsertTail(link);
}

bool ABuildingExit::DoesHaveAnyInteriorLinks() const
{
	return m_oLinks.Count() > 0;
}

AInteriorLink* ABuildingExit::GetInteriorLinkForNetwork(AUnitBuilding& building,
                                                        AInteriorNetworkNames::NetworkTypes network, int index)
{
	for (AInteriorLink* link = m_oLinks.Begin(); link != m_oLinks.End(); link = link->Next())
	{
		if (building.GetInteriorNetworkForIndex(link->m_iNetwork).GetNetworkType() == network && index-- <= 0)
			return link;
	}
	return nullptr;
}

AInteriorLink* ABuildingExit::GetInteriorLinkForNetworkPath(AUnitBuilding& building,
                                                            AInteriorNetworkNames::NetworkTypes network, int path)
{
	for (AInteriorLink* link = m_oLinks.Begin(); link != m_oLinks.End(); link = link->Next())
	{
		if (building.GetInteriorNetworkForIndex(link->m_iNetwork).GetNetworkType() == network && link->m_iPath == path)
			return link;
	}
	return nullptr;
}

void ABuildingExit::SetPosition(const TVector3& position, const TVector3& direction)
{
	m_oPosition = position;
	m_oDirection = direction;
}

const TVector3& ABuildingExit::GetPosition() const
{
	return m_oPosition;
}

const TVector3& ABuildingExit::GetDirection() const
{
	return m_oDirection;
}

void ABuildingExit::GetRoadPosition(Toshi::TVector2& position)
{
	position.x = static_cast<float>(m_iRoadX);
	position.y = static_cast<float>(m_iRoadY);
}

void ABuildingExit::SetRoadPoint(AUnitBuilding* building, ARoadPoint* point, bool isNew)
{
	if (m_pRoadPoint)
		m_pRoadPoint->RemoveBuilding(*building);
	m_pRoadPoint = point;
	if (point)
		point->AddBuilding(building, isNew);
}

ARoadPoint* ABuildingExit::GetRoadPoint() const
{
	return m_pRoadPoint;
}

void ABuildingExit::SetSafariPoint(AUnitBuilding*, ASafariPoint* point)
{
	m_pSafariPoint = point;
}

ASafariPoint* ABuildingExit::GetSafariPoint() const
{
	return m_pSafariPoint;
}

void ABuildingExit::SetFlags(int flags)
{
	m_iFlags = flags;
}

JPOG_CONST_RESULT int ABuildingExit::GetFlags() const
{
	return m_iFlags;
}

JPOG_CONST_RESULT bool ABuildingExit::IsFlagInteriorOnly() const
{
	return (m_iFlags & EXIT_INTERIOR) != 0;
}

JPOG_CONST_RESULT bool ABuildingExit::IsFlagSnapToStart() const
{
	return (m_iFlags & EXIT_SNAP_TO_START) != 0;
}

JPOG_CONST_RESULT bool ABuildingExit::IsFlagMarker() const
{
	return (m_iFlags & EXIT_MARKER) != 0;
}

JPOG_CONST_RESULT bool ABuildingExit::IsFlagSafariStart() const
{
	return (m_iFlags & EXIT_SAFARI_START) != 0;
}

JPOG_CONST_RESULT bool ABuildingExit::IsFlagSafariEnd() const
{
	return (m_iFlags & EXIT_SAFARI_END) != 0;
}

JPOG_CONST_RESULT bool ABuildingExit::IsFlagSafariRest() const
{
	return (m_iFlags & EXIT_SAFARI_REST) != 0;
}

JPOG_CONST_RESULT bool ABuildingExit::IsNormalRoadPoint() const
{
	return (m_iFlags & (EXIT_INTERIOR | EXIT_MARKER | EXIT_SAFARI_START | EXIT_SAFARI_END)) == 0;
}

JPOG_CONST_RESULT bool ABuildingExit::IsSafariRoadPoint() const
{
	return (m_iFlags & (EXIT_SAFARI_START | EXIT_SAFARI_END)) != 0;
}
