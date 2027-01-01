#include "game/APointerController.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AGUISystem.h"
#include "game/ATarget.h"
#include "game/UnitLink.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(APointerController, ATargetController)

APointerController::APointerController() = default;
APointerController::~APointerController() = default;

void APointerController::RequestTargetPosition(ATarget& target) const
{
	const Toshi::TGUIScreen& screen = *AGUISystem::GetGUISystem()->GetScreen();
	const TVector2 pointer(static_cast<float>(screen.GetPointerPositionX()),
	                       static_cast<float>(screen.GetPointerPositionY()));
	TVector2 pixel;
	ACamera::ConvertGuiScreenToRenderScreen(pointer, pixel);
	const ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
	TVector3 origin;
	TVector3 direction;
	jpog::ConvertScreenCoordsToWorldCoords(camera.GetPosition(), camera.GetOrientation(), pixel, origin, direction);
	target.SetTargetRay(origin, direction);
}
