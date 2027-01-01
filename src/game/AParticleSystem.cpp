#include "game/AParticleSystem.h"

#include "game/AAnimParticleLibrary.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectCreateData.h"
#include "game/AAnimationSystem.h"
#include "game/AAvoidanceBeconParticles.h"
#include "game/ABloodParticles.h"
#include "game/AButterflyParticles.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ACloudParticles.h"
#include "game/ADebrisParticles.h"
#include "game/AElectricFenceParticles.h"
#include "game/AFireDisasterParticles.h"
#include "game/AFireParticles.h"
#include "game/AFishParticles.h"
#include "game/AFlyingModelParticles.h"
#include "game/ALandModelParticles.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/ALensFlareLocatorParticles.h"
#include "game/AMistParticles.h"
#include "game/AModel.h"
#include "game/AMusterPulseParticles.h"
#include "game/AOptionLogic.h"
#include "game/AOptions.h"
#include "game/APPMHandler.h"
#include "game/AParticles.h"
#include "game/APuffCloudParticles.h"
#include "game/ARopeParticles.h"
#include "game/AShellParticles.h"
#include "game/ASmokeParticles.h"
#include "game/ASparkParticles.h"
#include "game/ASwarmParticles.h"
#include "game/ATornadoParticles.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TTextureResource.h"

#include <algorithm>
#include <iterator>
#include <new>
#include <utility>
#include <vector>

using namespace Toshi;

struct AParticleSystem::AMeshNode : TNodeList<AMeshNode>::TNode
{
	AMeshNode() = default;
	AMeshNode(const AMeshNode&) = delete;
	AMeshNode& operator=(const AMeshNode&) = delete;
	~AMeshNode()
	{
		if (m_pMesh != nullptr)
			m_pMesh->DestroyResource();
	}

	TSysMesh* m_pMesh = nullptr;
};

struct AParticleSystem::AParticlesNode : TNodeList<AParticlesNode>::TNode
{
	AParticles* m_pParticles = nullptr;
	SYSTEM m_eType = SYSTEM_SMOKE;
};

TClass AParticleSystem::m_sClass("AParticleSystem", &TTask::m_sClass, CreateObject, CreateObjectInPlace,
                                 InitialiseStatic, DeinitialiseStatic, 0x10000);

// The original's initial values: no detail set yet, high budgets.
AParticleSystem* AParticleSystem::sm_pParticleSystem = nullptr;
AParticleSystem::PARTICLEDETAIL AParticleSystem::m_eDetail = PARTICLEDETAIL_NONE;
float AParticleSystem::m_fFarDistModifier = 0.7f;
int AParticleSystem::m_iMaxVerts = 2000;
int AParticleSystem::m_iMaxNumMeshes = 20;
int AParticleSystem::m_aiNumMeshes[kMeshTypes];
int AParticleSystem::m_aiNumSystems[kSystemTypes];
const char* AParticleSystem::sm_aszTexName[NUM_MATERIALS] = {
    "Data/Particle/Smoke2",  "Data/Particle/Fire",     "Data/Particle/Bloodpar", "Data/Particle/Torn128",
    "Data/Particle/TornAdd", "Data/Particle/FWave128", "Data/Particle/LFlare2",  "Data/Particle/Splash",
    "Data/Particle/rope",    "Data/Particle/BFly01",   "Data/Particle/pufcld"};
const TCString AParticleSystem::m_aszMeshNames[kMeshTypes] = {
    "bird02",   "fish",     "object01", "object02", "object03", "object04", "object05", "object06", "object07",
    "object08", "object09", "object10", "object11", "object12", "object14", "object15", "GunShell"};

namespace
{

// Per system type, the same at every detail level.
constexpr int kNumSystems[AParticleSystem::kSystemTypes] = {5, 5,  5, 0,  50, 1,  10, 4, 3, 0, 10, 0,
                                                            1, 25, 1, 10, 40, 15, 1,  5, 6, 0, 15, 1};

// The material each type of effect starts with.
constexpr int kMaterials[AParticleSystem::kSystemTypes] = {0,  1, 1, 1, 0, 3, 2, 13, 13, 13, 13, 0,
                                                           10, 5, 8, 5, 6, 6, 6, 6,  0,  13, 9,  10};

constexpr unsigned int OPEN_READ = 1; // of TFile
constexpr unsigned short MESH_VERTICES = 0x400;
constexpr unsigned short MESH_INDICES = 0x600;
constexpr unsigned int MESH_FLAGS = TSysMesh::FLAG_VERTICES_4 | TSysMesh::FLAG_INDICES_4 | TSysMesh::FLAG_STRIP;
const TVector4 BLOOD_COLOUR(1.0f, 0.0f, 0.0f, 1.0f);
constexpr float FADE_START = 0.7f; // the effects get smaller from here to 0

TSysShader* GetSystemShader()
{
	return static_cast<TSysShader*>(jpog::GetRenderInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS));
}

void Show(AAnimatableObject& model, bool isVisible, bool isUpdated)
{
	model.SetVisible(isVisible);
	model.SetRender(isVisible, isUpdated);
}

TLightingNode* GetModelLights(int mesh)
{
	switch (mesh)
	{
	case AParticleSystem::MESH_BIRD:
	case AParticleSystem::MESH_FISH:
		return jpog::GetSceneLights(static_cast<jpog::SceneLights>(1));
	case 6:
	case 7:
	case AParticleSystem::MESH_OBJECT_14:
	case AParticleSystem::MESH_OBJECT_15:
		return jpog::GetSceneLights(static_cast<jpog::SceneLights>(2));
	default:
		return jpog::GetSceneLights(jpog::LIGHTS_MODELS);
	}
}

} // namespace

AParticleSystem::AAnimatableObjectNode::AAnimatableObjectNode(MESH mesh)
    : m_pObject(std::make_unique<AAnimatableObject>()), m_eMesh(mesh)
{
}

AParticleSystem::AAnimatableObjectNode::~AAnimatableObjectNode() = default;

void AParticleSystem::ALockedMesh::Lock(TSysMesh& mesh, TSysMaterial* material)
{
	m_pMesh = &mesh;
	mesh.Lock(&m_oBuffer);
	m_iNumVertices = 0;
	m_iNumIndices = 0;
	m_pIndices = m_oBuffer.oIndices.pIndices;
	m_pVertices = static_cast<Vertex*>(m_oBuffer.oVertices.apStreams[0]);
	mesh.SetMaterial(material);
}

void AParticleSystem::ALockedMesh::Add(int vertices, int indices)
{
	m_pIndices += indices;
	m_pVertices += vertices;
	m_iNumVertices += vertices;
	m_iNumIndices += indices;
	if (m_iNumVertices >= static_cast<int>(m_pMesh->GetMaxVertices()) ||
	    m_iNumIndices >= static_cast<int>(m_pMesh->GetMaxIndices()))
		Flush();
}

void AParticleSystem::ALockedMesh::Flush()
{
	if (m_pMesh == nullptr)
		return;
	m_pMesh->Unlock(static_cast<unsigned short>(m_iNumVertices), static_cast<unsigned short>(m_iNumIndices));
	m_pMesh->Validate();
	m_pMesh->Render();
	m_pMesh = nullptr;
	m_iNumVertices = 0;
	m_iNumIndices = 0;
	m_pIndices = nullptr;
	m_pVertices = nullptr;
}

int AParticleSystem::ALockedMesh::GetNumFreeVertices() const
{
	return static_cast<int>(m_pMesh->GetMaxVertices()) - m_iNumVertices;
}

AParticleSystem::AParticleSystem() : m_aLockedMeshes(std::make_unique<ALockedMesh[]>(NUM_MATERIALS))
{
	sm_pParticleSystem = this;
	const TVector3* normals[] = {&TVector3::VEC_POSX, &TVector3::VEC_NEGX, &TVector3::VEC_POSY,
	                             &TVector3::VEC_NEGY, &TVector3::VEC_POSZ, &TVector3::VEC_NEGZ};
	for (std::size_t i = 0; i < std::size(normals); ++i)
		m_aPlanes[i].Set(*normals[i], 1.0f);
	std::fill(std::begin(m_aiNumSystems), std::end(m_aiNumSystems), 1);
}

AParticleSystem::~AParticleSystem()
{
	sm_pParticleSystem = nullptr;
	for (TTextureResource* texture : m_apTextures)
	{
		if (texture != nullptr)
			texture->DestroyResource();
	}
	for (TSysMaterial* material : m_apMaterials)
	{
		if (material != nullptr)
			material->DestroyResource();
	}
	// The nodes belong to m_aNodes, not to these lists. The original only empties them in OnDestroy.
	const auto empty = [](ParticlesList& list)
	{
		while (!list.IsEmpty())
			list.Remove(list.Begin());
	};
	empty(m_oActive);
	empty(m_oBeforeScene);
	for (ParticlesList& list : m_aWaiting)
		empty(list);
}

bool AParticleSystem::Create()
{
	LoadParticleSettingsLibrary();
	for (int i = 0; i < NUM_MATERIALS; ++i)
		LoadTexture(m_apMaterials[i], m_apTextures[i], sm_aszTexName[i]);
	int effects = 0; // the original doesn't set it
	AOptions::GetOptions()->GetOption("Effects", effects);
	SetDetail(effects == 0 ? PARTICLEDETAIL_LOW : effects == 1 ? PARTICLEDETAIL_MEDIUM : PARTICLEDETAIL_HIGH);
	CreateMeshes();

	constexpr std::pair<MATERIAL, int> blendModes[] = {{MATERIAL_SMOKE, 1},
	                                                   {MATERIAL_FIRE, 3},
	                                                   {MATERIAL_BLOOD, 1},
	                                                   {MATERIAL_TORNADO, 1},
	                                                   {MATERIAL_TORNADO_ADDITIVE, 1},
	                                                   {MATERIAL_WAVE, 3},
	                                                   {MATERIAL_LENS_FLARE, 3},
	                                                   {MATERIAL_SPLASH, 1},
	                                                   {MATERIAL_ROPE, 0},
	                                                   {MATERIAL_PUFF_CLOUD, 1}};
	for (const auto& [material, mode] : blendModes)
		m_apMaterials[material]->SetBlendMode(mode);
	for (const MATERIAL material : {MATERIAL_ROPE, MATERIAL_LENS_FLARE, MATERIAL_BUTTERFLY})
		m_apMaterials[material]->SetFlag(1, true);
	return TTask::Create();
}

void AParticleSystem::OnDestroy()
{
	DestroyMeshes();
	m_pLibrary.reset();
}

bool AParticleSystem::OnLostDevice()
{
	DestroyMeshes();
	return true;
}

bool AParticleSystem::OnResetDevice()
{
	CreateMeshes();
	return true;
}

void TSTDCALL AParticleSystem::SetDetail(PARTICLEDETAIL detail)
{
	if (detail == m_eDetail)
		return;
	m_eDetail = detail;
	const bool isCreated = sm_pParticleSystem != nullptr && sm_pParticleSystem->IsCreated();
	if (isCreated)
		sm_pParticleSystem->DestroyMeshes();
	m_iMaxNumMeshes = 20;
	// The first mesh type, then types 2-10 and 16; 1 and 11-15 have none, 17-19 keep theirs.
	int first;
	int other;
	if (detail == PARTICLEDETAIL_LOW)
	{
		m_fFarDistModifier = 1.0f;
		m_iMaxVerts = 600;
		first = 8;
		other = 12;
	}
	else if (detail == PARTICLEDETAIL_MEDIUM)
	{
		m_fFarDistModifier = 0.85f;
		m_iMaxVerts = 1300;
		first = 15;
		other = 20;
	}
	else
	{
		m_fFarDistModifier = 0.7f;
		m_iMaxVerts = 2000;
		first = 20;
		other = 30;
	}
	for (int type = 0; type < kSystemTypes; ++type)
		m_aiNumSystems[type] = kNumSystems[type];
	m_aiNumMeshes[0] = first;
	m_aiNumMeshes[1] = 0;
	for (int type = 2; type <= 10; ++type)
		m_aiNumMeshes[type] = other;
	for (int type = 11; type <= 15; ++type)
		m_aiNumMeshes[type] = 0;
	m_aiNumMeshes[16] = other;
	if (isCreated)
	{
		sm_pParticleSystem->CreateMeshes();
		sm_pParticleSystem->CreateModels();
	}
}

bool AParticleSystem::CreateModels()
{
	for (int mesh = 0; mesh < NUM_MESHES; ++mesh)
	{
		TNodeList<AAnimatableObjectNode>& models = m_aFreeModels[mesh];
		while (models.Count() > m_aiNumMeshes[mesh] && !models.IsEmpty())
		{
			AAnimatableObjectNode* node = models.Begin();
			models.Remove(node);
			delete node;
		}
		AAnimatableObjectCreateData data;
		data.SetModelName(TCString("Data/Models/") + m_aszMeshNames[mesh]);
		// Those in use aren't counted, so there can be more than the detail asks for.
		while (models.Count() < m_aiNumMeshes[mesh])
		{
			auto* node = new AAnimatableObjectNode(static_cast<MESH>(mesh));
			AAnimatableObject& model = *node->m_pObject;
			model.Create(data, GetModelLights(mesh));
			Show(model, false, false);
			model.SetAutoBlend(false);
			// Only birds and fish move their bones.
			jpog::GetAnimationSystem()->SetUpdateModel(model.GetModelInstance(), mesh <= MESH_FISH);
			models.InsertTail(node);
		}
	}
	return true;
}

bool AParticleSystem::DestroyModels()
{
	for (AAnimatableObjectNode* node = m_oUsedModels.Begin(); node != m_oUsedModels.End();)
	{
		AAnimatableObjectNode* next = node->Next();
		Show(*node->m_pObject, false, false);
		ReturnModel(node);
		node = next;
	}
	for (TNodeList<AAnimatableObjectNode>& models : m_aFreeModels)
		models.DeleteAll();
	return true;
}

void AParticleSystem::InitModelParents()
{
	const auto setParents = [](const TNodeList<AAnimatableObjectNode>& models)
	{
		for (AAnimatableObjectNode* node = models.Begin(); node != models.End(); node = node->Next())
		{
			TLightingNode* lights = GetModelLights(node->m_eMesh);
			if (lights == nullptr)
				continue;
			AInstanceNode& instance = *node->m_pObject->GetModelInstance()->m_pInstanceNode;
			instance.m_pParent = lights;
			if (instance.GetInstance() != nullptr)
				instance.GetInstance()->GetTransformObject()->SetParent(lights);
		}
	};
	for (const TNodeList<AAnimatableObjectNode>& models : m_aFreeModels)
		setParents(models);
	setParents(m_oUsedModels);
}

void AParticleSystem::PreSceneRender(TPlane*, unsigned int)
{
	for (int material = 0; material < NUM_MATERIALS; ++material)
	{
		Draw(m_oBeforeScene, static_cast<MATERIAL>(material));
		m_aLockedMeshes[material].Flush();
	}
	FlushMeshes();
}

void AParticleSystem::Render(TPlane* planes, unsigned int count)
{
	GetParticleOffsets();
	std::copy_n(planes, count, m_aPlanes);
	m_uiNumPlanes = count;
	for (AAnimatableObjectNode* node = m_oUsedModels.Begin(); node != m_oUsedModels.End();)
	{
		AAnimatableObjectNode* next = node->Next();
		Show(*node->m_pObject, false, false);
		node->m_pObject->SetMaterialBlendAlpha(0x80, 0, 0, 0);
		ReturnModel(node);
		node = next;
	}
	SetNumVisible();
	for (int material = 0; material < NUM_MATERIALS; ++material)
	{
		Draw(m_oActive, static_cast<MATERIAL>(material));
		m_aLockedMeshes[material].Flush();
	}
	Draw(m_oActive, MATERIAL_NONE);
	FlushMeshes();
	m_oFreeMeshes.TakeAll(m_oUsedMeshes);
}

void AParticleSystem::SetNumVisible()
{
	TVector3 camera;
	TRenderInterface::GetInterface()->GetCurrentRenderContext()->GetViewWorldMatrix().GetTranslate(camera);
	unsigned int vertices = 0;
	unsigned int waveVertices = 0;
	unsigned int models[NUM_MESHES + 2] = {}; // also MESH_NONE
	for (AParticlesNode* node = m_oActive.Begin(); node != m_oActive.End(); node = node->Next())
	{
		AParticles& particles = *node->m_pParticles;
		if (!particles.IsVisible())
		{
			particles.SetNumVisibleParticles(0);
			continue;
		}
		unsigned int count = 0;
		if (node->m_eType == SYSTEM_TORNADO)
		{
			count = particles.GetMaxNumParticles();
		}
		else
		{
			const auto distance = static_cast<double>(TVector3::DistanceSq(camera, particles.GetPosition()));
			const auto near = static_cast<float>(1.0 - static_cast<double>(particles.GetFadeFactor()) * distance);
			if (!(near < 0.0f))
			{
				const unsigned int least = particles.GetMinNumParticles();
				const auto others = static_cast<float>(static_cast<unsigned int>(particles.GetNumParticles()) - least);
				const float part = near >= FADE_START ? 1.0f : 1.0f / FADE_START * near;
				count = least + static_cast<unsigned int>(
				                    static_cast<int>(static_cast<double>(others) * static_cast<double>(part)));
			}
			particles.SetNumVisibleParticles(count);
		}
		if (particles.GetMaterial() == MATERIAL_NONE)
		{
			models[particles.GetMeshType()] += count;
			continue;
		}
		const unsigned int needed = particles.GetVertsPerNumParticles(count);
		vertices += needed;
		if (particles.GetMaterial() == MATERIAL_WAVE)
			waveVertices += needed;
	}
	if (vertices <= static_cast<unsigned int>(m_iMaxVerts))
		return; // also when there aren't enough models

	const auto budget = static_cast<unsigned int>(m_iMaxVerts);
	const float scale =
	    static_cast<float>(waveVertices > 0 ? budget - waveVertices : budget) / static_cast<float>(vertices);
	for (AParticlesNode* node = m_oActive.Begin(); node != m_oActive.End(); node = node->Next())
	{
		AParticles& particles = *node->m_pParticles;
		float part = scale;
		if (particles.GetMaterial() == MATERIAL_NONE)
		{
			const MESH mesh = particles.GetMeshType();
			const auto free = mesh < NUM_MESHES ? static_cast<unsigned int>(m_aFreeModels[mesh].Count()) : 0;
			const bool isEnough = mesh >= NUM_MESHES || models[mesh] <= free;
			part = isEnough ? 1.0f : static_cast<float>(free) / static_cast<float>(models[mesh]);
		}
		else if (node->m_eType == SYSTEM_TORNADO)
		{
			continue;
		}
		particles.SetNumVisibleParticles(static_cast<unsigned int>(
		    static_cast<int>(static_cast<double>(particles.GetNumVisibleParticles()) * static_cast<double>(part))));
	}
}

void AParticleSystem::Draw(ParticlesList& list, MATERIAL material)
{
	for (AParticlesNode* node = list.Begin(); node != list.End(); node = node->Next())
	{
		if (node->m_pParticles->GetMaterial() == material)
			node->m_pParticles->Render();
	}
}

void AParticleSystem::FlushMeshes()
{
	for (int material = 0; material < NUM_MATERIALS; ++material)
		m_aLockedMeshes[material].Flush();
}

bool AParticleSystem::OnUpdate(float deltaTime)
{
	if (m_oActive.Count() <= 0)
		return true; // even if there are clouds
	for (AParticlesNode* node = m_oActive.Begin(); node != m_oActive.End();)
	{
		AParticlesNode* next = node->Next();
		if (!node->m_pParticles->Update(deltaTime))
			Finish(m_oActive, node);
		node = next;
	}
	for (AParticlesNode* node = m_oBeforeScene.Begin(); node != m_oBeforeScene.End();)
	{
		AParticlesNode* next = node->Next();
		// Quirk `particle-count`: the original counts it as one of the other list, a mistake that we keep.
		if (!node->m_pParticles->Update(deltaTime))
			Finish(m_oActive, node);
		node = next;
	}
	return true;
}

AParticleSystem::MATERIAL TSTDCALL AParticleSystem::FindMaterial(const TCString& name)
{
	for (int material = 0; material < NUM_MATERIALS; ++material)
	{
		if (name.CompareNoCase(sm_aszTexName[material], -1) == 0)
			return static_cast<MATERIAL>(material);
	}
	return MATERIAL_NONE;
}

int AParticleSystem::GetMaterialWidth(MATERIAL material)
{
	return m_apTextures[material]->GetWidth();
}

int AParticleSystem::GetMaterialHeight(MATERIAL material)
{
	return m_apTextures[material]->GetHeight();
}

const TCString& AParticleSystem::GetMeshName(MESH mesh)
{
	return m_aszMeshNames[mesh];
}

void AParticleSystem::LoadParticleSettingsLibrary()
{
	m_pLibrary = std::make_unique<AAnimParticleLibrary>();
	m_pLibrary->Create("Data/Particle/DinoPar.ini");
}

AAnimParticleLibrary* AParticleSystem::GetAnimParticleLibrary()
{
	return m_pLibrary.get();
}

ASparkParticles* AParticleSystem::CreateConstantSparkParticles(const TVector3&, const TVector3&, float, float, float,
                                                               float, float, float)
{
	return nullptr;
}

ARainParticles* AParticleSystem::CreateRainParticles()
{
	return nullptr;
}

namespace
{

void StartFlares(AParticles* flares)
{
	flares->SetMaterial(AParticleSystem::MATERIAL_LENS_FLARE);
	flares->Initialize();
}

unsigned int ToCount(float amount)
{
	return static_cast<unsigned int>(static_cast<int>(amount));
}

} // namespace

template <class Function> AParticles* AParticleSystem::Start(SYSTEM type, const Function& setUp)
{
	AParticlesNode* node = TakeWaiting(type);
	if (node == nullptr)
		return nullptr;
	setUp(node->m_pParticles);
	Activate(node);
	return node->m_pParticles;
}

AParticles* AParticleSystem::CreateParticles(const TVector3& position)
{
	return Start(SYSTEM_SMOKE,
	             [&](AParticles* smoke)
	             {
		             smoke->SetPosition(position);
		             smoke->Initialize();
	             });
}

ASmokeParticles* AParticleSystem::CreateSmokeParticles(const TVector3& position)
{
	return static_cast<ASmokeParticles*>(Start(SYSTEM_SMOKE,
	                                           [&](AParticles* particles)
	                                           {
		                                           auto* smoke = static_cast<ASmokeParticles*>(particles);
		                                           smoke->SetNumParticles(100);
		                                           smoke->SetMaterial(MATERIAL_SMOKE);
		                                           smoke->SetRadius(2.5f);
		                                           smoke->SetPosition(position);
		                                           smoke->SetSize(3.0f, 6.0f);
		                                           smoke->Initialize();
	                                           }));
}

AFireParticles* AParticleSystem::CreateFireParticles(const TVector3& position)
{
	return static_cast<AFireParticles*>(Start(SYSTEM_FIRE,
	                                          [&](AParticles* fire)
	                                          {
		                                          fire->SetNumParticles(20);
		                                          fire->SetMaterial(MATERIAL_FIRE);
		                                          fire->SetPosition(position);
		                                          fire->SetSize(0.1f, 7.5f);
		                                          fire->Initialize();
	                                          }));
}

ABloodParticles* AParticleSystem::CreateBloodParticles(const TVector3& position, const TVector3& direction,
                                                       float startSize, float endSize, float radius, float weight,
                                                       float force, float amount)
{
	return static_cast<ABloodParticles*>(Start(SYSTEM_BLOOD,
	                                           [&](AParticles* particles)
	                                           {
		                                           auto* blood = static_cast<ABloodParticles*>(particles);
		                                           blood->SetNumParticles(TMath::RoundToInt(amount * 100.0f));
		                                           blood->SetPosition(position);
		                                           blood->SetSize(startSize, endSize);
		                                           blood->SetForce(force);
		                                           blood->SetDirection(direction);
		                                           blood->SetRadius(radius);
		                                           blood->SetWeight(weight);
		                                           blood->SetMaterial(MATERIAL_BLOOD);
		                                           blood->SetStartColour(BLOOD_COLOUR);
		                                           blood->SetChangingColour(false); // it does all the same
		                                           blood->Initialize();
	                                           }));
}

ASplashParticles* AParticleSystem::CreateSplashParticles(const TVector3& position, const TVector3& direction,
                                                         float startSize, float endSize, float radius, float weight,
                                                         float force, float amount)
{
	return static_cast<ASplashParticles*>(Start(SYSTEM_SPLASH,
	                                            [&](AParticles* particles)
	                                            {
		                                            auto* splash = static_cast<ASplashParticles*>(particles);
		                                            splash->SetMaterial(MATERIAL_SMOKE);
		                                            splash->SetPosition(position);
		                                            splash->SetSize(startSize, endSize);
		                                            splash->SetForce(force);
		                                            splash->SetDirection(direction);
		                                            splash->SetRadius(radius);
		                                            splash->SetWeight(weight);
		                                            splash->Initialize();
		                                            splash->SetNumParticles(TMath::RoundToInt(amount * 100.0f));
	                                            }));
}

ASparkParticles* AParticleSystem::CreateSparkParticles(const TVector3& position, const TVector3& direction,
                                                       float radius, float weight, float force, float amount)
{
	return static_cast<ASparkParticles*>(Start(SYSTEM_SPARK,
	                                           [&](AParticles* particles)
	                                           {
		                                           auto* sparks = static_cast<ASparkParticles*>(particles);
		                                           sparks->SetMaterial(MATERIAL_FIRE);
		                                           sparks->SetPosition(position);
		                                           sparks->SetForce(force);
		                                           sparks->SetDirection(direction);
		                                           sparks->SetRadius(radius);
		                                           sparks->SetWeight(weight);
		                                           sparks->SetShape(0.5f, -1.5f, 0.3f);
		                                           sparks->Initialize();
		                                           sparks->SetNumParticles(TMath::RoundToInt(amount * 100.0f));
	                                           }));
}

AAvoidanceBeconParticles* AParticleSystem::CreateAvoidanceBeconParticles(const TVector3& position)
{
	return static_cast<AAvoidanceBeconParticles*>(Start(SYSTEM_AVOIDANCE_BEACON,
	                                                    [&](AParticles* rings)
	                                                    {
		                                                    rings->SetNumParticles(2);
		                                                    rings->SetMaterial(MATERIAL_WAVE);
		                                                    rings->SetPosition(position);
		                                                    rings->Initialize();
	                                                    }));
}

AAvoidanceBeconParticles* AParticleSystem::CreateWaterSplashParticles(const TVector3& position)
{
	return static_cast<AAvoidanceBeconParticles*>(Start(SYSTEM_AVOIDANCE_BEACON,
	                                                    [&](AParticles* particles)
	                                                    {
		                                                    auto* ring =
		                                                        static_cast<AAvoidanceBeconParticles*>(particles);
		                                                    ring->SetNumParticles(1);
		                                                    ring->SetMaterial(MATERIAL_WAVE);
		                                                    ring->SetPosition(position);
		                                                    ring->SetSplash(true);
		                                                    ring->Initialize();
	                                                    }));
}

AMusterPulseParticles* AParticleSystem::CreateMusterPulseParticles()
{
	return static_cast<AMusterPulseParticles*>(Start(SYSTEM_MUSTER_PULSE, [](AParticles*) {})); // see Pulse
}

AFlyingModelParticles* AParticleSystem::CreateBirds(const TVector3& position, const TVector3& direction, float amount,
                                                    MESH mesh, bool isFlock)
{
	return static_cast<AFlyingModelParticles*>(Start(SYSTEM_FLYING_MODEL,
	                                                 [&](AParticles* particles)
	                                                 {
		                                                 auto* birds = static_cast<AFlyingModelParticles*>(particles);
		                                                 birds->SetMesh(mesh);
		                                                 birds->SetFlock(isFlock);
		                                                 birds->SetDirection(direction);
		                                                 birds->SetNumParticles(ToCount(amount * 15.0f));
		                                                 birds->SetPosition(position);
		                                                 birds->Initialize();
	                                                 }));
}

AFishParticles* AParticleSystem::CreateFish(const TVector3& position, float amount, MESH)
{
	return static_cast<AFishParticles*>(Start(SYSTEM_FISH,
	                                          [&](AParticles* fish)
	                                          {
		                                          fish->SetNumParticles(ToCount(amount * 10.0f));
		                                          fish->SetPosition(position);
		                                          fish->Initialize();
	                                          }));
}

ALandModelParticles* AParticleSystem::CreateRatParticles(ARoadPoint* road, unsigned int count)
{
	return static_cast<ALandModelParticles*>(Start(SYSTEM_LAND_MODEL,
	                                               [&](AParticles* particles)
	                                               {
		                                               auto* rats = static_cast<ALandModelParticles*>(particles);
		                                               rats->SetNumParticles(count);
		                                               rats->SetRoad(road);
		                                               rats->Initialize();
	                                               }));
}

AButterflyParticles* AParticleSystem::CreateButterflyParticles(const TVector3& position)
{
	return static_cast<AButterflyParticles*>(Start(SYSTEM_BUTTERFLY,
	                                               [&](AParticles* butterflies)
	                                               {
		                                               butterflies->SetNumParticles(15);
		                                               butterflies->SetPosition(position);
		                                               butterflies->Initialize();
	                                               }));
}

ASwarmParticles* AParticleSystem::CreateSwarmParticles(const TVector3& position, float amount)
{
	return static_cast<ASwarmParticles*>(Start(SYSTEM_SWARM,
	                                           [&](AParticles* particles)
	                                           {
		                                           auto* swarm = static_cast<ASwarmParticles*>(particles);
		                                           swarm->SetNumParticles(ToCount(amount * 15.0f));
		                                           swarm->SetSize(0.25f, 0.25f);
		                                           swarm->SetHeight(position.y, 4.0f);
		                                           swarm->SetPosition(position);
		                                           swarm->Initialize();
	                                           }));
}

AFireDisasterParticles* AParticleSystem::CreateFireDisaster(const TVector3& position)
{
	return static_cast<AFireDisasterParticles*>(Start(SYSTEM_FIRE_DISASTER,
	                                                  [&](AParticles* particles)
	                                                  {
		                                                  auto* effect =
		                                                      static_cast<AFireDisasterParticles*>(particles);
		                                                  effect->SetNumParticles(effect->GetMaxNumParticles());
		                                                  effect->SetMaterial(static_cast<MATERIAL>(1));
		                                                  effect->SetPosition(position);
		                                                  effect->SetSize(0.1f, 5.5f);
		                                                  effect->Initialize();
	                                                  }));
}

ATornadoParticles* AParticleSystem::CreateTornadoParticles(AUnit* tornado)
{
	return static_cast<ATornadoParticles*>(Start(SYSTEM_TORNADO,
	                                             [&](AParticles* particles)
	                                             {
		                                             auto* effect = static_cast<ATornadoParticles*>(particles);
		                                             effect->SetNumParticles(50);
		                                             effect->SetMaterial(MATERIAL_TORNADO);
		                                             effect->SetOwner(tornado);
		                                             effect->Initialize();
	                                             }));
}

ADebrisParticles* AParticleSystem::CreateDebris(const TVector3& position, const TVector3& velocity,
                                                const TVector3& direction, DEBRIS type, const TVector3& blastCentre,
                                                float blastRadius)
{
	return static_cast<ADebrisParticles*>(Start(SYSTEM_DEBRIS,
	                                            [&](AParticles* particles)
	                                            {
		                                            auto* debris = static_cast<ADebrisParticles*>(particles);
		                                            debris->SetPosition(position);
		                                            debris->SetVelocity(velocity);
		                                            debris->SetDirection(direction);
		                                            debris->SetType(type);
		                                            debris->SetBlast(blastCentre, blastRadius);
		                                            debris->Initialize();
	                                            }));
}

AMistParticles* AParticleSystem::CreateMistParticles(const TVector3& position, float red, float green, float blue)
{
	return static_cast<AMistParticles*>(Start(SYSTEM_MIST,
	                                          [&](AParticles* particles)
	                                          {
		                                          auto* effect = static_cast<AMistParticles*>(particles);
		                                          effect->SetNumParticles(20);
		                                          effect->SetPosition(position);
		                                          effect->SetMaterial(static_cast<MATERIAL>(0));
		                                          effect->SetSize(1.3f, 13.496f);
		                                          effect->SetMistColour(red, green, blue);
		                                          effect->Initialize();
	                                          }));
}

AElectricFenceParticles* AParticleSystem::CreateElectricFenceParticles(const TVector3& position, ELECTRICFENCE size,
                                                                       bool isAlongZ)
{
	return static_cast<AElectricFenceParticles*>(Start(SYSTEM_ELECTRIC_FENCE,
	                                                   [&](AParticles* particles)
	                                                   {
		                                                   auto* effect =
		                                                       static_cast<AElectricFenceParticles*>(particles);
		                                                   effect->SetMaterial(static_cast<MATERIAL>(6));
		                                                   effect->SetPosition(position);
		                                                   effect->SetFence(size, isAlongZ);
		                                                   effect->Initialize();
	                                                   }));
}

ACloudParticles* AParticleSystem::CreateClouds(const TVector3& position, float radius, float height)
{
	return static_cast<ACloudParticles*>(Start(SYSTEM_CLOUD,
	                                           [&](AParticles* particles)
	                                           {
		                                           auto* effect = static_cast<ACloudParticles*>(particles);
		                                           effect->SetPosition(position);
		                                           effect->SetRadius(radius);
		                                           effect->SetHeight(-height);
		                                           effect->Initialize();
	                                           }));
}

// The number isn't used.
APuffCloudParticles* AParticleSystem::CreatePuffCloudParticles(const TVector3& position, float, bool followsCamera)
{
	return static_cast<APuffCloudParticles*>(Start(SYSTEM_PUFF_CLOUD,
	                                               [&](AParticles* particles)
	                                               {
		                                               auto* effect = static_cast<APuffCloudParticles*>(particles);
		                                               effect->SetPosition(position);
		                                               effect->SetNumParticles(150);
		                                               effect->SetFollowsCamera(followsCamera);
		                                               effect->Initialize();
	                                               }));
}

ALensFlareParticles* AParticleSystem::CreateLensFlareParticles()
{
	return static_cast<ALensFlareParticles*>(Start(SYSTEM_LENS_FLARE, StartFlares));
}

ALensFlareGroupParticles* AParticleSystem::CreateLensFlareGroupParticles()
{
	return static_cast<ALensFlareGroupParticles*>(Start(SYSTEM_LENS_FLARE_GROUP, StartFlares));
}

ALensFlareLocatorParticles* AParticleSystem::CreateLensFlareLocatorParticles()
{
	return static_cast<ALensFlareLocatorParticles*>(Start(SYSTEM_LENS_FLARE_LOCATOR, StartFlares));
}

ARopeParticles* AParticleSystem::CreateRopeParticles()
{
	AParticlesNode* node = TakeWaiting(SYSTEM_ROPE);
	if (node == nullptr)
		return nullptr;
	auto* rope = static_cast<ARopeParticles*>(node->m_pParticles);
	rope->SetNumParticles(1);
	rope->SetMaterial(MATERIAL_ROPE);
	Activate(node); // without Initialize
	return rope;
}

AShellParticles* AParticleSystem::CreateShell(const TVector3& position, const TVector3& direction, MESH)
{
	AParticlesNode* node = TakeWaiting(SYSTEM_SHELL);
	if (node == nullptr)
		return nullptr;
	auto* shell = static_cast<AShellParticles*>(node->m_pParticles);
	shell->SetNumParticles(1);
	shell->SetPosition(position);
	shell->SetForceDir(direction);
	shell->Initialize();
	Activate(node);
	return shell;
}

void AParticleSystem::StopParticles(AParticles* particles)
{
	if (particles == nullptr)
		return;
	ParticlesList& list = particles->IsBeforeScene() ? m_oBeforeScene : m_oActive;
	for (AParticlesNode* node = list.Begin(); node != list.End(); node = node->Next())
	{
		if (node->m_pParticles == particles)
		{
			Finish(list, node);
			return;
		}
	}
}

void AParticleSystem::StopOwnedParticles(AUnit* owner)
{
	if (owner == nullptr)
		return;
	for (ParticlesList* list : {&m_oBeforeScene, &m_oActive})
	{
		for (AParticlesNode* node = list->Begin(); node != list->End();)
		{
			AParticlesNode* next = node->Next();
			if (node->m_pParticles->GetOwner() == owner)
				Finish(*list, node);
			node = next;
		}
	}
}

void AParticleSystem::StopAllParticles()
{
	for (ParticlesList* list : {&m_oBeforeScene, &m_oActive})
	{
		while (!list->IsEmpty())
			Finish(*list, list->Begin());
	}
}

float AParticleSystem::GetVisibleWildlifeScore()
{
	int count = 0;
	float sum = 0.0f;
	for (AParticlesNode* node = m_oActive.Begin(); node != m_oActive.End(); node = node->Next())
	{
		AParticles& particles = *node->m_pParticles;
		if (particles.GetMeshType() != MESH_BIRD && particles.GetMaterial() != MATERIAL_BUTTERFLY)
			continue;
		if (particles.GetNumVisibleParticles() == 0)
			continue;
		++count;
		sum = static_cast<float>(static_cast<double>(particles.GetNumVisibleParticles()) /
		                             static_cast<double>(static_cast<float>(particles.GetMaxNumParticles())) +
		                         static_cast<double>(sum));
	}
	return count > 0 ? sum / static_cast<float>(count) : 0.0f;
}

unsigned int AParticleSystem::GetNumClipPlanes()
{
	return m_uiNumPlanes;
}

TPlane* AParticleSystem::GetCurClipPlanes()
{
	return m_aPlanes;
}

const TVector3& AParticleSystem::GetUpVertOffset()
{
	return m_vUp;
}

const TVector3& AParticleSystem::GetRightVertOffset()
{
	return m_vRight;
}

const TVector3& AParticleSystem::GetBRVertOffset()
{
	return m_vBottomRight;
}

const TVector3& AParticleSystem::GetBLVertOffset()
{
	return m_vBottomLeft;
}

const TVector3& AParticleSystem::GetTRVertOffset()
{
	return m_vTopRight;
}

const TVector3& AParticleSystem::GetTLVertOffset()
{
	return m_vTopLeft;
}

AParticleSystem::ALockedMesh* AParticleSystem::GetMesh(unsigned int vertices, unsigned int indices, MATERIAL material)
{
	ALockedMesh& mesh = m_aLockedMeshes[material];
	if (mesh.IsLocked())
	{
		// Quirk `particle-mesh-room`: the original compares with the number of indices; callers give the number of
		// vertices for both.
		if (mesh.GetNumFreeVertices() >= static_cast<int>(indices))
			return &mesh;
		mesh.Flush();
	}
	if (m_oFreeMeshes.Count() <= 0)
		return nullptr;
	AMeshNode* node = m_oFreeMeshes.Begin();
	while (node != m_oFreeMeshes.End() && node->m_pMesh->GetMaxVertices() < vertices)
		node = node->Next();
	if (node == m_oFreeMeshes.End())
		node = m_oFreeMeshes.Last(); // too small, but better than none
	m_oFreeMeshes.Remove(node);
	m_oUsedMeshes.InsertTail(node);
	mesh.Lock(*node->m_pMesh, m_apMaterials[material]);
	return &mesh;
}

AAnimatableObject* AParticleSystem::GetAnimatableMesh(MESH mesh)
{
	AAnimatableObjectNode* node = GetExclusiveAnimatableMesh(mesh);
	if (node == nullptr)
		return nullptr;
	m_oUsedModels.InsertTail(node);
	return node->m_pObject.get();
}

AParticleSystem::AAnimatableObjectNode* AParticleSystem::GetExclusiveAnimatableMesh(MESH mesh)
{
	TNodeList<AAnimatableObjectNode>& models = m_aFreeModels[mesh];
	if (models.Count() <= 0)
		return nullptr;
	AAnimatableObjectNode* node = models.Begin();
	models.Remove(node);
	Show(*node->m_pObject, true, true);
	return node;
}

void AParticleSystem::FreeExclusiveAnimatableMesh(AAnimatableObjectNode* node)
{
	Show(*node->m_pObject, false, true);
	node->m_pObject->StopAllUserAnimationsInstant(false);
	m_aFreeModels[node->m_eMesh].InsertHead(node);
}

void AParticleSystem::FreeExclusiveAnimatableMeshList(TNodeList<AAnimatableObjectNode>& nodes)
{
	while (nodes.Count() > 0)
	{
		AAnimatableObjectNode* node = nodes.Begin();
		nodes.Remove(node);
		FreeExclusiveAnimatableMesh(node);
	}
}

void AParticleSystem::ReturnModel(AAnimatableObjectNode* node)
{
	m_oUsedModels.Remove(node);
	m_aFreeModels[node->m_eMesh].InsertHead(node);
}

std::unique_ptr<AParticles> AParticleSystem::MakeParticles(SYSTEM type)
{
	switch (type)
	{
	case SYSTEM_SMOKE:
		return std::make_unique<ASmokeParticles>();
	case SYSTEM_SPARK:
		return std::make_unique<ASparkParticles>();
	case SYSTEM_FIRE:
		return std::make_unique<AFireParticles>();
	case SYSTEM_SPLASH:
		return std::make_unique<ASplashParticles>();
	case SYSTEM_AVOIDANCE_BEACON:
		return std::make_unique<AAvoidanceBeconParticles>();
	case SYSTEM_MUSTER_PULSE:
		return std::make_unique<AMusterPulseParticles>();
	case SYSTEM_LENS_FLARE:
		return std::make_unique<ALensFlareParticles>();
	case SYSTEM_LENS_FLARE_GROUP:
		return std::make_unique<ALensFlareGroupParticles>();
	case SYSTEM_LENS_FLARE_LOCATOR:
		return std::make_unique<ALensFlareLocatorParticles>();
	case SYSTEM_BLOOD:
		return std::make_unique<ABloodParticles>();
	case SYSTEM_FLYING_MODEL:
		return std::make_unique<AFlyingModelParticles>();
	case SYSTEM_FISH:
		return std::make_unique<AFishParticles>();
	case SYSTEM_SWARM:
		return std::make_unique<ASwarmParticles>();
	case SYSTEM_LAND_MODEL:
		return std::make_unique<ALandModelParticles>();
	case SYSTEM_BUTTERFLY:
		return std::make_unique<AButterflyParticles>();
	case SYSTEM_CLOUD:
		return std::make_unique<ACloudParticles>();
	case SYSTEM_ELECTRIC_FENCE:
		return std::make_unique<AElectricFenceParticles>();
	case SYSTEM_FIRE_DISASTER:
		return std::make_unique<AFireDisasterParticles>();
	case SYSTEM_MIST:
		return std::make_unique<AMistParticles>();
	case SYSTEM_PUFF_CLOUD:
		return std::make_unique<APuffCloudParticles>();
	case SYSTEM_TORNADO:
		return std::make_unique<ATornadoParticles>();
	case SYSTEM_DEBRIS:
		return std::make_unique<ADebrisParticles>();
	case SYSTEM_SHELL:
		return std::make_unique<AShellParticles>();
	case SYSTEM_ROPE:
		return std::make_unique<ARopeParticles>();
	default:
		return nullptr;
	}
}

AParticleSystem::AParticlesNode* AParticleSystem::TakeWaiting(SYSTEM type)
{
	ParticlesList& waiting = m_aWaiting[type];
	if (waiting.Count() <= 0)
		return nullptr;
	AParticlesNode* node = waiting.Begin();
	waiting.Remove(node);
	return node;
}

void AParticleSystem::Activate(AParticlesNode* node)
{
	(node->m_pParticles->IsBeforeScene() ? m_oBeforeScene : m_oActive).InsertTail(node);
}

void AParticleSystem::Finish(ParticlesList& list, AParticlesNode* node)
{
	list.Remove(node);
	node->m_pParticles->Deinitialize();
	m_aWaiting[node->m_eType].InsertHead(node);
}

void AParticleSystem::InitParticleTweak()
{
}

void AParticleSystem::CreateMeshes()
{
	TSysShader* shader = GetSystemShader();
	while (m_oFreeMeshes.Count() > m_iMaxNumMeshes)
	{
		AMeshNode* node = m_oFreeMeshes.Begin();
		m_oFreeMeshes.Remove(node);
		delete node;
	}
	while (m_oFreeMeshes.Count() < m_iMaxNumMeshes)
	{
		auto node = std::make_unique<AMeshNode>();
		node->m_pMesh = shader->CreateMesh(nullptr);
		if (node->m_pMesh == nullptr || !node->m_pMesh->Create(MESH_FLAGS, MESH_VERTICES, MESH_INDICES))
			break; // the node destroys the mesh
		node->m_pMesh->SetMaterial(m_apMaterials[0]);
		m_oFreeMeshes.InsertHead(node.release());
	}
	if (!m_aNodes.empty())
		return;
	if (jpog::GetAnimationSystem() != nullptr)
	{
		ALensFlareGroupParticles::LoadLights();
		ADebrisParticles::LoadPieces();
	}
	for (int type = 0; type < kSystemTypes; ++type)
	{
		for (int i = 0; i < m_aiNumSystems[type]; ++i)
		{
			auto particles = MakeParticles(static_cast<SYSTEM>(type));
			if (particles == nullptr)
				break;
			particles->SetMaterial(static_cast<MATERIAL>(kMaterials[type]));
			auto node = std::make_unique<AParticlesNode>();
			node->m_pParticles = particles.get();
			node->m_eType = static_cast<SYSTEM>(type);
			m_aWaiting[type].InsertHead(node.get());
			m_aParticles.push_back(std::move(particles));
			m_aNodes.push_back(std::move(node));
		}
	}
}

void AParticleSystem::DestroyMeshes()
{
	for (ParticlesList* list : {&m_oActive, &m_oBeforeScene})
	{
		while (!list->IsEmpty())
			Finish(*list, list->Begin());
	}
	for (ParticlesList& waiting : m_aWaiting)
	{
		while (!waiting.IsEmpty())
			waiting.Remove(waiting.Begin());
	}
	m_aNodes.clear();
	m_aParticles.clear();
}

void AParticleSystem::LoadTexture(TSysMaterial*& material, TTextureResource*& texture, const char* name)
{
	material = GetSystemShader()->CreateMaterial(nullptr);
	material->Create(0);
	auto* factory = static_cast<TTextureFactory*>(
	    jpog::GetRenderInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY));
	TRenderInterface* renderer = TRenderInterface::GetInterface();

	AOptionLogic logic;
	int depth = 0; // the original doesn't set it
	AOptionLogic::LMH quality = AOptionLogic::LMH_LOW;
	AOptions::GetOptions()->GetOption("ScreenDepth", depth);
	logic.GetOption(AOptionLogic::OPTION_TEXTUREQUALITY, quality);
	TCString fileName;
	if (depth != 16 && renderer->Supports32BitTextures() && quality == AOptionLogic::LMH_HIGH)
	{
		fileName.Format("%s.ppm", name);
		APPMHandler picture;
		picture.Load(fileName.GetString(0));
		std::vector<unsigned char> pixels = picture.GetPixels(); // blue, green, red and alpha
		// P7 files have them in that order.
		for (std::size_t i = 0; !picture.HasAlpha() && i < pixels.size(); i += 4)
			std::swap(pixels[i], pixels[i + 2]);
		texture = factory->CreateTextureFromMemory(pixels.data(), static_cast<unsigned int>(pixels.size()), 32,
		                                           picture.GetWidth(), picture.GetHeight());
	}
	else
	{
		fileName.Format("%s.dds", name);
		TFile* file = TFile::Create(fileName, OPEN_READ);
		if (file == nullptr)
		{
			texture = renderer->GetInvalidTexture();
		}
		else
		{
			std::vector<unsigned char> data(static_cast<std::size_t>(file->GetSize()));
			file->Read(data.data(), static_cast<int>(data.size()));
			texture = factory->CreateTextureFromMemory(data.data(), static_cast<unsigned int>(data.size()), 0, 0, 0);
			TFile::Destroy(file);
		}
	}
	material->SetNumTextures(1);
	material->m_apTextures[0] = texture;
}

void AParticleSystem::GetParticleOffsets()
{
	const auto sum = [](double a, double b) { return static_cast<float>(a + b); };
	const auto product = [](float a, float b) { return static_cast<double>(a) * static_cast<double>(b); };
	ACamera& camera = *jpog::GetCameraManager()->GetActiveCamera();
	const float pitch = sum(camera.GetPitch(), product(TMath::PI, 0.5f));
	const float rotation = camera.GetRotation();
	float sine = 0.0f;
	float cosine = 0.0f;
	TMath::SinCos(pitch, sine, cosine);
	const float height = 0.5f * sine;
	const float depth = cosine * 0.5f;
	TMath::SinCos(rotation, sine, cosine);
	const float sideX = 0.5f * cosine;
	const float sideZ = 0.5f * sine;

	// To the left or right, and up or down.
	m_vTopLeft = TVector3(sum(product(depth, sine), -sideX), -height, sum(product(depth, cosine), sideZ));
	m_vBottomLeft = TVector3(sum(product(-depth, sine), -sideX), height, sum(product(-depth, cosine), sideZ));
	m_vTopRight = TVector3(sum(product(depth, sine), sideX), -height, sum(product(depth, cosine), -sideZ));
	m_vBottomRight = TVector3(sum(product(-depth, sine), sideX), height, sum(product(-depth, cosine), -sideZ));
	m_vRight = TVector3(sideX, 0.0f, -sideZ);
	// Quirk `particle-up`: the original also adds the offset to the right here, as if by mistake.
	m_vUp = TVector3(sum(product(depth, sine), sideX), -height, sum(product(depth, cosine), -sideZ));
}

TClass& AParticleSystem::GetClass() const
{
	return m_sClass;
}

TObject* TSTDCALL AParticleSystem::CreateObject()
{
	return new AParticleSystem();
}

TObject* TSTDCALL AParticleSystem::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AParticleSystem();
}

void TSTDCALL AParticleSystem::InitialiseStatic()
{
}

void TSTDCALL AParticleSystem::DeinitialiseStatic()
{
}
