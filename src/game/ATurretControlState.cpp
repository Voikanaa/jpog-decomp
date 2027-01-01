#include "game/ATurretControlState.h"

#include "game/AAnimatableObject.h"
#include "game/AGUISystem.h"
#include "game/AScopeCamera.h"
#include "game/ATurretComponent.h"
#include "game/AVisibleUnit.h"
#include "game/StateLink.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIColour;
using Toshi::TGUIScreen;
using Toshi::TGUIScreenPaintEvent;
using Toshi::TInputInterface;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Commands = AGUICommands;

JPOG_DEFINE_ABSTRACT_CLASS(ATurretControlState, ASecurityCameraState)

float ATurretControlState::sm_fBlackoutDuration = 4.0f;
const Toshi::TCString ATurretControlState::sm_sCameraLocatorName("bld_loc4");

namespace
{

// Keys; our names.
constexpr int LEFT_STICK = 0x10019;
constexpr int VIRTUAL_STICK = 0x20001; // the arrow keys
constexpr int MOUSE_MOVE = 0x3000B;
constexpr float FIRE_REPEAT = 0.1f;

} // namespace

ATurretControlState::ATurretControlState(TManagedPtr<AUnitProxy> owner) : ASecurityCameraState(owner)
{
}

ATurretControlState::ATurretControlState(AUnit* owner) : ASecurityCameraState(owner)
{
}

ATurretControlState::~ATurretControlState() = default;

ATurretComponent* ATurretControlState::GetTurret()
{
	return static_cast<ATurretComponent*>(GetCameraComponent());
}

bool ATurretControlState::ProcessCommand(Commands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	return command == Commands::COMMAND_TAC_MAP_ACTIVATE || ASecurityCameraState::ProcessCommand(command, widget);
}

bool ATurretControlState::OnUpdate(float deltaTime)
{
	GetTimeLeftHud()->SetTime(static_cast<float>(TMath::RoundToInt(GetTurret()->GetBulletsLeft())));
	if (m_fTime < sm_fBlackoutDuration)
		m_fTime += deltaTime;
	GetTurret()->GetCameraUnit()->GetAnimatableObject()->UpdateAllBones();
	return ASecurityCameraState::OnUpdate(deltaTime);
}

void ATurretControlState::OnInsertion()
{
	ASecurityCameraState::OnInsertion();
	SetCameraViewState(VIEW_PLAYER);
	GetTurret()->RaiseTurret();
}

void ATurretControlState::OnRemoval()
{
	ASecurityCameraState::OnRemoval();
	ATurretComponent* turret = GetTurret();
	if (!turret)
		return;
	turret->ShowCameraAttachment();
	turret->LowerTurret();
	turret->SetState_AutoControlled();
	turret->StopServoMotorSounds();
}

// Shows the bullets where the games show the time that is left.
void ATurretControlState::OnActivate()
{
	constexpr float MAX_PITCH = 0.25f; // of a right angle
	ASecurityCameraState::OnActivate();
	GetHUDState().SetContextCommands(Commands::COMMAND_BACK, Commands::COMMAND_NONE, Commands::COMMAND_SHOOT,
	                                 Commands::COMMAND_NONE);
	GetTimeLeftHud()->SetVisible(true);
	GetTimeLeftHud()->SetPosition(AGUISystem::SCREEN_MARGIN_LEFT, AGUISystem::SCREEN_MARGIN_TOP);
	GetScopeCamera()->SetHorizBoundAngle(-1.0f);
	GetScopeCamera()->SetVertBoundAngleDown(TMath::HALF_PI * MAX_PITCH);
	GetScopeCamera()->SetVertBoundAngleUp(TMath::HALF_PI * MAX_PITCH);
	jpog::UseCameraManagerAsTarget(true);
}

void ATurretControlState::OnDeactivate()
{
	ASecurityCameraState::OnDeactivate();
	jpog::UseCameraManagerAsTarget(false);
}

bool ATurretControlState::ProcessInput_View(const TInputInterface::InputEvent* event, AInputMap* map)
{
	const int doodad = event->GetDoodad();
	const TInputInterface::EventType type = event->GetEventType();
	const auto turn = [this](const TVector2& speed)
	{
		GetTurret()->TurnTurret(speed.x);
		GetTurret()->PitchTurret(speed.y);
	};
	switch (type)
	{
	case TInputInterface::EVENT_BUTTON_DOWN:
	case TInputInterface::EVENT_BUTTON_REPEAT:
		if (!IsInput(doodad, Commands::COMMAND_SHOOT) && !IsInput(doodad, Commands::COMMAND_SELECT))
			break;
		if (type == TInputInterface::EVENT_BUTTON_DOWN)
			event->GetSource()->StartRepeat(doodad, FIRE_REPEAT, FIRE_REPEAT);
		GetTurret()->FireTurret(type);
		return true;
	case TInputInterface::EVENT_AXIS_ABSOLUTE:
		if ((doodad == LEFT_STICK || doodad == VIRTUAL_STICK) && IsCameraViewState(VIEW_PLAYER))
			turn(TransformStickInput_MoveScopeCamera(event, map));
		return true;
	case TInputInterface::EVENT_AXIS_RELATIVE:
		if (doodad != MOUSE_MOVE)
			break;
		if (IsCameraViewState(VIEW_PLAYER))
			turn(TransformMouseInput_MoveScopeCamera(event, map));
		return true;
	default:
		break;
	}
	return ASecurityCameraState::ProcessInput_View(event, map);
}

// The scope, and black that fades away.
bool ATurretControlState::OnGUIPaint(TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	constexpr int NUM_SCOPE_PARTS = 4;
	constexpr float BLACK_TIME = 1.0f;
	if (event->m_ePhase == TGUIScreenPaintEvent::PHASE_END)
		return true;
	const bool isHandled = ASecurityCameraState::OnGUIPaint(screen, event);
	Toshi::TGUIDisplayContext& context = *screen->GetDisplayContext();
	const TGUIColour white(1.0f, 1.0f, 1.0f, 1.0f);
	for (int i = 0; i < NUM_SCOPE_PARTS; ++i)
	{
		const Toshi::TGUITextureSection* section = m_apZoomScope[i];
		const int width = static_cast<int>(static_cast<float>(section->GetWidth()) * sm_caiZoomScopeScaleX[i]);
		const int height = static_cast<int>(static_cast<float>(section->GetHeight()) * sm_caiZoomScopeScaleY[i]);
		context.DrawTextureSection(section, white, sm_caiZoomScopeOffsetX[i] * width + screen->GetWidth() / 2,
		                           sm_caiZoomScopeOffsetY[i] * height + screen->GetHeight() / 2, width, height,
		                           Toshi::ALIGN_STRETCH, Toshi::ALIGN_STRETCH);
	}
	if (m_fTime < sm_fBlackoutDuration)
	{
		const float alpha =
		    m_fTime < BLACK_TIME ? 1.0f : 1.0f - (m_fTime - BLACK_TIME) / (sm_fBlackoutDuration - BLACK_TIME);
		context.DrawFilledRectangle(0, 0, screen->GetWidth(), screen->GetHeight(), TGUIColour(0.0f, 0.0f, 0.0f, alpha));
	}
	return isHandled;
}

// Looks along the gun, which is a unit of its own.
void ATurretControlState::AttachScopeCamera()
{
	GetTurret()->ShowCameraAttachment();
	SetScopeCameraAttachPoint(GetTurret()->GetCameraUnit(), sm_sCameraLocatorName, true);
	SetState_View();
	GetScopeCamera()->SetHorizBoundAngle(-1.0f);
}
