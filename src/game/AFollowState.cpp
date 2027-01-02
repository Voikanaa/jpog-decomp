#include "game/AFollowState.h"

#include "game/ACameraManager.h"
#include "game/AParkManager.h"
#include "game/AUnit.h"
#include "game/AUnitSelection.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AFollowState)
JPOG_DEFINE_CLASS_COMMON(AFollowState, AScrollingState)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x59F4B);
constexpr auto SELECTION_FOLLOWED = static_cast<AUnitSelection::UnitSelectionType>(2); // our name

} // namespace

// It needs a unit.
TObject* TSTDCALL AFollowState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AFollowState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AFollowState::AFollowState(Toshi::TManagedPtr<AUnitProxy> unit) : m_pUnit(unit)
{
	AParkManager::GetUnitSelection()->SetSelectedUnit(unit->GetUnit());
}

AFollowState::~AFollowState() = default;

bool AFollowState::OnUpdate(float deltaTime)
{
	const bool result = AScrollingState::OnUpdate(deltaTime);
	const AUnit* unit = AFollowState::GetSelectedUnit();
	if (!unit || unit->IsDying())
		RemoveSelf();
	return result;
}

void AFollowState::OnInsertion()
{
	AGameState::OnInsertion();
	GetHUDState().SetHUD(HUD_COMPONENTS);
}

void AFollowState::OnRemoval()
{
	AGameState::OnRemoval();
}

void AFollowState::OnActivate()
{
	if (const AUnit* selected = AParkManager::GetUnitSelection()->GetSelectedUnit())
	{
		// Quirk `dialog-other-unit`: that of a window that was above this one, which keeps its own dialog.
		m_pUnit = jpog::GetUnitProxy(*selected);
	}
	else
	{
		const AUnit* unit = AFollowState::GetSelectedUnit();
		if (!unit || unit->IsDying())
		{
			m_pUnit = nullptr; // the next update ends the state
			return;
		}
	}
	ACameraManager::GetCameraManager()->SetCameraType(Toshi::TCString("AFollowCamera"));
	AParkManager::GetUnitSelection()->SetSelectionType(SELECTION_FOLLOWED);
	AScrollingState::OnActivate();
}

void AFollowState::OnDeactivate()
{
	AScrollingState::OnDeactivate();
}

void AFollowState::FlushUnitProxy()
{
	m_pUnit = nullptr;
}

void AFollowState::SetSelectedUnit(AUnit* unit)
{
	if (!unit || unit->IsDying())
		return;
	AParkManager::GetUnitSelection()->SetSelectedUnit(unit);
	m_pUnit = jpog::GetUnitProxy(*unit);
	UpdateSelection();
}

AUnit* AFollowState::GetSelectedUnit()
{
	return m_pUnit ? m_pUnit->GetUnit() : nullptr;
}

void AFollowState::UpdateSelection()
{
}
