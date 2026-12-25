#include "game/AWallUnitNode.h"

#include "game/AActiveUnit.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/AWallManager.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>
#include <bit>
#include <limits>
#include <string>

using Toshi::TMath;
using Toshi::TVector3;

AUnit* AWallUnitNode::sm_pPT1Unit = nullptr;
AUnit* AWallUnitNode::sm_pPT2Unit = nullptr;
AUnit* AWallUnitNode::sm_pPT3Unit = nullptr;

namespace
{

constexpr unsigned int EXITS_MASK = 0xFF;
constexpr unsigned int FLAG_ELECTRIC = 0x100;
constexpr unsigned int FLAG_CHECKED = 0x200;
constexpr unsigned int FLAG_BROKEN = 0x400;
constexpr unsigned int FLARE_SHIFT = 11;
constexpr unsigned int FLARE_MASK = 0xFFu << FLARE_SHIFT;

constexpr unsigned int VAR_HEALTH = AActiveUnit::VAR_HEALTH; // fences have the same one

// The place of the size in the names of the types, such as "wt1sct90".
constexpr std::size_t SIZE_CHARACTER = 2;

float GetMaxHealth(const AUnit& unit)
{
	float health = 0.0f;
	unit.GetTypeInfo()->GetUnitAttribute(health, AUnitTraits::GetTraitString(TRAIT_HEALTH), "Traits");
	return health;
}

// `size` is a digit.
void ChangeSize(AUnit& unit, char size)
{
	std::string name = unit.GetTypeInfo()->GetName();
	name[SIZE_CHARACTER] = size;
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitType(name.c_str());
	unit.GetTypeInfo()->DecrUnitCount();
	type->IncrUnitCount();
	unit.SetTypeInfo(type);
}

void UpgradeUnit(AUnit& unit, bool toLargest)
{
	ChangeSize(unit, toLargest ? '3' : static_cast<char>(unit.GetTypeInfo()->GetName()[SIZE_CHARACTER] + 1));
}

WALLTYPE Add(WALLTYPE type, int amount)
{
	return static_cast<WALLTYPE>(type + amount);
}

WALLTYPE GetUpgradedType(WALLTYPE type, bool toLargest)
{
	const bool isSmallest = type < WALLTYPE_MEDIUM_SECTION;
	return Add(type, toLargest && isSmallest ? 2 * WALLTYPE_COUNT_PER_SIZE : WALLTYPE_COUNT_PER_SIZE);
}

AUnit* CreatePostUnit(WALLTYPE type)
{
	AUnit* unit = AUnitManager::GetUnitManager()->CreateStandAloneUnit(AWallManager::sm_aszWallNames[type]);
	unit->SetVar(VAR_HEALTH, 0.0f);
	return unit;
}

void DestroyStandAloneUnit(AUnit*& unit)
{
	AUnitManager::GetUnitManager()->DestroyStandAloneUnit(unit);
	delete unit;
	unit = nullptr;
}

// Shows a change of a fence.
void Refresh(const TVector3& position, WALLTYPE type)
{
	AWallManager& walls = *AWallManager::GetWallManager();
	walls.SetRenderBufDirty(static_cast<int>(position.x), static_cast<int>(position.z));
	walls.PrecacheModel(type);
}

} // namespace

AWallUnitNode::AWallUnitNode()
{
	Init();
}

AWallUnitNode::AWallUnitNode(const AWallUnitNode& other) = default;

AWallUnitNode& AWallUnitNode::operator=(const AWallUnitNode& other) = default;

AWallUnitNode::~AWallUnitNode()
{
	Remove();
}

void AWallUnitNode::CreateStatics()
{
	sm_pPT1Unit = CreatePostUnit(WALLTYPE_POST);
	sm_pPT2Unit = CreatePostUnit(Add(WALLTYPE_POST, WALLTYPE_MEDIUM_SECTION));
	sm_pPT3Unit = CreatePostUnit(Add(WALLTYPE_POST, WALLTYPE_LARGE_SECTION));
}

void AWallUnitNode::DestroyStatics()
{
	DestroyStandAloneUnit(sm_pPT1Unit);
	DestroyStandAloneUnit(sm_pPT2Unit);
	DestroyStandAloneUnit(sm_pPT3Unit);
}

void AWallUnitNode::Init()
{
	m_pUnit = nullptr;
	m_vPosition = TVector3::VEC_ZERO;
	m_vFacing = TVector3::VEC_POSX;
	m_eType = WALLTYPE_POST;
	m_eDir = WALLDIR_POSZ;
	m_pAddon = nullptr;
	m_uiFlags = FLARE_MASK;
	SetElectric(true);
}

void AWallUnitNode::Destroy()
{
	if (m_pUnit)
		DestroyStandAloneUnit(m_pUnit);
	if (m_pAddon)
	{
		AUnitManager::GetUnitManager()->DestroyUnit(m_pAddon);
		m_pAddon = nullptr;
	}
}

AUnit* AWallUnitNode::GetWallUnit()
{
	if (m_pUnit)
		return m_pUnit;
	if (m_eType >= WALLTYPE_GATE)
		return nullptr;
	AUnit* unit = m_eType < WALLTYPE_MEDIUM_SECTION  ? sm_pPT1Unit
	              : m_eType < WALLTYPE_LARGE_SECTION ? sm_pPT2Unit
	                                                 : sm_pPT3Unit;
	unit->SetPosition(m_vPosition);
	unit->SetFacing(m_vFacing);
	return unit;
}

AUnitBuilding* AWallUnitNode::GetAddonUnit()
{
	return m_pAddon;
}

bool AWallUnitNode::IsAddon() const
{
	return m_pAddon != nullptr;
}

const TVector3& AWallUnitNode::GetPosition() const
{
	return m_vPosition;
}

void AWallUnitNode::SetPosition(const TVector3& position)
{
	m_vPosition = position;
	if (m_pUnit)
		m_pUnit->SetPosition(position);
	AWallManager::GetWallManager()->SetRenderBufDirty(static_cast<int>(position.x), static_cast<int>(position.z));
}

const TVector3& AWallUnitNode::GetFacing() const
{
	return m_vFacing;
}

void AWallUnitNode::SetFacing(const TVector3& facing)
{
	if (facing.z > 0.5f)
		m_eDir = WALLDIR_POSZ;
	else if (facing.z < -0.5f)
		m_eDir = WALLDIR_NEGZ;
	else
		m_eDir = facing.x > 0.5f ? WALLDIR_POSX : WALLDIR_NEGX;
	m_vFacing = facing;
	if (m_pUnit)
		m_pUnit->SetFacing(m_vFacing);
}

eWallDirEnum AWallUnitNode::GetDir()
{
	return m_eDir;
}

float AWallUnitNode::GetHealth() const
{
	return m_pUnit ? m_pUnit->GetVar(VAR_HEALTH) : std::numeric_limits<float>::max();
}

float AWallUnitNode::GetHealthRatio() const
{
	if (!m_pUnit)
		return 1.0f;
	return std::clamp(m_pUnit->GetVar(VAR_HEALTH) / GetMaxHealth(*m_pUnit), 0.0f, 1.0f);
}

void AWallUnitNode::SetHealth(float health)
{
	if (m_pUnit)
		m_pUnit->SetVar(VAR_HEALTH, health > 0.0f ? health : 0.0f);
}

void AWallUnitNode::DecrHealth(float amount)
{
	if (m_pUnit)
		SetHealth(m_pUnit->GetVar(VAR_HEALTH) - amount);
}

WALLTYPE AWallUnitNode::GetType()
{
	return m_eType;
}

void AWallUnitNode::SetType(WALLTYPE type)
{
	m_eType = type;
	if (m_pUnit && type < WALLTYPE_GATE)
	{
		ChangeSize(*m_pUnit, type < WALLTYPE_MEDIUM_SECTION ? '1' : type < WALLTYPE_LARGE_SECTION ? '2' : '3');
		SetHealth(GetMaxHealth(*m_pUnit));
	}
	Refresh(m_vPosition, m_eType);
}

void AWallUnitNode::UpgradeNode(bool toLargest)
{
	if (m_pAddon)
		UpgradeAsAddon(toLargest);
	else
		UpgradeAsNonAddon(toLargest);
}

void AWallUnitNode::UpgradeAsNonAddon(bool toLargest)
{
	m_eType = GetUpgradedType(m_eType, toLargest);
	if (m_pUnit)
	{
		UpgradeUnit(*m_pUnit, toLargest);
		SetHealth(GetMaxHealth(*m_pUnit));
	}
	Refresh(m_vPosition, m_eType);
}

void AWallUnitNode::UpgradeAsAddon(bool toLargest)
{
	if (m_eType < WALLTYPE_GATE)
		m_eType = GetUpgradedType(m_eType, toLargest);
	else
		m_eType = Add(m_eType, toLargest && (m_eType == WALLTYPE_GATE || m_eType == WALLTYPE_VENT) ? 2 : 1);
	if (m_pUnit)
		UpgradeUnit(*m_pUnit, toLargest);
	Refresh(m_vPosition, m_eType);
}

unsigned char AWallUnitNode::GetExits() const
{
	return static_cast<unsigned char>(m_uiFlags & EXITS_MASK);
}

void AWallUnitNode::SetExits(unsigned char exits)
{
	m_uiFlags = (m_uiFlags & ~EXITS_MASK) | exits;
}

void AWallUnitNode::AddExits(unsigned char exits)
{
	m_uiFlags |= exits;
}

void AWallUnitNode::DelExits(unsigned char exits)
{
	m_uiFlags &= ~static_cast<unsigned int>(exits);
}

int AWallUnitNode::GetNumExits() const
{
	return std::popcount(m_uiFlags & EXITS_MASK);
}

bool AWallUnitNode::IsElectric()
{
	return (m_uiFlags & FLAG_ELECTRIC) != 0;
}

void AWallUnitNode::SetElectric(bool isElectric)
{
	SetFlag(FLAG_ELECTRIC, isElectric);
}

bool AWallUnitNode::IsBroken()
{
	return (m_uiFlags & FLAG_BROKEN) != 0;
}

void AWallUnitNode::SetBroken(bool isBroken)
{
	SetFlag(FLAG_BROKEN, isBroken);
}

bool AWallUnitNode::HasBeenChecked() const
{
	return (m_uiFlags & FLAG_CHECKED) != 0;
}

void AWallUnitNode::SetChecked(bool isChecked)
{
	SetFlag(FLAG_CHECKED, isChecked);
}

unsigned char AWallUnitNode::GetFlareID()
{
	return static_cast<unsigned char>(m_uiFlags >> FLARE_SHIFT);
}

void AWallUnitNode::SetFlareID(unsigned char id)
{
	m_uiFlags = (m_uiFlags & ~FLARE_MASK) | (static_cast<unsigned int>(id) << FLARE_SHIFT);
}

void AWallUnitNode::SetFlag(unsigned int flag, bool isSet)
{
	if (isSet)
		m_uiFlags |= flag;
	else
		m_uiFlags &= ~flag;
}
