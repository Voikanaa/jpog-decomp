#include "game/AFrontEndNewGameState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AGUIGameHUD.h"
#include "game/AMissionController.h"
#include "game/AMoviePlayer.h"
#include "game/AParkManager.h"
#include "game/ASimJPTerrainPreview.h"
#include "game/ASoundManager.h"
#include "game/ATreeManager.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/WeatherLink.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUISliderBar.h"
#include "simjpterrain/ASimJPHeightField.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

#include <array>
#include <cstddef>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TMath;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AFrontEndNewGameState, AFrontEndDialogState)

namespace
{

constexpr int RIGHT_STICK = 0x1001A;
constexpr int SOUND_WIND = 0x1E9;
constexpr int SOUND_GENERATE = 0xC;
constexpr const char* SITE_B_MISSION = "siteb.mis";

// What each position of the slider for the island's shape stands for, from many bays to a round island.
constexpr std::array SHAPES = {0.5f, 1.0f, 1.5f, 2.5f, 6.0f};

int GetShapePosition(float power)
{
	constexpr std::array LIMITS = {0.6f, 1.1f, 1.6f, 2.6f};
	int position = 0;
	for (const float limit : LIMITS)
		position += power >= limit;
	return position;
}

// The trees at each position of their slider.
struct Trees
{
	float clumpingPoints;
	float clumpingDistance;
	float chanceOutsideClump;
};
constexpr std::array TREES = {Trees{0.0f, 0.0f, 0.0f}, Trees{7.0f, 160.0f, 0.0f}, Trees{14.0f, 200.0f, 0.0f},
                              Trees{25.0f, 220.0f, 0.05f}};

float GetTreePosition(int clumpingPoints)
{
	const auto points = static_cast<float>(clumpingPoints);
	if (clumpingPoints <= 7)
		return points / 7.0f;
	if (clumpingPoints <= 14)
		return 1.0f + static_cast<float>(clumpingPoints - 7) / 7.0f;
	if (clumpingPoints < 25)
		return static_cast<float>(clumpingPoints - 14) / 10.0f + 2.0f;
	return 3.0f;
}

// An item of the difficulties' list.
class DifficultyItem : public PGUIItemData
{
public:
	int m_iDifficulty; // 0 is a game with cheats
};

} // namespace

AFrontEndNewGameState::AFrontEndNewGameState(bool isSiteB) : AFrontEndDialogState("FrontEndNewGame"), m_bSiteB(isSiteB)
{
}

AFrontEndNewGameState::~AFrontEndNewGameState() = default;

PGUISliderBar& AFrontEndNewGameState::SetUpSlider(const char* name, SliderListener& listener, SliderCallback callback,
                                                  float maximum, float step)
{
	auto& slider = static_cast<PGUISliderBar&>(*m_pDialog->FindNamedChild(name));
	listener.Connect(slider.GetValueEmitter(), this, callback, 0);
	slider.SetMinimumValue(0.0f);
	slider.SetMaximumValue(maximum);
	slider.SetStepValue(step);
	return slider;
}

void AFrontEndNewGameState::OnInsertion()
{
	if (Toshi::AMoviePlayer* movies = jpog::GetMoviePlayer())
		movies->ShutdownMoviePlayer();
	AFrontEndDialogState::OnInsertion();
	m_bTreesShown = true;
	m_fTime = 0.0f;
	m_pPreview = std::make_unique<ASimJPTerrainPreview>();
	m_pPreview->RenderSky(false);
	m_pDialog->SetPosition(0, 0);

	// The island is the last one that the player made, but with another seed.
	m_uiSeed = jpog::GetGameRandom().GetInt();
	m_fShapePower = ASimJPHeightField::sm_fDefaultIslandShapePower;
	m_uiMountains = static_cast<unsigned char>(ASimJPHeightField::sm_iDefaultNoOfMountains);
	m_uiRivers = static_cast<unsigned char>(ASimJPHeightField::sm_iDefaultNoOfRivers);
	m_uiRiverJoins = static_cast<unsigned char>(ASimJPHeightField::sm_iDefaultNoOfRiverJoins);
	m_iClumpingPoints = ATreeManager::sm_iDefaultNoOfClumpingPoints;
	m_iClumpingDistance = ATreeManager::sm_iDefaultClumpingDist;
	m_fChanceOutsideClump = ATreeManager::sm_fDefaultChanceOfTreesOutsideClump;
	m_fChanceOnFlatGround = ATreeManager::sm_fDefaultChanceOfTreesOnFlatGround;
	m_fChanceOnSteepGround = ATreeManager::sm_fDefaultChanceOfTreesOnSteepGround;
	m_fNoise = ATreeManager::sm_fDefaultNoise;
	m_fChanceHigh = ATreeManager::sm_fDefaultChanceOfAppearingHigh;

	auto& generate = static_cast<PGUIButton&>(*m_pDialog->FindNamedChild("Generate"));
	m_oGenerateListener.Connect(generate.GetActionEmitter(), this, OnGenerateEvent, 0);
	auto& start = static_cast<PGUIButton&>(*m_pDialog->FindNamedChild("Start"));
	m_oStartListener.Connect(start.GetActionEmitter(), this, OnStartEvent, 0);

	m_iLastShape = -1;
	m_iLastRivers = -1;
	m_iLastMountains = -1;
	SetUpSlider("TerrainParam", m_oTerrainListener, OnTerrainParamChange, 4.0f, 1.0f)
	    .SetCurrentValue(static_cast<float>(GetShapePosition(m_fShapePower)));
	const float trees = GetTreePosition(m_iClumpingPoints);
	SetUpSlider("TreeParam", m_oTreeListener, OnTreeParamChange, 3.0f, 1.0f).SetCurrentValue(trees);
	RecalcTreesFromSliderVal(trees);
	SetUpSlider("RiverParam", m_oRiverListener, OnRiverParamChange, 5.0f, 1.0f)
	    .SetCurrentValue(static_cast<float>(m_uiRivers));
	SetUpSlider("MountainParam", m_oMountainListener, OnMountainParamChange, 10.0f, 2.0f)
	    .SetCurrentValue(static_cast<float>(m_uiMountains));

	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_GENERATE,
	                                 AGUICommands::COMMAND_START, AGUICommands::COMMAND_NONE);
	GetHUDState().ClearBackgroundPicture();
	m_bInitialized = true;
	GenerateTerrain();
	ShowTrees(m_bTreesShown);
}

void AFrontEndNewGameState::OnRemoval()
{
	m_oGenerateListener.Disconnect();
	m_oStartListener.Disconnect();
	m_oTerrainListener.Disconnect();
	m_oTreeListener.Disconnect();
	m_oRiverListener.Disconnect();
	m_oMountainListener.Disconnect();
	SetDefaultGenerationValuesFromCurrent();
	AFrontEndDialogState::OnRemoval();
}

void AFrontEndNewGameState::OnActivate()
{
	m_pPreview->RenderSky(true);
	AFrontEndDialogState::OnActivate();
	m_oFocusListener.Connect(m_pDialog->GetScreen()->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	jpog::SetRenderBackground(0, 60, 80);
	if (!m_bSiteB)
		ASoundManager::GetInstance()->PlaySound(SOUND_WIND, 2, 1.0f);
}

void AFrontEndNewGameState::OnDeactivate()
{
	m_oFocusListener.Disconnect();
	ASoundManager::GetInstance()->StopVoice();
	jpog::SetRenderBackground(0, 0, 0);
	AFrontEndDialogState::OnDeactivate();
}

bool AFrontEndNewGameState::OnUpdate(float deltaTime)
{
	m_fTime += deltaTime;
	m_pPreview->Update(deltaTime);
	return AFrontEndDialogState::OnUpdate(deltaTime);
}

void AFrontEndNewGameState::Render()
{
	m_pPreview->Render();
}

bool AFrontEndNewGameState::HasInitialized()
{
	return m_bInitialized;
}

void AFrontEndNewGameState::SetSiteB(bool isSiteB)
{
	m_bSiteB = isSiteB;
}

bool AFrontEndNewGameState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	constexpr float DEAD_ZONE = 0.2f;
	if (event->GetEventType() != Toshi::TInputInterface::EVENT_AXIS_ABSOLUTE || event->GetDoodad() != RIGHT_STICK)
		return AFrontEndDialogState::ProcessInput(event, map);
	const float amount = event->GetMagnitudeFloat(0);
	if (TMath::Abs(amount) > DEAD_ZONE)
		m_pPreview->RotateIsland(false); // until there is another island
	m_pPreview->GetCamera()->InputRotateRight(amount * jpog::GetGameKernel()->GetSystemTimer()->GetDelta());
	return true;
}

bool AFrontEndNewGameState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_GENERATE)
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_GENERATE);
		m_uiSeed = jpog::GetGameRandom().GetInt();
		m_pPreview->SetSeed(m_uiSeed);
		GenerateTerrain();
	}
	else if (command == AGUICommands::COMMAND_START)
	{
		jpog::ResetForNewGame();
		if (m_bSiteB)
		{
			AMissionController& missions = *AMissionController::GetInstance();
			missions.SetCurrentMission(missions.FindMissionForFilename(TCString(SITE_B_MISSION)));
			ACamera& camera = *jpog::GetCameraManager()->GetActiveCamera();
			camera.StopAllInterpolations();
			camera.SetFocalPoint(Toshi::TVector3(500.0f, 0.0f, 500.0f), false);
		}
		SetDefaultGenerationValuesFromCurrent();
		AParkManager::s_eIslandCreationType = AParkManager::ISLAND_CREATION{};
		jpog::SetNewPark(true);
		m_pPreview.reset(); // its memory is for the park
		TransferControl(jpog::CreateDefaultState());
		return true;
	}
	return AFrontEndDialogState::ProcessCommand(command, widget);
}

bool TSTDCALL AFrontEndNewGameState::OnFocusChange(AFrontEndNewGameState* state, Toshi::TGUIScreen*,
                                                   Toshi::TGUIFocusChangeEvent*)
{
	state->m_bTreesShown = true;
	state->ShowTrees(true);
	return true;
}

bool TSTDCALL AFrontEndNewGameState::OnStartEvent(AFrontEndNewGameState* state, PGUIButton*, Toshi::TGUIActionEvent*)
{
	state->ProcessCommand(AGUICommands::COMMAND_START, nullptr);
	return true;
}

bool TSTDCALL AFrontEndNewGameState::OnGenerateEvent(AFrontEndNewGameState* state, PGUIButton*, Toshi::TGUIActionEvent*)
{
	state->ProcessCommand(AGUICommands::COMMAND_GENERATE, nullptr);
	return true;
}

bool TSTDCALL AFrontEndNewGameState::OnTerrainParamChange(AFrontEndNewGameState* state, PGUISliderBar*,
                                                          Toshi::TGUIValueChangeEvent* event)
{
	const int position = event->GetInteger();
	if (position == state->m_iLastShape)
		return true;
	state->m_iLastShape = position;
	if (position >= 0 && position < static_cast<int>(SHAPES.size()))
	{
		state->m_fShapePower = SHAPES[static_cast<std::size_t>(position)];
		state->m_pPreview->SetIslandShape(state->m_fShapePower);
	}
	state->GenerateTerrain();
	return true;
}

bool TSTDCALL AFrontEndNewGameState::OnTreeParamChange(AFrontEndNewGameState* state, PGUISliderBar*,
                                                       Toshi::TGUIValueChangeEvent* event)
{
	state->RecalcTreesFromSliderVal(event->GetFloat());
	return true;
}

bool TSTDCALL AFrontEndNewGameState::OnRiverParamChange(AFrontEndNewGameState* state, PGUISliderBar*,
                                                        Toshi::TGUIValueChangeEvent* event)
{
	const int count = event->GetInteger();
	if (count == state->m_iLastRivers)
		return true;
	state->m_iLastRivers = count;
	if (count != -1)
	{
		// The original has 255 joins when there are no rivers, which makes no difference.
		state->m_uiRivers = static_cast<unsigned char>(count);
		state->m_uiRiverJoins = static_cast<unsigned char>(count - 1);
		state->m_pPreview->SetRivers(state->m_uiRivers, state->m_uiRiverJoins);
	}
	state->GenerateTerrain();
	return true;
}

bool TSTDCALL AFrontEndNewGameState::OnMountainParamChange(AFrontEndNewGameState* state, PGUISliderBar*,
                                                           Toshi::TGUIValueChangeEvent* event)
{
	const int count = event->GetInteger();
	if (count == state->m_iLastMountains)
		return true;
	state->m_iLastMountains = count;
	if (count != -1)
	{
		state->m_uiMountains = static_cast<unsigned char>(count);
		state->m_pPreview->SetMountains(state->m_uiMountains);
	}
	state->GenerateTerrain();
	return true;
}

bool TSTDCALL AFrontEndNewGameState::OnDifficultyParamChange(AFrontEndNewGameState*, PGUIListBox*,
                                                             Toshi::PGUIItemChangeEvent* event)
{
	jpog::SetCheatMode(static_cast<DifficultyItem*>(event->m_pItem)->m_iDifficulty == 0);
	return true;
}

void AFrontEndNewGameState::RecalcTreesFromSliderVal(float value)
{
	constexpr float LAST_POSITION = 3.9f; // the slider only goes to 3
	const int position = static_cast<int>(value);
	if (position <= 0)
	{
		m_iClumpingPoints = static_cast<int>(7.0f * value);
		m_iClumpingDistance = static_cast<int>(160.0f * value);
		m_fChanceOutsideClump = 0.0f;
		m_fChanceOnFlatGround = value;
	}
	else
	{
		const Trees& from = TREES[position < 2 ? 1 : 2];
		const Trees& to = TREES[position < 2 ? 2 : 3];
		const float share = value < LAST_POSITION ? value - (position < 2 ? 1.0f : 2.0f) : 1.0f;
		m_iClumpingPoints = static_cast<int>(TMath::LERP(from.clumpingPoints, to.clumpingPoints, share));
		m_iClumpingDistance = static_cast<int>(TMath::LERP(from.clumpingDistance, to.clumpingDistance, share));
		m_fChanceOutsideClump = to.chanceOutsideClump * share;
		m_fChanceOnFlatGround = 1.0f;
	}
	// The original also calculates these three, and then sets them to 0.
	m_fNoise = 0.0f;
	m_fChanceHigh = 0.0f;
	m_fChanceOnSteepGround = 0.0f;
	m_pPreview->SetTrees(m_iClumpingPoints, m_iClumpingDistance, m_fChanceOutsideClump, m_fChanceOnFlatGround,
	                     m_fChanceOnSteepGround, m_fNoise, m_fChanceHigh);
	GenerateTrees();
	GenTextureFromTerrain(true);
}

void AFrontEndNewGameState::SetDefaultGenerationValuesFromCurrent()
{
	ASimJPHeightField::sm_uiDefaultSeed = m_uiSeed;
	ASimJPHeightField::sm_fDefaultIslandShapePower = m_fShapePower;
	ASimJPHeightField::sm_iDefaultNoOfMountains = m_uiMountains;
	ASimJPHeightField::sm_iDefaultNoOfRivers = m_uiRivers;
	ASimJPHeightField::sm_iDefaultNoOfRiverJoins = m_uiRiverJoins;
	ATreeManager::sm_iDefaultNoOfClumpingPoints = m_iClumpingPoints;
	ATreeManager::sm_iDefaultClumpingDist = m_iClumpingDistance;
	ATreeManager::sm_fDefaultChanceOfTreesOutsideClump = m_fChanceOutsideClump;
	ATreeManager::sm_fDefaultChanceOfTreesOnFlatGround = m_fChanceOnFlatGround;
	ATreeManager::sm_fDefaultChanceOfTreesOnSteepGround = m_fChanceOnSteepGround;
	ATreeManager::sm_fDefaultNoise = m_fNoise;
	ATreeManager::sm_fDefaultChanceOfAppearingHigh = m_fChanceHigh;
}

void AFrontEndNewGameState::ShowTrees(bool isShown)
{
	m_pPreview->ShowTrees(isShown);
}

void AFrontEndNewGameState::GenTextureFromTerrain(bool isShown)
{
	m_pPreview->GenTextureFromTerrain(isShown);
}

void AFrontEndNewGameState::GenerateTrees()
{
	if (!m_bInitialized)
		return;
	m_pPreview->RotateIsland(true);
	m_pPreview->GenerateTrees();
}

void AFrontEndNewGameState::GenerateTerrain()
{
	if (!m_bInitialized)
		return;
	m_pPreview->RotateIsland(true);
	m_pPreview->GenerateTerrain();
}
