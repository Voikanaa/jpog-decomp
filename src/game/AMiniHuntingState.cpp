#include "game/AMiniHuntingState.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AMiniHuntingState, AMiniGameState)

AMiniHuntingState::AMiniHuntingState(AUnit* owner) : AMiniGameState(owner)
{
}

AMiniHuntingState::~AMiniHuntingState() = default;

bool AMiniHuntingState::OnUpdate(float deltaTime)
{
	AMiniGameState::OnUpdate(deltaTime);
	UpdateContextButtons();
	return true;
}

void AMiniHuntingState::OnInsertion()
{
	AMiniGameState::OnInsertion();
}

void AMiniHuntingState::OnActivate()
{
	AMiniGameState::OnActivate();
}

void AMiniHuntingState::OnDeactivate()
{
	AMiniGameState::OnDeactivate();
}

bool AMiniHuntingState::ShotTarget(AUnit*, const Toshi::TVector3&, UnitShotPosition)
{
	return false;
}

void AMiniHuntingState::ShowActualWeapons(bool)
{
}

void AMiniHuntingState::UpdateContextButtons()
{
}
