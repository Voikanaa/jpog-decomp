#include "game/ATerraformPreset.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/APlayerInfo.h"
#include "game/ASoundManager.h"
#include "game/ASplashParticles.h"
#include "game/ASteer.h"
#include "game/ATacMapState.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/AUnit.h"
#include "game/AUnitManager.h"
#include "game/AVibrationManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "simjpterrain/APerlinNoise.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(ATerraformPreset)
JPOG_DEFINE_CLASS_COMMON(ATerraformPreset, AScrollingState)

const float ATerraformPreset::s_mfLakeHeight = -3.0f;
const float ATerraformPreset::s_mfHillHeight = 12.0f;
const float ATerraformPreset::s_mfMountainHeight = 26.0f;

namespace
{

using TerrainType = ASimJPHeightField::TERRAIN_TYPE;

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x5704B);
constexpr auto MONEY_TYPE = static_cast<APlayerInfo::MoneyType>(8);
constexpr unsigned int MAX_UNITS = 50;
constexpr float SELECTION_START_SIZE = 7.0f;
constexpr float HINT_TIME = 2.0f;
constexpr float PREVIEW_STEP = 4.0f;
constexpr float COST_STEP = 2.0f;
constexpr float LAKE_SLOPE = 3.0f; // not TerraFormLakeDeformRatio, which the preview has
constexpr float SHALLOW_WATER_HEIGHT = -1.0f;
constexpr float PARTICLES_ABOVE_GROUND = 5.0f; // y points down
constexpr float PARTICLES_IN_MOUNTAIN = 8.0f;

enum Sound : int
{
	SOUND_BLOCKED = 0xB,
	SOUND_TERRAFORM = 0xC,
	SOUND_LAKE = 0xA6,
	SOUND_NO_MONEY = 0x21E
};

enum Text : int
{
	TEXT_NO_MONEY = 0x1407,
	TEXT_BUILDING = 0x1409,
	TEXT_ROAD = 0x140A,
	TEXT_SAFARI_POINT = 0x140B,
	TEXT_IMPOSSIBLE = 0x140C,
	TEXT_UNITS = 0x1467
};

// What ASimJPHeightField::CreateTerrain makes of each type, and how much of its height is noise.
struct Shape
{
	TerrainType m_eTerrain;
	AConstantTypes::eFloatConstants m_eSlope;
	float m_fBaseShare;
	float m_fNoiseShare;
	float m_fLacunarity;
};

constexpr Shape SHAPES[ATerraformPreset::TERRAFORM_COUNT] = {
    {ASimJPHeightField::TERRAIN_TYPE_SHALLOW_WATER, AConstantTypes::TerraFormLakeDeformRatio, 1.0f - 0.6f, 0.6f,
     200.4f},
    {ASimJPHeightField::TERRAIN_TYPE_MOUNTAINS, AConstantTypes::TerraFormMountainDeformRatio, 0.8f, 0.2f, 60.4f},
    {ASimJPHeightField::TERRAIN_TYPE_HILLS, AConstantTypes::TerraFormHillDeformRatio, 0.8f, 0.2f, 50.4f},
    // The lakes of new islands and levelled ground are the same to the height field.
    {ASimJPHeightField::TERRAIN_TYPE_LAKE, AConstantTypes::TerraFormFlatDeformRatio, 0.9f, 0.1f, 70.4f},
};

// The slopes at both edges of new terrain, along one side.
struct Edges
{
	float m_fFirst;
	float m_fSlopeEnd;   // of the first edge's slope
	float m_fSlopeStart; // of the last edge's
	float m_fLast;

	bool IsOnSlope(float position) const { return position > m_fSlopeStart || position < m_fSlopeEnd; }
	// How much of the terrain's height a position gets.
	float GetShare(float position, bool useReciprocals) const
	{
		const auto divide = [&](float dividend, float divisor)
		{ return useReciprocals ? 1.0f / divisor * dividend : dividend / divisor; };
		float share = 1.0f;
		if (position > m_fSlopeStart)
			share = 1.0f - divide(position - m_fSlopeStart, m_fLast - m_fSlopeStart);
		if (position < m_fSlopeEnd)
			share = std::min(share, divide(position - m_fFirst, m_fSlopeEnd - m_fFirst));
		return share;
	}
	// How far on a slope a position is.
	float GetDistance(float position) const
	{
		return std::max({position - m_fSlopeStart, m_fSlopeEnd - position, 0.0f});
	}
};

ASimJPHeightField& GetHeightField()
{
	return *static_cast<ASimJPHeightField*>(AParkManager::GetTerrain()->GetHeightField());
}

// Into the field: positions up to one past the last cell are left alone.
float ClipToField(float position, unsigned int size)
{
	if (position < 0.0f)
		return 0.0f;
	return position < static_cast<float>(size) ? position : static_cast<float>(size) - 1.0f;
}

float GetLastX()
{
	return static_cast<float>(AParkManager::GetTerrain()->GetSizeX() - 1);
}

float GetLastZ()
{
	return static_cast<float>(AParkManager::GetTerrain()->GetSizeZ() - 1);
}

void InitializeNoise(APerlinNoise& noise, float lacunarity, float roughness)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	noise.InitializePerlinNoise(1, lacunarity, roughness, 0.0f, 0.0f, static_cast<float>(terrain.GetSizeX()) / 2000.0f,
	                            static_cast<float>(terrain.GetSizeZ()) / 2000.0f, 2000.0f, 2000.0f);
}

// How much of a change the slope of a lake gets: gentle in the shallow part.
float GetLakeGain(float share)
{
	constexpr float SHALLOW = 0.2f;
	constexpr float DEEP = 1.0f - SHALLOW;
	return share < SHALLOW ? TMath::Gain075(share * DEEP) * SHALLOW
	                       : TMath::Gain075((share - SHALLOW) * (1.0f / DEEP)) * DEEP + SHALLOW;
}

// The bottom of a lake has less noise in the middle.
float SmoothLakeFloor(float noise, float share)
{
	constexpr float SMOOTH = 0.8f;
	if (!(share > SMOOTH))
		return noise;
	float factor = 1.0f - (share - SMOOTH) * (1.0f / (1.0f - SMOOTH));
	TMath::Clip(factor, 0.0f, 1.0f);
	return noise * factor;
}

unsigned int AlignToCell(float position)
{
	return static_cast<unsigned int>(static_cast<int>(position)) & ~7u;
}

TVector3 GetMiddle(const TVector3& start, const TVector3& end)
{
	TVector3 middle = end;
	middle.Subtract(start);
	middle.Multiply(0.5f);
	middle.Add(start);
	return middle;
}

// The splash of a new lake, or the earth that new terrain throws up.
void ShowParticles(const TVector3& position, float size, bool isLake)
{
	AParticleSystem& system = *jpog::GetParticleSystem();
	const TVector3& up = TVector3::VEC_NEGY;
	ASplashParticles* particles = isLake
	                                  ? system.CreateSplashParticles(position, up, 0.0f, 1.0f, 3.0f, 1.0f, 5.0f, 0.0f)
	                                  : system.CreateSplashParticles(position, up, 0.5f, 1.5f, 1.5f, 1.0f, 5.0f, 1.0f);
	if (particles == nullptr)
		return; // there are too many
	if (isLake)
	{
		particles->SetSize(1.14f, 8.07f);
		particles->SetMaterial(AParticleSystem::MATERIAL_SPLASH);
		particles->SetLifeLostPerSecond(0.820008f);
		particles->SetForce(7.143f);
		particles->SetWeight(1.5432f);
		particles->SetColours(Toshi::TVector4(82.0f / 255.0f, 91.0f / 255.0f, 142.0f / 255.0f, 108.0f / 255.0f),
		                      Toshi::TVector4(238.0f / 255.0f, 238.0f / 255.0f, 244.0f / 255.0f, 0.0f));
		particles->SetForceRandoms(0.0f, 8.0f, 1.0f);
		particles->SetDirection(up);
	}
	else
	{
		particles->SetNumParticles(0);
		particles->SetSize(1.14f, 12.37f);
		particles->SetLifeLostPerSecond(1.171646f);
		particles->SetForce(0.0f);
		particles->SetWeight(0.0f);
		particles->SetColours(Toshi::TVector4(130.0f / 255.0f, 100.0f / 255.0f, 60.0f / 255.0f, 108.0f / 255.0f),
		                      Toshi::TVector4(184.0f / 255.0f, 147.0f / 255.0f, 111.0f / 255.0f, 0.0f));
		particles->SetForceRandoms(0.0f, 20.0f, 1.0f);
		particles->SetDirection(TVector3::VEC_ZERO);
		particles->SetFlat(true);
	}
	particles->SetLooping(false);
	particles->SetRadius(0.3f * size);
	particles->SetChangingColour(true);
	particles->SetStartSizeRandom(0.0f);
	particles->SetLifeLostRandom(0.4f);
	particles->Initialize();
	particles->SetNumParticles(100);
}

} // namespace

// The square around the target that the player shapes.
struct jpog::TerraformSquare
{
	ATerraformPreset& state;

	float GetSize() const { return state.m_afSizes[state.m_iSize]; }
	void Select() const
	{
		const float halfSize = GetSize() * 0.5f;
		state.m_vStart.x = -halfSize + state.m_vTarget.x;
		state.m_vStart.z = -halfSize + state.m_vTarget.z;
		state.m_vEnd.x = state.m_vTarget.x + halfSize;
		state.m_vEnd.z = halfSize + state.m_vTarget.z;
	}
	void UpdateMountainHeight() const
	{
		state.m_fHeight =
		    GetSize() / state.m_afSizes[ATerraformPreset::NUM_SIZES - 1] * ATerraformPreset::s_mfMountainHeight;
	}
	void ShowHint(int text) const
	{
		state.GetHUDState().SetHintMessage(Toshi::TSystem::GetLocale()->Get(text), 0.0f);
		state.m_fHintTime = HINT_TIME;
	}
};

// It needs a type.
TObject* TSTDCALL ATerraformPreset::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL ATerraformPreset::CreateObjectInPlace(void*)
{
	return nullptr;
}

ATerraformPreset::ATerraformPreset(TERRAFORM_TYPE type) : m_eType(type)
{
	const auto setSizes = [this](AConstantTypes::eFloatConstants small, AConstantTypes::eFloatConstants medium,
	                             AConstantTypes::eFloatConstants large)
	{
		m_afSizes[0] = AConstants::GetFloatConstant(small);
		m_afSizes[1] = AConstants::GetFloatConstant(medium);
		m_afSizes[2] = AConstants::GetFloatConstant(large);
	};
	using Constants = AConstantTypes;
	switch (type)
	{
	case TERRAFORM_LAKE:
		m_fHeight = s_mfLakeHeight;
		setSizes(Constants::TerraFormLakeLevel0Width, Constants::TerraFormLakeLevel1Width,
		         Constants::TerraFormLakeLevel2Width);
		break;
	case TERRAFORM_MOUNTAIN:
		setSizes(Constants::TerraFormMountainLevel0Width, Constants::TerraFormMountainLevel1Width,
		         Constants::TerraFormMountainLevel2Width);
		jpog::TerraformSquare{*this}.UpdateMountainHeight();
		break;
	case TERRAFORM_HILL:
		m_fHeight = s_mfHillHeight;
		setSizes(Constants::TerraFormHillLevel0Width, Constants::TerraFormHillLevel1Width,
		         Constants::TerraFormHillLevel2Width);
		break;
	default:
		m_fHeight = AParkManager::GetParkManager()->GetBuildingFlattenHeight();
		setSizes(Constants::TerraFormFlatLevel0Width, Constants::TerraFormFlatLevel1Width,
		         Constants::TerraFormFlatLevel2Width);
		break;
	}
}

ATerraformPreset::~ATerraformPreset()
{
	for (TObject* object : m_apObjects)
		if (object)
			object->Delete();
}

bool ATerraformPreset::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	if (m_bFree)
	{
		if (IsInput(event->GetDoodad(), AGUICommands::COMMAND_UP))
		{
			m_fHeight = std::min(m_fHeight + 1.0f, m_fMaxHeight);
			return true;
		}
		if (IsInput(event->GetDoodad(), AGUICommands::COMMAND_DOWN))
		{
			m_fHeight = std::max(m_fHeight - 1.0f, m_fMinHeight);
			return true;
		}
	}
	return AScrollingState::ProcessInput(event, map);
}

bool ATerraformPreset::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	const auto setSize = [this](int size)
	{
		m_iSize = size;
		if (m_eType == TERRAFORM_MOUNTAIN)
			jpog::TerraformSquare{*this}.UpdateMountainHeight();
	};
	switch (command)
	{
	case AGUICommands::COMMAND_PLACE:
		if (!m_bDragging && !m_bPreset)
		{
			m_vStart = jpog::GetTarget()->GetTargettedTerrain();
			m_vEnd = m_vStart;
			m_vEnd.x += SELECTION_START_SIZE;
			m_vEnd.z += SELECTION_START_SIZE;
			m_bDragging = true;
			return true;
		}
		if (m_bPreset)
			jpog::TerraformSquare{*this}.Select();
		ClipSelection();
		if (CanTerraform() && PayForTerraForm())
			TerraformSelection();
		return true;
	case AGUICommands::COMMAND_PREV_SELECTION:
		if (m_iSize > 0)
			setSize(m_iSize - 1);
		return true;
	case AGUICommands::COMMAND_NEXT_SELECTION:
		if (m_iSize + 1 < NUM_SIZES)
			setSize(m_iSize + 1);
		return true;
	case AGUICommands::COMMAND_SIZE:
		setSize((m_iSize + 1) % NUM_SIZES);
		return true;
	case AGUICommands::COMMAND_BACK:
		if (m_bDragging)
			m_bDragging = false;
		else
			RemoveSelf();
		return true;
	case AGUICommands::COMMAND_MENU:
		RemoveSelf();
		return true;
	case AGUICommands::COMMAND_TAC_MAP_ACTIVATE:
		TransferControl(new ATacMapState);
		return true;
	default:
		return AGameState::ProcessCommand(command, widget);
	}
}

bool ATerraformPreset::OnUpdate(float deltaTime)
{
	m_fHintTime -= deltaTime;
	if (m_fHintTime < 0.0f)
		GetHUDState().SetHintMessage(Toshi::TLString(), 0.0f);

	if (m_bDragging || m_bPreset)
	{
		float left;
		float top;
		float right;
		float bottom;
		if (m_bDragging)
		{
			ClipSelection();
			std::tie(left, right) = std::minmax(m_vStart.x, m_vEnd.x);
			std::tie(top, bottom) = std::minmax(m_vStart.z, m_vEnd.z);
		}
		else
		{
			m_vTarget = jpog::GetTarget()->GetTargettedTerrain();
			const float halfSize = jpog::TerraformSquare{*this}.GetSize() * 0.5f;
			left = -halfSize + m_vTarget.x;
			top = -halfSize + m_vTarget.z;
			right = m_vTarget.x + halfSize;
			bottom = halfSize + m_vTarget.z;
		}
		const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
		left = ClipToField(left, terrain.GetSizeX());
		top = ClipToField(top, terrain.GetSizeZ());
		right = ClipToField(right, terrain.GetSizeX());
		bottom = ClipToField(bottom, terrain.GetSizeZ());
		if (m_bFree)
		{
			GetEndPoint();
			for (float* edge : {&left, &top, &right, &bottom})
				*edge = static_cast<float>(AlignToCell(*edge));
		}
		if (right == left || bottom == top)
		{
			m_iCost = -1;
			ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
		}
		else
		{
			m_iCost = GetCostForSection(left, top, right, bottom, COST_STEP, COST_STEP, m_fHeight);
			const Shape& shape = SHAPES[m_eType];
			AParkManager::GetTerrainSelection()->RenderTerrainMesh(
			    left, top, right, bottom, PREVIEW_STEP, PREVIEW_STEP, m_fHeight,
			    AConstants::GetFloatConstant(shape.m_eSlope), shape.m_eTerrain);
		}
	}

	// As in the original, they stay in the language of the first time.
	static const Toshi::TLString s_aDescriptions[TERRAFORM_COUNT] = {
	    Toshi::TSystem::GetLocale()->Get("Menu_ParkManager_Lake"),
	    Toshi::TSystem::GetLocale()->Get("Menu_ParkManager_Mountain"),
	    Toshi::TSystem::GetLocale()->Get("Menu_ParkManager_Hill"),
	    Toshi::TSystem::GetLocale()->Get("Menu_ParkManager_Flatten"),
	};
	if (m_iCost < 0)
		AParkManager::GetPlayerInfo()->ClearMoneyPreview();
	else
		AParkManager::GetPlayerInfo()->SetMoneyPreview(m_iCost, MONEY_TYPE, s_aDescriptions[m_eType]);

	m_fTimeSinceUnitCheck += deltaTime;
	if (m_fTimeSinceUnitCheck >= m_fUnitCheckPeriod)
	{
		m_fTimeSinceUnitCheck = 0.0f;
		RecheckForUnits(false);
	}
	return AScrollingState::OnUpdate(deltaTime);
}

void ATerraformPreset::OnInsertion()
{
	AGameState::OnInsertion();
	AParkManager::GetTerrainSelection()->Activate(true);
	AParkManager::GetTerrainSelection()->ClearTerraformObstructions();
	GetHUDState().SetHUD(HUD_COMPONENTS);
	ACameraManager::GetCameraManager()->GetActiveCamera()->GotoMaxHeight();
}

void ATerraformPreset::OnRemoval()
{
	AGameState::OnRemoval();
	AParkManager::GetTerrainSelection()->Activate(false);
	AParkManager::GetTerrainSelection()->ClearTerraformObstructions();
	AParkManager::GetPlayerInfo()->ClearMoneyPreview();
}

void ATerraformPreset::OnActivate()
{
	AScrollingState::OnActivate();
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_SIZE);
}

void ATerraformPreset::OnDeactivate()
{
	AScrollingState::OnDeactivate();
}

void ATerraformPreset::Render()
{
}

// The volume of earth that is moved, less 10 cm everywhere. Goes through the same steps as
// ASimJPHeightField::CreateTerrain, but not with the same shape for lakes, nor with the slopes of mountains.
int ATerraformPreset::GetCostForSection(float left, float top, float right, float bottom, float stepX, float stepZ,
                                        float height)
{
	const float width = right + -left;
	const float depth = -top + bottom;
	if (width <= 0.0f || depth <= 0.0f)
		return 0;
	if (right == left || left == 1.0f + right || top == bottom || top == 1.0f + bottom)
		return -1;

	const Shape& shape = SHAPES[m_eType];
	const float slope = AConstants::GetFloatConstant(shape.m_eSlope);
	ASimJPHeightField& field = GetHeightField();
	field.CalcBlendArea(ASimJPHeightField::TERRAIN_TYPE_LAKE, static_cast<unsigned int>(static_cast<int>(left)),
	                    static_cast<unsigned int>(static_cast<int>(top)),
	                    static_cast<unsigned int>(static_cast<int>(right)),
	                    static_cast<unsigned int>(static_cast<int>(bottom)), height, slope);
	const float baseHeight = shape.m_fBaseShare * height;
	const float noiseHeight = shape.m_fNoiseShare * height;
	if (m_eType == TERRAFORM_LAKE && height > -0.2f)
		return -1;

	APerlinNoise noise(0x9F44D);
	APerlinNoise fineNoise(0x9F44D);
	InitializeNoise(noise, shape.m_fLacunarity, 0.01f);
	if (m_eType == TERRAFORM_MOUNTAIN)
		InitializeNoise(fineNoise, 400.4f, 0.1f);

	float sum = 0.0f;
	float lowest = 100.0f; // on the slopes
	int count = 0;
	const auto addPosition = [&](float x, float z)
	{
		const auto cellX = static_cast<unsigned int>(static_cast<int>(x));
		const auto cellZ = static_cast<unsigned int>(static_cast<int>(z));
		const float oldHeight = field.GetHeight(cellX, cellZ);
		if (m_eType == TERRAFORM_LAKE && oldHeight < 0.0f)
			return; // already a lake

		const Edges edgesZ{top, static_cast<float>(field.GetBlendZStart(cellX)),
		                   static_cast<float>(field.GetBlendZEnd(cellX)), bottom};
		const Edges edgesX{left, static_cast<float>(field.GetBlendXStart(cellZ)),
		                   static_cast<float>(field.GetBlendXEnd(cellZ)), right};
		const bool onSlope = edgesX.IsOnSlope(x) || edgesZ.IsOnSlope(z);
		const float share = edgesX.GetShare(x, false) * edgesZ.GetShare(z, true);

		float newHeight;
		if (m_eType == TERRAFORM_MOUNTAIN)
		{
			const float level = noise.GetPerlinNoise(x, z) * noiseHeight + baseHeight;
			const float fine = fineNoise.GetPerlinNoise(x, z);
			newHeight = std::max(share * (fine + fine + level), oldHeight);
		}
		else
		{
			float noiseValue = noise.GetPerlinNoise(x, z);
			if (m_eType == TERRAFORM_LAKE)
				noiseValue = SmoothLakeFloor(noiseValue, share);
			newHeight = noiseValue * noiseHeight + baseHeight;
			if (newHeight > oldHeight)
			{
				newHeight = newHeight * share;
				if (newHeight < oldHeight)
					return;
			}
			else
			{
				const float distance = std::max(edgesX.GetDistance(x), edgesZ.GetDistance(z));
				newHeight = newHeight + distance * (1.0f / slope);
				if (newHeight > oldHeight)
					return;
			}
		}

		if (onSlope)
		{
			const float gain = m_eType == TERRAFORM_LAKE ? GetLakeGain(share) : TMath::Gain075(share);
			newHeight = TMath::LERP(oldHeight, newHeight, gain);
		}
		if (m_eType == TERRAFORM_LAKE)
			newHeight = std::max(newHeight, SHALLOW_WATER_HEIGHT);
		if (onSlope)
			lowest = std::min(lowest, newHeight);
		sum += std::fabs(oldHeight - newHeight);
	};
	const auto endX = static_cast<unsigned int>(TMath::RoundToInt(right));
	const auto endZ = static_cast<unsigned int>(TMath::RoundToInt(bottom));
	const auto cellStepX = static_cast<unsigned int>(TMath::RoundToInt(stepX));
	const auto cellStepZ = static_cast<unsigned int>(TMath::RoundToInt(stepZ));
	float z = top;
	for (auto cellZ = static_cast<unsigned int>(static_cast<int>(top)); cellZ <= endZ; cellZ += cellStepZ, z += stepZ)
	{
		float x = left;
		for (auto cellX = static_cast<unsigned int>(static_cast<int>(left)); cellX < endX;
		     cellX += cellStepX, x += stepX, ++count)
			addPosition(x, z);
	}
	if (m_eType == TERRAFORM_LAKE && lowest > 0.1f)
		return -1;

	const float area = width * 0.125f * depth * 0.125f;
	const float volume = sum / static_cast<float>(count) * area - area * 0.1f;
	// Without any positions it isn't a number.
	return volume >= 0.0f ? static_cast<int>(
	                            static_cast<float>(AConstants::GetIntConstant(AConstantTypes::TerraformCost)) * volume)
	                      : 0;
}

void ATerraformPreset::ClipSelection()
{
	const float lastX = GetLastX();
	const float lastZ = GetLastZ();
	TMath::Clip(m_vEnd.x, 0.0f, lastX);
	TMath::Clip(m_vEnd.z, 0.0f, lastZ);
	TMath::Clip(m_vStart.x, 0.0f, lastX);
	TMath::Clip(m_vStart.z, 0.0f, lastZ);
}

void ATerraformPreset::GetEndPoint()
{
	m_vEnd = jpog::GetTarget()->GetTargettedTerrain();
	if (m_vEnd.x == m_vStart.x)
		m_vEnd.x += SELECTION_START_SIZE;
	if (m_vEnd.z == m_vStart.z)
		m_vEnd.z += SELECTION_START_SIZE;
}

void ATerraformPreset::TerraformSelection()
{
	if (m_vEnd.x < m_vStart.x)
		std::swap(m_vStart.x, m_vEnd.x);
	if (m_vEnd.z < m_vStart.z)
		std::swap(m_vStart.z, m_vEnd.z);
	const unsigned int left = AlignToCell(std::max(m_vStart.x, 0.0f));
	const unsigned int top = AlignToCell(std::max(m_vStart.z, 0.0f));
	const unsigned int right = AlignToCell(std::min(m_vEnd.x, GetLastX()));
	const unsigned int bottom = AlignToCell(std::min(m_vEnd.z, GetLastZ()));
	if (left >= right || top >= bottom)
		return;

	const auto create = [&](float height, float slope)
	{ GetHeightField().CreateTerrain(SHAPES[m_eType].m_eTerrain, left, top, right, bottom, height, slope); };
	// Quirk `terraform-hill-slope`: the original gives hills the slope of mountains, while the preview and the cost
	// have that of hills.
	const float mountainSlope = AConstants::GetFloatConstant(AConstantTypes::TerraFormMountainDeformRatio);
	switch (m_eType)
	{
	case TERRAFORM_LAKE:
		create(s_mfLakeHeight, LAKE_SLOPE);
		break;
	case TERRAFORM_MOUNTAIN:
		create(jpog::TerraformSquare{*this}.GetSize() / m_afSizes[NUM_SIZES - 1] * s_mfMountainHeight, mountainSlope);
		break;
	case TERRAFORM_HILL:
		create(s_mfHillHeight, mountainSlope);
		break;
	default:
		create(m_fHeight, AConstants::GetFloatConstant(AConstantTypes::TerraFormFlatDeformRatio));
		break;
	}
	ASoundManager::GetInstance()->PlaySound(m_eType == TERRAFORM_LAKE ? SOUND_LAKE : SOUND_TERRAFORM);

	const float halfWidth = (m_vEnd.x - m_vStart.x) * 0.5f;
	const float halfDepth = (m_vEnd.z - m_vStart.z) * 0.5f;
	const float halfSize = std::max(halfWidth, halfDepth);
	TVector3 middle = GetMiddle(m_vStart, m_vEnd);
	const float radius = halfSize * 2.0f;
	AVibrationManager::GetVibrationManager()->AddVibration(Toshi::TVector4(middle.x, middle.y, middle.z, 1.0f), 128.0f,
	                                                       1.0f, radius, radius + radius, 2);

	if (m_eType == TERRAFORM_LAKE)
	{
		middle.y = SHALLOW_WATER_HEIGHT;
	}
	else
	{
		jpog::PutOnGround(middle);
		middle.y -= PARTICLES_ABOVE_GROUND;
		if (m_eType == TERRAFORM_MOUNTAIN)
			middle.y += PARTICLES_IN_MOUNTAIN;
	}
	ShowParticles(middle, halfSize, m_eType == TERRAFORM_LAKE);
	AParkManager::GetTerrainSelection()->RefreshTerrainObjects();
}

bool ATerraformPreset::CanTerraform()
{
	const auto [left, right] = std::minmax({static_cast<int>(m_vStart.x), static_cast<int>(m_vEnd.x)});
	const auto [top, bottom] = std::minmax({static_cast<int>(m_vStart.z), static_cast<int>(m_vEnd.z)});
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const unsigned int shift = ASimJPTerrain::s_uiTerrainUIShift;
	const auto align = [shift](int position)
	{ return static_cast<int>(static_cast<unsigned int>(position) >> shift << shift); };
	for (int z = align(top); z <= bottom; ++z)
	{
		for (int x = align(left); x <= right; ++x)
		{
			const auto cellX = static_cast<unsigned int>(x);
			const auto cellZ = static_cast<unsigned int>(z);
			if (!terrain.IsObstructed(cellX, cellZ))
				continue;
			const unsigned int content = terrain.GetUIFlags(x, z);
			if (content == ASimJPTerrain::s_uiFence || content == ASimJPTerrain::s_uiWater)
				continue;
			if (content == ASimJPTerrain::s_uiBuilding || content == ASimJPTerrain::s_uiFreeBuilding ||
			    content >= ASimJPTerrain::s_uiFreeBuildingHighRectBL)
			{
				jpog::TerraformSquare{*this}.ShowHint(TEXT_BUILDING);
			}
			else if (content == ASimJPTerrain::s_uiSafariPoint)
			{
				if (m_eType == TERRAFORM_LAKE || m_eType == TERRAFORM_FLATTEN)
					continue;
				jpog::TerraformSquare{*this}.ShowHint(TEXT_SAFARI_POINT);
			}
			else if (content == ASimJPTerrain::s_uiRoad)
			{
				if (m_eType == TERRAFORM_FLATTEN)
					continue;
				jpog::TerraformSquare{*this}.ShowHint(TEXT_ROAD);
			}
			ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
			return false;
		}
	}
	return RecheckForUnits(true);
}

bool ATerraformPreset::PayForTerraForm()
{
	if (m_iCost < 0)
	{
		jpog::TerraformSquare{*this}.ShowHint(TEXT_IMPOSSIBLE);
		return false;
	}
	if (m_iCost == 0)
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
		return false;
	}
	APlayerInfo& player = *AParkManager::GetPlayerInfo();
	if (m_iCost > player.GetPlayerMoney())
	{
		jpog::TerraformSquare{*this}.ShowHint(TEXT_NO_MONEY);
		ASoundManager::GetInstance()->PlaySound(SOUND_NO_MONEY);
		return false;
	}
	player.HaveCost(m_iCost, MONEY_TYPE);
	return true;
}

bool ATerraformPreset::RecheckForUnits(bool isWarning)
{
	ATerrainSelection& selection = *AParkManager::GetTerrainSelection();
	selection.ClearTerraformObstructions();
	jpog::TerraformSquare{*this}.Select();
	const int left = static_cast<int>(m_vStart.x);
	const int top = static_cast<int>(m_vStart.z);
	const int right = static_cast<int>(m_vEnd.x);
	const int bottom = static_cast<int>(m_vEnd.z);
	const TVector3 middle(static_cast<float>(left + right) / 2.0f, 0.0f, static_cast<float>(top + bottom) / 2.0f);

	unsigned int numUnits = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    middle, static_cast<float>(std::max(right - left, bottom - top)), numUnits, false, MAX_UNITS, false, nullptr);
	const TClass* dynamicsSteer = TClass::Find("ADynamicsSteer", &ASteer::m_sClass);
	bool isAnyoneThere = false;
	for (unsigned int i = 0; i < numUnits; ++i)
	{
		AUnit& unit = *units[i].m_pUnit;
		if (unit.IsDying())
			continue;
		TVector3 position;
		unit.GetSteer().GetPosition(position);
		const int x = TMath::RoundToInt(position.x);
		const int z = TMath::RoundToInt(position.z);
		if (x < left || x > right || z < top || z > bottom || (dynamicsSteer && unit.GetSteer().IsA(*dynamicsSteer)))
			continue;
		isAnyoneThere = true;
		selection.AddTerraformObstruction(static_cast<unsigned int>(x), static_cast<unsigned int>(z));
	}
	if (isAnyoneThere && isWarning)
	{
		jpog::TerraformSquare{*this}.ShowHint(TEXT_UNITS);
		ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
	}
	return !isAnyoneThere;
}
