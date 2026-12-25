// Drawing fences (AWallManager). All parts of a type share a model, which is drawn at one place after the other.

#include "game/AAnimatableObject.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/AUnitBuilding.h"
#include "game/AWallBlockPath.h"
#include "game/Ground.h"
#include "game/UnitLink.h"
#include "game/WallNodes.h"
#include "game/WallRenderCache.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TAABox.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>

using Toshi::TPlane;
using Toshi::TRenderContext;
using Toshi::TRenderInterface;
using Toshi::TVector3;

const unsigned int AWallManager::sm_uiRenderTerToCacheShift = 5;
const unsigned int AWallManager::sm_uiRenderCacheWidthShift = 4;
const unsigned int AWallManager::sm_uiRenderCacheWidth = 16;
const unsigned int AWallManager::sm_uiRenderCacheWidthMask = 15;

namespace
{

constexpr int BLOCK_SHIFT = jpog::WallRenderCache::BLOCK_SHIFT;
constexpr int BLOCK_SIZE = 1 << BLOCK_SHIFT;
constexpr int NUM_PLANES = 6;
constexpr float MAX_DISTANCE = 160.0f; // of fences that are drawn

bool IsSection(AWallUnitNode& wall)
{
	return wall.GetType() < WALLTYPE_GATE && wall.GetType() % WALLTYPE_COUNT_PER_SIZE == WALLTYPE_SECTION;
}

// Posts of electric fences have a lamp: the number of its type.
int GetFlareType(AWallUnitNode& post)
{
	return post.GetType() - 1 - post.GetType() / WALLTYPE_COUNT_PER_SIZE;
}

void ShowWall(AWallManager& walls, AWallUnitNode& wall)
{
	walls.RenderModel(&wall);
	if (wall.GetType() >= WALLTYPE_GATE || IsSection(wall) || !wall.IsElectric() ||
	    wall.GetFlareID() != AWallUnitNode::NO_FLARE)
		return;
	const signed char id = AParkManager::GetGroupFlares()->Add(GetFlareType(wall), wall.GetPosition(),
	                                                           AWallManager::GetModelYRot(wall.GetDir()));
	wall.SetFlareID(static_cast<unsigned char>(id));
}

void HideWall(AWallUnitNode& wall)
{
	if (wall.GetFlareID() == AWallUnitNode::NO_FLARE || wall.GetType() >= WALLTYPE_GATE || IsSection(wall))
		return;
	AParkManager::GetGroupFlares()->Remove(GetFlareType(wall), static_cast<signed char>(wall.GetFlareID()));
	wall.SetFlareID(AWallUnitNode::NO_FLARE);
}

// The lights of the building's model in the park's scene.
void SetLights(AWallUnitNode& wall, jpog::SceneLights lights)
{
	AUnitBuilding* building = wall.GetAddonUnit();
	if (!building)
		return;
	if (Toshi::TGFXFileInstanceObject* model =
	        building->GetAnimatableObject()->GetModelInstance()->m_pInstanceNode->GetInstance())
		model->GetTransformObject()->SetParent(jpog::GetSceneLights(lights));
}

} // namespace

// The parts of a block

void AWallManager::ARenderList::Clear()
{
	Hide();
	m_apWalls.clear();
	m_iBlockX = -1;
	m_iBlockZ = -1;
}

void AWallManager::ARenderList::SetBlock(int x, int z)
{
	m_iBlockX = x;
	m_iBlockZ = z;
}

bool AWallManager::ARenderList::IsBlock(int x, int z) const
{
	return m_iBlockX == x && m_iBlockZ == z;
}

void AWallManager::ARenderList::Add(AWallUnitNode& wall)
{
	m_apWalls.push_back(&wall);
}

bool AWallManager::ARenderList::IsHidden() const
{
	return m_eState == STATE_HIDDEN;
}

void AWallManager::ARenderList::Render(AWallManager& walls)
{
	if (m_eState == STATE_VISIBLE)
	{
		for (AWallUnitNode* wall : m_apWalls)
			walls.RenderModel(wall);
		return;
	}
	m_eState = STATE_VISIBLE;
	StopParticles();
	for (AWallUnitNode* wall : m_apWalls)
	{
		ShowWall(walls, *wall);
		AddParticles(*wall);
	}
}

void AWallManager::ARenderList::Hide()
{
	if (m_eState == STATE_HIDDEN)
		return;
	m_eState = STATE_HIDDEN;
	StopParticles();
	for (AWallUnitNode* wall : m_apWalls)
		HideWall(*wall);
}

void AWallManager::ARenderList::RenderClipped(AWallManager& walls, const TPlane* planes, unsigned int clipFlags)
{
	if (m_apWalls.empty())
		return;
	if (clipFlags == 0)
	{
		Render(walls);
		return;
	}
	StopParticles();
	for (AWallUnitNode* wall : m_apWalls)
	{
		const float radius = walls.GetWallModel(static_cast<unsigned int>(wall->GetType()))
		                         ->GetGFXFile()
		                         ->GetModel()
		                         ->GetCoarseBoundingRadius();
		bool isVisible = true;
		for (int i = 0; i < NUM_PLANES && isVisible; ++i)
		{
			if (clipFlags & 1u << i)
				isVisible = TVector3::DotProduct(planes[i].AsNormal(), wall->GetPosition()) - planes[i].d >= -radius;
		}
		if (isVisible)
		{
			ShowWall(walls, *wall);
			AddParticles(*wall);
		}
		else
			HideWall(*wall);
	}
	m_eState = STATE_PARTLY_VISIBLE;
}

void AWallManager::ARenderList::AddParticles(const AWallUnitNode& wall)
{
	AWallUnitNode& part = const_cast<AWallUnitNode&>(wall); // the original's getters aren't const
	if (IsSection(part) && part.IsElectric())
		m_apParticles.push_back(jpog::CreateElectricFence(part.GetPosition(), part.GetType() / WALLTYPE_COUNT_PER_SIZE,
		                                                  part.GetDir() % 4 == WALLDIR_POSZ));
}

void AWallManager::ARenderList::StopParticles()
{
	for (AElectricFenceParticles* particles : m_apParticles)
	{
		if (particles)
			jpog::StopElectricFence(particles);
	}
	m_apParticles.clear();
}

// All blocks

namespace jpog
{

void WallRenderCache::Clear()
{
	for (List& list : m_aLists)
		list.Clear();
	m_apSelected.fill(nullptr);
}

WallRenderCache::List& WallRenderCache::GetList(int blockX, int blockZ)
{
	return m_aLists[static_cast<std::size_t>(blockX % WIDTH + blockZ % WIDTH * WIDTH)];
}

void WallRenderCache::SetDirty(int blockX, int blockZ)
{
	List& list = GetList(blockX, blockZ);
	if (list.IsBlock(blockX, blockZ))
		list.Clear();
}

void WallRenderCache::BeginFrame()
{
	std::swap(m_apDrawn, m_apDrawnBefore);
	m_apDrawn.clear();
}

bool WallRenderCache::WasDrawn(const List& list) const
{
	return std::find(m_apDrawn.begin(), m_apDrawn.end(), &list) != m_apDrawn.end();
}

void WallRenderCache::SetDrawn(List& list)
{
	m_apDrawn.push_back(&list);
}

void WallRenderCache::HideOthers()
{
	for (List* list : m_apDrawnBefore)
	{
		if (!WasDrawn(*list))
			list->Hide();
	}
}

bool WallRenderCache::IsSelected(const AWallUnitNode& wall) const
{
	return std::find(m_apSelected.begin(), m_apSelected.end(), &wall) != m_apSelected.end();
}

void WallRenderCache::Forget(const AWallUnitNode& wall)
{
	std::replace(m_apSelected.begin(), m_apSelected.end(), const_cast<AWallUnitNode*>(&wall),
	             static_cast<AWallUnitNode*>(nullptr));
}

} // namespace jpog

void AWallManager::SetRenderBufDirty(unsigned int x, unsigned int z)
{
	m_pRenderCache->SetDirty(static_cast<int>(x >> BLOCK_SHIFT), static_cast<int>(z >> BLOCK_SHIFT));
}

void AWallManager::SetRenderBufDirty(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	for (unsigned int z = top; z < bottom; z += BLOCK_SIZE)
		for (unsigned int x = left; x < right; x += BLOCK_SIZE)
			SetRenderBufDirty(x, z);
}

void AWallManager::PrecacheModel(WALLTYPE)
{
}

void AWallManager::RenderScene(Toshi::TScene& scene)
{
	m_pScene = &scene;
	TRenderContext& context = *TRenderInterface::GetInterface()->GetCurrentRenderContext();
	std::array<TPlane, NUM_PLANES> planes;
	context.GetWorldPlanes(planes.data(), NUM_PLANES);
	for (TPlane& plane : planes)
		plane.AsVector4().Negate4();
	const Toshi::TMatrix44& camera = context.GetViewWorldMatrix();
	const TVector3& direction = camera.AsBasisVector3(2);
	const TVector3& position = camera.AsBasisVector3(3);

	// Fences end before the camera's far plane.
	const TVector3 back(-direction.x, -direction.y, -direction.z);
	planes[NUM_PLANES - 1].Set(back, direction * (MAX_DISTANCE - 4.0f) + position);

	m_pRenderCache->BeginFrame();
	const TRenderContext::PROJECTIONPARAMS& projection = context.GetProjectionParameters();
	const float farthest = std::min(projection.fFarClip, MAX_DISTANCE);
	const TVector3 centre = position + direction * (projection.fNearClip + (farthest - projection.fNearClip) * 0.5f);
	for (Toshi::TGFXFileInstanceObject* model : m_apModels)
	{
		model->SetVisible(true);
		model->GetTransformObject()->Update(scene);
	}
	const int clipFlags = context.GetClipFlags();
	const auto toBlock = [](float value)
	{ return static_cast<float>(static_cast<int>(value) >> BLOCK_SHIFT << BLOCK_SHIFT); };
	constexpr float HALF_SIZE = 256.0f;
	CullQuadTree(toBlock(centre.x), toBlock(centre.z), HALF_SIZE, HALF_SIZE, planes.data(),
	             static_cast<unsigned int>(clipFlags));
	context.SetClipFlags(clipFlags);
	for (Toshi::TGFXFileInstanceObject* model : m_apModels)
		model->SetVisible(false);
	m_pRenderCache->HideOthers();
}

void AWallManager::CullQuadTree(float x, float z, float halfWidth, float halfDepth, TPlane* planes,
                                unsigned int clipFlags)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int sizeX = static_cast<int>(terrain.GetSizeX());
	const int sizeZ = static_cast<int>(terrain.GetSizeZ());
	const int left = static_cast<int>(x - halfWidth);
	const int top = static_cast<int>(z - halfDepth);
	const int right = static_cast<int>(x + halfWidth);
	const int bottom = static_cast<int>(z + halfDepth);

	const int centreX = static_cast<int>(x);
	const int centreZ = static_cast<int>(z);
	float y = 0.0f;
	if (centreX >= 0 && centreX < sizeX && centreZ >= 0 && centreZ < sizeZ)
		y = -terrain.GetHeightField()->GetHeight(static_cast<unsigned int>(centreX),
		                                         static_cast<unsigned int>(centreZ));
	Toshi::TAABox box(TVector3(x, y - 2.0f, z), TVector3(halfWidth + 1.0f, 12.0f, halfDepth + 1.0f));
	for (int i = 0; i < NUM_PLANES; ++i)
	{
		if (!(clipFlags & 1u << i))
			continue;
		const TPlane::PlaneComparison side = box.ComparePlane(planes[i]);
		if (side == TPlane::PlaneComparison_Negative)
			return;
		if (side == TPlane::PlaneComparison_Positive)
			clipFlags &= ~(1u << i);
	}

	const auto draw = [&](int blockX, int blockZ)
	{
		ARenderList& list = m_pRenderCache->GetList(blockX, blockZ);
		if (m_pRenderCache->WasDrawn(list))
			return;
		TRenderInterface::GetInterface()->GetCurrentRenderContext()->SetClipFlags(static_cast<int>(clipFlags));
		if (!list.IsBlock(blockX, blockZ))
		{
			const auto start = [](int block) { return static_cast<unsigned int>(block << BLOCK_SHIFT); };
			FillCache(list, start(blockX), start(blockZ), start(blockX + 1), start(blockZ + 1));
			list.SetBlock(blockX, blockZ);
		}
		list.RenderClipped(*this, planes, clipFlags);
		m_pRenderCache->SetDrawn(list);
	};
	if (clipFlags == 0)
	{
		if (right <= 0 || bottom <= 0)
			return;
		for (int blockZ = std::max(top, 0) >> BLOCK_SHIFT; blockZ < std::min(bottom, sizeZ - 1) >> BLOCK_SHIFT;
		     ++blockZ)
			for (int blockX = std::max(left, 0) >> BLOCK_SHIFT; blockX < std::min(right, sizeX - 1) >> BLOCK_SHIFT;
			     ++blockX)
				draw(blockX, blockZ);
		return;
	}
	if (halfWidth <= 16.0f && halfDepth <= 16.0f)
	{
		if (left >= 0 && left < sizeX && top >= 0 && top < sizeZ)
			draw(left >> BLOCK_SHIFT, top >> BLOCK_SHIFT);
		return;
	}
	halfWidth *= 0.5f;
	halfDepth *= 0.5f;
	CullQuadTree(x - halfWidth, z - halfDepth, halfWidth, halfDepth, planes, clipFlags);
	CullQuadTree(x - halfWidth, z + halfDepth, halfWidth, halfDepth, planes, clipFlags);
	CullQuadTree(x + halfWidth, z - halfDepth, halfWidth, halfDepth, planes, clipFlags);
	CullQuadTree(x + halfWidth, z + halfDepth, halfWidth, halfDepth, planes, clipFlags);
}

void AWallManager::FillCache(ARenderList& list, unsigned int left, unsigned int top, unsigned int right,
                             unsigned int bottom)
{
	list.Clear();
	const auto add = [&](AWallUnitNode& node)
	{
		const TVector3& position = node.m_vPosition;
		if (position.x >= static_cast<float>(left) && position.x < static_cast<float>(right) &&
		    position.z >= static_cast<float>(top) && position.z < static_cast<float>(bottom))
			list.Add(node);
	};
	for (AWallUnitNode* post : m_pNodes->GetAllPosts())
		add(*post);
	for (const std::unique_ptr<AWallUnitNode>& wall : m_pNodes->GetWalls())
		add(*wall);
}

void AWallManager::Render(TPlane*, unsigned int)
{
	// The original only stores what it gets.
}

void AWallManager::RenderModel(AWallUnitNode* wall)
{
	const Toshi::TVector2& direction = ABlockPath::m_avDir[wall->m_eDir];
	const TVector3& position = wall->m_vPosition;
	// Models have z up.
	const Toshi::TMatrix44 transform(-direction.y, 0.0f, direction.x, 0.0f, -direction.x, 0.0f, -direction.y, 0.0f,
	                                 0.0f, -1.0f, 0.0f, 0.0f, position.x, position.y, position.z, 1.0f);
	Toshi::TGFXFileInstanceObject* model = m_apModels[static_cast<std::size_t>(wall->m_eType)];
	const auto render = [&]
	{
		model->GetTransformObject()->SetMatrix(transform);
		model->Render(*m_pScene);
	};

	const Toshi::TLightingNode* lights = jpog::GetSceneLights(jpog::LIGHTS_INVALID);
	if (lights && m_pRenderCache->IsSelected(*wall))
	{
		TRenderInterface& renderer = *TRenderInterface::GetInterface();
		TRenderContext& context = *renderer.GetCurrentRenderContext();
		const Toshi::TMatrix44 directions = renderer.GetLightDirectionMatrix();
		const Toshi::TMatrix44 colours = renderer.GetLightColourMatrix();
		const Toshi::TVector4 ambient = context.GetAmbientColour();
		renderer.SetLightDirectionMatrix(lights->GetLightDirectionMatrix());
		renderer.SetLightColourMatrix(lights->GetLightColourMatrix());
		context.SetAmbientColour(lights->GetAmbientColour());
		render();
		renderer.SetLightDirectionMatrix(directions);
		renderer.SetLightColourMatrix(colours);
		context.SetAmbientColour(ambient);
	}
	render();
}

void AWallManager::SetSelectedWall(AWallUnitNode* wall, int index)
{
	std::array<AWallUnitNode*, jpog::WallRenderCache::MAX_SELECTED>& selected = m_pRenderCache->GetSelected();
	AWallUnitNode*& old = selected[static_cast<std::size_t>(index)];
	if (wall)
	{
		for (AWallUnitNode* node : {old, wall})
		{
			if (node)
				SetRenderBufDirty(static_cast<unsigned int>(static_cast<int>(node->m_vPosition.x)),
				                  static_cast<unsigned int>(static_cast<int>(node->m_vPosition.z)));
		}
		if (old)
			SetLights(*old, jpog::LIGHTS_MODELS);
		old = wall;
		SetLights(*wall, jpog::LIGHTS_INVALID);
		return;
	}
	for (AWallUnitNode*& node : selected)
	{
		if (node)
			SetLights(*node, jpog::LIGHTS_MODELS);
		node = nullptr;
	}
}

Toshi::TGFXFileInstanceObject* AWallManager::GetWallModel(unsigned int type)
{
	return m_apModels[type];
}

Toshi::TScene* AWallManager::GetScene()
{
	return m_pScene;
}

float AWallManager::GetModelYRot(eWallDirEnum direction)
{
	return sm_fModelYRot[direction];
}

void AWallManager::RenderCollisionBox(const AWallUnitNode&)
{
}
