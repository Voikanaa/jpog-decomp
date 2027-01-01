// The units near the vehicle of a small game, those among them the player can aim at, and the radar (AMiniGameState).

#include "game/ACameraManager.h"
#include "game/ALocator.h"
#include "game/AMiniGameState.h"
#include "game/AParkManager.h"
#include "game/AScopeCamera.h"
#include "game/ASteer.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/GameKernel.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/time/THPTimer.h"

#include <algorithm>
#include <cmath>

using Toshi::TGUIColour;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TVector3;
using RadarTarget = ARadarHudElement::Target;

namespace
{

AUnit* GetUnit(const TManagedPtr<AUnitProxy>& proxy)
{
	return proxy ? proxy->GetUnit() : nullptr;
}

} // namespace

void AMiniGameState::Target::Reset()
{
	m_pUnit = nullptr;
	m_fDistance = 0.0f;
	m_eColour = COLOUR_NONE;
	m_iFrame = -1;
	m_bCurrent = false;
	SetMark(MARK_HIDDEN);
}

void AMiniGameState::Target::SetMark(Mark mark)
{
	m_eMark = mark;
	m_fMarkTime = 0.0f;
}

void AMiniGameState::UpdateProxUnits()
{
	constexpr unsigned int MAX_UNITS = 500;
	m_oProxCentre = GetOwner()->GetSteer().GetPosition();
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(m_oProxCentre, m_fProxRange, count,
	                                                                             false, MAX_UNITS, false, nullptr);
	m_oProxUnits.Clear();
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (!unit || (unit->IsDinosaur() && unit->IsUnitDead()))
			continue;
		ProxUnit near;
		near.m_pUnit = jpog::GetUnitProxy(*unit);
		near.m_fDistance = units[i].m_fReach;
		m_oProxUnits.Push(near);
	}
}

Toshi::TArray<AMiniGameState::ProxUnit>& AMiniGameState::GetProxList()
{
	return m_oProxUnits;
}

float AMiniGameState::GetProxRange() const
{
	return m_fProxRange;
}

void AMiniGameState::SetProxRange(float range)
{
	m_fProxRange = range;
}

void AMiniGameState::Imp_UpdateTargets()
{
}

// Removes the targets that weren't added again, and looks for the current one.
void AMiniGameState::UpdateTargets()
{
	Imp_UpdateTargets();
	for (Target* target = m_oTargets.Begin(); target != m_oTargets.End();)
	{
		Target* next = target->Next();
		if (target->m_iFrame < m_iFrame)
			DeleteTargetFromList(target);
		else
			target->m_bCurrent = false;
		target = next;
	}
	SetCurrentTarget(m_pCurrentUnit);
}

AMiniGameState::Target* AMiniGameState::NewTargetPtr()
{
	if (m_oFreeTargets.IsEmpty())
		return nullptr;
	Target* target = m_oFreeTargets.Begin();
	m_oFreeTargets.Remove(target);
	target->Reset();
	return target;
}

void AMiniGameState::DeleteTargetFromList(Target* target)
{
	if (!target)
		return;
	m_oTargets.Remove(target);
	m_oFreeTargets.InsertTail(target);
}

AMiniGameState::Target* AMiniGameState::FindTarget(AUnit* unit) const
{
	if (!unit)
		return nullptr;
	for (Target* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		if (GetUnit(target->m_pUnit) == unit)
			return target;
	}
	return nullptr;
}

void AMiniGameState::UpdateTarget(Target* target)
{
	AUnit* unit = target ? GetUnit(target->m_pUnit) : nullptr;
	if (!unit || !IsValidTarget(unit))
		return;
	if (unit->IsDinosaur())
		target->m_eColour =
		    static_cast<AUnitDinosaur*>(unit)->IsCarnivore() ? Target::COLOUR_CARNIVORE : Target::COLOUR_HERBIVORE;
	else if (unit->IsVisitor())
		target->m_eColour = Target::COLOUR_VISITOR;
	else
		target->m_eColour = unit->IsHashing() ? Target::COLOUR_OTHER : Target::COLOUR_NONE;
	target->m_iFrame = m_iFrame;
}

// Quirk `game-target-distance`: this distance is a square (without the unit's radius), but that of a ProxUnit isn't.
void AMiniGameState::InitTargetFromUnitProxy(Target& target, const TManagedPtr<AUnitProxy>& proxy)
{
	target.m_pUnit = proxy;
	AUnit* unit = GetUnit(proxy);
	if (!unit || !IsValidTarget(unit))
	{
		target.m_iFrame = -1;
		return;
	}
	const TVector3 centre = GetOwner()->GetSteer().GetPosition();
	const TVector3 position = unit->GetSteer().GetPosition();
	const float radius = unit->GetSteer().GetCollisionRadius();
	if (!TMath::SphereIntersectionPlanar(centre, m_fProxRange, position, radius, &target.m_fDistance, nullptr, nullptr))
	{
		const TVector3 offset = centre - position;
		target.m_fDistance = offset.x * offset.x + offset.z * offset.z - radius * radius;
	}
	UpdateTarget(&target);
}

AMiniGameState::Target* AMiniGameState::AddTarget(ProxUnit& near)
{
	AUnit* unit = GetUnit(near.m_pUnit);
	if (!unit || !IsValidTarget(unit))
		return nullptr;
	Target* target = FindTarget(unit);
	if (!target)
	{
		target = NewTargetPtr();
		if (!target)
			return nullptr;
		target->m_pUnit = near.m_pUnit;
		m_oTargets.InsertTail(target);
	}
	target->m_fDistance = near.m_fDistance;
	UpdateTarget(target);
	return target;
}

AMiniGameState::Target* AMiniGameState::AddTarget(AUnit* unit)
{
	return AddTarget(jpog::GetUnitProxy(*unit));
}

AMiniGameState::Target* AMiniGameState::AddTarget(const TManagedPtr<AUnitProxy>& proxy)
{
	AUnit* unit = GetUnit(proxy);
	if (!unit || !IsValidTarget(unit))
		return nullptr;
	Target* target = FindTarget(unit);
	if (!target)
	{
		target = NewTargetPtr();
		if (!target)
			return nullptr;
		m_oTargets.InsertTail(target);
	}
	InitTargetFromUnitProxy(*target, proxy);
	return target;
}

// With the next update.
void AMiniGameState::RemoveTarget(const TManagedPtr<AUnitProxy>& proxy)
{
	if (Target* target = FindTarget(GetUnit(proxy)))
		target->m_iFrame = 0;
}

void AMiniGameState::AddVisibleTargets(float angle, float distance)
{
	const double minimum = std::cos(static_cast<double>(angle));
	if (!m_pScopeLocator)
		return;
	TVector3 centre;
	TVector3 forward;
	m_pScopeLocator->GetTranslate(centre);
	m_pScopeLocator->GetForward(forward);
	forward.RotateY(TMath::HALF_PI);
	for (int i = 0; i < m_oProxUnits.GetNumElements(); ++i)
	{
		ProxUnit& near = m_oProxUnits[i];
		AUnit* unit = GetUnit(near.m_pUnit);
		if (!unit || distance <= near.m_fDistance)
			continue;
		TVector3 position;
		unit->GetSteer().GetPosition(position);
		TVector3 direction = position - centre;
		direction.Normalise();
		if (minimum < static_cast<double>(TVector3::DotProduct(forward, direction)))
			AddTarget(near);
	}
}

void AMiniGameState::AddAllProxTargets()
{
	for (int i = 0; i < m_oProxUnits.GetNumElements(); ++i)
		AddTarget(m_oProxUnits[i]);
}

int AMiniGameState::NumTargets() const
{
	return m_oTargets.Count();
}

// The given one if no other can be seen.
AMiniGameState::Target* AMiniGameState::NextVisibleTarget(Target* target) const
{
	if (m_oTargets.IsEmpty())
		return nullptr;
	Target* start = target ? target : m_oTargets.Begin();
	const auto next = [this](Target* from)
	{ return from->Next() == m_oTargets.End() ? m_oTargets.Begin() : from->Next(); };
	for (Target* other = next(start); other != start; other = next(other))
	{
		if (other->m_eMark == Target::MARK_FADES_IN || other->m_eMark == Target::MARK_SHOWN)
			return other;
	}
	return target;
}

// Quirk `game-target-fading`: also those that fade out.
AMiniGameState::Target* AMiniGameState::PrevVisibleTarget(Target* target) const
{
	if (m_oTargets.IsEmpty())
		return nullptr;
	Target* start = target ? target : m_oTargets.Begin();
	const auto previous = [this](Target* from)
	{ return from == m_oTargets.Begin() ? m_oTargets.Last() : from->Prev(); };
	for (Target* other = previous(start); other != start; other = previous(other))
	{
		if (other->m_eMark != Target::MARK_HIDDEN)
			return other;
	}
	return target;
}

AMiniGameState::Target* AMiniGameState::FindNextTarget(Target* target) const
{
	if (m_oTargets.IsEmpty())
		return nullptr;
	return target && target != m_oTargets.Last() ? target->Next() : m_oTargets.Begin();
}

AMiniGameState::Target* AMiniGameState::FindPrevTarget(Target* target) const
{
	if (m_oTargets.IsEmpty())
		return nullptr;
	return target && target != m_oTargets.Begin() ? target->Prev() : m_oTargets.Last();
}

AMiniGameState::Target* AMiniGameState::FindPrevNearestTarget(Target* target) const
{
	return FindDistTarget(target, false);
}

AMiniGameState::Target* AMiniGameState::FindNextNearestTarget(Target* target) const
{
	return FindDistTarget(target, true);
}

// The next one by distance; from the nearest to the farthest and the other way round.
AMiniGameState::Target* AMiniGameState::FindDistTarget(Target* target, bool isNearer) const
{
	if (m_oTargets.IsEmpty())
		return nullptr;
	if (!target)
		return NearestTarget();
	Target* nearest = target;
	Target* farthest = target;
	Target* nearer = target;
	Target* farther = target;
	for (Target* other = m_oTargets.Begin(); other != m_oTargets.End(); other = other->Next())
	{
		if (other == target)
			continue;
		if (other->m_fDistance > farthest->m_fDistance)
			farthest = other;
		if (other->m_fDistance < nearest->m_fDistance)
			nearest = other;
		// Those at the same distance count as nearer.
		const float difference = other->m_fDistance - target->m_fDistance;
		if (difference > 0.0f)
		{
			if (farther == target || difference < farther->m_fDistance - target->m_fDistance)
				farther = other;
		}
		else if (nearer == target || difference > nearer->m_fDistance - target->m_fDistance)
		{
			nearer = other;
		}
	}
	if (nearer == target)
		nearer = farthest;
	if (farther == target)
		farther = nearest;
	return isNearer ? nearer : farther;
}

AMiniGameState::Target* AMiniGameState::NearestTarget() const
{
	Target* nearest = nullptr;
	for (Target* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		if (!nearest || target->m_fDistance < nearest->m_fDistance)
			nearest = target;
	}
	return nearest;
}

void AMiniGameState::SelectNearestUnitAsTarget()
{
	const ProxUnit* nearest = nullptr;
	for (int i = 0; i < m_oProxUnits.GetNumElements(); ++i)
	{
		const ProxUnit& near = m_oProxUnits[i];
		if (!nearest || near.m_fDistance < nearest->m_fDistance)
			nearest = &near;
	}
	if (nearest)
		SetCurrentTarget(nearest->m_pUnit);
}

AMiniGameState::Target* AMiniGameState::GetCurrentTarget()
{
	AUnit* unit = m_pCurrentTarget ? GetUnit(m_pCurrentTarget->m_pUnit) : nullptr;
	// Quirk `game-target-gone`: still one if its unit is gone.
	return m_pCurrentTarget && (!unit || IsValidTarget(unit)) ? m_pCurrentTarget : nullptr;
}

void AMiniGameState::SetCurrentTarget(const TManagedPtr<AUnitProxy>& unit)
{
	if (m_pCurrentTarget)
		m_pCurrentTarget->m_bCurrent = false;
	m_pCurrentUnit = unit;
	m_pCurrentTarget = AddTarget(m_pCurrentUnit);
	if (m_pCurrentTarget)
		m_pCurrentTarget->m_bCurrent = true;
}

void AMiniGameState::SetCurrentTarget(Target* target)
{
	if (m_pCurrentTarget)
		m_pCurrentTarget->m_bCurrent = false;
	if (!target)
	{
		m_pCurrentUnit = nullptr;
		m_pCurrentTarget = nullptr;
		return;
	}
	AUnit* unit = GetUnit(target->m_pUnit);
	if (!unit || !IsValidTarget(unit))
		return;
	m_pCurrentUnit = target->m_pUnit;
	m_pCurrentTarget = target;
	target->m_bCurrent = true;
	UpdateTarget(target);
}

bool AMiniGameState::IsValidTarget(AUnit*) const
{
	return true;
}

void AMiniGameState::EnableTargettingRectical(bool isEnabled)
{
	m_bTargetMarks = isEnabled;
}

void AMiniGameState::SetOtherTargetDrawDist(float distance)
{
	m_fOtherTargetDrawDistance = distance;
}

void AMiniGameState::SetCurrTargetDrawDist(float distance)
{
	m_fCurrTargetDrawDistance = distance;
}

void AMiniGameState::SetArrowTargetNone()
{
	m_eArrowTarget = ARROW_NONE;
}

void AMiniGameState::SetArrowTargetCurrTarget()
{
	m_eArrowTarget = ARROW_CURRENT_TARGET;
}

void AMiniGameState::SetArrowTargetPos(const TVector3& position)
{
	m_oArrowPosition = position;
	m_eArrowTarget = ARROW_POSITION;
}

void AMiniGameState::SetArrowTargetUnit(const TManagedPtr<AUnitProxy>& unit)
{
	m_pArrowUnit = unit;
	m_eArrowTarget = ARROW_UNIT;
}

void AMiniGameState::UpdateArrow()
{
	const Target* current = GetCurrentTarget();
	bool isShown = false;
	if (m_eState == STATE_USER_DRIVE_VEHICLE && m_eArrowTarget != ARROW_NONE)
	{
		AUnit* unit = nullptr;
		if (m_eArrowTarget == ARROW_CURRENT_TARGET)
			unit = current ? GetUnit(current->m_pUnit) : nullptr;
		else if (m_eArrowTarget == ARROW_UNIT)
			unit = GetUnit(m_pArrowUnit);
		isShown = unit || m_eArrowTarget == ARROW_POSITION;
		// The original uses an undefined position without a unit, but then the arrow is hidden.
		m_oArrow.PointAt(m_oViewerPosition, m_oViewerFacing, unit ? unit->GetSteer().GetPosition() : m_oArrowPosition);
	}
	m_oArrow.SetState(Toshi::TGUIWidget::STATE_VISIBLE, isShown);
}

void AMiniGameState::SetGenericDestinationTarget(const TManagedPtr<AUnitProxy>& target)
{
	m_pDestination = target;
	m_bHasDestination = true;
	m_fBlinkAngle = 0.0f;
	m_oDestinationColour.m_uiRed = 0xff;
	m_oDestinationColour.m_uiGreen = 0;
	m_oDestinationColour.m_uiBlue = 0;
}

void AMiniGameState::RemoveGenericDestinationTarget()
{
	m_bHasDestination = false;
}

void AMiniGameState::UpdateRadar()
{
	m_oRadarHud.SetViewer(m_oViewerPosition, m_oViewerFacing, m_fProxRange);
	if (!m_bHasDestination)
		return;
	AUnit* unit = GetUnit(m_pDestination);
	if (!unit)
	{
		m_bHasDestination = false;
		return;
	}
	// From red to white and back.
	const float wave = static_cast<float>(std::sin(static_cast<double>(m_fBlinkAngle)));
	const int brightness = TMath::RoundToInt((wave + 1.0f) * 0.5f * m_fBlinkStrength);
	m_oDestinationColour.m_uiBlue = static_cast<unsigned char>(brightness);
	m_oDestinationColour.m_uiGreen = static_cast<unsigned char>(brightness);
	m_fBlinkAngle += jpog::GetGameKernel()->GetSystemTimer()->GetDelta() * m_fBlinkSpeed;
	if (m_fBlinkAngle >= TMath::TWO_PI)
		m_fBlinkAngle = 0.0f;
	m_oRadarHud.AddTarget(static_cast<int>(unit->GetUID()), unit->GetSteer().GetPosition(),
	                      RadarTarget::SYMBOL_CROSS_BIG, m_oDestinationColour);
}

RadarTarget* AMiniGameState::AddUnitToRadar(AUnit* unit)
{
	static const TGUIColour HERBIVORE(0.2f, 1.0f, 0.2f, 1.0f);
	static const TGUIColour CARNIVORE(0.8f, 0.2f, 0.2f, 1.0f);
	static const TGUIColour VISITOR(0.2f, 0.2f, 0.7f, 1.0f);
	RadarTarget::Symbol symbol = RadarTarget::SYMBOL_PLUS_SMALL;
	const TGUIColour* colour = &VISITOR;
	if (!unit->IsVisitor())
	{
		if (!unit->IsDinosaur())
			return nullptr;
		symbol = RadarTarget::SYMBOL_CIRCLE_SMALL;
		colour = static_cast<AUnitDinosaur*>(unit)->IsCarnivore() ? &CARNIVORE : &HERBIVORE;
	}
	RadarTarget* target =
	    m_oRadarHud.AddTarget(static_cast<int>(unit->GetUID()), unit->GetSteer().GetPosition(), symbol, *colour);
	if (target)
		target->ClearFlags(RadarTarget::FLAG_SELECTED);
	return target;
}

void AMiniGameState::AddProxUnitsToRadar()
{
	const AUnit* owner = GetOwner();
	for (int i = 0; i < m_oProxUnits.GetNumElements(); ++i)
	{
		AUnit* unit = GetUnit(m_oProxUnits[i].m_pUnit);
		if (unit && unit != owner && unit->IsHashing())
			AddUnitToRadar(unit);
	}
}

void AMiniGameState::AddValidTargetsToRadar()
{
	for (Target* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		if (AUnit* unit = GetUnit(target->m_pUnit))
			AddUnitToRadar(unit);
	}
	const Target* current = GetCurrentTarget();
	AUnit* unit = current ? GetUnit(current->m_pUnit) : nullptr;
	if (!unit)
		return;
	RadarTarget* target = m_oRadarHud.FindTarget(static_cast<int>(unit->GetUID()));
	if (!target)
		target = AddUnitToRadar(unit);
	if (target)
		target->SetFlags(RadarTarget::FLAG_SELECTED);
}
