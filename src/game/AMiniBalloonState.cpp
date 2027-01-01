#include "game/AMiniBalloonState.h"

#include "game/ABalloonSteer.h"
#include "game/ADefaultState.h"
#include "game/AGUISystem.h"
#include "game/APhotoAlbum.h"
#include "game/ARootStateController.h"
#include "game/AScopeCamera.h"
#include "game/ASelectState.h"
#include "game/AUnit.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TObject;
using Commands = AGUICommands;

JPOG_DEFINE_ABSTRACT_CLASS(AMiniBalloonState, AMiniGameState)

float AMiniBalloonState::sm_fDefaultFOVScale = 0.5f;
float AMiniBalloonState::sm_fHorizontalViewBooundry = 0.0f;
float AMiniBalloonState::sm_fUpperViewBooundry = TMath::HALF_PI;
float AMiniBalloonState::sm_fLowerViewBooundry = TMath::HALF_PI * 0.1f;
const Toshi::TCString AMiniBalloonState::scm_sCameraAttachPoint("bld_loc3");

AMiniBalloonState::AMiniBalloonState(TManagedPtr<AUnitProxy> owner) : AMiniGameState(owner)
{
}

AMiniBalloonState::AMiniBalloonState(AUnit* owner) : AMiniGameState(owner)
{
}

AMiniBalloonState::~AMiniBalloonState() = default;

bool AMiniBalloonState::ProcessCommand(Commands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command == Commands::COMMAND_TAKE_PHOTO)
	{
		TakePhoto();
		return true;
	}
	if (command == Commands::COMMAND_BACK)
	{
		ReturnToSelectedState();
		return true;
	}
	return AMiniGameState::ProcessCommand(command, widget);
}

bool AMiniBalloonState::OnUpdate(float deltaTime)
{
	const bool result = AMiniGameState::OnUpdate(deltaTime);
	if (GetState() != STATE_TAKE_PHOTO)
		return result;
	AUnit* owner = GetOwner();
	if (!owner)
	{
		RemoveSelf();
		return true;
	}
	if (static_cast<ABalloonSteer&>(owner->GetSteer()).GetSteerState() != AHelicopterSteer::STATE_FLY_TO_WAYPOINT)
	{
		ReturnToSelectedState();
		return true;
	}
	UpdatePhotosLeftMessage();
	if (m_bMoneyPaidShown)
		UpdateMoneyPaidHUD(deltaTime);
	const bool canTakePhoto = m_pPhotoAlbum->PhotoCount() < m_pPhotoAlbum->MaxPhotoCount();
	GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_NONE,
	                                 canTakePhoto ? Commands::COMMAND_TAKE_PHOTO : Commands::COMMAND_NONE,
	                                 Commands::COMMAND_NONE);
	return result;
}

void AMiniBalloonState::OnInsertion()
{
	AMiniGameState::OnInsertion();
	GetMessageHUD()->Init(); // for the second time
	GetMessageHUD()->EnableInput(true);
	GetMessageHUD()->SetVisible(false);
	SetScopeCameraAttachPoint(GetOwner(), scm_sCameraAttachPoint, true);
	SetState(STATE_TAKE_PHOTO);
}

void AMiniBalloonState::OnRemoval()
{
	AMiniGameState::OnRemoval();
}

void AMiniBalloonState::OnActivate()
{
	AMiniGameState::OnActivate();
}

void AMiniBalloonState::OnDeactivate()
{
	AMiniGameState::OnDeactivate();
}

void AMiniBalloonState::SetState_TakePhoto()
{
	constexpr int GAP = 8;
	AMiniGameState::SetState_TakePhoto();
	GetTimeLeftHud()->SetVisible(true);
	GetTimeLeftHud()->SetPosition(AGUISystem::SCREEN_MARGIN_LEFT + GAP, AGUISystem::SCREEN_MARGIN_TOP + GAP);
	GetMessageHUD()->SetVisible(true);

	AScopeCamera& camera = *GetScopeCamera();
	camera.SetHorizBoundAngle(sm_fHorizontalViewBooundry);
	camera.SetVertBoundAngleUp(sm_fUpperViewBooundry);
	camera.SetVertBoundAngleDown(sm_fLowerViewBooundry);
	camera.SetFacing(GetOwner()->GetSteer().GetFacingDir());
	SetCurrentTarget(static_cast<Target*>(nullptr));
	SetScopeZoomScale(sm_fDefaultFOVScale);
	SetScopeZoomLevel(GetScopeZoomLevel(), false, true);
	ResetMoneyPaidHUD();
	GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_NONE, Commands::COMMAND_TAKE_PHOTO,
	                                 Commands::COMMAND_BACK);
}

void AMiniBalloonState::ClearState_TakePhoto()
{
	AMiniGameState::ClearState_TakePhoto();
	GetTimeLeftHud()->SetVisible(false);
	GetMessageHUD()->SetVisible(false);
}

void AMiniBalloonState::ReturnToSelectedState()
{
	ARootStateController& states = jpog::GetRootStateController();
	const TManagedPtr<AUnitProxy> owner = jpog::GetUnitProxy(*GetOwner());
	states.ReturnToState(ADefaultState::m_sClass);
	states.TransferControl(new ASelectState(owner));
}
