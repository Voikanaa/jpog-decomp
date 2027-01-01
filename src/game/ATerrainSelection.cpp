#include "game/ATerrainSelection.h"

#include "game/AActiveUnit.h"
#include "game/ACameraManager.h"
#include "game/AParkManager.h"
#include "game/ASoundManager.h"
#include "game/ASteerManager.h"
#include "game/ATarget.h"
#include "game/ATreeManager.h"
#include "game/AUnitArtifact.h"
#include "game/AUnitFood.h"
#include "game/AUnitManager.h"
#include "game/AUnitTerritory.h"
#include "game/AWallManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSysMesh.h"
#include "toshi/terrain/TTerrainDecal.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TRenderInterface;
using Toshi::TSysMaterial;
using Toshi::TSysMesh;
using Toshi::TSysShader;
using Toshi::TTask;
using Toshi::TVector2;
using Toshi::TVector3;

jpog::SelectionMesh::~SelectionMesh()
{
	if (pMesh)
		pMesh->DestroyResource();
}

JPOG_DEFINE_CLASS(ATerrainSelection, TTask)

const TVector3 ATerrainSelection::sm_vStandardCol(1.0f, 1.0f, 1.0f);
const TVector3 ATerrainSelection::sm_vValidCol(0.21960784f, 0.5803922f, 0.8862745f);
const TVector3 ATerrainSelection::sm_vInvalidCol(0.8862745f, 0.26666668f, 0.21960784f);
const TVector3 ATerrainSelection::sm_vValidRoadPointCol(0.0f, 1.0f, 0.0f);
const TVector3 ATerrainSelection::sm_vValidSafariPointCol(1.0f, 1.0f, 0.3f);
const unsigned int ATerrainSelection::s_iMaxDim = 20;
const unsigned int ATerrainSelection::s_iMinDim = 2;
const unsigned int ATerrainSelection::s_iDimStep = 2;

namespace
{

constexpr int NUM_MESHES = 128; // and as many footprints
constexpr int SOUND_NOT_POSSIBLE = 0xB;
constexpr int SECTION_SIZE = 16;

// A mesh of the preview has this many vertices along each side.
constexpr int MESH_SIZE = 17;
constexpr int MESH_VERTICES = MESH_SIZE * MESH_SIZE;

struct Vertex
{
	float x, y, z;
	unsigned int uiColour;
	float u, v;
};
static_assert(sizeof(Vertex) == TSysMesh::VERTEX_SIZE);

ASimJPTerrain& GetTerrain()
{
	return *AParkManager::GetTerrain();
}

ASimJPHeightField& GetHeightField()
{
	return *static_cast<ASimJPHeightField*>(GetTerrain().GetHeightField());
}

float GetHeightAt(const TVector2& position)
{
	return GetHeightField().GetHeight(static_cast<unsigned int>(static_cast<int>(position.x)),
	                                  static_cast<unsigned int>(static_cast<int>(position.y)));
}

float GetHeightAt(float x, float z)
{
	return GetHeightAt(TVector2(x, z));
}

TSysShader& GetSystemShader()
{
	return *static_cast<TSysShader*>(
	    TRenderInterface::GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS));
}

unsigned int ToColour(const TVector3& colour)
{
	const auto toByte = [](float value) { return static_cast<unsigned int>(static_cast<int>(value * 255.0f)); };
	return 0xFF000000 | toByte(colour.x) << 16 | toByte(colour.y) << 8 | toByte(colour.z);
}

float GetCellMiddle(float position)
{
	const unsigned int shift = ASimJPTerrain::s_uiTerrainUIShift;
	return static_cast<float>((static_cast<int>(position) >> shift << shift) +
	                          static_cast<int>(ASimJPTerrain::s_uiTerrainUIBlockSize / 2));
}

template <class T> void DeleteAll(Toshi::TQList<T>& list)
{
	while (T* element = list.PopFront())
		delete element;
}

// The preview

// How a position along one side is on the slopes of new terrain, as when ASimJPHeightField::CreateTerrain makes it.
struct Blend
{
	float fShare = 1.0f; // of the terrain's height
	bool bIsOnSlope = false;
	bool bIsAtStart = false; // keeps its value on flat ground

	// The slopes end at `slopeEnd` and start again at `slopeStart`.
	void Update(float position, float first, float slopeEnd, float slopeStart, float last)
	{
		const float fromStart = (position - first) * (1.0f / (slopeEnd - first));
		const float toEnd = 1.0f - (position - slopeStart) * (1.0f / (last - slopeStart));
		bIsOnSlope = true;
		if (position > slopeStart)
		{
			bIsAtStart = position < slopeEnd;
			fShare = bIsAtStart ? std::min(toEnd, fromStart) : toEnd;
		}
		else if (position < slopeEnd)
		{
			bIsAtStart = true;
			fShare = fromStart;
		}
		else
		{
			bIsOnSlope = false;
			fShare = 1.0f;
		}
	}

	static float GetDistance(float position, float slopeEnd, float slopeStart)
	{
		const float distance = slopeStart < position ? position - slopeStart : 0.0f;
		return position < slopeEnd ? std::max(distance, slopeEnd - position) : distance;
	}
};

struct Preview
{
	ASimJPHeightField::TERRAIN_TYPE eType;
	float fLeft, fTop, fRight, fBottom;
	float fHeight;
	float fSlope;

	Blend oBlendX = {};
	Blend oBlendZ = {};
	float fEdgeX = 0.0f; // the height at the left or right end; the original doesn't set it at first

	float GetNewHeight(float x, float z, float oldHeight)
	{
		ASimJPHeightField& field = GetHeightField();
		const auto column = static_cast<unsigned int>(x);
		const auto row = static_cast<unsigned int>(z);
		const float slopeEndX = field.GetBlendXStart(row);
		const float slopeStartX = field.GetBlendXEnd(row);
		const float slopeEndZ = field.GetBlendZStart(column);
		const float slopeStartZ = field.GetBlendZEnd(column);
		oBlendX.Update(x, fLeft, slopeEndX, slopeStartX, fRight);
		oBlendZ.Update(z, fTop, slopeEndZ, slopeStartZ, fBottom);
		const bool isOnSlope = oBlendX.bIsOnSlope || oBlendZ.bIsOnSlope;
		const float share = oBlendZ.fShare * oBlendX.fShare;
		const float level = GetLevel();

		float height;
		if (eType == ASimJPHeightField::TERRAIN_TYPE_MOUNTAINS || level > oldHeight)
		{
			height = std::max(level * share, oldHeight);
		}
		else
		{
			const float distance =
			    std::max(Blend::GetDistance(x, slopeEndX, slopeStartX), Blend::GetDistance(z, slopeEndZ, slopeStartZ));
			height = std::min(distance / fSlope + level, oldHeight);
		}

		switch (eType)
		{
		case ASimJPHeightField::TERRAIN_TYPE_MOUNTAINS:
		case ASimJPHeightField::TERRAIN_TYPE_HILLS:
			return isOnSlope ? TMath::LERP(oldHeight, height, TMath::Gain075(share)) : height;
		case ASimJPHeightField::TERRAIN_TYPE_SHALLOW_WATER:
			if (!isOnSlope)
				return SHALLOW_WATER_HEIGHT;
			return std::max(std::min(TMath::LERP(oldHeight, height, TMath::Gain075(share)), oldHeight),
			                SHALLOW_WATER_HEIGHT);
		case ASimJPHeightField::TERRAIN_TYPE_LAKE:
			return GetLakeHeight(x, z, oldHeight, height, isOnSlope, share);
		}
		return oldHeight;
	}

private:
	static constexpr float SHALLOW_WATER_HEIGHT = -1.0f;

	// Away from the edges. The noise is taken to be a half everywhere.
	float GetLevel() const
	{
		float noise = 0.2f;
		float base = 0.8f;
		if (eType == ASimJPHeightField::TERRAIN_TYPE_LAKE)
		{
			noise = 0.1f;
			base = 0.9f;
		}
		else if (eType == ASimJPHeightField::TERRAIN_TYPE_SHALLOW_WATER)
		{
			noise = 0.75f;
			base = 1.0f - 0.75f;
		}
		return noise * fHeight * 0.5f + base * fHeight;
	}

	float GetLakeHeight(float x, float z, float oldHeight, float height, bool isOnSlope, float share)
	{
		float gain = 1.0f;
		if (isOnSlope)
		{
			const float edgeZ = GetHeightAt(x, oBlendZ.bIsAtStart ? fTop : fBottom);
			if (oBlendX.bIsOnSlope)
				fEdgeX = GetHeightAt(oBlendX.bIsAtStart ? fLeft : fRight, z);
			// Quirk `terrain-selection-edge`: the original forgets the other edge if only that has a slope here.
			const float edge = oBlendX.bIsOnSlope ? std::min(edgeZ, fEdgeX) : fEdgeX;
			gain = TMath::Gain075(share);
			if (edge <= 0.0f)
			{
				height = TMath::LERP(edge, height, gain);
				if (height < fHeight && height < oldHeight)
					height = std::min(oldHeight, fHeight);
			}
		}
		if (height >= 0.0f)
			return height;
		if (height < oldHeight)
			return oldHeight;
		return gain > 0.08f ? SHALLOW_WATER_HEIGHT : TMath::LERP(height, SHALLOW_WATER_HEIGHT, gain / 0.08f);
	}
};

// Whether nothing can be changed there.
bool IsBlocked(unsigned int content, ASimJPHeightField::TERRAIN_TYPE type)
{
	const bool isWater =
	    type == ASimJPHeightField::TERRAIN_TYPE_LAKE || type == ASimJPHeightField::TERRAIN_TYPE_SHALLOW_WATER;
	return content == ASimJPTerrain::s_uiBuilding || content == ASimJPTerrain::s_uiFreeBuilding ||
	       content >= ASimJPTerrain::s_uiFreeBuildingHighRectBL ||
	       (content == ASimJPTerrain::s_uiSafariPoint && !isWater) ||
	       (content == ASimJPTerrain::s_uiRoad && type != ASimJPHeightField::TERRAIN_TYPE_LAKE);
}

// Blue for water, otherwise from white to green the more the height changes.
TVector3 GetPreviewColour(float oldHeight, float newHeight)
{
	if (newHeight <= 0.0f)
		return TVector3(0.0f, 0.0f, std::min(-newHeight * (1.0f / 1.6f), 1.0f));
	const float change = newHeight > oldHeight ? newHeight - oldHeight : oldHeight - newHeight;
	const float share = std::min(change * (1.0f / 6.0f), 1.0f);
	return TVector3(1.0f - share, (1.0f - share) + share, 1.0f - share);
}

// Black at the edges.
float GetPreviewBrightness(float position, float first, float last)
{
	constexpr float BORDER = 10.0f;
	if (position - first < BORDER)
		return (position - first) * (1.0f / BORDER);
	return last - position < BORDER ? (last - position) * (1.0f / BORDER) : 1.0f;
}

} // namespace

// As a task

ATerrainSelection::ATerrainSelection()
    : m_vCenter(8.0f, 8.0f), m_vColour(1.0f, 1.0f, 1.0f), m_uiWidth(8), m_uiHeight(8), m_fAlpha(1.0f), m_uiFlags(0),
      m_eType(SELECT_NONE), m_pDecal(nullptr), m_pMaterial(nullptr), m_fLeft(0.0f), m_fTop(0.0f), m_fRight(0.0f),
      m_fBottom(0.0f), m_fStepX(0.0f), m_fStepZ(0.0f), m_fTerrainHeight(0.0f), m_fSlope(0.0f), m_bPreview(false),
      m_eTerrainType(ASimJPHeightField::TERRAIN_TYPE_LAKE), m_uiNumObstructions(0), m_auiObstructionX{},
      m_auiObstructionZ{}
{
}

ATerrainSelection::~ATerrainSelection()
{
	if (m_pMaterial)
		m_pMaterial->DestroyResource();
	DeleteAll(m_oFootPrints);
	DeleteAll(m_oFreeFootPrints);
}

bool ATerrainSelection::OnCreate()
{
	CreateTexture();
	for (int i = 0; i < NUM_MESHES; ++i)
	{
		TSysMesh* mesh = GetSystemShader().CreateMesh(nullptr);
		if (mesh && mesh->Create(TSysMesh::FLAG_VERTICES_4 | TSysMesh::FLAG_INDICES_4 | TSysMesh::FLAG_STRIP,
		                         MESH_VERTICES, 2 * MESH_VERTICES))
			mesh->SetMaterial(m_pMaterial);
		else if (mesh)
		{
			mesh->DestroyResource();
			mesh = nullptr;
		}
		// The original keeps those without a mesh too, but would crash if it used them.
		if (mesh)
			m_oFreeMeshes.InsertTail(new jpog::SelectionMesh(mesh));
		m_oFreeFootPrints.PushFront(new jpog::FootPrint);
	}
	return TTask::OnCreate();
}

void ATerrainSelection::CreateTexture()
{
	m_pMaterial = GetSystemShader().CreateMaterial(nullptr);
	m_pMaterial->Create(0);
	m_pMaterial->SetNumTextures(1);
	m_pMaterial->m_apTextures[0] = jpog::GetGameTexture(2);
	m_pMaterial->Validate();
	m_pMaterial->SetBlendMode(3);
	m_pMaterial->SetFlag(1, true);
}

bool ATerrainSelection::OnUpdate(float deltaTime)
{
	const TVector3& target = jpog::GetTarget()->GetTargettedTerrain();
	TVector2 center(target.x, target.z);
	if ((m_uiFlags & FLAG_CELLS) != 0)
		center.Set(GetCellMiddle(center.x), GetCellMiddle(center.y));

	if ((m_uiFlags & FLAG_ANIMATED) != 0)
	{
		constexpr float SPEED = 0.3f;
		constexpr float MIN_ALPHA = 0.501f;
		const float change = SPEED * deltaTime;
		if ((m_uiFlags & FLAG_BRIGHTER) != 0)
		{
			m_fAlpha = change + m_fAlpha;
			if (m_fAlpha > 1.0f)
			{
				m_fAlpha = 1.0f;
				m_uiFlags &= static_cast<unsigned char>(~FLAG_BRIGHTER);
			}
		}
		else
		{
			m_fAlpha = m_fAlpha - change;
			if (m_fAlpha < MIN_ALPHA)
			{
				m_fAlpha = MIN_ALPHA;
				m_uiFlags |= FLAG_BRIGHTER;
			}
		}
	}

	if (center.x != m_vCenter.x || center.y != m_vCenter.y)
		SetCenter(center);
	return TTask::OnUpdate(deltaTime);
}

void ATerrainSelection::OnActivate()
{
	m_fAlpha = 1.0f;
	m_uiFlags = 0;
	BuildCursor();
	TTask::OnActivate();
}

void ATerrainSelection::OnDeactivate()
{
	jpog::DestroyDecal(m_pDecal);
	m_pDecal = nullptr;
	TTask::OnDeactivate();
	m_bPreview = false;
	m_eType = SELECT_NONE;
}

// The cursor

// Always 8 wide, no matter what the size of the selection is.
void ATerrainSelection::BuildCursor()
{
	jpog::DestroyDecal(m_pDecal);
	m_pDecal = nullptr;

	unsigned int material;
	TVector3 colour = m_vColour;
	float alpha = 1.0f;
	switch (m_eType)
	{
	case SELECT_SQUARE:
		material = 0xE;
		break;
	case SELECT_CIRCLE:
		material = 0xD;
		break;
	case SELECT_MATERIAL_B:
		material = 0xB;
		break;
	case SELECT_MATERIAL_C:
		material = 0xC;
		colour = TVector3(0.625f, 0.72265625f, 0.29296875f);
		alpha = (m_uiFlags & FLAG_ANIMATED) != 0 ? m_fAlpha : 0.5f;
		break;
	case SELECT_MATERIAL_10:
		material = 0x10;
		break;
	case SELECT_MATERIAL_F:
		material = 0xF;
		break;
	default:
		return;
	}

	constexpr float HALF_WIDTH = 4.0f;
	const float left = m_vCenter.x - HALF_WIDTH;
	const float top = m_vCenter.y - HALF_WIDTH;
	const float right = m_vCenter.x + HALF_WIDTH;
	const float bottom = m_vCenter.y + HALF_WIDTH;
	TVector2 corners[4] = {TVector2(left, top), TVector2(right, top), TVector2(right, bottom), TVector2(left, bottom)};
	TVector2 uvs[4] = {TVector2(0.0f, 0.0f), TVector2(1.0f, 0.0f), TVector2(1.0f, 1.0f), TVector2(0.0f, 1.0f)};
	m_pDecal = jpog::CreateDecal(corners, uvs, jpog::GetGameMaterial(material), colour, 4, alpha);
}

void ATerrainSelection::SetSelectionType(eTerrainSelectTypeEnum type)
{
	m_eType = type;
}

void ATerrainSelection::SetSelectionType(eTerrainSelectTypeEnum type, const TVector2& center, unsigned int width,
                                         unsigned int height)
{
	m_eType = type;
	m_vCenter = center;
	m_uiWidth = width;
	m_uiHeight = height;
	BuildCursor();
}

void ATerrainSelection::SetSquareSelection(const TVector2& center, unsigned int width, unsigned int height)
{
	SetSelectionType(SELECT_SQUARE, center, width, height);
}

void ATerrainSelection::SetSquareSelection(unsigned int width, unsigned int height)
{
	m_eType = SELECT_SQUARE;
	m_uiWidth = width;
	m_uiHeight = height;
	BuildCursor();
}

void ATerrainSelection::SetCircleSelection(const TVector2& center, unsigned int width, unsigned int height)
{
	SetSelectionType(SELECT_CIRCLE, center, width, height);
}

void ATerrainSelection::SetPathSelection(const TVector2&, TVector2&)
{
	BuildCursor();
}

bool ATerrainSelection::IsSquareSelection()
{
	return m_eType == SELECT_SQUARE;
}

bool ATerrainSelection::IsCircleSelection()
{
	return m_eType == SELECT_CIRCLE;
}

const TVector2& ATerrainSelection::GetCenter()
{
	return m_vCenter;
}

void ATerrainSelection::SetCenter(const TVector2& center)
{
	m_vCenter = center;
	BuildCursor();
}

unsigned int ATerrainSelection::GetWidth()
{
	return m_uiWidth;
}

void ATerrainSelection::SetWidth(unsigned int width)
{
	m_uiWidth = width;
	BuildCursor();
}

unsigned int ATerrainSelection::GetHeight()
{
	return m_uiHeight;
}

void ATerrainSelection::SetHeight(unsigned int height)
{
	m_uiHeight = height;
	BuildCursor();
}

void ATerrainSelection::SetColour(const TVector3& colour)
{
	m_vColour = colour;
	if (m_pDecal)
		m_pDecal->SetColour(m_vColour);
}

void ATerrainSelection::SetFlags(unsigned char flags)
{
	m_uiFlags |= flags;
}

void ATerrainSelection::ClearFlags(unsigned char flags)
{
	m_uiFlags &= static_cast<unsigned char>(~flags);
}

// The ground

void ATerrainSelection::ClampSelectionCenter()
{
	const ASimJPHeightField& field = GetHeightField();
	m_vCenter.x = std::min(std::max(m_vCenter.x, 0.0f), static_cast<float>(field.GetFieldSizeX()));
	m_vCenter.y = std::min(std::max(m_vCenter.y, 0.0f), static_cast<float>(field.GetFieldSizeZ()));
}

bool ATerrainSelection::Level(float height, bool isUneven)
{
	ClampSelectionCenter();
	if (!IsSquareSelection() && !IsCircleSelection())
		return false;

	ASimJPHeightField& field = GetHeightField();
	const float slope = ASimJPHeightField::sm_fDefaultDeformRatio;
	const float radiusZ = static_cast<float>(m_uiHeight / 2);
	const float radiusX = static_cast<float>(m_uiWidth / 2);

	// How far the slopes can go.
	const auto border = static_cast<int>(
	    std::max(height - ASimJPHeightField::sm_fMinHeight, ASimJPHeightField::sm_fMaxHeight - height) * slope);
	const int borderX = static_cast<int>(m_uiWidth / 2) + border;
	const int borderZ = static_cast<int>(m_uiHeight / 2) + border;
	const int centerX = static_cast<int>(m_vCenter.x);
	const int centerZ = static_cast<int>(m_vCenter.y);
	const int right = std::min(centerX + borderX, static_cast<int>(field.GetFieldSizeX()) - 1);
	const int bottom = std::min(centerZ + borderZ, static_cast<int>(field.GetFieldSizeZ()) - 1);
	for (int row = std::max(centerZ - borderZ, 0); row <= bottom; ++row)
	{
		for (int column = std::max(centerX - borderX, 0); column <= right; ++column)
		{
			const auto x = static_cast<unsigned int>(column);
			const auto z = static_cast<unsigned int>(row);
			const bool isSafe =
			    IsSquareSelection()
			        ? GetTerrain().IsSafeToLevelSquareRegionUI(x, z, m_vCenter, m_uiWidth, m_uiHeight, height, slope)
			        : GetTerrain().IsSafeToLevelCircleRegionUI(x, z, m_vCenter, radiusZ, radiusX, height, slope);
			if (!isSafe)
			{
				ASoundManager::GetInstance()->PlaySound(SOUND_NOT_POSSIBLE);
				return false;
			}
		}
	}

	const float noise = isUneven ? ASimJPHeightField::sm_fDeformNoiseMag : 0.0f;
	if (IsSquareSelection())
		field.LevelSquareRegion(m_vCenter, m_uiWidth, m_uiHeight, height, slope, noise);
	else
		field.LevelCircleRegion(m_vCenter, radiusZ, radiusX, height, slope, noise);
	RefreshTerrainObjects();
	return true;
}

bool ATerrainSelection::Level(bool isUneven)
{
	return Level(GetSelectedHeight(), isUneven);
}

bool ATerrainSelection::Raise(float height)
{
	ClampSelectionCenter();
	return Level(GetSelectedHeight() + height, true);
}

bool ATerrainSelection::Lower(float height)
{
	return Raise(-height);
}

float ATerrainSelection::GetSelectedHeight()
{
	return GetHeightAt(m_vCenter);
}

namespace
{

// Marks the cells of a section that are now under water, or no longer.
void RefreshWater(unsigned int sectionX, unsigned int sectionZ)
{
	ASimJPTerrain& terrain = GetTerrain();
	const ASimJPHeightField& field = GetHeightField();
	if (field.GetSection(sectionX, sectionZ)->m_fBaseHeight - 128.0f * Toshi::THeightField::s_fSectionHRangeOn128 >=
	    0.0f)
		return; // all of it is higher
	const unsigned int cellSize = ASimJPTerrain::s_uiTerrainUIBlockSize;
	const auto isWater = [&](unsigned int left, unsigned int top)
	{
		for (unsigned int z = top; z < top + cellSize; z += 2)
			for (unsigned int x = left; x < left + cellSize; x += 2)
				if (field.GetHeight(x, z) <= 0.0f)
					return true;
		return false;
	};
	for (unsigned int i = 0; i < 4; ++i)
	{
		const unsigned int x = sectionX * SECTION_SIZE + i % 2 * cellSize;
		const unsigned int z = sectionZ * SECTION_SIZE + i / 2 * cellSize;
		const unsigned int content = terrain.GetUIFlags(x, z);
		if (content == ASimJPTerrain::s_uiFence || content == ASimJPTerrain::s_uiRoad ||
		    content == ASimJPTerrain::s_uiSafariPoint || content == ASimJPTerrain::s_uiBuilding ||
		    content == ASimJPTerrain::s_uiFreeBuilding || content >= ASimJPTerrain::s_uiFreeBuildingHighRectBL)
			continue;
		if (isWater(x, z))
			terrain.SetUIFlags(x + cellSize / 2, z + cellSize / 2, ASimJPTerrain::s_uiWater);
		else if (content == ASimJPTerrain::s_uiWater)
			terrain.SetUIFlags(x + cellSize / 2, z + cellSize / 2, 0);
	}
}

bool IsKindOf(const AUnit& unit, const char* className)
{
	const TClass* type = TClass::Find(className, nullptr);
	return type && unit.IsA(*type);
}

} // namespace

void ATerrainSelection::RefreshTerrainObjects()
{
	ASimJPHeightField& field = GetHeightField();
	const int firstX = field.GetDeformMinX();
	const int firstZ = field.GetDeformMinZ();
	const int lastX = field.GetDeformMaxX();
	const int lastZ = field.GetDeformMaxZ();
	for (int z = firstZ; z <= lastZ; ++z)
		for (int x = firstX; x <= lastX; ++x)
			RefreshWater(static_cast<unsigned int>(x), static_cast<unsigned int>(z));

	const int left = std::max(firstX * SECTION_SIZE, 0);
	const int top = std::max(firstZ * SECTION_SIZE, 0);
	const int right = std::min((lastX + 1) * SECTION_SIZE, static_cast<int>(field.GetFieldSizeX()) - 1);
	const int bottom = std::min((lastZ + 1) * SECTION_SIZE, static_cast<int>(field.GetFieldSizeZ()) - 1);
	const auto refresh = [&](const auto& action)
	{
		action(static_cast<unsigned int>(left), static_cast<unsigned int>(top), static_cast<unsigned int>(right),
		       static_cast<unsigned int>(bottom));
	};
	refresh([&](auto... sides) { GetTerrain().RefreshGrassFlags(sides...); });
	refresh([&](auto... sides) { RefreshTrees(sides...); });
	refresh([&](auto... sides) { AParkManager::GetWallManager()->RefreshWallHeights(sides...); });
	refresh([&](auto... sides) { ASteerManager::GetSteerManager()->UpdatePathfinding(sides..., false); });
	refresh([&](auto... sides) { jpog::RefreshMinimap(sides...); });

	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying())
			continue;
		if (unit->IsDinosaur())
		{
			AUnitTerritory* territory = static_cast<AActiveUnit*>(unit)->GetTerritory();
			if (!territory)
				continue;
			const int centerX = static_cast<int>(territory->GetTerritoryCentre().x);
			const int centerZ = static_cast<int>(territory->GetTerritoryCentre().z);
			const int radius = static_cast<int>(territory->GetTerritoryRadius());
			if (left <= centerX + radius && right >= centerX - radius && top <= centerZ + radius &&
			    bottom >= centerZ - radius)
				territory->EnableDecal(false);
		}
		else if (IsKindOf(*unit, "AUnitFoodBale"))
			static_cast<AUnitFood*>(unit)->RefreshObject();
		else if (IsKindOf(*unit, "AUnitCarnLure") || IsKindOf(*unit, "AUnitHerbLure"))
			static_cast<AUnitArtifact*>(unit)->RefreshObject();
	}
}

void ATerrainSelection::RefreshTrees(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	ATreeManager& trees = *AParkManager::GetTreeManager();
	for (unsigned int x = left / SECTION_SIZE; x <= right / SECTION_SIZE; ++x)
		for (unsigned int z = top / SECTION_SIZE; z <= bottom / SECTION_SIZE; ++z)
			trees.CalcSteepness(x, z);
	trees.ResetCacheRegion(left, top, right, bottom, true);
}

// The preview of new terrain

void ATerrainSelection::RenderTerrainMesh(float left, float top, float right, float bottom, float stepX, float stepZ,
                                          float height, float slope, ASimJPHeightField::TERRAIN_TYPE type)
{
	m_fLeft = left;
	m_fTop = top;
	m_fRight = right;
	m_fBottom = bottom;
	m_fStepX = stepX;
	m_fStepZ = stepZ;
	m_fTerrainHeight = height;
	m_fSlope = slope;
	m_bPreview = true;
	m_eTerrainType = type;
}

void ATerrainSelection::AddTerraformObstruction(unsigned int x, unsigned int z)
{
	if (m_uiNumObstructions >= MAX_OBSTRUCTIONS)
		return;
	m_auiObstructionX[m_uiNumObstructions] = x;
	m_auiObstructionZ[m_uiNumObstructions] = z;
	++m_uiNumObstructions;
}

void ATerrainSelection::ClearTerraformObstructions()
{
	m_uiNumObstructions = 0;
}

void ATerrainSelection::Render()
{
	m_oFreeMeshes.TakeAll(m_oUsedMeshes);
	if (IsActive() && m_bPreview)
		RenderMesh();
	RenderUIMeshes();
}

void ATerrainSelection::RenderMesh()
{
	if (m_fRight == m_fLeft)
		m_fRight = m_fRight + 1.0f;
	if (m_fBottom == m_fTop)
		m_fBottom = m_fBottom + 1.0f;
	Preview preview = {m_eTerrainType, m_fLeft, m_fTop, m_fRight, m_fBottom, m_fTerrainHeight, m_fSlope};
	ASimJPHeightField& field = GetHeightField();
	field.CalcBlendArea(m_eTerrainType, static_cast<unsigned int>(m_fLeft), static_cast<unsigned int>(m_fTop),
	                    static_cast<unsigned int>(m_fRight), static_cast<unsigned int>(m_fBottom), preview.fHeight,
	                    m_fSlope);

	const auto isObstructed = [&](float x, float z)
	{
		const auto isNear = [](float position, float step, unsigned int obstruction)
		{
			const auto middle = static_cast<unsigned int>(position);
			const auto distance = static_cast<unsigned int>(TMath::RoundToInt(step));
			return middle - distance <= obstruction && obstruction < middle + distance;
		};
		for (unsigned int i = 0; i < m_uiNumObstructions; ++i)
			if (isNear(x, m_fStepX, m_auiObstructionX[i]) && isNear(z, m_fStepZ, m_auiObstructionZ[i]))
				return true;
		return false;
	};
	const auto makeVertex = [&](float x, float z, float meshLeft, float meshTop)
	{
		const auto column = static_cast<unsigned int>(x);
		const auto row = static_cast<unsigned int>(z);
		const float oldHeight = field.GetHeight(column, row);
		const float newHeight = preview.GetNewHeight(x, z, oldHeight);
		TVector3 colour(0.6f, 0.0f, 0.0f);
		if (!isObstructed(x, z) && !IsBlocked(GetTerrain().GetUIFlags(column, row), m_eTerrainType))
		{
			colour = GetPreviewColour(oldHeight, newHeight);
			colour.Multiply(
			    std::min(GetPreviewBrightness(x, m_fLeft, m_fRight), GetPreviewBrightness(z, m_fTop, m_fBottom)));
		}
		return Vertex{x,
		              -3.2f - std::max(newHeight, oldHeight),
		              z,
		              ToColour(colour),
		              (x - meshLeft) / m_fStepX,
		              (z - meshTop) / m_fStepZ};
	};

	const float meshWidth = m_fStepX * static_cast<float>(MESH_SIZE - 1);
	const float meshDepth = m_fStepZ * static_cast<float>(MESH_SIZE - 1);
	for (float meshTop = m_fTop; meshTop < m_fBottom; meshTop += meshDepth)
	{
		for (float meshLeft = m_fLeft; meshLeft < m_fRight; meshLeft += meshWidth)
		{
			if (m_oFreeMeshes.IsEmpty())
				return;
			jpog::SelectionMesh* node = m_oFreeMeshes.Begin();
			TSysMesh& mesh = *node->pMesh;
			mesh.SetMaterial(m_pMaterial);
			TSysMesh::LockBuffer buffer = {};
			mesh.Lock(&buffer);

			auto* vertices = static_cast<Vertex*>(buffer.oVertices.apStreams[0]);
			const float meshRight = std::min(meshLeft + meshWidth, m_fRight);
			const float meshBottom = std::min(meshTop + meshDepth, m_fBottom);
			unsigned int numVertices = 0;
			for (float z = meshTop; z <= meshBottom; z += m_fStepZ)
				for (float x = meshLeft; x <= meshRight; x += m_fStepX)
					vertices[numVertices++] = makeVertex(x, z, meshLeft, meshTop);

			// One strip; its rows are connected by triangles without a size.
			unsigned short* indices = buffer.oIndices.pIndices;
			const unsigned int width = static_cast<unsigned int>((meshRight - meshLeft) / m_fStepX) + 1;
			unsigned int numIndices = 0;
			const auto addIndex = [&](unsigned int index)
			{ indices[numIndices++] = static_cast<unsigned short>(index); };
			for (unsigned int start = 0; start + width < numVertices; start += width)
			{
				addIndex(start);
				for (unsigned int i = start; i < start + width; ++i)
				{
					addIndex(i);
					addIndex(i + width);
				}
				addIndex(start + 2 * width - 1);
			}
			mesh.Unlock(static_cast<unsigned short>(numVertices), static_cast<unsigned short>(numIndices));
			mesh.Validate();
			mesh.Render();
			m_oFreeMeshes.Remove(node);
			m_oUsedMeshes.InsertTail(node);
		}
	}
}

// Pictures on the ground

void ATerrainSelection::AddUIFootPrint(unsigned int x, unsigned int z, eUIRot rotation, float halfWidth,
                                       const TVector3& colour, Toshi::TMaterial* material)
{
	jpog::FootPrint* footPrint = m_oFreeFootPrints.PopFront();
	if (!footPrint)
		return;
	footPrint->usX = static_cast<unsigned short>(x);
	footPrint->usZ = static_cast<unsigned short>(z);
	footPrint->pMaterial = material;
	footPrint->eRotation = rotation;
	footPrint->vColour = colour;
	TMath::Clip(footPrint->vColour.x, 0.0f, 1.0f);
	TMath::Clip(footPrint->vColour.y, 0.0f, 1.0f);
	TMath::Clip(footPrint->vColour.z, 0.0f, 1.0f);
	footPrint->fHalfWidth = halfWidth;
	m_oFootPrints.PushBack(footPrint);
}

// The original sorts them by their materials to put many into one mesh, but then makes one for each anyway.
void ATerrainSelection::RenderUIMeshes()
{
	constexpr int SIZE = 3; // vertices along each side
	while (jpog::FootPrint* footPrint = m_oFootPrints.Head())
	{
		if (m_oFreeMeshes.IsEmpty())
			return;
		jpog::SelectionMesh* node = m_oFreeMeshes.Begin();
		m_oFreeMeshes.Remove(node);
		m_oUsedMeshes.InsertTail(node);
		node->pMesh->SetMaterial(footPrint->pMaterial);
		TSysMesh::LockBuffer buffer = {};
		node->pMesh->Lock(&buffer);

		auto* vertex = static_cast<Vertex*>(buffer.oVertices.apStreams[0]);
		const float step = footPrint->fHalfWidth;
		const float left = static_cast<float>(footPrint->usX) - step;
		const float top = static_cast<float>(footPrint->usZ) - step;
		const float scale = 1.0f / step;
		float z = top;
		for (int row = 0; row < SIZE; ++row, z += step)
		{
			float x = left;
			for (int column = 0; column < SIZE; ++column, x += step, ++vertex)
			{
				const float height = GetTerrain().GetLODHeight(static_cast<float>(static_cast<int>(x)),
				                                               static_cast<float>(static_cast<int>(z)));
				const float u = (x - left) * scale * 0.5f;
				const float v = (z - top) * scale * 0.5f;
				*vertex = {x, std::min(-height, 0.0f) - 1.0f, z, ToColour(footPrint->vColour), u, v};
				switch (footPrint->eRotation)
				{
				case UIROT_1:
					vertex->u = v;
					vertex->v = 1.0f - u;
					break;
				case UIROT_2:
					vertex->u = 1.0f - u;
					vertex->v = 1.0f - v;
					break;
				case UIROT_3:
					vertex->u = 1.0f - v;
					vertex->v = u;
					break;
				default:
					break;
				}
			}
		}
		UnlockUISquareMesh(node->pMesh, buffer.oIndices.pIndices, SIZE * SIZE, 1);
		footPrint->Remove();
		m_oFreeFootPrints.PushFront(footPrint);
	}
}

// Draws squares of 3x3 vertices.
void ATerrainSelection::UnlockUISquareMesh(TSysMesh* mesh, unsigned short* indices, int numVertices, int numSquares)
{
	int numIndices = 0;
	const auto addIndex = [&](int index) { indices[numIndices++] = static_cast<unsigned short>(index); };
	for (int square = 0; square < numSquares; ++square)
	{
		for (int row = 0; row < 2; ++row)
		{
			const int start = square * 9 + row * 3;
			addIndex(start);
			for (int i = start; i < start + 3; ++i)
			{
				addIndex(i);
				addIndex(i + 3);
			}
			addIndex(start + 5);
		}
	}
	mesh->Unlock(static_cast<unsigned short>(numVertices), static_cast<unsigned short>(numIndices));
	mesh->Validate();
	mesh->Render();
}
