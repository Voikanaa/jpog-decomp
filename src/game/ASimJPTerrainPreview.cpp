#include "game/ASimJPTerrainPreview.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectCreateData.h"
#include "game/AAnimationSystem.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AFlyingModelParticles.h"
#include "game/AGUISystem.h"
#include "game/AModel.h"
#include "game/AModelRepos.h"
#include "game/APPMHandler.h"
#include "game/AParticleSystem.h"
#include "game/APuffCloudParticles.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/RenderLink.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "pguirenderer/PGUITRTextureFactory.h"
#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/TAtmosphere.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TScene.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TSun.h"
#include "toshi/render/TTextureResource.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <utility>

using namespace Toshi;

namespace
{

constexpr unsigned int TERRAIN_SECTIONS = 7;
constexpr int SECTION_SIZE = 16;
constexpr int SECTION_SHIFT = 4;
constexpr int PLANE_COUNT = 6;
constexpr unsigned int ALL_PLANES = 0x3F;
constexpr unsigned int TEXTURE_FLAG_PPM = 0x20;
constexpr int TREE_KEY_FRAMES = 10; // AAnimationSystem::LoadKeyFrameLibrary
constexpr unsigned int MAX_TREES = 1000;
constexpr unsigned int NO_MODEL = 0xFFFFFFFF;
constexpr float BIRD_HEIGHT = -10.0f;

// The light, for the terrain and for the models.
constexpr float SUN_THETA = 1.0362f;
constexpr float SUN_INTENSITY = 1.8f;
constexpr float BETA_RAY = 0.46f;
constexpr float BETA_MIE = 0.14f;
constexpr float INSCATTERING = 3.375f;
constexpr float EXTINCTION = 0.5f;
constexpr float HG = -0.108f;
constexpr float FAR_CLIP = 501.0f;

struct Size
{
	int width;
	int depth;
};

Size GetTerrainSize(const ASimJPTerrain* terrain)
{
	if (terrain == nullptr)
		return {TERRAIN_SECTIONS * SECTION_SIZE, TERRAIN_SECTIONS * SECTION_SIZE};
	return {static_cast<int>(terrain->GetSizeX()), static_cast<int>(terrain->GetSizeZ())};
}

TVector3 GetCentre(const ASimJPTerrain* terrain)
{
	const Size size = GetTerrainSize(terrain);
	return {static_cast<float>(size.width >> 1), 0.0f, static_cast<float>(size.depth >> 1)};
}

TVector3 GetBirdPosition(const TVector3& offset, const ASimJPTerrain* terrain)
{
	TVector3 position = offset + GetCentre(terrain);
	position.y = BIRD_HEIGHT;
	return position;
}

float GetBirdAmount()
{
	return jpog::GetGameRandom().GetFloat() * 0.4f + 0.6f;
}

// Turns and scales the texture of the ground a bit differently for each kind of cell.
void SetUVMatrices(ASimJPTerrain& terrain)
{
	constexpr int COUNT = 16;
	for (int i = 0; i < COUNT; ++i)
	{
		const float scale = (jpog::GetGameRandom().GetFloat2() * 0.2f + 1.0f) * 0.0625f;
		const float angle = jpog::GetGameRandom().GetFloat2() * TMath::PI;
		TMatrix44 matrix;
		for (auto& row : matrix.m)
			std::ranges::fill(row, 0.0f);
		matrix.m[0][0] = scale;
		matrix.m[2][1] = scale;
		matrix.m[3][3] = 1.0f;
		matrix.RotateY(angle);
		terrain.SetUVMatrix(&matrix, i);
	}
	terrain.CompileUVMatrices();
}

// The water reflects nothing here.
void DisableReflection(ASimJPTerrain& terrain)
{
	terrain.EnableRenderEnvMap(false);
	terrain.GetTerrainShader()->EnableRenderEnvMap(false);
	static_cast<TSkinShader*>(jpog::GetRenderInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSKIN))
	    ->EnableRenderEnvMap(false);
}

void SetUpShaders(ASimJPTerrain& terrain)
{
	TTerrainShader& shader = *terrain.GetTerrainShader();
	jpog::SetFarClip(300.0f);
	shader.SetSkySize(20, 20, 300.0f, 280.0f);
	shader.SetWaterSize(12, 18, 0.5f, 5.0f);
	shader.ClearEnvMap(0x80808080);
	DisableReflection(terrain);
	shader.SetSunTheta(SUN_THETA);
	shader.SetSunIntensity(SUN_INTENSITY);
	shader.SetBetaRayMult(BETA_RAY);
	shader.SetBetaMieMult(BETA_MIE);
	shader.SetInscatteringMult(INSCATTERING);
	shader.SetHG(HG);
	if (TGrassShader* grass = terrain.GetGrassShader())
	{
		// No grass, as it can only be seen nearby.
		grass->SetAlphaNear(0.0f);
		grass->SetAlphaFar(0.1f);
	}
	jpog::SetFarClip(FAR_CLIP);
	shader.Unknown67(100.0f + FAR_CLIP, FAR_CLIP + 200.0f);
}

TMatrix44 MakeFirstRow(const TVector3& row)
{
	TMatrix44 matrix;
	for (auto& values : matrix.m)
		std::ranges::fill(values, 0.0f);
	matrix.m[0][0] = row.x;
	matrix.m[0][1] = row.y;
	matrix.m[0][2] = row.z;
	return matrix;
}

// Null if the picture is missing. The original goes on without its data.
TTextureResource* LoadPicture(const char* file)
{
	APPMHandler picture;
	if (!picture.Load(file))
		return nullptr;
	auto* factory = static_cast<TTextureFactory*>(
	    jpog::GetRenderInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY));
	std::vector<unsigned char> pixels = picture.GetPixels();
	return factory->CreateTextureFromMemory(pixels.data(), static_cast<unsigned int>(pixels.size()), TEXTURE_FLAG_PPM,
	                                        picture.GetWidth(), picture.GetHeight());
}

} // namespace

ASimJPTerrainPreview::ASimJPTerrainPreview()
    : m_vOffset(0.0f, 0.0f, 0.0f), m_vLastOffset(0.0f, 0.0f, 0.0f), m_vFocalPoint(30.7f, 0.0f, 34.0f)
{
	ACameraManager& cameras = *jpog::GetCameraManager();
	cameras.SetCameraType(TCString("ADebugCamera"));
	m_pCamera = cameras.GetActiveCamera();
	m_pCamera->SetFocalPoint(TVector3(0.0f, 0.0f, 0.0f), false);
	m_pCamera->SetIgnoreTerrain(true);
	m_pCamera->SetRotation(2.89789009f, false, true);
	m_pCamera->SetDistance(130.0f, false);
	m_pCamera->SetFocalPoint(m_vFocalPoint, false);
	m_pCamera->SetPitch(m_pCamera->ConstMinPitch() + (m_pCamera->ConstMaxPitch() - m_pCamera->ConstMinPitch()), false);

	AGUISystem& gui = *jpog::GetGameGUISystem();
	constexpr const char* SKY_FILES[] = {"Data\\terrskya.ppm", "Data\\terrskyb.ppm"};
	constexpr const char* SKY_NAMES[] = {"terprevskyl", "terprevskyr"};
	for (int i = 0; i < 2; ++i)
	{
		m_apSkyTextures[i] = LoadPicture(SKY_FILES[i]);
		if (m_apSkyTextures[i] == nullptr)
			continue;
		m_aiSkyTextureIDs[i] = gui.GetTextureFactory()->GetTextureID(m_apSkyTextures[i]);
		m_apSkySections[i] = new TGUITextureSection(m_aiSkyTextureIDs[i], TSystem::GetCStringPool()->Get(SKY_NAMES[i]),
		                                            1, 1, m_apSkyTextures[i]->GetWidth() - 2,
		                                            m_apSkyTextures[i]->GetHeight() - 2, 0, false, false, false);
	}

	TRenderInterface& renderer = *jpog::GetRenderInterface();
	if (const TClass* terrain = TClass::Find("ASimJPTerrain", nullptr))
	{
		m_pTerrain = static_cast<ASimJPTerrain*>(terrain->CreateObject());
		m_pTerrain->Create(TERRAIN_SECTIONS, TERRAIN_SECTIONS, &renderer, "preview");
		m_pTerrain->SetKernel(jpog::GetGameKernel());
		SetUVMatrices(*m_pTerrain);
		SetUpShaders(*m_pTerrain);
	}

	auto& scene = static_cast<TScene&>(*renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE));
	scene.GetDefaultCamera(TScene::DEFCAMERA_USER)->SetFOV(60.0f); // degrees, but ARenderer sets it for each picture
	m_pLight = static_cast<TLightingNode*>(renderer.CreateResource(&TLightingNode::m_sClass, nullptr, &scene));
	m_pLight->SetLightDirectionMatrix(MakeFirstRow(TVector3(0.47f, -0.74f, 0.47f)));
	m_pLight->SetLightColourMatrix(MakeFirstRow(TVector3(1.0f, 1.0f, 1.0f)));
	m_pLight->SetAmbientColour(TVector4(0.5f, 0.5f, 0.5f, 0.0f));

	jpog::GetAnimationSystem()->LoadKeyFrameLibrary(TREE_KEY_FRAMES);
	for (unsigned int i = 0; i < MAX_TREES; ++i)
		AddTree(TVector3(0.0f, 0.0f, 0.0f), TVector3(1.0f, 1.0f, 1.0f), 0.0f);
	ResetTrees();
	// The model's number is only known while a tree can be seen.
	m_uiTreeModel = NO_MODEL;
	AAnimatableObject& tree = *m_aTrees[0];
	tree.SetVisible(true);
	tree.SetRender(true, true);
	if (const AModelInstanceData* model = jpog::GetModel(tree))
		m_uiTreeModel = model->m_pInstanceNode->m_pModel->m_uiID;
	tree.SetVisible(false);
	tree.SetRender(false, true);

	const Size size = GetTerrainSize(m_pTerrain);
	for (unsigned int i = 0; i < NUM_ISLANDS; ++i)
	{
		m_aHeights[i] = std::make_unique<ASimJPHeightFieldGeneration>(size.width, size.depth);
		m_aHeights[i]->EnableScratchPad();
		m_aTreeRegions[i] = std::make_unique<ATreeManager::ATreeRegionsPreview>(
		    static_cast<int>(m_uiWorldWidth), static_cast<int>(m_uiWorldDepth), m_aHeights[i].get());
	}

	m_uiSeed = ASimJPHeightField::sm_uiDefaultSeed;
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

	m_oPaintListener.Connect(gui.GetScreen()->GetPaintEmitter(), this, OnGUIPaint, 0);

	const TVector3 position = GetBirdPosition(m_vOffset, m_pTerrain);
	AParticleSystem& particles = *jpog::GetParticleSystem();
	m_pBirds = particles.CreateBirds(position, TVector3::VEC_POSX, GetBirdAmount(), AParticleSystem::MESH(0), false);
	if (m_pBirds != nullptr)
	{
		m_pBirds->SetIsCircling(true);
		m_pBirds->SetFarDistance(1000.0f);
	}
	m_pClouds = particles.CreatePuffCloudParticles(position, 40.0f, false);
	Update(0.01f);
}

ASimJPTerrainPreview::~ASimJPTerrainPreview()
{
	m_oPaintListener.Disconnect();
	for (TGUITextureSection* section : m_apSkySections)
		delete section;
	AParticleSystem& particles = *jpog::GetParticleSystem();
	if (m_pBirds != nullptr)
		particles.StopParticles(m_pBirds);
	if (m_pClouds != nullptr)
		particles.StopParticles(m_pClouds);
	// The original does these in the opposite order, and then uses the models that were deleted with the light.
	m_aTrees.clear();
	if (m_uiTreeModel != NO_MODEL)
		jpog::GetAnimationSystem()->GetModelRepos()->UnloadModel(m_uiTreeModel);
	m_pLight->DestroyResource();
	for (const short id : m_aiSkyTextureIDs)
	{
		if (id != -1)
			jpog::GetGameGUISystem()->GetTextureFactory()->DestroyTexture(id);
	}
	for (TTextureResource* texture : m_apSkyTextures)
	{
		if (texture != nullptr)
			texture->DestroyResource();
	}
	delete m_pTerrain;
	jpog::GetRenderInterface()->FlushDyingResources();
	jpog::GetRenderInterface()->FlushDyingResources(); // what the first ones had
}

void ASimJPTerrainPreview::SetSeed(unsigned int seed)
{
	m_uiSeed = seed;
}

void ASimJPTerrainPreview::SetIslandShape(float power)
{
	m_fShapePower = power;
}

void ASimJPTerrainPreview::SetMountains(unsigned int count)
{
	m_uiMountains = static_cast<unsigned char>(count);
}

void ASimJPTerrainPreview::SetRivers(unsigned int count, unsigned int joins)
{
	m_uiRivers = static_cast<unsigned char>(count);
	m_uiRiverJoins = static_cast<unsigned char>(joins);
}

void ASimJPTerrainPreview::SetTrees(int clumpingPoints, int clumpingDistance, float chanceOutsideClump,
                                    float chanceOnFlatGround, float chanceOnSteepGround, float noise, float chanceHigh)
{
	m_iClumpingPoints = clumpingPoints;
	m_iClumpingDistance = clumpingDistance;
	m_fChanceOutsideClump = chanceOutsideClump;
	m_fChanceOnFlatGround = chanceOnFlatGround;
	m_fChanceOnSteepGround = chanceOnSteepGround;
	m_fNoise = noise;
	m_fChanceHigh = chanceHigh;
}

void ASimJPTerrainPreview::SetDefaultGenerationValuesFromCurrent()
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

void ASimJPTerrainPreview::GenerateTerrain()
{
	m_aHeights[m_uiIsland]->CreatePreviewIsland(
	    m_uiWorldWidth, m_uiWorldDepth, m_uiSeed, ASimJPHeightField::sm_fDefaultBeachHeight,
	    ASimJPHeightField::sm_fDefaultFalloff, m_fShapePower, ASimJPHeightField::sm_fDefaultHillHeight, m_uiMountains,
	    ASimJPHeightField::sm_iDefaultMaxMountainRadius, ASimJPHeightField::sm_iDefaultMaxMountainHeight >> 1,
	    m_uiRivers, m_uiRiverJoins, ASimJPHeightField::sm_fDefaultMinPercentBuildableLand,
	    ASimJPHeightField::sm_fDefaultMaxPercentBuildableLand, 0.7f);
	if (m_pTerrain != nullptr)
		m_pTerrain->Copy(m_aHeights[m_uiIsland].get());
	GenerateTrees();
	GenTextureFromTerrain(m_bTreesShown);
	if (m_pBirds != nullptr)
		m_pBirds->SetPosition(GetBirdPosition(m_vOffset, m_pTerrain));
}

void ASimJPTerrainPreview::GenerateTrees()
{
	// The original measures how long it takes, but ignores that.
	ATreeManager::GenererateTreeRegions(nullptr, m_uiSeed, static_cast<int>(m_uiWorldWidth),
	                                    static_cast<int>(m_uiWorldDepth), m_aTreeRegions[m_uiIsland].get(),
	                                    m_iClumpingPoints, m_iClumpingDistance, m_fChanceOutsideClump,
	                                    m_fChanceOnFlatGround, m_fChanceOnSteepGround, m_fChanceHigh, m_fNoise);
}

// One tree of the preview stands for 4x4 cells of the park, if there are trees in more than four of them.
void ASimJPTerrainPreview::GenTextureFromTerrain(bool isShown)
{
	constexpr int GROUP = 4;
	constexpr int MIN_CELLS = 4;
	constexpr float CELL_SIZE = 8.0f;
	constexpr unsigned int SEED = 123456789;

	ResetTrees();
	if (!isShown)
		return;
	const Size size = GetTerrainSize(m_pTerrain);
	const auto width = static_cast<float>(size.width);
	const auto depth = static_cast<float>(size.depth);
	const float scaleX = static_cast<float>(m_uiWorldWidth) / width;
	const float scaleZ = static_cast<float>(m_uiWorldDepth) / depth;
	const float cellX = CELL_SIZE / scaleX;
	const float cellZ = CELL_SIZE / scaleZ;
	const float spread = cellX * static_cast<float>(GROUP) * 0.45f;
	const ATreeManager::ATreeRegionsPreview& regions = *m_aTreeRegions[m_uiIsland];
	TRandom random;
	random.SetSeed(SEED);
	for (float z = 0.0f; z < depth; z += static_cast<float>(GROUP) * cellZ)
	{
		for (float x = 0.0f; x < width; x += static_cast<float>(GROUP) * cellX)
		{
			int count = 0;
			for (int j = 0; j < GROUP; ++j)
				for (int i = 0; i < GROUP; ++i)
				{
					const auto worldX = static_cast<int>((cellX * static_cast<float>(i) + x) * scaleX);
					const auto worldZ = static_cast<int>((cellZ * static_cast<float>(j) + z) * scaleZ);
					count += regions.IsSet(worldX, worldZ);
				}
			if (count <= MIN_CELLS)
				continue;
			TVector3 position(static_cast<float>(GROUP) * cellX * 0.5f + x, 0.0f,
			                  static_cast<float>(GROUP) * cellZ * 0.5f + z);
			random.SetSeed(std::bit_cast<unsigned int>(position.x) + std::bit_cast<unsigned int>(position.z));
			position.x += random.GetFloat2() * spread;
			position.z += random.GetFloat2() * spread;
			TMath::Clip(position.x, 0.0f, static_cast<float>(size.width - 2));
			TMath::Clip(position.z, 0.0f, static_cast<float>(size.depth - 2));
			const float height = m_pTerrain != nullptr ? m_pTerrain->GetLODHeight(position.x, position.z) : 0.0f;
			if (-height > -0.4f) // the sea and the beach
				continue;
			position.y = -height - 0.2f;
			AddTree(position, TVector3(1.0f, 1.0f, 1.0f), random.GetFloat() * TMath::PI);
		}
	}
}

void ASimJPTerrainPreview::ShowTrees(bool isShown)
{
	if (isShown == m_bTreesShown)
		return;
	m_bTreesShown = isShown;
	if (isShown)
		GenTextureFromTerrain(true);
	else
		ResetTrees();
}

// The heights of a saved park (see THeightField::Serialise): one for each section, and the difference from it.
void ASimJPTerrainPreview::LoadFromTerrainSaveFile(TFile* file)
{
	struct Header
	{
		unsigned int width; // in sections
		unsigned int depth;
		unsigned int unknown;
	};
	constexpr unsigned int MAX_SECTIONS = 64;
	constexpr int TERRAIN_OFFSET = 0x20; // of the terrain in a saved game
	constexpr float EXAGGERATION = 2.5f;

	if (file == nullptr)
		return;
	Header header = {};
	file->Read(&header, sizeof(header));
	if (header.width != header.depth || header.width > MAX_SECTIONS)
	{
		file->Seek(TERRAIN_OFFSET, TFile::TSEEK_SET);
		file->Read(&header, sizeof(header));
	}
	if (header.width == 0 || header.width > MAX_SECTIONS || header.depth == 0 || header.depth > MAX_SECTIONS)
		return; // the original reads it all the same
	const unsigned int saveWidth = header.width << SECTION_SHIFT;
	const unsigned int saveDepth = header.depth << SECTION_SHIFT;
	std::vector<float> sections(std::size_t{header.width} * header.depth);
	std::vector<signed char> details(std::size_t{saveWidth} * saveDepth);
	file->Read(sections.data(), static_cast<int>(sections.size() * sizeof(float)));
	file->Read(details.data(), static_cast<int>(details.size()));

	ASimJPHeightFieldGeneration& heights = *m_aHeights[m_uiIsland];
	const float scaleX = static_cast<float>(saveWidth) / static_cast<float>(heights.GetWidth());
	const float scaleZ = static_cast<float>(saveDepth) / static_cast<float>(heights.GetHeight());
	float scale = std::min(scaleX, scaleZ);
	if (!(scale > 0.0f))
		scale = 1.0f;
	const float heightScale = 1.0f / scale * EXAGGERATION;
	for (int x = 0; x < heights.GetWidth(); ++x)
	{
		for (int z = 0; z < heights.GetHeight(); ++z)
		{
			const auto saveX = static_cast<unsigned int>(scaleX * static_cast<float>(x));
			const auto saveZ = static_cast<unsigned int>(static_cast<float>(z) * scaleZ);
			const float height =
			    static_cast<float>(details[saveX + std::size_t{saveZ} * saveWidth]) *
			        THeightField::s_fSectionHRangeOn128 +
			    sections[(saveX >> SECTION_SHIFT) + std::size_t{saveZ >> SECTION_SHIFT} * header.width];
			heights.SetData(x, z, height * heightScale);
		}
	}
	if (m_pTerrain != nullptr)
		m_pTerrain->Copy(&heights);
}

bool ASimJPTerrainPreview::Update(float deltaTime)
{
	constexpr float MAX_STEP = 1.0f / 30.0f;
	const float step = std::min(deltaTime, MAX_STEP);
	if (m_bRotating)
		m_pCamera->InputRotateRight(step * 0.5f);
	if (m_bMoving)
	{
		m_fMoveTime += step;
		const float share = m_fMoveTime / m_fMoveDuration;
		m_bHalfMoved = m_bHalfMoved || share > 0.5f;
		m_bMoving = share <= 1.0f;
		if (m_pBirds != nullptr)
			m_pBirds->SetPosition(m_vOffset + m_vFocalPoint);
		// The original also moves the focal point, but sets it again below.
	}
	m_pCamera->SetFocalPoint(GetCentre(m_pTerrain), false);
	return true;
}

void ASimJPTerrainPreview::Render()
{
	jpog::SetMovieVisible(false);
	TRenderInterface& renderer = *jpog::GetRenderInterface();
	TRenderContext& context = *renderer.GetCurrentRenderContext();
	const TVector3 white(1.0f, 1.0f, 1.0f);
	TAtmosphere& atmosphere = context.GetAtmosphere();
	atmosphere.SetNear(0.5f);
	atmosphere.SetFar(1.0f);
	atmosphere.SetAll(BETA_RAY, BETA_MIE, white, white, INSCATTERING, EXTINCTION, HG);
	context.GetSun().Set(SUN_THETA, SUN_INTENSITY, white, 0.0f);

	std::array<TPlane, PLANE_COUNT> planes;
	context.GetWorldPlanes(planes.data(), PLANE_COUNT);
	for (TPlane& plane : planes)
		plane.Negate();
	AParticleSystem& particles = *jpog::GetParticleSystem();
	particles.PreSceneRender(planes.data(), PLANE_COUNT);
	particles.Render(planes.data(), PLANE_COUNT);

	if (m_pTerrain == nullptr)
		return;
	const TMatrix44& view = context.GetViewWorldMatrix();
	const TVector3 up(-view.m[1][0], -view.m[1][1], -view.m[1][2]);
	const TVector3 forward(view.m[2][0], view.m[2][1], view.m[2][2]);
	const TVector3 position(view.m[3][0], view.m[3][1], view.m[3][2]);
	auto& scene = static_cast<TScene&>(*renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE));
	TCameraObject& camera = *scene.GetDefaultCamera(TScene::DEFCAMERA_USER);
	TestCreatePlanes(planes.data(), position, camera.GetNear(), camera.GetFar(), camera.GetFOV() * 0.5f, up, forward);
	TTerrainSection* sections = nullptr;
	m_pTerrain->CullTerrain(planes.data(), PLANE_COUNT, &sections, ALL_PLANES, nullptr, 0);
	DisableReflection(*m_pTerrain);
	// As detailed as if the camera were at its focal point.
	TVector3 eye = m_pCamera->GetFocalPoint();
	for (TTerrainSection* section = sections; section != nullptr; section = section->NextSection())
		m_pTerrain->ActivateTerrainSection(section, &eye);
}

void ASimJPTerrainPreview::RenderSky(bool isShown)
{
	m_bSkyShown = isShown;
}

void ASimJPTerrainPreview::RenderSky(TGUIScreen* screen)
{
	if (!m_bSkyShown)
		return;
	const int width = screen->GetScreen()->GetWidth() >> 1;
	const int height = screen->GetScreen()->GetHeight() >> 1;
	const TGUIColour white(static_cast<unsigned char>(0xFF), 0xFF, 0xFF, 0xFF);
	for (int i = 0; i < 2; ++i)
	{
		if (m_apSkySections[i] != nullptr)
			screen->GetDisplayContext()->DrawTextureSection(m_apSkySections[i], white, i * width, 0, width, height,
			                                                ALIGN_STRETCH, ALIGN_STRETCH);
	}
}

void ASimJPTerrainPreview::RotateIsland(bool isRotating)
{
	m_bRotating = isRotating;
}

ACamera* ASimJPTerrainPreview::GetCamera()
{
	return m_pCamera;
}

bool TSTDCALL ASimJPTerrainPreview::OnGUIPaint(ASimJPTerrainPreview* preview, TGUIScreen* screen,
                                               TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase == TGUIScreenPaintEvent::PHASE_BEGIN)
		preview->RenderSky(screen);
	return true;
}

void ASimJPTerrainPreview::ActivateNextTerrain()
{
	m_uiLastIsland = m_uiIsland;
	m_uiIsland = (m_uiIsland + 1) % NUM_ISLANDS;
	m_bMoving = true;
	m_bHalfMoved = false;
	m_fMoveTime = 0.0f;
	// The original also gets a random direction, but doesn't use it.
	jpog::GetGameRandom().GetFloat2();
	jpog::GetGameRandom().GetFloat2();
	m_vLastOffset = m_vOffset;
	m_vOffset.x += 1800.0f;
}

void ASimJPTerrainPreview::AddBirds()
{
	TVector3 position = jpog::GetCameraManager()->GetActiveCamera()->GetFocalPoint();
	position.x += 300.0f;
	jpog::GetParticleSystem()->CreateBirds(position, TVector3::VEC_POSX, GetBirdAmount(), AParticleSystem::MESH(0),
	                                       true);
}

void ASimJPTerrainPreview::CreateClouds()
{
}

void ASimJPTerrainPreview::TestCreatePlanes(TPlane* const planes, const TVector3& position, float nearDistance,
                                            float farDistance, float halfAngle, const TVector3& up,
                                            const TVector3& forward)
{
	constexpr float ASPECT = 4.0f / 3.0f;
	const auto tangent = static_cast<float>(std::tan(static_cast<double>(halfAngle)));
	const auto halfAngleX = static_cast<float>(std::atan(static_cast<double>(tangent * ASPECT)));
	const auto sinX = static_cast<float>(std::sin(static_cast<double>(halfAngleX)));
	const auto cosX = static_cast<float>(std::cos(static_cast<double>(halfAngleX)));
	const auto sinY = static_cast<float>(std::sin(static_cast<double>(halfAngle)));
	const auto cosY = static_cast<float>(std::cos(static_cast<double>(halfAngle)));
	TVector3 right;
	right.CrossProduct(up, forward);
	TVector3 backward;
	backward.Negate(forward);
	planes[0].Set(forward, position + forward * nearDistance);
	planes[1].Set(backward, position + forward * farDistance);
	TVector3 normal;
	normal.CrossProduct(forward * cosX + right * sinX, up);
	planes[2].Set(normal, position);
	normal.CrossProduct(right * sinX - forward * cosX, up);
	planes[3].Set(normal, position);
	normal.CrossProduct(right, forward * cosY + up * sinY);
	planes[4].Set(normal, position);
	normal.CrossProduct(right, up * sinY - forward * cosY);
	planes[5].Set(normal, position);
}

void ASimJPTerrainPreview::ResetTrees()
{
	for (unsigned int i = 0; i < m_uiTreesShown; ++i)
	{
		m_aTrees[i]->SetVisible(false);
		m_aTrees[i]->SetRender(false, true);
	}
	m_uiTreesShown = 0;
}

void ASimJPTerrainPreview::AddTree(const TVector3& position, const TVector3&, float angle)
{
	if (m_uiTreesShown > MAX_TREES)
		return;
	if (m_uiTreesShown == m_aTrees.size())
	{
		auto tree = std::make_unique<AAnimatableObject>();
		AAnimatableObjectCreateData data;
		data.SetModelName(TCString("Data/Models/IPTree1"));
		tree->Create(data, m_pLight);
		if (AModelInstanceData* model = jpog::GetModel(*tree))
			jpog::GetAnimationSystem()->SetUpdateModel(model, false);
		m_aTrees.push_back(std::move(tree));
	}
	AAnimatableObject& tree = *m_aTrees[m_uiTreesShown++];
	TVector3 direction = TVector3::VEC_POSX;
	direction.RotateY(angle);
	tree.SetVisible(true);
	tree.SetRender(true, true);
	tree.SetTranslateDirect(position);
	tree.SetFacingDirect(direction);
}
