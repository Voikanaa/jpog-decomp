#include "game/AGameLoaderState.h"

#include "game/AGameController.h"
#include "game/AParkManager.h"
#include "game/ATerrainSelection.h"
#include "game/GameKernel.h"
#include "game/RenderLink.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AGameLoaderState, ARootState)

namespace
{

constexpr int TEXT_LOADING = 0x1801;

} // namespace

AGameLoaderState::AGameLoaderState(AGameController*& controller) : m_pController(controller)
{
}

AGameLoaderState::~AGameLoaderState() = default;

bool AGameLoaderState::OnUpdate(float deltaTime)
{
	const bool result = ARootState::OnUpdate(deltaTime);
	RemoveSelf(); // deletes this state
	return result;
}

void AGameLoaderState::OnInsertion()
{
	ARootState::OnInsertion();
	m_pController = static_cast<AGameController*>(
	    jpog::GetGameKernel()->GetScheduler()->CreateTask(AGameController::m_sClass, jpog::GetFirstUpdateTask()));
	jpog::ShowLoadingMessage(Toshi::TSystem::GetLocale()->Get(TEXT_LOADING));
	AGameController::SetInitialisePark(true);
	m_pController->Create();
	m_pController->GetParkManager();
	AParkManager::GetTerrainSelection()->Activate(false);
}

void AGameLoaderState::OnRemoval()
{
	ARootState::OnRemoval();
}

void AGameLoaderState::OnActivate()
{
	ARootState::OnActivate();
}

void AGameLoaderState::OnDeactivate()
{
	ARootState::OnDeactivate();
}
