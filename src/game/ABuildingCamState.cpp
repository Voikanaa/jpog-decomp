#include "game/ABuildingCamState.h"

#include "game/AConstants.h"
#include "game/AScopeCamera.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TObject;
using Commands = AGUICommands;

JPOG_DEFINE_ABSTRACT_CLASS(ABuildingCamState, AMiniGameState)

namespace
{

constexpr const char* SECTION = "UnitSpecific";

} // namespace

ABuildingCamState::ABuildingCamState(AUnit* owner) : AMiniGameState(owner)
{
}

ABuildingCamState::~ABuildingCamState() = default;

bool ABuildingCamState::ProcessCommand(Commands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command != Commands::COMMAND_NEXT_CAMERA_ANGLE)
		return AMiniGameState::ProcessCommand(command, widget);
	if (m_iNumCameras > 1)
	{
		m_iCamera = (m_iCamera + 1) % m_iNumCameras;
		SetScopeCameraAttachPoint(GetOwner(), GenerateLocatorName(), false);
		SetScopeZoomLevel(0.0f, false, false);
	}
	return true;
}

bool ABuildingCamState::OnUpdate(float deltaTime)
{
	AMiniGameState::OnUpdate(deltaTime);
	UpdateContextButtons();
	return true;
}

// Quirk `camera-start`: it always begins with the first camera, and the file's "StartCameraLocator" only changes which
// one is next.
void ABuildingCamState::OnInsertion()
{
	AMiniGameState::OnInsertion();
	SetTimeLeft(static_cast<float>(AConstants::GetIntConstant(AConstantTypes::MiniGameHuntStartTime)));
	SetScopeCameraAttachPoint(GetOwner(), GenerateLocatorName(), false);
	SetState(STATE_CAMERA);
	AUnitFactoryUnitType& type = *GetOwner()->GetTypeInfo();
	type.GetUnitAttribute(m_iNumCameras, "NumCameraLocators", SECTION);
	type.GetUnitAttribute(m_iCamera, "StartCameraLocator", SECTION);
}

void ABuildingCamState::OnActivate()
{
	AMiniGameState::OnActivate();
	AScopeCamera& camera = *GetScopeCamera();
	AUnitFactoryUnitType& type = *GetOwner()->GetTypeInfo();
	const auto setAngle = [&](const char* name, void (AScopeCamera::*set)(float))
	{
		float degrees = 0.0f;
		if (type.GetUnitAttribute(degrees, name, SECTION))
			(camera.*set)(static_cast<float>(static_cast<double>(TMath::PI) / 180.0 * degrees));
	};
	setAngle("CamAngleHoriz", &AScopeCamera::SetHorizBoundAngle);
	setAngle("CamAngleUp", &AScopeCamera::SetVertBoundAngleUp);
	setAngle("CamAngleDown", &AScopeCamera::SetVertBoundAngleDown);
	static_cast<AUnitBuilding*>(GetOwner())->SetBuildingClosed(true);
	UpdateContextButtons();
}

void ABuildingCamState::OnDeactivate()
{
	static_cast<AUnitBuilding*>(GetOwner())->SetBuildingClosed(false);
	AMiniGameState::OnDeactivate();
}

TCString ABuildingCamState::GenerateLocatorName()
{
	TCString name;
	name.Format("%s%i", "bld_camera", m_iCamera + 1);
	return name;
}

void ABuildingCamState::UpdateContextButtons()
{
	GetHUDState().SetContextCommands(Commands::COMMAND_CLOSE, Commands::COMMAND_NONE,
	                                 m_iNumCameras > 1 ? Commands::COMMAND_NEXT_CAMERA_ANGLE : Commands::COMMAND_NONE,
	                                 Commands::COMMAND_NONE);
}
