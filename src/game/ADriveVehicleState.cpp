#include "game/ADriveVehicleState.h"

#include "game/ACameraManager.h"
#include "game/AFollowCamera.h"
#include "game/ASteer.h"
#include "game/AUnitStaff.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TInputInterface;
using Toshi::TMath;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(ADriveVehicleState)
JPOG_DEFINE_CLASS_COMMON(ADriveVehicleState, AFollowState)

namespace
{

constexpr int LEFT_STICK = 0x10019; // our names
constexpr int RIGHT_STICK = 0x1001A;

} // namespace

// It needs a vehicle.
TObject* TSTDCALL ADriveVehicleState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL ADriveVehicleState::CreateObjectInPlace(void*)
{
	return nullptr;
}

ADriveVehicleState::ADriveVehicleState(Toshi::TManagedPtr<AUnitProxy> vehicle)
    : AFollowState(vehicle), m_pVehicle(static_cast<AUnitStaff*>(vehicle->GetUnit()))
{
}

ADriveVehicleState::~ADriveVehicleState() = default;

bool ADriveVehicleState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	if (event->GetEventType() == TInputInterface::EVENT_AXIS_ABSOLUTE)
	{
		ASteer& steer = m_pVehicle->GetSteer();
		if (event->GetDoodad() == LEFT_STICK)
		{
			steer.Command_Translate(Toshi::TVector2(event->GetMagnitudeFloat(0), -event->GetMagnitudeFloat(1)));
			return true;
		}
		if (event->GetDoodad() == RIGHT_STICK)
		{
			steer.Command_Elevate(event->GetMagnitudeFloat(1));
			steer.Command_Rotate(event->GetMagnitudeFloat(0));
			return true;
		}
	}
	return AScrollingState::ProcessInput(event, map);
}

bool ADriveVehicleState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_OK)
		return true;
	if (command == AGUICommands::COMMAND_BACK)
		m_pVehicle->CmdRemoveUserControl();
	return AGameState::ProcessCommand(command, widget);
}

bool ADriveVehicleState::OnUpdate(float deltaTime)
{
	return AFollowState::OnUpdate(deltaTime);
}

void ADriveVehicleState::OnActivate()
{
	AFollowState::OnActivate();
	if (!m_pVehicle->CmdRequestUserControl())
	{
		RemoveSelf();
		return;
	}
	auto& camera = *static_cast<AFollowCamera*>(ACameraManager::GetCameraManager()->GetActiveCamera());
	camera.LockHorizAngle(-TMath::PI * 0.2f, TMath::PI * 0.2f, false);
	camera.LockVertAngle(0.0f, 0.0f);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
}

void ADriveVehicleState::OnDeactivate()
{
	AFollowState::OnDeactivate();
}

AUnitStaff* ADriveVehicleState::GetVehicle()
{
	return m_pVehicle;
}
