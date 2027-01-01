#include "game/ATacMapState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ADefaultState.h"
#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/AMusterTrigger.h"
#include "game/APPMHandler.h"
#include "game/AParkManager.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASteer.h"
#include "game/ATacMapDialog.h"
#include "game/ATriggerManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitSelection.h"
#include "game/AVisitorInterface.h"
#include "game/AWallManager.h"
#include "game/AWeatherForecastPopup.h"
#include "game/GameKernel.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIDialog.h"
#include "pguirenderer/PGUITRDisplayContext.h"
#include "pguirenderer/PGUITRTextureFactory.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TTextureResource.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>
#include <cstring>

using Toshi::TClass;
using Toshi::TGUIColour;
using Toshi::TGUIRectangle;
using Toshi::TGUIScreen;
using Toshi::TGUIScreenPaintEvent;
using Toshi::TGUITextureSection;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TRenderInterface;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ATacMapState, AModalDialogState)

APPMHandler ATacMapState::s_oGrass;
APPMHandler ATacMapState::s_oRock;

namespace
{

constexpr auto HUD_WITH_MAP = static_cast<AGUIGameHUD::HUDComponents>(8);
constexpr auto TEXTURE_FACTORY = static_cast<TRenderInterface::SYSRESOURCES>(0x12);
constexpr unsigned int TEXTURE_FLAGS = 2;
constexpr unsigned short OPAQUE_PIXEL = 0x8000;
constexpr unsigned short DAMAGE_COLOUR = 0xFC00; // red
constexpr int TEXT_YOU_ARE_HERE = 0x1474;

constexpr int DOODAD_DPAD_FIRST = 0x10011;
constexpr int DOODAD_DPAD_LAST = 0x10014;
constexpr int DOODAD_LEFT_STICK = 0x10019;
constexpr int DOODAD_RIGHT_STICK = 0x1001A;
constexpr float DEAD_ZONE = 0.1f;
constexpr float STICK_SPEED = 2.5f;

constexpr float NEAR_SELECTION = 50.0f; // meters from the selected unit
constexpr float FADE_SPEED = 0.5f;
constexpr float DAMAGED_HEALTH = 0.5f;
constexpr int NEAR_PIXELS_SQUARED = 100;
constexpr int NEIGHBOUR_CELLS = 8; // the distance to the next piece of a road or fence

// The ground: water, a coast that gets lighter, grass, a transition to rock, and snow.
constexpr float COAST_HEIGHT = 2.5f;
constexpr float GRASS_HEIGHT = 9.0f;
constexpr float ROCK_HEIGHT = 20.0f;

Toshi::THeightField& GetField()
{
	return *AParkManager::GetTerrain()->GetHeightField();
}

// The last places that are on the terrain.
TVector2 GetFieldEnd()
{
	return {static_cast<float>(GetField().GetFieldSizeX() - 1), static_cast<float>(GetField().GetFieldSizeZ() - 1)};
}

int GetPowerOfTwo(int size)
{
	if (size <= 0)
		return 0;
	int power = 1;
	while (power < size)
		power <<= 1;
	return power;
}

ACamera& GetCamera()
{
	return *ACameraManager::GetCameraManager()->GetActiveCamera();
}

// The five bits of the colour: 0 is blue and 2 red.
int GetPart(unsigned short pixel, int part)
{
	return pixel >> (5 * part) & 0x1F;
}

unsigned short MakePixel(int red, int green, int blue)
{
	return static_cast<unsigned short>(OPAQUE_PIXEL | red << 10 | green << 5 | blue);
}

int ClampCell(int cell, unsigned int size)
{
	return std::clamp(cell, 0, static_cast<int>(size) - 1);
}

bool IsShown(const AGameDialog& dialog)
{
	const PGUIDialog& gui = *dialog.GetGUIDialog();
	return gui.GetParentWidget() != nullptr && gui.IsVisible();
}

} // namespace

ATacMapState::ATacMapState() : AModalDialogState(&ATacMapDialog::m_sClass)
{
	m_iMapWidth = static_cast<int>(GetField().GetFieldSizeX() >> m_iShift);
	m_iMapHeight = static_cast<int>(GetField().GetFieldSizeZ() >> m_iShift);
	m_iWidth = GetPowerOfTwo(m_iMapWidth);
	m_iHeight = GetPowerOfTwo(m_iMapHeight);
	m_pFont = jpog::GetGUIInterface()->FindFont(Toshi::TSystem::GetCStringPool()->Get("Jungle14"));

	const auto getColour = [this](AConstantTypes::eVector3Constants name)
	{ return Get16BitColour(AConstants::GetVector3Constant(name), 1.0f); };
	m_uiBuildingColour = getColour(AConstantTypes::TacMapBuildingColour);
	m_uiCarnivoreColour = getColour(AConstantTypes::TacMapDinoCarnColour);
	m_uiHerbivoreColour = getColour(AConstantTypes::TacMapDinoHerbColour);
	m_uiVisitorColour = getColour(AConstantTypes::TacMapVisitorColour);
	m_uiFenceColour = getColour(AConstantTypes::TacMapFenceColour);
	m_uiHelicopterColour = getColour(AConstantTypes::TacMapHelicoptersColour);
	m_uiRoadColour = getColour(AConstantTypes::TacMapRoadColour);
	m_uiVehicleColour = getColour(AConstantTypes::TacMapVehicleColour);
	m_uiTornadoColour = getColour(AConstantTypes::TacMapTornadoColour);
	m_uiStrandedColour = getColour(AConstantTypes::TacMapStrandedVisitor);
	m_uiSafariPointColour = Get16BitColour(TVector3(0.73f, 0.513f, 0.35f), 1.0f);
	m_uiDamageColour = DAMAGE_COLOUR;
	m_oBeginSceneListener.Connect(jpog::GetRenderInterface()->GetBeginSceneEmitter(), this, BeginSceneCallback, 0);
}

ATacMapState::~ATacMapState() = default;

bool ATacMapState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	const int doodad = event->GetDoodad();
	if (doodad >= DOODAD_DPAD_FIRST && doodad <= DOODAD_DPAD_LAST)
		return true;
	if (event->GetEventType() != Toshi::TInputInterface::EVENT_AXIS_ABSOLUTE ||
	    (doodad != DOODAD_LEFT_STICK && doodad != DOODAD_RIGHT_STICK))
		return AModalDialogState::ProcessInput(event, map);

	const float deltaTime = jpog::GetGameKernel()->GetSystemTimer()->GetDelta();
	const float x = event->GetMagnitudeFloat(0);
	const float y = event->GetMagnitudeFloat(1);
	if (doodad == DOODAD_RIGHT_STICK)
	{
		m_fRotation = x * deltaTime * 2.0f * STICK_SPEED + m_fRotation;
		m_fDistance = y * deltaTime * 40.0f + m_fDistance;
		TMath::Clip(m_fDistance, m_fMinDistance, m_fMaxDistance);
		if (TMath::Abs(x) > DEAD_ZONE || TMath::Abs(y) > DEAD_ZONE)
			RefreshCamera();
		return true;
	}
	const TVector2 end = GetFieldEnd();
	m_vPosition.x = x * deltaTime * 200.0f * STICK_SPEED + m_vPosition.x;
	m_vPosition.z = -y * deltaTime * 200.0f * STICK_SPEED + m_vPosition.z;
	TMath::Clip(m_vPosition.x, 0.0f, end.x);
	TMath::Clip(m_vPosition.z, 0.0f, end.y);
	return true;
}

bool ATacMapState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_WEATHER:
		TransferControl(new AModalDialogState(&AWeatherForecastPopup::m_sClass));
		return true;
	case AGUICommands::COMMAND_TAC_MAP_ACTIVATE:
		RemoveSelf();
		return true;
	case AGUICommands::COMMAND_SELECT:
		if (!m_bIsPointerOnMap)
			return AModalDialogState::ProcessCommand(command, widget);
		break;
	case AGUICommands::COMMAND_TAC_MAP_GOTO:
		break;
	default:
		return AModalDialogState::ProcessCommand(command, widget);
	}

	if (!m_bIsGotoEnabled)
	{
		RemoveSelf();
		return true;
	}
	const auto moveCamera = [this]
	{
		GetCamera().SetFocalPoint(m_vPosition, false);
		GetCamera().SetDistance(m_fDistance, false);
		GetCamera().SetRotation(m_fRotation, false, true);
	};
	AUnitSelection& selection = *AParkManager::GetUnitSelection();
	AUnit* selected = selection.GetSelectedUnit();
	if (selected == nullptr)
	{
		moveCamera();
		RemoveSelf();
	}
	else if (TVector3::DistanceSq(selected->GetSteer().GetPosition(), m_vPosition) > NEAR_SELECTION * NEAR_SELECTION)
	{
		selection.SetSelectedUnit(nullptr);
		moveCamera();
		ReturnToState(ADefaultState::m_sClass);
	}
	else // the camera stays with the unit
	{
		m_bIsGotoEnabled = false;
		RemoveSelf();
	}
	return true;
}

bool ATacMapState::OnUpdate(float deltaTime)
{
	m_fTimeSinceUpdate += deltaTime;
	const float fade = FADE_SPEED * deltaTime;
	m_fBlink = m_fBlink - fade < 0.0f ? 1.0f : m_fBlink - fade;
	m_fTimeUntilFlash -= deltaTime;
	if (m_fTimeUntilFlash <= 0.0f)
	{
		m_fTimeUntilFlash = m_fFlashTime;
		m_bIsFlashOn = !m_bIsFlashOn;
	}
	if (m_fYouAreHereTime > 0.0f)
		m_fYouAreHereTime = std::max(m_fYouAreHereTime - fade, 0.0f);

	TGUIScreen& screen = *AGUISystem::GetGUISystem()->GetScreen();
	m_bIsPointerOnMap = screen.GetWidgetUnderPointer() == m_pMap;
	if (m_bIsPointerOnMap)
	{
		int x = 0;
		int y = 0;
		m_pMap->TransformDeviceToWidget(screen.GetPointerPositionX(), screen.GetPointerPositionY(), x, y);
		const TVector2 end = GetFieldEnd();
		m_vPosition.x = end.x * (static_cast<float>(x) / static_cast<float>(m_pMap->GetWidth()));
		m_vPosition.z = end.y * (1.0f - static_cast<float>(y) / static_cast<float>(m_pMap->GetHeight()));
		TMath::Clip(m_vPosition.x, 0.0f, end.x);
		TMath::Clip(m_vPosition.z, 0.0f, end.y);
	}

	if (m_fTimeSinceUpdate > m_fUpdateInterval)
	{
		m_fTimeSinceUpdate = 0.0f;
		if (m_bHasTornado)
			FindDamagedStructures();
		Pixel* pixels = LockTexture();
		CopyStaticTextureIntoDynamic(pixels);
		AddDynamicObjectsToTexture(pixels);
		UnLockTexture();
	}
	return AModalDialogState::OnUpdate(deltaTime);
}

void ATacMapState::OnInsertion()
{
	AModalDialogState::OnInsertion();
	AGUISystem& system = *AGUISystem::GetGUISystem();
	PGUIDialog& dialog = *m_pDialog->GetGUIDialog();
	m_oBorderListener.Connect(system.GetScreen()->GetPaintEmitter(), this, OnGUIPaintBorder, 0);
	m_pMap = dialog.FindNamedChild("TacMap");
	if (m_aPixels.empty())
	{
		m_aPixels.resize(static_cast<std::size_t>(m_iWidth) * static_cast<std::size_t>(m_iHeight));
		auto* textures =
		    static_cast<Toshi::TTextureFactory*>(jpog::GetRenderInterface()->GetSystemResource(TEXTURE_FACTORY));
		m_pTexture = textures->CreateEx(m_aPixels.data(), static_cast<unsigned int>(m_aPixels.size() * sizeof(Pixel)),
		                                static_cast<unsigned int>(m_iWidth), static_cast<unsigned int>(m_iHeight), 0,
		                                Toshi::TEXTUREFORMAT_A1R5G5B5, TEXTURE_FLAGS);
	}
	m_pWeatherButton = static_cast<PGUIButton*>(dialog.FindNamedChild("WeatherForecast"));
	m_pForecast = jpog::GetCachedGameDialog(&AWeatherForecastPopup::m_sClass);
	m_oWeatherListener.Connect(m_pWeatherButton->GetActionEmitter(), this, OnWeatherAction, 0);

	Toshi::TCStringPool& names = *Toshi::TSystem::GetCStringPool();
	m_sTexture = system.GetTextureFactory()->GetTextureID(m_pTexture);
	m_pSection = std::make_unique<TGUITextureSection>(m_sTexture, names.Get("ATacMapState_TacMap"), 0, 0, m_iWidth,
	                                                  m_iHeight, 0, false, false, false);
	m_pMap->SetParameter(0, m_pSection.get());
	dialog.Layout(-1, -1);
	dialog.Pack();

	m_pCursor = jpog::FindTextureSection(names.Get("IslandMapCursor"));
	m_pDirection = jpog::FindTextureSection(names.Get("IslandMapCursorDir"));
	m_pTornado = jpog::FindTextureSection(names.Get("WeatherTornado"));
	m_pCircle = jpog::FindTextureSection(names.Get("radar_circle_small"));
	GetHUDState().SetHUD(HUD_WITH_MAP);
	InitCameraInfo();
	InitStaticTexture();
	CopyStaticTextureIntoDynamic(LockTexture());
	UnLockTexture();
	AParkManager::GetSafariNetworkManager()->RefreshTerrainFlags();
}

void ATacMapState::OnRemoval()
{
	if (m_sTexture != -1)
	{
		AGUISystem::GetGUISystem()->GetTextureFactory()->DestroyTexture(m_sTexture);
		m_sTexture = -1;
	}
	// Quirk `map-picture`: the original leaves the deleted picture in the dialog, which reads it when it is laid out
	// again.
	if (m_pMap != nullptr)
		m_pMap->SetParameter(0, static_cast<TGUITextureSection*>(nullptr));
	m_pSection.reset();
	m_aPixels.clear();
	if (m_pTexture != nullptr)
	{
		m_pTexture->DestroyResource();
		m_pTexture = nullptr;
	}
	m_oWeatherListener.Disconnect();
	m_oBorderListener.Disconnect();
	AModalDialogState::OnRemoval();
}

void ATacMapState::OnActivate()
{
	AModalDialogState::OnActivate();
	UpdateContextButtons();
	FindDamagedStructures();
	m_oRecticleListener.Connect(AGUISystem::GetGUISystem()->GetScreen()->GetPaintEmitter(), this, OnGUIPaintRecticle,
	                            0);
	m_bHasLabel = false;
	m_iLabelX = NO_LABEL;
	m_iLabelY = NO_LABEL;
}

void ATacMapState::OnDeactivate()
{
	AModalDialogState::OnDeactivate();
	if (m_bIsGotoEnabled)
	{
		ACameraManager::GetCameraManager()->SetCameraType(Toshi::TCString("AWorldCamera"));
		GetCamera().StopAllInterpolations();
	}
	m_oRecticleListener.Disconnect();
	if (IsShown(*m_pForecast))
		AGUISystem::GetGUISystem()->DeactivateDialog(m_pForecast);
}

void TSTDCALL ATacMapState::CreateTextures()
{
	s_oRock.Load("Data\\gen_rock.ppm");
	s_oGrass.Load("Data\\gen_gras.ppm");
}

void ATacMapState::InitStaticTexture()
{
	AddTerrain();
	if (m_bShowBuildings || m_bShowRoads || m_bShowFences)
		AddStructures();
	if (m_bShowMusterAreas)
		AddMusterTriggers();
}

void ATacMapState::SetGotoEnabled(bool isEnabled)
{
	m_bIsGotoEnabled = isEnabled;
	UpdateContextButtons();
}

void ATacMapState::SetYouAreHereFadeTime(float seconds)
{
	m_fYouAreHereTime = seconds;
}

void ATacMapState::UpdateContextButtons()
{
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_CLOSE, AGUICommands::COMMAND_NONE,
	                                 m_bIsGotoEnabled ? AGUICommands::COMMAND_TAC_MAP_GOTO : AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_WEATHER);
}

// The camera

void ATacMapState::InitCameraInfo()
{
	ACamera& camera = GetCamera();
	camera.GetTargetPosition(m_vPosition);
	const TVector2 end = GetFieldEnd();
	TMath::Clip(m_vPosition.x, 0.0f, end.x);
	TMath::Clip(m_vPosition.z, 0.0f, end.y);
	m_vPosition.y = -GetField().GetHeight(m_vPosition.x, m_vPosition.z);
	m_fDistance = camera.GetDistance();
	m_fMaxDistance = camera.ConstMaxDistance();
	m_fMinDistance = camera.ConstMinDistance();
	m_fRotation = camera.GetRotation();
	RefreshCamera();
}

void ATacMapState::RefreshCamera()
{
	const float meters = 1.0f / static_cast<float>(1 << m_iShift);
	const auto slope = static_cast<float>(std::tan(static_cast<double>(0.333333343f * TMath::PI)));
	const TVector2 end = GetFieldEnd();
	TMath::Clip(m_vPosition.x, 0.0f, end.x);
	TMath::Clip(m_vPosition.z, 0.0f, end.y);
	m_vPosition.y = -GetField().GetHeight(m_vPosition.x, m_vPosition.z);
	TMath::Clip(m_fDistance, m_fMinDistance, m_fMaxDistance);
	const float height = m_fDistance * 0.3f + m_vPosition.y;
	const auto size = static_cast<float>(TMath::FloorToInt((slope * height + slope * 10.0f) * meters));
	const float halfWidth = 5.0f / TMath::Sqrt(2.0f);

	m_fViewSize = size;
	m_avViewCorners[0] = TVector3(-size, 0.0f, size);
	m_avViewCorners[1] = TVector3(size, 0.0f, size);
	m_avViewCorners[2] = TVector3(-size, 0.0f, -size);
	m_avViewCorners[3] = TVector3(size, 0.0f, -size);
	m_vArrowStart = TVector3(0.0f, 0.0f, 0.0f);
	m_avArrow[0] = TVector3(0.0f, 0.0f, 20.0f);
	m_avArrow[1] = TVector3(-halfWidth, 0.0f, 20.0f - halfWidth);
	m_avArrow[2] = TVector3(halfWidth, 0.0f, 20.0f - halfWidth);
	for (TVector3& corner : m_avViewCorners)
		corner.RotateY(m_fRotation);
	for (TVector3& corner : m_avArrow)
		corner.RotateY(m_fRotation);
}

// The part that stays the same

void ATacMapState::AddTerrain()
{
	// Quirk `map-water`: water keeps the colour of the last land, but it is transparent.
	int parts[3] = {}; // red, green and blue
	for (int z = 0; z < m_iHeight; ++z)
	{
		const int row = m_iWidth - 1 - z; // quirk `map-height`: not the height
		for (int x = 0; x < m_iWidth; ++x)
		{
			const float height = GetField().GetHeight(static_cast<unsigned int>(x) << m_iShift,
			                                          static_cast<unsigned int>(z) << m_iShift);
			const bool isLand = height > 0.0f;
			const unsigned char* grass = s_oGrass.GetPixel(x, row);
			const unsigned char* rock = s_oRock.GetPixel(x, row);
			for (int i = 0; i < 3 && isLand; ++i)
			{
				const int grassPart = grass[i] >> 3;
				const int rockPart = rock[i] >> 3;
				if (height <= COAST_HEIGHT)
				{
					const float depth = (COAST_HEIGHT - height) * 0.4f;
					parts[i] = std::max(grassPart - TMath::RoundToInt(depth * 6.0f), 0);
				}
				else if (height <= GRASS_HEIGHT)
				{
					parts[i] = grassPart;
				}
				else if (height <= ROCK_HEIGHT)
				{
					const float grassShare = (ROCK_HEIGHT - height) * 0.09090909f;
					const float rockShare = 1.0f - grassShare;
					parts[i] = static_cast<int>(rockShare * static_cast<float>(rockPart)) +
					           static_cast<int>(grassShare * static_cast<float>(grassPart));
				}
				else
				{
					parts[i] = std::min(rockPart + 4, 0x1F);
				}
			}
			const int index = m_iWidth * row + x;
			if (index >= 0 && index < m_iWidth * m_iHeight)
				m_aPixels[static_cast<std::size_t>(index)] =
				    static_cast<Pixel>(MakePixel(parts[0], parts[1], parts[2]) & (isLand ? 0xFFFF : 0x7FFF));
		}
	}
}

void ATacMapState::AddStructures()
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int step = static_cast<int>(ASimJPTerrain::s_uiTerrainUIBlockSize >> m_iShift);
	const int lastX = static_cast<int>(GetField().GetFieldSizeX()) - NEIGHBOUR_CELLS - 1;
	const int lastZ = static_cast<int>(GetField().GetFieldSizeZ()) - NEIGHBOUR_CELLS - 1;
	for (int z = 0; z < m_iMapHeight; z += step)
	{
		for (int x = 0; x < m_iMapWidth; x += step)
		{
			const int cellX = x << m_iShift;
			const int cellZ = z << m_iShift;
			const unsigned int content =
			    terrain.GetUIFlags(static_cast<unsigned int>(cellX), static_cast<unsigned int>(cellZ));
			if (content == 0)
				continue;
			const int pixel = m_iWidth * (m_iWidth - 1 - z) + x;
			const auto isFree = [&](int offsetX, int offsetZ)
			{
				return !terrain.IsObstructed(static_cast<unsigned int>(cellX + offsetX),
				                             static_cast<unsigned int>(cellZ + offsetZ));
			};
			const auto lighten = [&](int offset) { AddWhite(static_cast<unsigned int>(pixel + offset), false); };
			// Around the pixels, where nothing is next to them.
			const auto addOutline = [&]
			{
				if (cellX >= NEIGHBOUR_CELLS && isFree(-NEIGHBOUR_CELLS, 0))
				{
					lighten(-1);
					lighten(-m_iWidth - 1);
				}
				if (cellZ >= NEIGHBOUR_CELLS && isFree(0, -NEIGHBOUR_CELLS))
				{
					lighten(m_iWidth);
					lighten(2 * m_iWidth); // quirk `map-light-right`: not the pixel to the right
				}
				if (cellX < lastX && isFree(NEIGHBOUR_CELLS, 0))
				{
					lighten(2);
					lighten(-m_iWidth + 1); // quirk `map-light-left`: one too far to the left
				}
				if (cellZ < lastZ && isFree(0, NEIGHBOUR_CELLS))
				{
					lighten(-2 * m_iWidth);
					lighten(-2 * m_iWidth + 1);
				}
			};

			Pixel colour = 0;
			if (m_bShowBuildings &&
			    (content == ASimJPTerrain::s_uiBuilding || content == ASimJPTerrain::s_uiFreeBuilding ||
			     content >= ASimJPTerrain::s_uiFreeBuildingHighRectBL))
			{
				colour = m_uiBuildingColour;
			}
			else if (m_bShowRoads && content == ASimJPTerrain::s_uiRoad)
			{
				addOutline();
				colour = m_uiRoadColour;
			}
			else if (m_bShowFences && content == ASimJPTerrain::s_uiFence)
			{
				addOutline();
				colour = m_uiFenceColour;
			}
			else if (m_bShowSafariPoints && content == ASimJPTerrain::s_uiSafariPoint)
			{
				colour = m_uiSafariPointColour;
			}
			else
			{
				continue;
			}
			for (const int offset : {0, 1, -m_iWidth, -m_iWidth + 1})
			{
				const auto index = static_cast<std::size_t>(pixel + offset);
				if (index < m_aPixels.size()) // the original doesn't check
					m_aPixels[index] = colour;
			}
		}
	}
}

// Quirk `map-muster-row`: one row too low.
void ATacMapState::AddMusterTriggers()
{
	ATriggerManager& triggers = *AParkManager::GetTriggerManager();
	const int count = triggers.GetTriggerCount();
	for (int i = 0; i < count; ++i)
	{
		ATrigger* trigger = triggers.GetTriggerFromIndex(i);
		if (trigger == nullptr || !trigger->IsA(AMusterTrigger::m_sClass))
			continue;
		auto& area = static_cast<AMusterTrigger&>(*trigger);
		TVector2 min(TMath::MAXFLOAT, TMath::MAXFLOAT);
		TVector2 max(-TMath::MAXFLOAT, -TMath::MAXFLOAT);
		for (int corner = 0; corner < 4; ++corner)
		{
			const TVector2& position = area.GetTriggerPosition(corner);
			min = TVector2(std::min(min.x, position.x), std::min(min.y, position.y));
			max = TVector2(std::max(max.x, position.x), std::max(max.y, position.y));
		}
		const auto toPixel = [this](float meters) { return static_cast<int>(meters) >> m_iShift; };
		const int right = std::min(toPixel(max.x), m_iMapWidth);
		const int top = std::min(toPixel(max.y), m_iMapHeight);
		for (int z = toPixel(min.y); z < top; ++z)
		{
			for (int x = toPixel(min.x); x < right; ++x)
				SetMusterOrange(static_cast<unsigned int>((m_iHeight - z) * m_iWidth + x));
		}
	}
}

ATacMapState::Pixel ATacMapState::Get16BitColour(const TVector3& colour, float alpha)
{
	const auto convert = [](float part) { return static_cast<int>(part * 31.0f); };
	return static_cast<Pixel>(convert(colour.x) << 10 | convert(colour.y) << 5 | convert(colour.z) |
	                          (alpha == 1.0f ? OPAQUE_PIXEL : 0));
}

unsigned int ATacMapState::Get32BitColour(const TVector3& colour, float alpha)
{
	const auto convert = [](float part) { return static_cast<unsigned int>(static_cast<int>(part * 255.0f)); };
	return convert(colour.x) | convert(colour.y) << 8 | convert(colour.z) << 16 | convert(alpha) << 24;
}

// Quirk `map-red-blue`: red and blue are the wrong way around in all of these.
void ATacMapState::AddRed(unsigned int pixel)
{
	if (pixel >= m_aPixels.size())
		return;
	Pixel& colour = m_aPixels[pixel];
	colour = static_cast<Pixel>((colour & 0xFFE0) | (GetPart(colour, 0) / 2 + 13));
}

void ATacMapState::AddGreen(unsigned int pixel)
{
	if (pixel >= m_aPixels.size())
		return;
	Pixel& colour = m_aPixels[pixel];
	colour = static_cast<Pixel>((colour & 0xFC1F) | (GetPart(colour, 1) / 2 + 13) << 5);
}

// Quirk `map-blue`: writes the wrong part.
void ATacMapState::AddBlue(unsigned int pixel)
{
	if (pixel >= m_aPixels.size())
		return;
	Pixel& colour = m_aPixels[pixel];
	colour = static_cast<Pixel>((colour & 0xFFE0) | (GetPart(colour, 2) / 2 + 13));
}

void ATacMapState::AddWhite(unsigned int pixel, bool isBlack)
{
	if (pixel >= m_aPixels.size())
		return;
	Pixel& colour = m_aPixels[pixel];
	const auto mix = [&](int part) { return GetPart(colour, part) / 2 + (isBlack ? 0 : 13); };
	colour = MakePixel(mix(0), mix(1), mix(2));
}

void ATacMapState::AddBlack(unsigned int pixel)
{
	AddWhite(pixel, true);
}

void ATacMapState::SetMusterOrange(unsigned int pixel)
{
	if (pixel >= m_aPixels.size())
		return;
	const TVector3& orange = AConstants::GetVector3Constant(AConstantTypes::BuildingLensFlareOrange);
	const auto convert = [](float part) { return TMath::FloorToInt(part * 31.0f) & 0x1F; };
	m_aPixels[pixel] = MakePixel(convert(orange.x), convert(orange.y), convert(orange.z));
}

// What changes

// The original, too, ignores how long a row of the texture really is.
ATacMapState::Pixel* ATacMapState::LockTexture()
{
	Toshi::TTextureResource::LOCKSTATE state{};
	m_pTexture->Lock(state);
	return static_cast<Pixel*>(state.pBits);
}

void ATacMapState::UnLockTexture()
{
	m_pTexture->Unlock();
}

void ATacMapState::CopyStaticTextureIntoDynamic(Pixel* pixels)
{
	std::memcpy(pixels, m_aPixels.data(), m_aPixels.size() * sizeof(Pixel));
}

void ATacMapState::AddDynamicObjectsToTexture(Pixel* pixels)
{
	AddDynamicUnits(pixels);
	AddDamageFlash(pixels);
}

void ATacMapState::AddDynamicUnits(Pixel* pixels)
{
	m_bHasLabel = false;
	m_bHasTornado = false;
	m_iLabelX = NO_LABEL;
	m_iLabelY = NO_LABEL;
	const unsigned int sizeX = GetField().GetFieldSizeX();
	const unsigned int sizeZ = GetField().GetFieldSizeZ();

	const auto setLabel = [this](const AUnit& unit, bool isRed)
	{
		m_sLabel = unit.GetScreenName().GetLocalisedString();
		m_bHasLabel = true;
		m_oLabelColour.m_uiRed = 0xFF;
		m_oLabelColour.m_uiGreen = m_oLabelColour.m_uiBlue = isRed ? 0 : 0xFF;
	};
	struct Place
	{
		int x;
		int y;
	};
	const auto getPixel = [&](AUnit& unit)
	{
		const TVector3 position = unit.GetSteer().GetPosition();
		return Place{ClampCell(TMath::RoundToInt(position.x), sizeX) >> m_iShift,
		             m_iWidth - 1 - (ClampCell(TMath::RoundToInt(position.z), sizeZ) >> m_iShift)};
	};
	const auto addVisitor = [&](AUnit& unit, Pixel strandedColour)
	{
		const Place place = getPixel(unit);
		const bool isStranded = !m_bIsFlashOn && static_cast<AVisitorInterface&>(unit).IsOffRoad();
		pixels[m_iWidth * place.y + place.x] = isStranded ? strandedColour : m_uiVisitorColour;
		if (IsClosestToCam(place.x, place.y))
			setLabel(unit, false);
	};
	const auto addLargeUnit = [&](AUnit& unit, Pixel colour)
	{
		const Place place = getPixel(unit);
		Pixel* pixel = pixels + place.y * m_iWidth + place.x;
		if (place.x > 0)
			pixel[-1] = colour;
		if (place.x > 0 && place.y != 0)
			pixel[-m_iWidth - 1] = colour;
		if (place.y != 0)
			pixel[-m_iWidth] = colour;
		*pixel = m_uiVisitorColour; // quirk `map-corner`: the one in the corner looks like a visitor
		if (IsClosestToCam(place.x, place.y))
			setLabel(unit, false);
	};

	auto& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying())
			continue;
		const bool isShownVisitor = m_bShowVisitors && unit->IsVisitor();
		if (!unit->IsHashing())
		{
			if (isShownVisitor)
				addVisitor(*unit, m_uiCarnivoreColour);
			continue;
		}
		const Toshi::TCString& type = unit->GetTypeInfo()->GetTypeName().GetCString();
		if (m_bShowDinosaurs && unit->IsDinosaur() && !unit->IsUnitDead())
		{
			const bool isCarnivore = static_cast<AUnitDinosaur&>(*unit).IsCarnivore();
			addLargeUnit(*unit, isCarnivore ? m_uiCarnivoreColour : m_uiHerbivoreColour);
		}
		else if (m_bShowVehicles && unit->IsVehicle())
		{
			addLargeUnit(*unit, m_uiVehicleColour);
		}
		else if (type.CompareNoCase("tornado", -1) == 0)
		{
			m_bHasTornado = true;
			const TVector3 position = unit->GetSteer().GetPosition();
			m_iTornadoX = ClampCell(static_cast<int>(position.x), sizeX);
			m_iTornadoZ = ClampCell(static_cast<int>(position.z), sizeZ);
			addLargeUnit(*unit, m_uiTornadoColour);
		}
		else if (type.CompareNoCase("rgrcopt", -1) == 0)
		{
			addLargeUnit(*unit, m_uiHelicopterColour);
		}
		else if (unit->IsBuilding() && unit->IsSelectable())
		{
			const Place place = getPixel(*unit); // the map has the building already
			if (IsClosestToCam(place.x, place.y))
				setLabel(*unit, static_cast<AUnitBuilding&>(*unit).GetHealthRatio() <= DAMAGED_HEALTH);
		}
		else if (isShownVisitor && unit->GetCurrentlyInsideBuilding() == nullptr)
		{
			addVisitor(*unit, m_uiStrandedColour);
		}
	}
}

void ATacMapState::AddDamageFlash(Pixel* pixels)
{
	if (!m_bIsFlashOn)
		return;
	for (const Area& area : m_aDamage)
	{
		// The original doesn't keep the area on the map.
		for (int z = std::max(area.iBottom, 0); z < std::min(area.iTop, m_iHeight); ++z)
		{
			for (int x = std::max(area.iLeft, 0); x < std::min(area.iRight, m_iWidth); ++x)
				pixels[(m_iWidth - 1 - z) * m_iWidth + x] = m_uiDamageColour;
		}
	}
}

// Quirk `map-repaired`: what is repaired flashes until the map closes.
void ATacMapState::FindDamagedStructures()
{
	auto& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsBuilding())
			continue;
		auto& building = static_cast<AUnitBuilding&>(*unit);
		if (building.GetHealthRatio() > DAMAGED_HEALTH)
			continue;
		const TVector3 position = building.GetSteer().GetPosition();
		const TVector2& size = building.GetHalfFootPrint();
		m_aDamage.push_back(
		    {static_cast<int>(position.x - size.x) >> m_iShift, static_cast<int>(position.z - size.y) >> m_iShift,
		     static_cast<int>(position.x + size.x) >> m_iShift, static_cast<int>(position.z + size.y) >> m_iShift});
	}

	constexpr int HALF_POST = 4;
	AWallManager& walls = *AParkManager::GetWallManager();
	for (int i = 0; i < walls.GetPostListTotalLength(); ++i)
	{
		const Toshi::TQList<AWallUnitNode>& posts = walls.GetPostList()[i];
		for (auto it = posts.Begin(); it != posts.End(); ++it)
		{
			AWallUnitNode& post = *it;
			if (!post.IsBroken())
				continue;
			const int x = static_cast<int>(post.GetPosition().x);
			const int z = static_cast<int>(post.GetPosition().z);
			m_aDamage.push_back({(x - HALF_POST) >> m_iShift, (z - HALF_POST) >> m_iShift, (x + HALF_POST) >> m_iShift,
			                     (z + HALF_POST) >> m_iShift});
		}
	}
}

void ATacMapState::AddCurrentPositionInMap(Pixel*)
{
}

void ATacMapState::AddEvents(Pixel*)
{
}

void ATacMapState::InitMaterial()
{
}

bool TSTDCALL ATacMapState::BeginSceneCallback(ATacMapState*, TRenderInterface*, TRenderInterface::BeginSceneEvent*)
{
	return true;
}

// Painting

// What is around the dialog.
bool TSTDCALL ATacMapState::OnGUIPaintBorder(ATacMapState* state, TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase != TGUIScreenPaintEvent::PHASE_BEGIN)
		return true;
	const TGUIColour colour(0xFFDBD7CAu, TGUIColour::FORMAT_ARGB);
	const PGUIDialog& dialog = *state->m_pDialog->GetGUIDialog();
	Toshi::TGUIDisplayContext& display = *screen->GetDisplayContext();
	int left = 0;
	int top = 0;
	dialog.GetPosition(left, top);
	const int right = left + dialog.GetWidth();
	const int bottom = top + dialog.GetHeight();
	display.DrawFilledRectangle(0, 0, screen->GetWidth(), top, colour);
	display.DrawFilledRectangle(0, bottom, screen->GetWidth(), screen->GetHeight(), colour);
	display.DrawFilledRectangle(0, top, left, bottom, colour);
	display.DrawFilledRectangle(right, top, screen->GetWidth(), bottom, colour);
	return true;
}

bool TSTDCALL ATacMapState::OnGUIPaintRecticle(ATacMapState* state, TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase != TGUIScreenPaintEvent::PHASE_END)
		return true;
	int left = 0;
	int top = 0;
	state->m_pMap->TransformWidgetToDevice(0, 0, left, top);
	// From the left and the top of the map.
	const auto getX = [&](float x)
	{ return x / static_cast<float>(GetField().GetFieldSizeX()) * static_cast<float>(state->m_pMap->GetWidth()); };
	const auto getY = [&](float z)
	{
		return (1.0f - z / static_cast<float>(GetField().GetFieldSizeZ())) *
		       static_cast<float>(state->m_pMap->GetHeight());
	};
	if (state->m_bHasTornado)
	{
		state->RenderIcon(screen, state->m_pTornado,
		                  left + static_cast<int>(getX(static_cast<float>(state->m_iTornadoX))),
		                  top + static_cast<int>(getY(static_cast<float>(state->m_iTornadoZ))));
	}
	if (state->m_bIsPointerOnMap)
	{
		const float cursorX = getX(state->m_vPosition.x);
		const float cursorY = getY(state->m_vPosition.z);
		state->RenderIcon(screen, state->m_pCursor, left + static_cast<int>(cursorX), top + static_cast<int>(cursorY));

		Toshi::TGUIDisplayContext& display = *screen->GetDisplayContext();
		const TGUITextureSection& circle = *state->m_pCircle;
		const TGUIColour colour(state->m_fBlink > 0.5f ? 0xFF0000FFu : 0xFFFFFFFFu, TGUIColour::FORMAT_ARGB);
		display.DrawTextureSection(&circle, colour,
		                           left + static_cast<int>(state->m_fYouAreHereX) - circle.GetWidth() / 2,
		                           top + static_cast<int>(state->m_fYouAreHereY) - circle.GetHeight() / 2,
		                           circle.GetWidth(), circle.GetHeight(), Toshi::ALIGN_STRETCH, Toshi::ALIGN_STRETCH);

		const float x = static_cast<float>(left) + cursorX;
		const float y = static_cast<float>(top) + cursorY;
		const TVector2 halfCursor(static_cast<float>(state->m_pCursor->GetWidth() / 2),
		                          static_cast<float>(state->m_pCursor->GetHeight() / 2));
		display.PushRotation(state->m_fRotation, static_cast<int>(x), static_cast<int>(y));
		state->RenderIcon(screen, state->m_pDirection, static_cast<int>(x),
		                  static_cast<int>(y - halfCursor.Magnitude()));
		display.PopTransform();
	}
	state->RenderLabels(screen);
	return true;
}

// Shows or hides the forecast, below the button.
bool TSTDCALL ATacMapState::OnWeatherAction(ATacMapState* state, PGUIButton*, Toshi::TGUIActionEvent*)
{
	AGUISystem& system = *AGUISystem::GetGUISystem();
	if (IsShown(*state->m_pForecast))
	{
		system.DeactivateDialog(state->m_pForecast);
		return true;
	}
	system.ActivateDialog(state->m_pForecast, AGUISystem::DIALOG_POPUP);
	const PGUIButton& button = *state->m_pWeatherButton;
	int x = 0;
	int y = 0;
	button.TransformWidgetToDevice(button.GetWidth(), button.GetHeight() + 2, x, y);
	PGUIDialog& forecast = *state->m_pForecast->GetGUIDialog();
	forecast.SetPosition(x - forecast.GetWidth(), y);
	return true;
}

// Quirk `map-label-place`: both texts are moved by the place of the map in its dialog, or that of the label, twice.
void ATacMapState::RenderLabels(TGUIScreen* screen)
{
	Toshi::TGUIDisplayContext& display = *screen->GetDisplayContext();
	const auto width = static_cast<float>(m_pMap->GetWidth());
	const auto height = static_cast<float>(m_pMap->GetHeight());
	if (m_fYouAreHereTime != 0.0f)
	{
		if (!m_bKnowsYouAreHere)
		{
			const TVector3& focalPoint = GetCamera().GetFocalPoint();
			m_fYouAreHereX = focalPoint.x / static_cast<float>(GetField().GetFieldSizeX()) * width;
			m_fYouAreHereY = (1.0f - focalPoint.z / static_cast<float>(GetField().GetFieldSizeZ())) * height;
			m_bKnowsYouAreHere = true;
		}
		constexpr int OFFSET_X = -110;
		constexpr int OFFSET_Y = -30;
		int mapX = 0;
		int mapY = 0;
		m_pMap->GetPosition(mapX, mapY);
		int x = 0;
		int y = 0;
		m_pMap->TransformWidgetToDevice(mapX, mapY, x, y);
		TGUIRectangle place;
		place.iX = x + OFFSET_X + static_cast<int>(m_fYouAreHereX);
		place.iY = y + OFFSET_Y + static_cast<int>(m_fYouAreHereY);
		place.iWidth = 0;
		place.iHeight = 0;
		TGUIColour colour;
		// Quirk `map-here-fade`: only the last eight bits, so that it fades out more than once.
		const float opacity = m_fYouAreHereTime < 0.0f ? 1.0f : m_fYouAreHereTime;
		colour.m_uiAlpha = static_cast<unsigned char>(static_cast<int>(opacity * 255.0f) & 0xFF);
		display.DrawLabel(&place, m_pFont, colour,
		                  Toshi::TSystem::GetLocale()->Get(TEXT_YOU_ARE_HERE).GetLocalisedString(), false);
	}
	if (!m_bHasLabel)
		return;
	int x = 0;
	int y = 0;
	m_pMap->TransformWidgetToDevice(m_iLabelX, m_iLabelY, x, y);
	TGUIRectangle place;
	place.iX = x + static_cast<int>(static_cast<float>(m_iLabelX) / static_cast<float>(m_iMapWidth) * width) - 40;
	place.iY = y + static_cast<int>(static_cast<float>(m_iLabelY) / static_cast<float>(m_iMapHeight) * height) - 5;
	place.iWidth = 0;
	place.iHeight = 0;
	display.DrawLabel(&place, m_pFont, m_oLabelColour, m_sLabel, false);
}

// Around a point.
void ATacMapState::RenderIcon(TGUIScreen* screen, TGUITextureSection* icon, int x, int y)
{
	const int width = icon->GetWidth();
	const int height = icon->GetHeight();
	screen->GetDisplayContext()->DrawTextureSection(icon, TGUIColour(), x - width / 2, y - height / 2, width, height,
	                                                Toshi::ALIGN_CENTRE, Toshi::ALIGN_CENTRE);
}

bool ATacMapState::IsClosestToCam(int x, int y)
{
	const int chosenX = static_cast<int>(m_vPosition.x) >> m_iShift;
	const int chosenY = m_iWidth - 1 - (static_cast<int>(m_vPosition.z) >> m_iShift);
	// Quirk `map-label-corner`: this overflows for the first one, as NO_LABEL stands for no label. In a corner there is
	// none then.
	const auto getDistanceSquared = [&](int toX, int toY)
	{
		const unsigned int distanceX = static_cast<unsigned int>(chosenX) - static_cast<unsigned int>(toX);
		const unsigned int distanceY = static_cast<unsigned int>(chosenY) - static_cast<unsigned int>(toY);
		return static_cast<int>(distanceX * distanceX + distanceY * distanceY);
	};
	const int distance = getDistanceSquared(x, y);
	if (distance > NEAR_PIXELS_SQUARED || distance >= getDistanceSquared(m_iLabelX, m_iLabelY))
		return false;
	m_iLabelX = x;
	m_iLabelY = y;
	return true;
}
