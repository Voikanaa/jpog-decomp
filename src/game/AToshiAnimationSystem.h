#pragma once

#include "common/layout.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationSystem.h"
#include "game/AMaterialLibraryFiles.h"
#include "game/AModel.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"

namespace Toshi
{
class TAnimation;
class TBoneObject;
class TKeyframeLibrary;
class TMatrix44;
} // namespace Toshi

namespace jpog
{

// The animations of all objects with the same model.
struct AnimationMapping : Toshi::TNodeList<AnimationMapping>::TNode
{
	Toshi::TCString modelName;
	AAnimatableObjectType type;
};

// A model that moves with a bone of another one.
struct ModelAttachment : Toshi::TNodeList<ModelAttachment>::TNode
{
	AModelInstanceData* parent = nullptr;
	AModelInstanceData* child = nullptr;
	ALocator* parentLocator = nullptr;
	ALocator* childLocator = nullptr; // which is put onto the parent's; null for the child's origin
	int lastFrame = 0;                // in which the child was moved
};

} // namespace jpog

// Moves and draws the models of the units with the engine's scene graph (SimJP.exe).
class AToshiAnimationSystem : public AAnimationSystem
{
public:
	enum KEYFRAMELIBS : int // our names, after the files
	{
		KEYFRAMELIB_NONE,
		KEYFRAMELIB_STRUCT,
		KEYFRAMELIB_FLORA,
		KEYFRAMELIB_MISC,
		KEYFRAMELIB_PEOPLE,
		KEYFRAMELIB_VEHICLE,
		KEYFRAMELIB_DMA, // the dinosaurs by dig site, such as Morrison A
		KEYFRAMELIB_DMBT,
		KEYFRAMELIB_DHA,
		KEYFRAMELIB_DHBJA,
		KEYFRAMELIB_DJB,
		KEYFRAMELIB_DC,
		KEYFRAMELIB_DF,
		KEYFRAMELIB_COUNT
	};

	AToshiAnimationSystem();
	AToshiAnimationSystem(const AToshiAnimationSystem&) = delete;
	AToshiAnimationSystem& operator=(const AToshiAnimationSystem&) = delete;
	~AToshiAnimationSystem() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override; // moves the models to where their objects are
	void OnDestroy() override;
	void OnActivate() override;
	void OnDeactivate() override;

	bool PreCacheModel(const Toshi::TCString& name) override;
	void DestroyAllModels() override;
	// Null if the model can't be loaded.
	AModelInstanceData* InstantiateNewModel(AAnimatableObjectCreateData& data, Toshi::TResource* parent) override;
	AAnimatableObjectType* GetAnimationMapping(const Toshi::TCString& name) override; // null if there is none
	bool DeInitialiseModel(AModelInstanceData* model) override;
	void Render() override; // gives models that became visible an instance

	bool AddAnimationControlled(AAnimationRef& animation, AModelInstanceData* model) override;
	bool RemoveAnimation(AAnimationRef& animation, AModelInstanceData* model) override;
	bool StopAnimation(AAnimationRef& animation, AModelInstanceData* model) override;
	bool ModifyAnimationParams(AAnimationRef& animation, AModelInstanceData* model) override;
	bool SetAnimationParam(AAnimationRef& animation, ANIMATION_PARAM param, AModelInstanceData* model) override;
	bool IsAnimationPlaying(AAnimationRef& animation, AModelInstanceData* model) override; // not when it blends out
	bool LockLastPose(bool isLocked, AAnimationRef* animation, AModelInstanceData* model) override;
	bool GetLastLockedPose(AModelInstanceData* model, Toshi::TCString& name) override;
	bool SetAnimTime(AModelInstanceData* model, AAnimationRef& animation, float time) override;
	float GetAnimTime(AModelInstanceData* model, AAnimationRef& animation) override;
	float GetAnimMaxTime(AModelInstanceData* model, AAnimationRef& animation) override;
	float GetAnimMaxTime(AModelInstanceData* model, unsigned int animation) override;

	void SetScaleDirect(AModelInstanceData* model, const Toshi::TVector3& scale) override;
	void SetQuatDirect(AModelInstanceData* model, const Toshi::TQuaternion& rotation) override;
	void SetEulerDirect(AModelInstanceData* model, const Toshi::TVector3& angles) override;
	void SetTranslateDirect(AModelInstanceData* model, const Toshi::TVector3& position) override;
	void SetFacingDirect(AModelInstanceData* model, const Toshi::TVector3& direction) override;
	// `isUpdated` gives the model its own instance now, or takes it away, instead of in the next Render.
	void SetVisible(AModelInstanceData* model, bool isVisible, bool isUpdated) override;
	void SetVisible(Toshi::TGFXFileInstanceObject* model, bool isVisible) override;
	void GetTranslateDirect(AModelInstanceData* model, Toshi::TVector3& position) override;
	void GetFacingDirect(AModelInstanceData* model, Toshi::TVector3& direction) override;

	// `transform` is how the child is placed at the locator; null for exactly there. Replaces the child's old parent.
	void AttachUnit(AModelInstanceData* parent, AModelInstanceData* child, ALocator* parentLocator,
	                ALocator* childLocator, const Toshi::TTransformObject* transform) override;
	bool DetachChildUnit(AModelInstanceData* parent, AModelInstanceData* child) override; // any parent if it is null
	void SetNoTransformAttachedUnit(AModelInstanceData* parent) override; // its first child doesn't move any more
	void UpdateAttachments() override;
	void UpdateMaterial(AModelInstanceData* model) override;
	void SetUpdateModel(AModelInstanceData* model, bool isUpdated) override;
	void UpdateAllBones(AModelInstanceData* model) override;
	const Toshi::TVector3& GetRootNodeOffset(AModel* model) override;
	const Toshi::TVector3& GetRootNodeRotOffset(AModel* model) override;

	AModelRepos* GetModelRepos() override;
	// `name` has no extension. Prefers the file for the player's model quality ("_lo", "_md" or "_hi").
	AModel* LoadModel(const Toshi::TCString& name) override;
	AModel* GetModel(const Toshi::TCString& name) override; // only those without a quality
	bool UnloadModel(const AModel* model) override;
	// The one that goes with a material library (ARootTask::LoadMaterialLibrary); some have none.
	bool LoadKeyFrameLibrary(int materialLibrary) override;
	bool UnLoadKeyFrameLibrary(int materialLibrary) override;

protected:
	virtual bool LoadAnimations(AModelInstanceData* model, const Toshi::TCString& name);
	virtual bool SetupLocators(AModelInstanceData* model);
	virtual void UpdateInstance(AModelInstanceData* model);
	virtual Toshi::TAnimation* GetAnimController(AModelInstanceData* model, int sequence); // null if it isn't playing

private:
	virtual void DetachAll(AModelInstanceData* model);
	virtual const Toshi::TMatrix44& GetUpdatedBoneTransform(AModelInstanceData* model, int bone);
	virtual void UpdateParentBoneTransform(Toshi::TBoneObject* bone); // does nothing
	virtual void SetupRootNodeOffset(AModelInstanceData* model);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const char* sm_aszKeyFrameLibraryNames[KEYFRAMELIB_COUNT];
	static const KEYFRAMELIBS sm_aKeyFrameMatlibMap[AMaterialLibraryFiles::COUNT];

	AModelRepos* m_pModelRepos = nullptr;
	Toshi::TNodeList<AModelInstanceData> m_oCachedModels; // these have an instance only while they are visible
	Toshi::TNodeList<AModelInstanceData> m_oNotUpdatedModels;
	Toshi::TNodeList<AModelInstanceData> m_oModels;
	Toshi::TNodeList<jpog::AnimationMapping> m_oMappings;
	Toshi::TNodeList<jpog::ModelAttachment> m_oAttachments;
	Toshi::TKeyframeLibrary* m_apLibraries[KEYFRAMELIB_COUNT] = {};
};

JPOG_ASSERT_SIZE(AToshiAnimationSystem, 0xAC);
