#include "game/AArtifactPlacementState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ADeployArtifactServiceTarget.h"
#include "game/AParkManager.h"
#include "game/ARangerControllerList.h"
#include "game/ASoundManager.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(AArtifactPlacementState)
JPOG_DEFINE_CLASS_COMMON(AArtifactPlacementState, AScrollingState)

namespace
{

constexpr int SOUND_PLACED = 3;
constexpr int SOUND_BLOCKED = 0xB;
constexpr unsigned int MATERIAL_SAFARI_POINT = 5;

} // namespace

// It needs an artifact.
TObject* TSTDCALL AArtifactPlacementState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AArtifactPlacementState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AArtifactPlacementState::AArtifactPlacementState(int artifact)
    : m_iArtifact(artifact), m_bIsValid(false), m_bHasMoved(false)
{
}

AArtifactPlacementState::~AArtifactPlacementState() = default;

bool AArtifactPlacementState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command != AGUICommands::COMMAND_OK)
		return AGameState::ProcessCommand(command, widget);
	if (m_bIsValid)
	{
		ProcessDeployCommand();
		ASoundManager::GetInstance()->PlaySound(SOUND_PLACED);
		RemoveSelf();
	}
	else
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
	}
	return true;
}

// The camera stays, as the original doesn't call AScrollingState.
bool AArtifactPlacementState::OnUpdate(float)
{
	const TVector3& target = jpog::GetTarget()->GetTargettedTerrain();
	if (std::fabs(-target.x + m_vPosition.x) >= TMath::FLOATEPSILON ||
	    std::fabs(-target.z + m_vPosition.y) >= TMath::FLOATEPSILON)
	{
		m_vPosition.x = target.x;
		m_vPosition.y = target.z;
		m_bHasMoved = true;
		m_bIsValid = IsPositionValid(m_vPosition);
	}
	return true;
}

void AArtifactPlacementState::OnActivate()
{
	AScrollingState::OnActivate();
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_OK,
	                                 AGUICommands::COMMAND_NONE);
	TVector3 position;
	ACameraManager::GetCameraManager()->GetActiveCamera()->GetTargetPosition(position);
	m_vPosition.x = position.x;
	m_vPosition.y = position.z;
	m_bIsValid = IsPositionValid(m_vPosition);
	TVector3 colour = m_bIsValid ? ATerrainSelection::sm_vValidCol : ATerrainSelection::sm_vInvalidCol;
	SetPositionDecal(m_vPosition, colour);
}

void AArtifactPlacementState::OnDeactivate()
{
	RemovePositionDecal();
	AScrollingState::OnDeactivate();
}

void AArtifactPlacementState::Render()
{
	if (!m_bHasMoved)
		return;
	RemovePositionDecal();
	TVector3 colour = m_bIsValid ? ATerrainSelection::sm_vValidCol : ATerrainSelection::sm_vInvalidCol;
	SetPositionDecal(m_vPosition, colour);
	m_bHasMoved = false;
}

bool TSTDCALL AArtifactPlacementState::IsPositionValid(const TVector2& position)
{
	return !AParkManager::GetTerrain()->IsObstructed(static_cast<int>(position.x), static_cast<int>(position.y));
}

void AArtifactPlacementState::SetPositionDecal(const TVector2& position, TVector3& colour)
{
	TVector2 corners[4] = {
	    TVector2(position.x + -2.0f, position.y + -2.0f), TVector2(position.x + 2.0f, position.y + -2.0f),
	    TVector2(position.x + 2.0f, position.y + 2.0f), TVector2(position.x + -2.0f, position.y + 2.0f)};
	TVector2 uvs[4] = {TVector2(0.0f, 0.0f), TVector2(1.0f, 0.0f), TVector2(1.0f, 1.0f), TVector2(0.0f, 1.0f)};
	m_pDecal = jpog::CreateDecal(corners, uvs, jpog::GetGameMaterial(MATERIAL_SAFARI_POINT), colour, 4, 1.0f);
}

void AArtifactPlacementState::RemovePositionDecal()
{
	jpog::DestroyDecal(m_pDecal);
}

void AArtifactPlacementState::ProcessDeployCommand()
{
	switch (m_iArtifact)
	{
	case ARTIFACT_HERBIVORE_LURE:
		DeployArtifact_HerbivoreLure(m_vPosition);
		break;
	case ARTIFACT_CARNIVORE_LURE:
		DeployArtifact_CarnivoreLure(m_vPosition);
		break;
	case ARTIFACT_CHEW_TOY:
		DeployArtifact_DinoChewToy(m_vPosition);
		break;
	case ARTIFACT_FUN_BALL:
		DeployArtifact_DinoFunBall(m_vPosition);
		break;
	default:
		break;
	}
}

void AArtifactPlacementState::DeployArtifact_HerbivoreLure(const TVector2& position)
{
	AParkManager::GetParkManager()->GetRangerControllerList()->AddServiceTarget(
	    new ADeployArtifactServiceTarget(TVector3(position.x, 0.0f, position.y), 0));
}

void AArtifactPlacementState::DeployArtifact_CarnivoreLure(const TVector2& position)
{
	AParkManager::GetParkManager()->GetRangerControllerList()->AddServiceTarget(
	    new ADeployArtifactServiceTarget(TVector3(position.x, 0.0f, position.y), 1));
}

void AArtifactPlacementState::DeployArtifact_DinoChewToy(const TVector2&)
{
}

void AArtifactPlacementState::DeployArtifact_DinoFunBall(const TVector2&)
{
}
