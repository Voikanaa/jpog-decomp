#include "game/AGameController.h"

#include "game/ACameraManager.h"
#include "game/ACheatActivator.h"
#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/ADefaultState.h"
#include "game/AFeatureInfo.h"
#include "game/AFloraPlacementState.h"
#include "game/AGUIMenu.h"
#include "game/AGUISystem.h"
#include "game/ALocale.h"
#include "game/AMessagePopupState.h"
#include "game/AMissionController.h"
#include "game/AMoviePlayer.h"
#include "game/AMoviePlayingState.h"
#include "game/AOptionLogic.h"
#include "game/AOptions.h"
#include "game/APPMHandler.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/AParticleSystem.h"
#include "game/APlayerInfo.h"
#include "game/APointerController.h"
#include "game/ARoadNetwork.h"
#include "game/ARootStateController.h"
#include "game/ASample.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/ATreeManager.h"
#include "game/AUnitManager.h"
#include "game/AWallManager.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TTextureResource.h"

#include <iterator>
#include <string>
#include <vector>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TFile;
using Toshi::TJPShadowFudgeNode;
using Toshi::TLightingNode;
using Toshi::TMatrix44;
using Toshi::TObject;
using Toshi::TRenderInterface;
using Toshi::TSystem;
using Toshi::TTask;
using Toshi::TTextureResource;
using Toshi::TVector3;
using Toshi::TVector4;

JPOG_DEFINE_CLASS(AGameController, TTask)

bool AGameController::sm_bInitializePark = true;

// Nothing uses them.
const TCString AGameController::sm_saMovieNames[] = {
    TCString("commence_game"),     TCString("open_park"),           TCString("first_bday"),
    TCString("visitor_fatality"),  TCString("financial_shortfall"), TCString("one_star_rating"),
    TCString("three_star_rating"), TCString("game_over_victory"),   TCString("game_over_defeat"),
    TCString("storm_warning"),
};

namespace
{

// The names of the textures, whose numbers are also those of the materials.
constexpr const char* TEXTURE_NAMES[] = {"path2",    "pathdirt", "buildcur", "buildarr", "roadplc1", "waypoint",
                                         "blood",    "road1",    "road2",    "terrtory", "marea",    "terrcur",
                                         "dinomove", "tercircl", "tersquar", "delete",   "treepl_d"};
constexpr const char* TEXTURE_FOLDER = "Data/Terrain/Textures/";
constexpr unsigned int TEXTURE_FLAG_PPM = 0x20; // the colours are in the order of the file
constexpr int BLEND_ALPHA = 1;
TTextureResource* s_apTextures[std::size(TEXTURE_NAMES)] = {};

constexpr int FIRST_DINOSAUR_LIBRARY = 0x10; // material libraries
constexpr int LAST_DINOSAUR_LIBRARY = 0x18;

constexpr float DIAGONAL = 0.70710677f;
constexpr float CURSOR_AMBIENT = 0.71f; // of the colour of what can or can't be built

constexpr int TEXT_HEADING = 0x1093;
constexpr int TEXT_FATALITY = 0x108F;
constexpr int TEXT_MONEY_WARNING = 0x1090; // with a month and a year
constexpr int TEXT_PARK_OPENED = 0x1094;
constexpr int VOICE_FATALITY = 0x1E8;
constexpr int VOICE_MONEY_WARNING = 0x1E6;
constexpr int VOICE_PARK_OPENED = 0x1EA;
constexpr float POPUP_SECONDS = 60.0f;
constexpr int MONTHS_OF_QUARTER = 3;
constexpr int MONTHS_OF_YEAR = 12;

// The message that the next update shows.
struct Popup
{
	bool isQueued = false;
	bool isWaiting = true; // until the player is back in the park
	int voice = 0;
	Toshi::TLString heading;
	Toshi::TLString message;
};

Popup& GetPopup()
{
	static Popup popup;
	return popup;
}

template <class Task> Task* CreateTask(TTask* parent)
{
	return static_cast<Task*>(jpog::GetGameKernel()->GetScheduler()->CreateTask(Task::m_sClass, parent));
}

template <class Part> const char* GetPartName(const Part& part)
{
	return part.GetClass().GetName();
}

// The light comes from one side, as the first row of both matrices says.
void SetDirectionalLight(TLightingNode& node, const TVector3& colour)
{
	const TMatrix44 direction(0.0f, -DIAGONAL, DIAGONAL, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	                          0.0f, 0.0f, 0.0f);
	const TMatrix44 colours(colour.x, colour.y, colour.z, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	                        0.0f, 0.0f, 0.0f);
	node.SetLightDirectionMatrix(direction);
	node.SetLightColourMatrix(colours);
}

void SetVisible(Toshi::TSceneObject& object, bool isVisible)
{
	constexpr unsigned int FLAG = Toshi::TSceneObject::FLAG_VISIBLE;
	object.SetFlags(isVisible ? object.GetFlags() | FLAG : object.GetFlags() & ~FLAG);
}

void Flush(int count)
{
	for (int i = 0; i < count; ++i)
		jpog::GetRenderInterface()->FlushDyingResources();
}

// Whether to use the pictures with 32 bits for each pixel, and not the smaller DDS files.
bool IsFullQuality()
{
	int depth = 0;
	AOptions::GetOptions()->GetOption("ScreenDepth", depth);
	AOptionLogic::LMH quality = AOptionLogic::LMH_LOW;
	AOptionLogic().GetOption(AOptionLogic::OPTION_TEXTUREQUALITY, quality);
	return jpog::GetRenderInterface()->Supports32BitTextures() && depth != 16 && quality == AOptionLogic::LMH_HIGH;
}

TTextureResource* LoadTextureFile(Toshi::TTextureFactory& factory, const std::string& name)
{
	TFile* file = TFile::Create(TCString(name.c_str()), 1);
	if (file == nullptr)
		return nullptr;
	std::vector<unsigned char> data(static_cast<std::size_t>(file->GetSize()));
	file->Read(data.data(), static_cast<int>(data.size()));
	TFile::Destroy(file);
	return factory.CreateTextureFromMemory(data.data(), static_cast<unsigned int>(data.size()), 0, 0, 0);
}

TTextureResource* LoadPicture(Toshi::TTextureFactory& factory, const std::string& name)
{
	APPMHandler picture;
	if (!picture.Load(name.c_str())) // the original goes on without the picture's data
		return nullptr;
	std::vector<unsigned char> pixels = picture.GetPixels();
	return factory.CreateTextureFromMemory(pixels.data(), static_cast<unsigned int>(pixels.size()), TEXTURE_FLAG_PPM,
	                                       picture.GetWidth(), picture.GetHeight());
}

bool TSTDCALL Deselect(PGUIMenuTreeItem* item, void*)
{
	constexpr unsigned int STATE_SELECTED = 0x10;
	item->RemoveState(STATE_SELECTED);
	return true;
}

} // namespace

AGameController::AGameController()
{
	GetPopup().isQueued = false;
	GetPopup().isWaiting = true;
	m_pPointerController = CreateTask<APointerController>(this);
	m_pUnitManager = CreateTask<AUnitManager>(this);
	m_pParkManager = CreateTask<AParkManager>(this);
	m_pTarget = CreateTask<ATarget>(this);
	m_pCheatActivator = new ACheatActivator();
}

AGameController::~AGameController()
{
	GetPopup().heading = Toshi::TLString();
	GetPopup().message = Toshi::TLString();
}

void AGameController::OnActivate()
{
	for (TTask* task : {m_pPointerController, static_cast<TTask*>(m_pUnitManager), static_cast<TTask*>(m_pParkManager),
	                    static_cast<TTask*>(m_pTarget)})
		task->Activate(true);
	TTask::OnActivate();
}

void AGameController::OnDeactivate()
{
	for (TTask* task : {m_pPointerController, static_cast<TTask*>(m_pUnitManager), static_cast<TTask*>(m_pParkManager),
	                    static_cast<TTask*>(m_pTarget)})
		task->Activate(false);
	TTask::OnDeactivate();
}

bool AGameController::OnCreate()
{
	m_bParkVisible = false;
	Toshi::TGUIScreen& screen = *jpog::GetGUIScreen();
	screen.SetPointerVisible(false);
	jpog::IncrementLoadingProgress(1.0f);
	jpog::IncrementLoadingProgress(1.0f);

	TRenderInterface& renderer = *jpog::GetRenderInterface();
	Toshi::TResource* scene = renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE);
	for (int i = 0; i < SCENEGRAPHMODELGROUP_COUNT; ++i)
	{
		m_apLights[i] = static_cast<TLightingNode*>(renderer.CreateResource(&TLightingNode::m_sClass, nullptr, scene));
		SetDirectionalLight(*m_apLights[i], TVector3(1.0f, 1.0f, 1.0f));
		SetVisible(*m_apLights[i], false);
		m_apShadowNodes[i] = static_cast<TJPShadowFudgeNode*>(
		    renderer.CreateResource(&TJPShadowFudgeNode::m_sClass, nullptr, m_apLights[i]));
	}

	const TVector3& valid = ATerrainSelection::sm_vValidCol;
	const TVector3& invalid = ATerrainSelection::sm_vInvalidCol;
	constexpr int GROUP_GREEN = 5; // our names
	constexpr int GROUP_RED = 6;
	constexpr int GROUP_LAST = 10;
	for (const int group : {static_cast<int>(jpog::LIGHTS_MODELS), static_cast<int>(jpog::LIGHTS_DINOSAURS),
	                        static_cast<int>(jpog::LIGHTS_TREES), static_cast<int>(jpog::LIGHTS_GROUND)})
		m_apLights[group]->SetAmbientColour(0.27f, 0.27f, 0.27f);
	m_apLights[jpog::LIGHTS_VALID]->SetAmbientColour(valid.x * CURSOR_AMBIENT, valid.y * CURSOR_AMBIENT,
	                                                 valid.z * CURSOR_AMBIENT);
	m_apLights[jpog::LIGHTS_INVALID]->SetAmbientColour(invalid.x * CURSOR_AMBIENT, invalid.y * CURSOR_AMBIENT,
	                                                   invalid.z * CURSOR_AMBIENT);
	m_apLights[GROUP_GREEN]->SetAmbientColour(0.14f, 0.39f, 0.13f);
	m_apLights[GROUP_RED]->SetAmbientColour(0.8f, 0.3f, 0.3f);
	m_apLights[jpog::LIGHTS_PREVIEW]->SetAmbientColour(0.3f, 0.3f, 0.9f);
	m_apLights[GROUP_LAST]->SetAmbientColour(0.8f, 0.8f, 0.8f);
	SetAlphaUnitAmbient(0.27f, 0.27f, 0.27f);
	SetDirectionalLight(*m_apLights[jpog::LIGHTS_VALID], valid);
	SetDirectionalLight(*m_apLights[jpog::LIGHTS_INVALID], invalid);
	SetDirectionalLight(*m_apLights[GROUP_GREEN], TVector3(0.24f, 0.59f, 0.21f));
	SetDirectionalLight(*m_apLights[GROUP_RED], TVector3(0.9f, 0.4f, 0.4f));
	SetDirectionalLight(*m_apLights[jpog::LIGHTS_PREVIEW], TVector3(0.3f, 0.3f, 0.9f));

	LoadTextures();
	jpog::IncrementLoadingProgress(1.0f);
	m_pUnitManager->Create();
	AGUISystem::GetGUISystem()->GetMenu()->ResolveUnits();
	m_pPointerController->Create();
	jpog::IncrementLoadingProgress(1.0f);
	m_pParkManager->Create();
	m_pTarget->Create();
	UseCameraManagerAsTarget(false);
	AMissionController::GetInstance()->StartCurrentMission(false);
	screen.SetPointerPosition(screen.GetWidth() / 2, screen.GetHeight() / 2);
	screen.SetPointerVisible(true);
	return TTask::OnCreate();
}

void AGameController::OnDestroy()
{
	for (int i = 0; i < SCENEGRAPHMODELGROUP_COUNT; ++i)
	{
		if (m_apLights[i])
			m_apLights[i]->DestroyResource();
		if (m_apShadowNodes[i])
			m_apShadowNodes[i]->DestroyResource();
	}
	UnloadTextures();
	delete m_pCheatActivator;
	m_pCheatActivator = nullptr;
}

// The original also looks at the movies that wait, but QueueMovie never adds any.
bool AGameController::OnUpdate(float deltaTime)
{
	Popup& popup = GetPopup();
	if (popup.isQueued)
	{
		ARootState& state = jpog::GetRootStateController().GetCurrentGameState();
		if (!popup.isWaiting || state.IsExactly(ADefaultState::m_sClass))
		{
			popup.isQueued = false;
			ASoundManager::GetInstance()->PlaySound(popup.voice);
			state.TransferControl(new AMessagePopupState(popup.heading, popup.message, true, AGUICommands::COMMAND_OK,
			                                             AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
			                                             AGUICommands::COMMAND_NONE, true, POPUP_SECONDS));
		}
	}
	return TTask::OnUpdate(deltaTime);
}

void AGameController::SetAlphaUnitAmbient(float red, float green, float blue)
{
	const auto clip = [](float value) { return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value; };
	m_apLights[jpog::LIGHTS_BRIGHT]->SetAmbientColour(clip(red), clip(green), clip(blue));
}

bool AGameController::Serialise(ASaveData& data)
{
	m_pUnitManager->SerialiseUID(data);
	data.StartSubSection(GetPartName(*m_pParkManager));
	m_pParkManager->Serialise(data);
	data.EndSubSection(GetPartName(*m_pParkManager));
	ACameraManager& cameras = *jpog::GetCameraManager();
	data.StartSubSection(GetPartName(cameras));
	cameras.Serialise(data);
	data.EndSubSection(GetPartName(cameras));
	data.StartSubSection(GetPartName(*m_pUnitManager));
	m_pUnitManager->Serialise(data);
	data.EndSubSection(GetPartName(*m_pUnitManager));
	return true;
}

bool AGameController::Deserialise(ASaveData& data)
{
	if (m_pCheatActivator)
		m_pCheatActivator->ResetActiveCheats();
	AParkManager::GetWallManager()->DestroyAllUnits();
	m_pUnitManager->DestroyAllUnits();
	FlushDinosaurModelsEvent event;
	m_oFlushDinosaurModelsEmitter.Throw(&event);
	Flush(3);
	AParkManager::GetDNAManager()->GetDinoList()->UnloadAllModels();
	Flush(3);
	for (int library = FIRST_DINOSAUR_LIBRARY; library <= LAST_DINOSAUR_LIBRARY; ++library)
	{
		if (jpog::IsLoadedMaterialLibrary(library))
			jpog::UnloadMaterialLibrary(library);
	}

	m_pUnitManager->DeserialiseUID(data);
	jpog::IncrementLoadingProgress(1.0f);
	data.StartSubSection(GetPartName(*m_pParkManager));
	m_pParkManager->Deserialise(data);
	data.EndSubSection(GetPartName(*m_pParkManager));
	ACameraManager& cameras = *jpog::GetCameraManager();
	data.StartSubSection(GetPartName(cameras));
	cameras.Deserialise(data);
	data.EndSubSection(GetPartName(cameras));
	jpog::IncrementLoadingProgress(1.0f);
	data.StartSubSection(GetPartName(*m_pUnitManager));
	m_pUnitManager->Deserialise(data);
	data.EndSubSection(GetPartName(*m_pUnitManager));
	AParkManager::GetRoadNetwork()->PostDeserialise();
	AParkManager::GetTerrain()->Precache();
	return true;
}

void AGameController::SetParkVisible(bool isVisible)
{
	m_bParkVisible = isVisible;
	if (!isVisible)
	{
		const Toshi::THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
		AParkManager::GetTreeManager()->ResetCacheRegion(0, 0, field.GetFieldSizeX() - 1, field.GetFieldSizeZ() - 1,
		                                                 false);
	}
	for (TLightingNode* lights : m_apLights)
		SetVisible(*lights, isVisible);
}

void AGameController::UseCameraManagerAsTarget(bool isUsed)
{
	if (isUsed)
		m_pTarget->SetTargetController(*jpog::GetCameraManager());
	else
		m_pTarget->SetTargetController(*static_cast<APointerController*>(m_pPointerController));
}

void AGameController::ResetForNewGame()
{
	jpog::ResetForNewGame(this);
}

void jpog::ResetForNewGame(AGameController* controller)
{
	GetFeatureInfo().ClearAll();
	ASoundManager::ResetPause();
	ASample::EndVoice();
	if (controller)
	{
		controller->EnableGameSystems(~0u);
		if (AParkManager* park = controller->GetParkManager())
		{
			AParkManager::GetParkEventSystem()->RemoveAllEvents();
			park->ResetResearchManager();
		}
	}
	AFloraPlacementState::ResetPlacedFlag();
	AWallManager::ClearUpgradeFlag();
	GetFeatureInfo().SetFeatureAllowed(TSystem::GetCStringPool()->Get("AHeadOfficeObjectivesDialog"), false);
	AMissionController::GetInstance()->ClearFossilGrounds();
	AMissionController::GetInstance()->EndCurrentMission();
	AGUISystem* gui = AGUISystem::GetGUISystem();
	gui->UnlockHintMessage();
	gui->GetMenu()->RecurseTree(nullptr, nullptr, Deselect, nullptr);
	GetParticleSystem()->CreateModels();
}

void AGameController::QueueGameEventPopup(GAME_EVENT_POPUP event, bool isImmediate)
{
	Popup& popup = GetPopup();
	Toshi::TLocale& locale = *TSystem::GetLocale();
	switch (event)
	{
	case POPUP_FATALITY:
		popup.message = locale.Get(TEXT_FATALITY);
		popup.heading = locale.Get(TEXT_HEADING);
		popup.voice = VOICE_FATALITY;
		AParkManager::GetParkManager()->SetRecievedVisitorWarning();
		break;
	case POPUP_PARK_OPENED:
		popup.message = locale.Get(TEXT_PARK_OPENED);
		popup.heading = locale.Get(TEXT_HEADING);
		popup.voice = VOICE_PARK_OPENED;
		break;
	case POPUP_MONEY_WARNING:
	{
		popup.heading = locale.Get(TEXT_HEADING);
		popup.voice = VOICE_MONEY_WARNING;
		AParkManager::GetPlayerInfo()->CheatGiveMoney(AConstants::GetIntConstant(AConstantTypes::ParkMoneyWarningGift));
		// Until the end of the next quarter.
		const AParkTime& time = *AParkManager::GetParkTime();
		const int month = static_cast<int>(time.GetCalanderMonth()) + MONTHS_OF_QUARTER;
		const int year = static_cast<int>(time.GetCalanderYear()) + month / MONTHS_OF_YEAR;
		popup.message = ALocale::FormatTags(locale.Get(TEXT_MONEY_WARNING),
		                                    PPropertyValue(ALocale::GetMonthNameLong(month % MONTHS_OF_YEAR)),
		                                    PPropertyValue(year));
		break;
	}
	}
	popup.isWaiting = !isImmediate;
	popup.isQueued = true;
}

bool AGameController::PlayMovieAux(MOVIE movie, const char* name, ARootState* next, bool isInGame)
{
	if (Toshi::AMoviePlayer* player = jpog::GetMoviePlayer())
		player->StopMovie();
	auto* state = new AMoviePlayingState(movie, name, nullptr, false, next, false);
	state->SetInGame(isInGame);
	jpog::GetRootStateController().TransferControl(state);
	return true;
}

bool AGameController::PlayMovieInGame(const char* name)
{
	return PlayMovieAux(MOVIE_NONE, name, nullptr, true);
}

bool AGameController::PlayMovieExplicit(const char* name, ARootState* next)
{
	return PlayMovieAux(MOVIE_NONE, name, next, false);
}

bool AGameController::PlayMovie(MOVIE, ARootState*)
{
	return false;
}

void AGameController::QueueMovie(MOVIE, float, bool, float)
{
}

void AGameController::MovieFinished(MOVIE movie)
{
	MovieFinishedEvent event{movie};
	m_oMovieFinishedEmitter.Throw(&event);
}

void AGameController::LoadTextures()
{
	TRenderInterface& renderer = *jpog::GetRenderInterface();
	auto& factory =
	    static_cast<Toshi::TTextureFactory&>(*renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY));
	const bool isFullQuality = IsFullQuality();
	for (std::size_t i = 0; i < std::size(TEXTURE_NAMES); ++i)
	{
		const std::string name = std::string(TEXTURE_FOLDER) + TEXTURE_NAMES[i];
		s_apTextures[i] = isFullQuality ? LoadPicture(factory, name + ".ppm") : LoadTextureFile(factory, name + ".dds");
		if (s_apTextures[i] == nullptr)
			s_apTextures[i] = renderer.GetInvalidTexture();
	}

	auto& shader = static_cast<Toshi::TSysShader&>(*renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS));
	const auto createMaterial = [&shader](TTextureResource* texture)
	{
		Toshi::TSysMaterial* material = shader.CreateMaterial(nullptr);
		material->Create(BLEND_ALPHA);
		material->m_apTextures[0] = texture;
		return material;
	};
	for (int i = 0; i < TEXTURE_COUNT; ++i)
		m_apMaterials[i] = createMaterial(s_apTextures[i]);
	m_pInvalidRoadMaterial = createMaterial(s_apTextures[0]);
	const TVector4& ambient = m_apLights[jpog::LIGHTS_INVALID]->GetAmbientColour();
	m_pInvalidRoadMaterial->m_afColour[0] = ambient.x;
	m_pInvalidRoadMaterial->m_afColour[1] = ambient.y;
	m_pInvalidRoadMaterial->m_afColour[2] = ambient.z;
	m_pInvalidRoadMaterial->m_afColour[3] = 1.0f;
}

void AGameController::UnloadTextures()
{
	for (TTextureResource*& texture : s_apTextures)
	{
		// The original also destroys the renderer's own texture, if it stands in for a file that isn't there.
		if (texture && texture != jpog::GetRenderInterface()->GetInvalidTexture())
			texture->DestroyResource();
		texture = nullptr;
	}
	for (Toshi::TSysMaterial*& material : m_apMaterials)
	{
		if (material)
			material->DestroyResource();
		material = nullptr;
	}
	if (m_pInvalidRoadMaterial)
		m_pInvalidRoadMaterial->DestroyResource();
	m_pInvalidRoadMaterial = nullptr;
}

void AGameController::UpdateMipTweaks()
{
}

bool AGameController::IsInitialisePark()
{
	return sm_bInitializePark;
}

void AGameController::SetInitialisePark(bool isNew)
{
	sm_bInitializePark = isNew;
}

bool AGameController::AreGameSystemsDisabled(unsigned int systems) const
{
	return (m_uiDisabledSystems & systems) != 0;
}

void AGameController::DisableGameSystems(unsigned int systems)
{
	m_uiDisabledSystems |= systems;
}

void AGameController::EnableGameSystems(unsigned int systems)
{
	m_uiDisabledSystems &= ~systems;
}

bool AGameController::IsParkVisible() const
{
	return m_bParkVisible;
}

float AGameController::GetWaterHeight()
{
	return m_fWaterHeight;
}

// Quirk `water-height`: the height is ignored, so a drought doesn't lower the water.
void AGameController::SetWaterHeight(float)
{
	m_fWaterHeight = 0.0f;
	AParkManager::GetTerrain()->SetWaterHeight(0.0f);
}

AUnitManager* AGameController::GetUnitManager()
{
	return m_pUnitManager;
}

AParkManager* AGameController::GetParkManager()
{
	return m_pParkManager;
}

const AParkManager* AGameController::GetParkManagerConst() const
{
	return m_pParkManager;
}

ATarget* AGameController::GetTarget()
{
	return m_pTarget;
}

AParticleSystem* AGameController::GetParticleSystem() const
{
	return jpog::GetParticleSystem();
}

ACheatActivator* AGameController::GetCheatActivator()
{
	return m_pCheatActivator;
}

TLightingNode* AGameController::GetSceneGraphGroup(unsigned int group)
{
	return m_apLights[group];
}

TJPShadowFudgeNode* AGameController::GetShadowingSceneGraphGroup(unsigned int group)
{
	return m_apShadowNodes[group];
}

Toshi::TMaterial* AGameController::GetMaterial(unsigned int material)
{
	return static_cast<int>(material) < 0 ? nullptr : m_apMaterials[material];
}

Toshi::TMaterial* AGameController::GetInvalidRoadMat()
{
	return m_pInvalidRoadMaterial;
}

TTextureResource* AGameController::GetTexture(unsigned int texture)
{
	return s_apTextures[texture];
}

Toshi::TEmitter<AGameController, AGameController::MovieFinishedEvent>& AGameController::GetMovieFinishedEmitter()
{
	return m_oMovieFinishedEmitter;
}

Toshi::TEmitter<AGameController, AGameController::FlushDinosaurModelsEvent>& AGameController::
    GetFlushDinosaurModelsEmitter()
{
	return m_oFlushDinosaurModelsEmitter;
}
