#include "game/AUnitSelection.h"

#include "game/AAnimatableObject.h"
#include "game/AModel.h"
#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitProxy.h"
#include "game/AUnitTraits.h"
#include "game/AVisibleUnit.h"
#include "game/UnitLink.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

using Toshi::TClass;
using Toshi::TEmitter;
using Toshi::TGUIColour;
using Toshi::TManagedPtr;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TTask;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AUnitSelection, TTask)

bool AUnitSelection::m_bStateUpdateNeeded = false;

// Red, green, blue and alpha, by UnitSelectionColour.
float AUnitSelection::m_afSelectionColour[][4] = {{1.0f, 1.0f, 1.0f, 1.0f},
                                                  {0.65882355f, 0.8862745f, 1.0f, 1.0f},
                                                  {0.93333334f, 1.0f, 0.5647059f, 1.0f},
                                                  {0.8666667f, 0.23137255f, 0.14509805f, 1.0f},
                                                  {0.8666667f, 0.23137255f, 0.14509805f, 1.0f}};

namespace
{

unsigned char ToByte(float value)
{
	return static_cast<unsigned char>(static_cast<int>(value * 255.0f));
}

TGUIColour ToColour(float red, float green, float blue, float alpha)
{
	return TGUIColour(ToByte(red), ToByte(green), ToByte(blue), ToByte(alpha));
}

TManagedPtr<AUnitProxy> GetProxy(const AUnit* unit)
{
	return unit ? jpog::GetUnitProxy(*unit) : TManagedPtr<AUnitProxy>();
}

AUnit* GetUnitOf(const TManagedPtr<AUnitProxy>& proxy)
{
	return proxy ? AUnit::GetUnitFromProxy(proxy) : nullptr;
}

} // namespace

// Events

AUnitSelection::UnitSelectionEvent::UnitSelectionEvent(TManagedPtr<AUnitProxy> unit, UnitSelectionType type,
                                                       const TGUIColour& colour)
    : m_pUnit(unit), m_eType(type), m_oColour(colour)
{
}

AUnitSelection::UnitSelectionEvent::UnitSelectionEvent(const UnitSelectionEvent& other) = default;
AUnitSelection::UnitSelectionEvent& AUnitSelection::UnitSelectionEvent::operator=(const UnitSelectionEvent& other) =
    default;
AUnitSelection::UnitSelectionEvent::~UnitSelectionEvent() = default;

TManagedPtr<AUnitProxy> AUnitSelection::UnitSelectionEvent::GetUnit()
{
	return m_pUnit;
}

AUnitSelection::UnitSelectionType AUnitSelection::UnitSelectionEvent::GetType()
{
	return m_eType;
}

TGUIColour AUnitSelection::UnitSelectionEvent::GetColour()
{
	return m_oColour;
}

TEmitter<AUnitSelection, AUnitSelection::UnitSelectionEvent>& AUnitSelection::GetUnitSelectionEmitter()
{
	return m_oSelectionEmitter;
}

TEmitter<AUnitSelection, AUnitSelection::UnitSelectionEvent>& AUnitSelection::GetUnitTargetEmitter()
{
	return m_oTargetEmitter;
}

void AUnitSelection::UpdateSelectionListeners()
{
	UnitSelectionEvent event(m_pSelected, m_eSelectionType, m_oSelectionColour);
	m_oSelectionEmitter.Throw(&event);
}

void AUnitSelection::UpdateTargetListeners()
{
	UnitSelectionEvent event(m_pTarget, m_eTargetType, m_oTargetColour);
	m_oTargetEmitter.Throw(&event);
}

// As a task

AUnitSelection::AUnitSelection()
    : m_eSelectionType(static_cast<UnitSelectionType>(0)), m_eTargetType(static_cast<UnitSelectionType>(0)),
      m_fTime(0.0f), m_bCalloutsEnabled(false), m_oSelectionEmitter(this), m_oTargetEmitter(this)
{
}

AUnitSelection::~AUnitSelection()
{
	SetSelectedUnit(nullptr);
}

// The original also calls RenderCallouts when the screen is painted; see there.
bool AUnitSelection::OnCreate()
{
	return TTask::OnCreate();
}

bool AUnitSelection::OnUpdate(float deltaTime)
{
	m_fTime += deltaTime;
	if (m_pSelected && !GetSelectedUnit())
		SetSelectedUnit(nullptr);
	return true;
}

void AUnitSelection::OnActivate()
{
	TTask::OnActivate();
}

void AUnitSelection::OnDeactivate()
{
	TTask::OnDeactivate();
}

// The selected unit

AUnit* AUnitSelection::GetSelectedUnit()
{
	AUnit* unit = GetUnitOf(m_pSelected);
	return unit && !unit->IsDying() ? unit : nullptr;
}

void AUnitSelection::GetSelectedUnit(TManagedPtr<AUnitProxy>& unit)
{
	unit = m_pSelected;
}

void AUnitSelection::SetSelectedUnit(const AUnit* unit)
{
	m_pSelected = GetProxy(unit);
	UpdateSelectionListeners();
}

void AUnitSelection::SetSelection(const AUnit* unit, UnitSelectionType type)
{
	if (unit == GetUnitOf(m_pSelected) && type == m_eSelectionType)
		return;
	m_pSelected = GetProxy(unit);
	m_eSelectionType = type;
	UpdateSelectionListeners();
}

void AUnitSelection::SetSelectionType(UnitSelectionType type)
{
	m_eSelectionType = type;
	UpdateSelectionListeners();
}

void AUnitSelection::SetSelectionColour(UnitSelectionColour colour)
{
	const float* values = m_afSelectionColour[colour];
	SetSelectionColour(values[0], values[1], values[2], values[3]);
}

void AUnitSelection::SetSelectionColour(float red, float green, float blue, float alpha)
{
	m_oSelectionColour = ToColour(red, green, blue, alpha);
	UpdateSelectionListeners();
}

TGUIColour AUnitSelection::GetSelectionColour(UnitSelectionColour colour)
{
	const float* values = m_afSelectionColour[colour];
	return ToColour(values[0], values[1], values[2], values[3]);
}

// The unit at the mouse

void AUnitSelection::SetTargetedUnit(const AUnit* unit)
{
	m_pTarget = GetProxy(unit);
	UpdateTargetListeners();
}

void AUnitSelection::SetTarget(const AUnit* unit, UnitSelectionType type)
{
	if (unit == GetUnitOf(m_pTarget) && type == m_eTargetType)
		return;
	m_pTarget = GetProxy(unit);
	m_eTargetType = type;
	UpdateTargetListeners();
}

void AUnitSelection::SetTargetColour(UnitSelectionColour colour)
{
	const float* values = m_afSelectionColour[colour];
	SetTargetColour(values[0], values[1], values[2], values[3]);
}

void AUnitSelection::SetTargetColour(float red, float green, float blue, float alpha)
{
	m_oTargetColour = ToColour(red, green, blue, alpha);
	UpdateTargetListeners();
}

// Other units

void AUnitSelection::SelectUnit(AUnit*(TSTDCALL* getUnit)(AUnit* unit, int direction), int direction)
{
	AUnit* selected = GetUnitOf(m_pSelected);
	if (!selected)
		return;
	if (AUnit* unit = getUnit(selected, direction))
		SetSelectedUnit(unit);
}

void AUnitSelection::SelectNextUnit()
{
	SelectUnit(GetUnitGlobal, 1);
}

void AUnitSelection::SelectPrevUnit()
{
	SelectUnit(GetUnitGlobal, -1);
}

void AUnitSelection::SelectNextUnitSameType()
{
	SelectUnit(GetUnitSameType, 1);
}

void AUnitSelection::SelectPrevUnitSameType()
{
	SelectUnit(GetUnitSameType, -1);
}

void AUnitSelection::SelectNextUnitNearest()
{
	SelectUnit(GetUnitNearest, 1);
}

void AUnitSelection::SelectPrevUnitNearest()
{
	SelectUnit(GetUnitNearest, -1);
}

AUnit* AUnitSelection::GetNextUnit(AUnit* unit)
{
	return GetUnitGlobal(unit, 1);
}

AUnit* AUnitSelection::GetPrevUnit(AUnit* unit)
{
	return GetUnitGlobal(unit, 1); // as in the original
}

AUnit* AUnitSelection::GetNextUnitSameType(AUnit* unit)
{
	return GetUnitSameType(unit, 1);
}

AUnit* AUnitSelection::GetPrevUnitSameType(AUnit* unit)
{
	return GetUnitSameType(unit, -1);
}

AUnit* AUnitSelection::GetNextNearestUnit(AUnit* unit)
{
	return GetUnitNearest(unit, 1);
}

AUnit* AUnitSelection::GetPrevNearestUnit(AUnit* unit)
{
	return GetUnitNearest(unit, -1);
}

// Quirk `selection-global`: the original wants to go through all units until it is back, but it looks at the first one
// before it starts.
AUnit* AUnitSelection::GetUnitGlobal(AUnit* unit, int)
{
	return unit;
}

// The same name on the screen is enough.
AUnit* AUnitSelection::GetUnitSameType(AUnit* unit, int direction)
{
	const Toshi::TLString& name = unit->GetTypeInfo()->GetScreenName();
	const AUnit* end = AUnitManager::GetUnitManager()->GetUnitList().End();
	AUnit* other = unit;
	do
		other = direction > 0 ? other->Next() : other->Prev();
	while (other != unit && (other == end || !other->IsSelectable() || other->GetTypeInfo()->GetScreenName() != name));
	return other;
}

// In the order in which the hash finds the units near this one.
AUnit* AUnitSelection::GetUnitNearest(AUnit* unit, int direction)
{
	constexpr float RADIUS = 15.0f; // as ATarget
	AUnitManager* manager = AUnitManager::GetUnitManager();
	if (!manager)
		return nullptr;
	unsigned int found = 0;
	const AProxUnit* units =
	    manager->VicinityHashCompare(unit->GetSteer().GetPosition(), RADIUS, found, false, 20, false, nullptr);
	const int count = static_cast<int>(found);
	int start = 0;
	while (start < count && units[start].m_pUnit != unit)
		++start;
	if (start == count)
		return unit;
	for (int i = (start + direction + count) % count; i != start; i = (i + direction + count) % count)
		if (units[i].m_pUnit->IsSelectable())
			return units[i].m_pUnit;
	return unit;
}

// Where it is

void AUnitSelection::GetExactUnitPosition(AUnit* unit, TVector3& position)
{
	if (!unit)
	{
		position = TVector3::VEC_ZERO;
		return;
	}
	if (unit->IsDinosaur() || unit->IsHuman())
	{
		if (AAnimatableObject* object = static_cast<AVisibleUnit*>(unit)->GetAnimatableObject())
		{
			auto& model = *object->GetModelInstance()->GetSequence();
			Toshi::TSkeletonInstance& skeleton = *model.GetModelInstance()->GetSkeletonInstance();
			const int bone = skeleton.GetSkeleton()->GetBoneID(unit->IsHuman() ? "H" : "d_spine1", 0);
			if (bone >= 0)
			{
				if (m_bStateUpdateNeeded)
				{
					skeleton.UpdateState();
					m_bStateUpdateNeeded = false;
				}
				TMatrix44 transform;
				model.GetTransformObject()->GetLocalMatrix(transform);
				TMatrix44 matrix;
				matrix.Multiply(transform, skeleton.GetBoneTransformCurrent(bone));
				position = matrix.AsBasisVector3(3);
				return;
			}
		}
	}
	position = unit->GetSteer().GetPosition();
	if (unit->IsBuilding())
		position.y -= unit->GetTrait(0x10);
}

void AUnitSelection::SetStateUpdatedNeeded()
{
	m_bStateUpdateNeeded = true;
}

// Names

bool AUnitSelection::IsCalloutEnabled() const
{
	return m_bCalloutsEnabled;
}

void AUnitSelection::EnableCallouts(bool isEnabled)
{
	m_bCalloutsEnabled = isEnabled;
}

void AUnitSelection::GenerateCallouts()
{
	if (!IsCalloutEnabled())
		return;
	const AUnit* selected = GetSelectedUnit();
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsAesthetics() || !(unit->IsSelectable() || unit->IsVisitor()))
			continue;
		jpog::ShowFloatingName(unit->GetScreenName(),
		                       unit == selected ? m_oSelectionColour : GetSelectionColour(COLOUR_WHITE),
		                       unit->GetSteer().GetPosition());
	}
}

// The original draws a list of texts here, but nothing adds any: the names have become floating texts.
bool AUnitSelection::RenderCallouts(AUnitSelection*, Toshi::TGUIScreen*, Toshi::TGUIScreenPaintEvent*)
{
	return true;
}
