#pragma once

#include "common/abi.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TSysMesh.h"

#include <memory>
#include <vector>

namespace Toshi
{
class TSysMaterial;
class TTextureResource;
} // namespace Toshi

class AAnimatableObject;
class AAnimParticleLibrary;
class AAvoidanceBeconParticles;
class ABloodParticles;
class AButterflyParticles;
class ACloudParticles;
class ADebrisParticles;
class AElectricFenceParticles;
class AFireDisasterParticles;
class AFireParticles;
class AFishParticles;
class AFlyingModelParticles;
class ALandModelParticles;
class ALensFlareGroupParticles;
class ALensFlareLocatorParticles;
class ALensFlareParticles;
class AMistParticles;
class AMusterPulseParticles;
class AParticles;
class APuffCloudParticles;
class ARainParticles;
class ARoadPoint;
class ARopeParticles;
class AShellParticles;
class ASmokeParticles;
class ASparkParticles;
class ASplashParticles;
class ASwarmParticles;
class ATornadoParticles;
class AUnit;

namespace jpog::test
{
struct ParticleSystemAccess;
} // namespace jpog::test

// All effects in the park, a task under ARootTask (SimJP.exe; TClass version assumed). It makes a fixed number of each
// type of effect at the start. The Create functions take one of those that wait, or give null if there is none; it
// goes back when it has ended or is stopped.
class AParticleSystem : public Toshi::TTask
{
	friend class ADebrisParticles;
	friend class AFlyingModelParticles;
	friend class AParticles;
	friend class ARopeParticles;
	friend class AShellParticles;
	friend class ATornadoParticles;
	friend struct jpog::test::ParticleSystemAccess;

public:
	class AAnimatableObjectNode;
	class ALockedMesh;

	AParticleSystem();
	~AParticleSystem() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// Any value can be passed (above medium is high), hence the fixed type.
	enum PARTICLEDETAIL : int
	{
		PARTICLEDETAIL_NONE = -1, // before the first SetDetail
		PARTICLEDETAIL_LOW,
		PARTICLEDETAIL_MEDIUM,
		PARTICLEDETAIL_HIGH,
	};

	// The names in these enums are ours.
	enum MATERIAL : int
	{
		MATERIAL_SMOKE,
		MATERIAL_FIRE,
		MATERIAL_BLOOD,
		MATERIAL_TORNADO,
		MATERIAL_TORNADO_ADDITIVE,
		MATERIAL_WAVE,
		MATERIAL_LENS_FLARE,
		MATERIAL_SPLASH,
		MATERIAL_ROPE,
		MATERIAL_BUTTERFLY,
		MATERIAL_PUFF_CLOUD,
		NUM_MATERIALS,
		MATERIAL_NONE = 13 // models; also a name that FindMaterial doesn't know
	};
	enum MESH : int
	{
		MESH_BIRD,
		MESH_FISH,
		MESH_OBJECT_01, // to MESH_OBJECT_12, then 14 and 15
		MESH_OBJECT_14 = 14,
		MESH_OBJECT_15,
		MESH_GUNSHELL,
		NUM_MESHES,
		MESH_NONE
	};
	enum DEBRIS : int;
	enum ELECTRICFENCE : int;

	static constexpr int kMeshTypes = 20;
	static constexpr int kSystemTypes = 24;

	struct Vertex // our name
	{
		Toshi::TVector3 vPosition;
		unsigned int uiColour;
		float fU;
		float fV;
	};

	static AParticleSystem* GetInstance() { return sm_pParticleSystem; } // our name

	bool Create() override;
	virtual bool OnLostDevice();
	virtual bool OnResetDevice();

	// Sets the vertex and mesh budgets and the fade modifier for `detail` (anything above medium is high), and makes
	// the effects and models again.
	static void TSTDCALL SetDetail(PARTICLEDETAIL detail);
	static PARTICLEDETAIL GetDetail() { return m_eDetail; }
	static float GetFarDistModifier() { return m_fFarDistModifier; }
	static int GetMaxVerts() { return m_iMaxVerts; }
	static int GetMaxNumMeshes() { return m_iMaxNumMeshes; }
	static int GetNumMeshes(int type) { return m_aiNumMeshes[type]; }
	static int GetNumSystems(int type) { return m_aiNumSystems[type]; }

	bool CreateModels(); // as many of each as the detail allows
	bool DestroyModels();
	void InitModelParents(); // the lights of the park

	void PreSceneRender(Toshi::TPlane* planes, unsigned int count); // what is behind the park
	void Render(Toshi::TPlane* planes, unsigned int count);

	static MATERIAL TSTDCALL FindMaterial(const Toshi::TCString& name); // such as "Data/Particle/Fire"
	int GetMaterialWidth(MATERIAL material);
	int GetMaterialHeight(MATERIAL material);
	const Toshi::TCString& GetMeshName(MESH mesh);

	void LoadParticleSettingsLibrary();
	AAnimParticleLibrary* GetAnimParticleLibrary();

	AParticles* CreateParticles(const Toshi::TVector3& position); // smoke with no particles yet
	ASmokeParticles* CreateSmokeParticles(const Toshi::TVector3& position);
	AFireParticles* CreateFireParticles(const Toshi::TVector3& position);
	AFireDisasterParticles* CreateFireDisaster(const Toshi::TVector3& position);
	ATornadoParticles* CreateTornadoParticles(AUnit* tornado);
	ABloodParticles* CreateBloodParticles(const Toshi::TVector3& position, const Toshi::TVector3& direction,
	                                      float startSize, float endSize, float radius, float weight, float force,
	                                      float amount);
	ASplashParticles* CreateSplashParticles(const Toshi::TVector3& position, const Toshi::TVector3& direction,
	                                        float startSize, float endSize, float radius, float weight, float force,
	                                        float amount); // 1 is 100 particles
	ASparkParticles* CreateSparkParticles(const Toshi::TVector3& position, const Toshi::TVector3& direction,
	                                      float radius, float weight, float force, float amount);
	// These two never create any.
	ASparkParticles* CreateConstantSparkParticles(const Toshi::TVector3&, const Toshi::TVector3&, float, float, float,
	                                              float, float, float);
	ARainParticles* CreateRainParticles();
	AElectricFenceParticles* CreateElectricFenceParticles(const Toshi::TVector3& position, ELECTRICFENCE size,
	                                                      bool isAlongZ);
	// The pieces of a wall. Those near the centre of the blast are the fastest.
	ADebrisParticles* CreateDebris(const Toshi::TVector3& position, const Toshi::TVector3& velocity,
	                               const Toshi::TVector3& direction, DEBRIS type, const Toshi::TVector3& blastCentre,
	                               float blastRadius);
	AFlyingModelParticles* CreateBirds(const Toshi::TVector3& position, const Toshi::TVector3&, float amount, MESH mesh,
	                                   bool);
	AFishParticles* CreateFish(const Toshi::TVector3& position, float amount, MESH mesh);
	ALandModelParticles* CreateRatParticles(ARoadPoint* road, unsigned int count);
	AButterflyParticles* CreateButterflyParticles(const Toshi::TVector3& position);
	ASwarmParticles* CreateSwarmParticles(const Toshi::TVector3& position, float amount);
	AMistParticles* CreateMistParticles(const Toshi::TVector3& position, float red, float green, float blue);
	ACloudParticles* CreateClouds(const Toshi::TVector3& position, float radius, float height);
	APuffCloudParticles* CreatePuffCloudParticles(const Toshi::TVector3& position, float, bool followsCamera);
	AAvoidanceBeconParticles* CreateAvoidanceBeconParticles(const Toshi::TVector3& position);
	AAvoidanceBeconParticles* CreateWaterSplashParticles(const Toshi::TVector3& position);
	AMusterPulseParticles* CreateMusterPulseParticles();
	ALensFlareParticles* CreateLensFlareParticles();
	ALensFlareGroupParticles* CreateLensFlareGroupParticles();
	ALensFlareLocatorParticles* CreateLensFlareLocatorParticles();
	ARopeParticles* CreateRopeParticles();
	AShellParticles* CreateShell(const Toshi::TVector3& position, const Toshi::TVector3& direction, MESH mesh);

	void StopParticles(AParticles* particles);
	void StopOwnedParticles(AUnit* owner);
	void StopAllParticles();

	// How many of the birds and butterflies near the camera were drawn last, from 0 to 1.
	float GetVisibleWildlifeScore();

	unsigned int GetNumClipPlanes(); // of the camera's view
	Toshi::TPlane* GetCurClipPlanes();
	// From the middle of a picture of size 1 that faces the camera to its corners and edges.
	const Toshi::TVector3& GetUpVertOffset();
	const Toshi::TVector3& GetRightVertOffset();
	const Toshi::TVector3& GetBRVertOffset();
	const Toshi::TVector3& GetBLVertOffset();
	const Toshi::TVector3& GetTRVertOffset();
	const Toshi::TVector3& GetTLVertOffset();

protected:
	bool OnUpdate(float deltaTime) override;

	// Room for `vertices` more vertices; null if there are no meshes left.
	ALockedMesh* GetMesh(unsigned int vertices, unsigned int indices, MATERIAL material);
	// A model for this frame only; null if there are none left.
	AAnimatableObject* GetAnimatableMesh(MESH mesh);
	// One to keep until it is freed.
	AAnimatableObjectNode* GetExclusiveAnimatableMesh(MESH mesh);
	void FreeExclusiveAnimatableMesh(AAnimatableObjectNode* node);
	void FreeExclusiveAnimatableMeshList(Toshi::TNodeList<AAnimatableObjectNode>& nodes);

private:
	struct AMeshNode;
	struct AParticlesNode;
	using ParticlesList = Toshi::TNodeList<AParticlesNode>;

	// The types of effects, in the order of the original's pools; our names.
	enum SYSTEM : int
	{
		SYSTEM_SMOKE,
		SYSTEM_SPARK,
		SYSTEM_FIRE,
		SYSTEM_FIRE_DISASTER,
		SYSTEM_SPLASH,
		SYSTEM_TORNADO,
		SYSTEM_BLOOD,
		SYSTEM_DEBRIS,
		SYSTEM_FLYING_MODEL,
		SYSTEM_FISH,
		SYSTEM_SHELL,
		SYSTEM_MIST,
		SYSTEM_CLOUD,
		SYSTEM_AVOIDANCE_BEACON,
		SYSTEM_MUSTER_PULSE,
		SYSTEM_ROPE,
		SYSTEM_ELECTRIC_FENCE,
		SYSTEM_LENS_FLARE,
		SYSTEM_LENS_FLARE_GROUP,
		SYSTEM_LENS_FLARE_LOCATOR,
		SYSTEM_SWARM,
		SYSTEM_LAND_MODEL,
		SYSTEM_BUTTERFLY,
		SYSTEM_PUFF_CLOUD
	};

	void OnDestroy() override;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void InitParticleTweak();
	void CreateMeshes();
	void DestroyMeshes();
	void LoadTexture(Toshi::TSysMaterial*& material, Toshi::TTextureResource*& texture, const char* name);
	void GetParticleOffsets();

	static std::unique_ptr<AParticles> MakeParticles(SYSTEM type); // null for those that aren't written yet
	AParticlesNode* TakeWaiting(SYSTEM type);
	template <class Function> AParticles* Start(SYSTEM type, const Function& setUp); // null if there are too many
	void Activate(AParticlesNode* node);
	void Finish(ParticlesList& list, AParticlesNode* node); // it waits again
	void ReturnModel(AAnimatableObjectNode* node);          // from the used ones
	void SetNumVisible();                                   // of each effect that will be drawn
	void Draw(ParticlesList& list, MATERIAL material);
	void FlushMeshes();

	static AParticleSystem* sm_pParticleSystem;
	static PARTICLEDETAIL m_eDetail;
	static float m_fFarDistModifier;
	static int m_iMaxVerts;
	static int m_iMaxNumMeshes;
	static int m_aiNumMeshes[kMeshTypes];
	static int m_aiNumSystems[kSystemTypes];
	static const char* sm_aszTexName[NUM_MATERIALS];
	static const Toshi::TCString m_aszMeshNames[kMeshTypes];

	Toshi::TTextureResource* m_apTextures[NUM_MATERIALS] = {};
	Toshi::TSysMaterial* m_apMaterials[NUM_MATERIALS] = {};
	Toshi::TNodeList<AMeshNode> m_oUsedMeshes;
	Toshi::TNodeList<AMeshNode> m_oFreeMeshes;
	Toshi::TNodeList<AAnimatableObjectNode> m_aFreeModels[NUM_MESHES];
	Toshi::TNodeList<AAnimatableObjectNode> m_oUsedModels;
	// The effects, which the lists point at. The original has an array for each type.
	std::vector<std::unique_ptr<AParticles>> m_aParticles;
	std::vector<std::unique_ptr<AParticlesNode>> m_aNodes;
	ParticlesList m_aWaiting[kSystemTypes];
	ParticlesList m_oActive;
	ParticlesList m_oBeforeScene; // the active ones that are drawn before the park
	Toshi::TPlane m_aPlanes[6];
	unsigned int m_uiNumPlanes = 0; // the original leaves it undefined
	Toshi::TVector3 m_vBottomLeft;
	Toshi::TVector3 m_vBottomRight;
	Toshi::TVector3 m_vTopLeft;
	Toshi::TVector3 m_vTopRight;
	Toshi::TVector3 m_vRight;
	Toshi::TVector3 m_vUp;
	std::unique_ptr<ALockedMesh[]> m_aLockedMeshes; // for each material
	std::unique_ptr<AAnimParticleLibrary> m_pLibrary;
};

// A model that effects can use.
class AParticleSystem::AAnimatableObjectNode : public Toshi::TNodeList<AAnimatableObjectNode>::TNode
{
public:
	explicit AAnimatableObjectNode(MESH mesh);
	~AAnimatableObjectNode();

	std::unique_ptr<AAnimatableObject> m_pObject;
	MESH m_eMesh;
};

// The mesh of a material that is being filled; the names of the members are ours.
class AParticleSystem::ALockedMesh
{
public:
	void Lock(Toshi::TSysMesh& mesh, Toshi::TSysMaterial* material);
	void Add(int vertices, int indices); // that were written; draws the mesh when it is full
	void Flush();                        // draws it

	bool IsLocked() const { return m_pMesh != nullptr; }
	int GetNumVertices() const { return m_iNumVertices; }
	int GetNumFreeVertices() const;
	Vertex* GetVertices() const { return m_pVertices; } // where the next ones go
	unsigned short* GetIndices() const { return m_pIndices; }

private:
	Toshi::TSysMesh* m_pMesh = nullptr;
	int m_iNumVertices = 0;
	int m_iNumIndices = 0;
	Toshi::TSysMesh::LockBuffer m_oBuffer = {};
	unsigned short* m_pIndices = nullptr;
	Vertex* m_pVertices = nullptr;
};
