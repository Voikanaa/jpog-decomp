// What ARenderer draws of the park: the terrain, what stands on it, and the sky.

#include "game/AAnimatableObject.h"
#include "game/AAnimationSystem.h"
#include "game/AEnvironmentManager.h"
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ARenderer.h"
#include "game/ARoadNetwork.h"
#include "game/ARootStateController.h"
#include "game/ATerrainSelection.h"
#include "game/ATreeManager.h"
#include "game/AUnitIcons.h"
#include "game/AUnitManager.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTraits.h"
#include "game/AVisibleUnit.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/RenderLink.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>
#include <vector>

using namespace Toshi;

TTerrainSection* ARenderer::ms_pStartOfSectionList = nullptr;
bool jpog::RendererPasses::s_bIsReflection = false;

namespace
{

constexpr int PLANE_COUNT = 6;
constexpr unsigned int ALL_PLANES = 0x3F;

using Planes = std::array<TPlane, PLANE_COUNT>;

struct SectionDistance
{
	TTerrainSection* section;
	int distance; // squared, in sections
};
std::vector<SectionDistance> s_aSections; // kept, so that a picture needs no memory

// The planes of the camera's view, facing inwards.
Planes GetViewPlanes(TRenderContext& context)
{
	Planes planes;
	context.GetWorldPlanes(planes.data(), PLANE_COUNT);
	for (TPlane& plane : planes)
		plane.Negate();
	return planes;
}

int GetSection(float position)
{
	constexpr int SECTION_SHIFT = 4;
	return static_cast<int>(std::lrint(static_cast<double>(position))) >> SECTION_SHIFT;
}

// Returns the list with the farthest section first.
TTerrainSection* SortSections(TTerrainSection* sections, const TVector3& eye)
{
	const int eyeX = GetSection(eye.x);
	const int eyeZ = GetSection(eye.z);
	s_aSections.clear();
	for (TTerrainSection* section = sections; section != nullptr; section = section->NextSection())
	{
		unsigned int x;
		unsigned int z;
		section->GetPos(x, z);
		const int distanceX = static_cast<int>(x) - eyeX;
		const int distanceZ = static_cast<int>(z) - eyeZ;
		s_aSections.push_back({section, distanceX * distanceX + distanceZ * distanceZ});
	}
	std::stable_sort(s_aSections.begin(), s_aSections.end(),
	                 [](const SectionDistance& a, const SectionDistance& b) { return a.distance > b.distance; });
	TTerrainSection* first = nullptr;
	for (const SectionDistance& entry : std::views::reverse(s_aSections))
		entry.section->InsertInList(&first);
	return first;
}

// With the lights of the ground.
void ActivateSections(TTerrainSection* sections, TVector3& eye)
{
	TRenderInterface& renderer = *TRenderInterface::GetInterface();
	TRenderContext& context = *renderer.GetCurrentRenderContext();
	const TLightingNode& lights = *jpog::GetSceneLights(jpog::LIGHTS_GROUND);
	const TMatrix44 oldDirection = renderer.GetLightDirectionMatrix();
	const TMatrix44 oldColour = renderer.GetLightColourMatrix();
	const TVector4 oldAmbient = context.GetAmbientColour();
	renderer.SetLightDirectionMatrix(lights.GetLightDirectionMatrix());
	renderer.SetLightColourMatrix(lights.GetLightColourMatrix());
	context.SetAmbientColour(lights.GetAmbientColour());
	for (TTerrainSection* section = sections; section != nullptr; section = section->NextSection())
		AParkManager::GetTerrain()->ActivateTerrainSection(section, &eye);
	renderer.SetLightDirectionMatrix(oldDirection);
	renderer.SetLightColourMatrix(oldColour);
	context.SetAmbientColour(oldAmbient);
}

// Whether the camera sees a part of the unit.
bool IsInView(const AVisibleUnit& unit, const Planes& planes)
{
	const AModelInstanceData* model = jpog::GetModel(*unit.GetAnimatableObject());
	if (model == nullptr || (model->m_uiFlags & AModelInstanceData::FLAG_VISIBLE) == 0)
		return false;
	const float radius = unit.GetTrait(TRAIT_CAMERA_RADIUS);
	return std::none_of(planes.begin(), planes.end(),
	                    [&](const TPlane& plane)
	                    {
		                    const float distance =
		                        TVector3::DotProduct(plane.AsNormal(), model->m_oPosition) - plane.GetD();
		                    return -radius > distance;
	                    });
}

void UpdateUnitsInView(const Planes& planes)
{
	TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsA(AVisibleUnit::m_sClass))
			continue;
		auto& visible = static_cast<AVisibleUnit&>(*unit);
		visible.SetRender(IsInView(visible, planes));
	}
}

} // namespace

void ARenderer::LeaveInGameState()
{
	ms_pStartOfSectionList = nullptr;
	std::vector<SectionDistance>().swap(s_aSections);
}

bool TSTDCALL ARenderer::RenderHandler(ARenderer* renderer, TViewport* viewport, TViewport::RenderEvent* event)
{
	renderer->Render(viewport, event);
	return true;
}

bool TSTDCALL ARenderer::RenderSkyHandler(ARenderer* renderer, TViewport* viewport, TViewport::RenderEvent* event)
{
	renderer->RenderSky(viewport, event);
	return true;
}

void ARenderer::Render(TViewport*, TViewport::RenderEvent*)
{
	TRenderContext& context = *TRenderInterface::GetInterface()->GetCurrentRenderContext();
	context.SetModelViewMatrix(context.GetWorldViewMatrix());
	if (jpog::IsParkDrawn())
	{
		if (!jpog::RendererPasses::s_bIsReflection)
			AParkManager::GetTerrainSelection()->Render();
		RenderTerrain(jpog::RendererPasses::s_bIsReflection);
		if (!jpog::RendererPasses::s_bIsReflection)
		{
			AParkManager::GetUnitSelection()->GenerateCallouts();
			AUnitIcons::UpdateIcons();
			UpdateUnitsInView(GetViewPlanes(context));
			jpog::GetAnimationSystem()->Render();
		}
	}
	jpog::GetRootStateController().Render();
}

void ARenderer::RenderSky(TViewport*, TViewport::RenderEvent*)
{
	TRenderContext& context = *TRenderInterface::GetInterface()->GetCurrentRenderContext();
	const bool hasPark = jpog::IsParkDrawn();
	context.SetModelViewMatrix(context.GetWorldViewMatrix());
	if (hasPark && AParkManager::GetWeatherManager() != nullptr)
		AParkManager::GetWeatherManager()->RenderSky();
}

void ARenderer::RenderTerrain(bool isReflection)
{
	TRenderContext& context = *TRenderInterface::GetInterface()->GetCurrentRenderContext();
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	for (TTerrainSection* section = ms_pStartOfSectionList; section != nullptr; section = section->NextSection())
		section->SetFlags(section->GetFlags() & ~ASimJPTerrain::TerrainSectionIsActive);

	Planes planes = GetViewPlanes(context);
	Planes guardPlanes;
	context.GetWorldGuardPlanes(guardPlanes.data(), PLANE_COUNT);
	for (TPlane& plane : guardPlanes)
		plane.Negate();
	TTerrainSection* sections = nullptr;
	terrain.CullTerrain(planes.data(), PLANE_COUNT, &sections, ALL_PLANES, guardPlanes.data(), context.GetGuardFlags());
	const TMatrix44& camera = context.GetViewWorldMatrix();
	TVector3 eye(camera.m[3][0], camera.m[3][1], camera.m[3][2]);
	sections = SortSections(sections, eye);
	ms_pStartOfSectionList = sections;

	if (!isReflection)
	{
		if (AParkManager::GetWeatherManager() != nullptr)
			AParkManager::GetWeatherManager()->Render(planes[0], sections);
		if (AParticleSystem* particles = jpog::GetParticleSystem())
		{
			particles->PreSceneRender(planes.data(), PLANE_COUNT);
			particles->Render(planes.data(), PLANE_COUNT);
		}
	}
	TTerrainSection::TickLODCounter(terrain);
	if (sections != nullptr)
		ActivateSections(sections, eye);
	if (sections == nullptr || terrain.GetTerrainShader()->GetNumRendPackets() == 0)
		terrain.ActivateTempSection(&eye);

	if (AParkManager::GetTreeManager() != nullptr)
		AParkManager::GetTreeManager()->Render(planes.data(), PLANE_COUNT);
	if (AParkManager::GetWallManager() != nullptr)
		AParkManager::GetWallManager()->Render(planes.data(), PLANE_COUNT);
	if (!isReflection && AParkManager::GetEnvironmentManager() != nullptr)
		AParkManager::GetEnvironmentManager()->Render(sections);
	if (AParkManager::GetRoadNetwork() != nullptr)
		AParkManager::GetRoadNetwork()->Render(planes.data(), PLANE_COUNT, sections);
}
