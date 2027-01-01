// ATreeManager: finds the sections that can be seen and draws their trees.
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/ATreeManager.h"
#include "game/Ground.h"
#include "game/StateLink.h"
#include "game/TreeHelpers.h"
#include "game/WeatherLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TAABox.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>

using namespace Toshi;

namespace
{

constexpr int MAX_VISIBLE = 512;       // sections
constexpr float FAR_DISTANCE = 160.0f; // of trees from the camera
constexpr int PLANE_NEAR = 4;
constexpr int PLANE_FAR = 5;
constexpr int NUM_PLANES = 6;

const THeightField& GetHeightField()
{
	return *AParkManager::GetTerrain()->GetHeightField();
}

// The one that a position in metres is in, or the next one from its middle on.
int GetSection(float position)
{
	return TMath::RoundToInt(position) >> 4;
}

} // namespace

void ATreeManager::Render(TPlane*, unsigned int)
{
}

void ATreeManager::RenderScene(TScene& scene)
{
	constexpr float MAX_CENTRE_DISTANCE = 128.0f;
	constexpr float HALF_SIZE = 256.0f;

	m_pScene = &scene;
	for (const unsigned int cell : m_aVisibleCells)
		m_aCells[cell].isVisible = false;
	m_aVisibleCells.clear();

	TRenderContext& context = jpog::GetParkRenderContext();
	context.GetWorldPlanes(m_aPlanes, NUM_PLANES);
	for (TPlane& plane : m_aPlanes)
		plane.AsVector4().Negate4();

	// The far plane comes closer.
	const TMatrix44& camera = context.GetViewWorldMatrix();
	const TVector3& forward = camera.AsBasisVector3(2);
	const TVector3& position = camera.AsBasisVector3(3);
	const TVector3 back(-forward.x, -forward.y, -forward.z);
	m_aPlanes[PLANE_FAR].Set(back, position + forward * FAR_DISTANCE);

	// The square around the middle of what can be seen.
	const float nearDistance = context.GetViewPlanes()[PLANE_NEAR].GetD();
	const float farDistance = std::min(context.GetViewPlanes()[PLANE_FAR].GetD(), FAR_DISTANCE);
	const TVector3 centre =
	    position + forward * std::min(nearDistance + (farDistance - nearDistance) * 0.5f, MAX_CENTRE_DISTANCE);

	for (AInstanceNode* model : m_apModels)
	{
		if (model == nullptr)
			continue;
		model->GetInstance()->SetVisible(true);
		model->GetInstance()->GetTransformObject()->Update(scene);
	}
	const int clipFlags = context.GetClipFlags();
	CheckVis(static_cast<float>(static_cast<int>(centre.x) & ~15), static_cast<float>(static_cast<int>(centre.z) & ~15),
	         HALF_SIZE, HALF_SIZE, m_aPlanes, static_cast<unsigned int>(clipFlags));
	context.SetClipFlags(clipFlags);
	for (TQList<ATreeNode>* trees : m_aBuildingTrees)
		RenderTreeList(*trees);
	for (AInstanceNode* model : m_apModels)
		if (model != nullptr)
			model->GetInstance()->SetVisible(false);
}

void ATreeManager::CheckVis(float x, float z, float halfWidth, float halfDepth, TPlane* planes, unsigned int clipFlags)
{
	constexpr float MIN_SIZE = 8.0f;     // half a section
	constexpr float BORDER = 2.0f;       // of trees that are in the next section
	constexpr float MIN_HEIGHT = 5.0f;   // half of it
	constexpr float HEIGHT_SCALE = 0.5f; // large squares can have hills
	const THeightField& field = GetHeightField();

	float height = 0.0f;
	const int pointX = static_cast<int>(x);
	const int pointZ = static_cast<int>(z);
	if (pointX >= 0 && pointX < static_cast<int>(field.GetFieldSizeX()) && pointZ >= 0 &&
	    pointZ < static_cast<int>(field.GetFieldSizeZ()))
		height = field.GetHeight(static_cast<unsigned int>(pointX), static_cast<unsigned int>(pointZ));
	TAABox box(TVector3(x, -height - MIN_HEIGHT, z),
	           TVector3(halfWidth + BORDER, MIN_HEIGHT + (halfWidth - MIN_SIZE) * HEIGHT_SCALE, halfDepth + BORDER));
	for (int i = 0; i < NUM_PLANES; ++i)
	{
		const unsigned int flag = 1u << i;
		if ((clipFlags & flag) == 0)
			continue;
		const TPlane::PlaneComparison side = box.ComparePlane(planes[i]);
		if (side == TPlane::PlaneComparison_Negative)
			return;
		if (side == TPlane::PlaneComparison_Positive)
			clipFlags ^= flag;
	}

	TRenderContext& context = jpog::GetParkRenderContext();
	const auto showSection = [&](int sectionX, int sectionZ)
	{
		const unsigned int index = jpog::GetTreeCellIndex(sectionX, sectionZ);
		jpog::TreeCell& cell = m_aCells[index];
		if (cell.isVisible)
			return;
		if (cell.x != sectionX || cell.z != sectionZ)
			FillCache(static_cast<unsigned int>(sectionX), static_cast<unsigned int>(sectionZ), index);
		RenderTreeList(m_pTrees[index]);
		m_aVisibleCells.push_back(index);
		cell.isVisible = true;
	};
	const int sectionsX = static_cast<int>(field.GetFieldSectionsX());
	const int sectionsZ = static_cast<int>(field.GetFieldSectionsZ());

	if (clipFlags == 0) // all of it can be seen
	{
		const int right = GetSection(x + halfWidth);
		const int bottom = GetSection(z + halfDepth);
		if (right <= 0 || bottom <= 0)
			return;
		const int left = std::max(GetSection(x - halfWidth), 0);
		const int top = std::max(GetSection(z - halfDepth), 0);
		const int endX = right < sectionsX ? right : sectionsX - 1;
		const int endZ = bottom < sectionsZ ? bottom : sectionsZ - 1;
		if ((endZ - top) * (endX - left) + static_cast<int>(m_aVisibleCells.size()) > MAX_VISIBLE)
			return;
		context.SetClipFlags(0);
		for (int sectionZ = top; sectionZ < endZ; ++sectionZ)
			for (int sectionX = left; sectionX < endX; ++sectionX)
				showSection(sectionX, sectionZ);
		return;
	}
	if (halfWidth <= MIN_SIZE && halfDepth <= MIN_SIZE)
	{
		context.SetClipFlags(static_cast<int>(clipFlags));
		const int sectionX = GetSection(x);
		const int sectionZ = GetSection(z);
		if (sectionX >= 0 && sectionX < sectionsX && sectionZ >= 0 && sectionZ < sectionsZ &&
		    m_aVisibleCells.size() < MAX_VISIBLE)
			showSection(sectionX, sectionZ);
		return;
	}
	const float width = halfWidth * 0.5f;
	const float depth = halfDepth * 0.5f;
	CheckVis(x - width, z - depth, width, depth, planes, clipFlags);
	CheckVis(x - width, z + depth, width, depth, planes, clipFlags);
	CheckVis(x + width, z - depth, width, depth, planes, clipFlags);
	CheckVis(x + width, z + depth, width, depth, planes, clipFlags);
}

void ATreeManager::RenderTreeList(TQList<ATreeNode>& trees)
{
	for (auto tree = trees.Begin(); tree != trees.End(); ++tree)
	{
		AInstanceNode* model = m_apModels[tree->m_uiType & 0x7F];
		if (model == nullptr)
			continue;
		TTransformObject& transform = *model->GetInstance()->GetTransformObject();
		transform.SetQuat(tree->m_oRotation);
		transform.SetTranslate(tree->m_vPosition);
		transform.SetScale(1.0f, 1.0f, tree->m_fScale);
		const TLightingNode* lights =
		    (tree->m_uiType & 0x80) != 0 ? jpog::GetSceneLights(jpog::LIGHTS_INVALID) : nullptr;
		if (lights == nullptr)
		{
			transform.Render(*m_pScene);
			continue;
		}
		TRenderInterface& renderer = *jpog::GetRenderInterface();
		TRenderContext& context = jpog::GetParkRenderContext();
		const TMatrix44 oldDirection = renderer.GetLightDirectionMatrix();
		const TMatrix44 oldColour = renderer.GetLightColourMatrix();
		const TVector4 oldAmbient = context.GetAmbientColour();
		renderer.SetLightDirectionMatrix(lights->GetLightDirectionMatrix());
		renderer.SetLightColourMatrix(lights->GetLightColourMatrix());
		context.SetAmbientColour(lights->GetAmbientColour());
		transform.Render(*m_pScene);
		renderer.SetLightDirectionMatrix(oldDirection);
		renderer.SetLightColourMatrix(oldColour);
		context.SetAmbientColour(oldAmbient);
	}
}

bool ATreeManager::IsVisible(TPlane* planes, unsigned int count, const TVector3& centre, float radius)
{
	return std::all_of(planes, planes + count, [&](const TPlane& plane)
	                   { return TVector3::DotProduct(centre, plane.GetNormal()) - plane.GetD() >= -radius; });
}

void ATreeManager::CheckVis(TQList<ATreeNode>*, unsigned int, unsigned int)
{
}

void ATreeManager::SetAllVisibleTo(TQList<ATreeNode>*, unsigned int, bool)
{
}

void ATreeManager::ResetVisibleTrees()
{
}

void ATreeManager::RenderCollisionBoxes(int, int, int, int)
{
}
