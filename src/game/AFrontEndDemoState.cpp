#include "game/AFrontEndDemoState.h"

#include "game/AAnimationSystem.h"
#include "game/AModelRepos.h"
#include "game/AParticleSystem.h"
#include "game/ParkState.h"
#include "game/RenderLink.h"
#include "game/UnitLink.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AFrontEndDemoState, AFrontEndState)

namespace
{

constexpr int IMAGE_COUNT = 11;
constexpr int FIRST_SHORT_IMAGE = 2;
constexpr float SHORT_TIME = 3.5f;

} // namespace

float AFrontEndDemoState::sm_fDisplayTime = 10.0f;
TCString AFrontEndDemoState::sm_asImageNames[IMAGE_COUNT] = {
    "Data/Matlibs/bkg_demo1.tml", "Data/Matlibs/bkg_demo2.tml",  "Data/Matlibs/bkg_demo3.tml",
    "Data/Matlibs/bkg_demo4.tml", "Data/Matlibs/bkg_demo9.tml",  "Data/Matlibs/bkg_demo6.tml",
    "Data/Matlibs/bkg_demo7.tml", "Data/Matlibs/bkg_demo8.tml",  "Data/Matlibs/bkg_demo10.tml",
    "Data/Matlibs/bkg_demo5.tml", "Data/Matlibs/bkg_demo11.tml",
};

AFrontEndDemoState::AFrontEndDemoState()
{
	SetAllowExit(false);
}

AFrontEndDemoState::~AFrontEndDemoState() = default;

bool AFrontEndDemoState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_CANCEL:
		RemoveSelf();
		return true;
	case AGUICommands::COMMAND_SELECT:
	case AGUICommands::COMMAND_SELECTION_HELP:
		if (!ShowNextImage())
			RemoveSelf();
		return true;
	default:
		return ARootState::ProcessCommand(command, widget);
	}
}

bool AFrontEndDemoState::OnUpdate(float deltaTime)
{
	const float time = m_fTime + deltaTime;
	if (time <= sm_fDisplayTime)
		m_fTime = time;
	else if (!ShowNextImage())
	{
		RemoveSelf(); // deletes this state
		return true;
	}
	return ARootState::OnUpdate(deltaTime);
}

// Quirk `demo-short-time`: the shorter time stays, also for the first two pictures of the next state of this kind.
bool AFrontEndDemoState::ShowNextImage()
{
	++m_iImage;
	m_fTime = 0.0f;
	if (m_iImage >= IMAGE_COUNT)
		return false;
	if (m_iImage >= FIRST_SHORT_IMAGE)
		sm_fDisplayTime = SHORT_TIME;
	ShowImage();
	return true;
}

void AFrontEndDemoState::ShowImage()
{
	GetHUDState().ClearBackgroundPicture();
	GetHUDState().SetBackgroundMatLib(sm_asImageNames[m_iImage].GetString(0));
}

void AFrontEndDemoState::OnInsertion()
{
	AFrontEndState::OnInsertion();
	ShowImage();
}

void AFrontEndDemoState::OnRemoval()
{
	jpog::GetParticleSystem()->DestroyModels();
	jpog::GetAnimationSystem()->GetModelRepos()->UnloadAllModels();
	jpog::QuitGame();
	AFrontEndState::OnRemoval();
}

void AFrontEndDemoState::OnActivate()
{
	ARootState::OnActivate();
}

void AFrontEndDemoState::OnDeactivate()
{
	ARootState::OnDeactivate();
}
