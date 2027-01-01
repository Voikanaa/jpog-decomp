#include "game/ASafariPoint.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimationRef.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/ATreeManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AWallManager.h"
#include "game/AWallUnitNode.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

#include <array>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ASafariPoint, TObject)

namespace
{

// Our names.
enum PointFlags : unsigned char
{
	POINT_PLAIN = 1,
	POINT_ANIMATED = 4,
	POINT_SLOW = 8,
	POINT_INVALID = 0x10, // not on the terrain
	POINT_AT_GATE = 0x20,
	POINT_LOADED = 0x40, // its animations have to find their gate again
	POINT_VISIBLE = 0x80
};

constexpr int GATE_RADIUS = 32;
constexpr int TREE_RADIUS = 12;
constexpr auto ANIM_BUILDING = static_cast<OBJECT_ANIM_STATES>(0x1F);

struct Cell
{
	unsigned int uiX;
	unsigned int uiZ;
};

// The cells that a point takes. Quirk `safari-point-corner`: the original forgets the one at the corner.
std::array<Cell, 3> GetCells(const TVector2& position)
{
	const auto x = static_cast<unsigned int>(TMath::RoundToInt(position.x));
	const auto z = static_cast<unsigned int>(TMath::RoundToInt(position.y));
	const unsigned int size = ASimJPTerrain::s_uiTerrainUIBlockSize;
	return {{{x, z}, {x - size, z}, {x, z - size}}};
}

} // namespace

ASafariPoint::ASafariPoint() : m_uiFlags(POINT_PLAIN | POINT_INVALID), m_oPosition(0.0f, 0.0f)
{
}

ASafariPoint::ASafariPoint(TVector2& position) : ASafariPoint()
{
	SetPos(position);
}

ASafariPoint::~ASafariPoint()
{
	RemoveFromTerrain();
}

bool ASafariPoint::Serialise(ASaveData& data)
{
	data.PutValue("Flags", m_uiFlags);
	data.PutValue("Pos", m_oPosition);
	data.PutValue("AnimCount", static_cast<int>(m_aAnimations.size()));
	for (AnimationLink& link : m_aAnimations)
	{
		data.StartSubSection("TObject"); // the original's links have no class of their own
		data.PutValue("AnimName", link.sName);
		data.PutValue("AnimDur", link.fDuration);
		AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, link.pUnit);
		data.EndSubSection("TObject");
	}
	return true;
}

bool ASafariPoint::Deserialise(ASaveData& data)
{
	int count = 0;
	data.GetValue("Flags", m_uiFlags);
	data.GetValue("Pos", m_oPosition);
	data.GetValue("AnimCount", count);
	if (count >= 0)
		SetFlag(POINT_LOADED);
	for (int i = 0; i < count; ++i)
	{
		AnimationLink link;
		data.StartSubSection("TObject");
		data.GetValue("AnimName", link.sName);
		data.GetValue("AnimDur", link.fDuration);
		AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, link.pUnit);
		data.EndSubSection("TObject");
		m_aAnimations.push_back(link);
	}
	return true;
}

const TVector2& ASafariPoint::GetPosition() const
{
	return m_oPosition;
}

void ASafariPoint::SetPos(TVector2& position)
{
	SetValid(true);
	m_oPosition = position;
	const int x = TMath::RoundToInt(position.x);
	const int z = TMath::RoundToInt(position.y);
	RefreshFlags();
	AParkManager::GetTreeManager()->ResetCacheRegion(x - TREE_RADIUS, z - TREE_RADIUS, x + TREE_RADIUS, z + TREE_RADIUS,
	                                                 true);
}

void ASafariPoint::RefreshFlags()
{
	for (const Cell& cell : GetCells(m_oPosition))
		if (!HasExistingFlag(cell.uiX, cell.uiZ))
			AParkManager::GetTerrain()->SetUIFlags(cell.uiX, cell.uiZ, ASimJPTerrain::s_uiSafariPoint);
}

void ASafariPoint::RemoveFromTerrain()
{
	if (IsFlag(POINT_INVALID))
		return;
	for (const Cell& cell : GetCells(m_oPosition))
		if (!HasExistingFlag(cell.uiX, cell.uiZ))
			AParkManager::GetTerrain()->SetUIFlags(cell.uiX, cell.uiZ, 0);
	RemoveFlag(POINT_VISIBLE);
	m_aAnimations.clear();
	SetFlag(POINT_INVALID);
}

void ASafariPoint::Destroy()
{
	delete this;
}

bool ASafariPoint::HasExistingFlag(const unsigned int& x, const unsigned int& z)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	return terrain.IsRoad(x, z) || terrain.IsFence(x, z) || terrain.IsBuilding(x, z);
}

void ASafariPoint::SetValid(bool isValid)
{
	if (isValid)
		RemoveFlag(POINT_INVALID);
	else
		SetFlag(POINT_INVALID);
}

bool ASafariPoint::IsLinkedToGate()
{
	return IsFlag(POINT_AT_GATE);
}

void ASafariPoint::SetLinkedToGate(bool isLinked)
{
	if (isLinked)
		SetFlag(POINT_AT_GATE);
	else
		RemoveFlag(POINT_AT_GATE);
}

bool ASafariPoint::VehicleShouldReduceSpeed()
{
	return IsFlag(POINT_SLOW);
}

void ASafariPoint::SetVehicleShouldReduceSpeed(bool isSlow)
{
	if (isSlow)
		SetFlag(POINT_SLOW);
	else
		RemoveFlag(POINT_SLOW);
}

void ASafariPoint::SetFlag(unsigned char flag)
{
	m_uiFlags = static_cast<unsigned char>(m_uiFlags | flag);
}

void ASafariPoint::RemoveFlag(unsigned char flag)
{
	m_uiFlags = static_cast<unsigned char>(m_uiFlags & ~flag);
}

bool ASafariPoint::IsFlag(unsigned char flag)
{
	return (m_uiFlags & flag) == flag;
}

void ASafariPoint::AddAnimationLink(AUnit* unit, TCString animation, float duration)
{
	m_aAnimations.push_back({jpog::GetUnitProxy(*unit), animation, duration});
	RemoveFlag(POINT_PLAIN);
	SetFlag(POINT_ANIMATED);
}

void ASafariPoint::PlayLinkedAnimations()
{
	if (m_aAnimations.empty())
		return;
	if (IsFlag(POINT_LOADED))
	{
		RelinkGateAnimation();
		RemoveFlag(POINT_LOADED);
	}
	for (const AnimationLink& link : m_aAnimations)
		if (AUnit* unit = AUnit::GetUnitFromProxy(link.pUnit))
			static_cast<AVisibleUnit*>(unit)->GetAnimatableObject()->PlayAnimExplicit(
			    ANIM_BUILDING, link.sName, AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
			    link.fDuration, AAnimationRef::DEFAULT_NOTIFY_MODE, AAnimationRef::DEFAULT_ANIM_PRIORITY,
			    AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION, AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION,
			    AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
}

void ASafariPoint::RelinkGateAnimation()
{
	const TVector3 position = m_oPosition.GetVector3XZ();
	AWallUnitNode* gate = AParkManager::GetWallManager()->GetClosestAddon(position, GATE_RADIUS);
	if (!gate)
	{
		m_aAnimations.clear();
		return;
	}
	for (AnimationLink& link : m_aAnimations)
		link.pUnit = jpog::GetUnitProxy(*gate->GetAddonUnit());
}

void ASafariPoint::BuildDecals()
{
	SetValid(true);
	SetFlag(POINT_VISIBLE);
}

void ASafariPoint::SetDecalVisible(bool isVisible)
{
	if (isVisible && !IsFlag(POINT_VISIBLE))
		BuildDecals();
}
