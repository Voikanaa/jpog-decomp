#pragma once

#include "toshi/kernel/TScheduler.h"

namespace Toshi
{
class TCString;
class TGFXFileInstanceObject;
class TQuaternion;
class TResource;
class TTransformObject;
class TVector3;
} // namespace Toshi

class AAnimatableObjectCreateData;
class AAnimatableObjectType;
class AAnimationRef;
class ALocator;
class AModelRepos;
struct AModel;
struct AModelInstanceData;
enum ANIMATION_PARAM : int;

// Moves and draws the models of the units (SimJP.exe); AToshiAnimationSystem does it. What this class defines itself
// does nothing.
class AAnimationSystem : public Toshi::TTask
{
public:
	AAnimationSystem();
	~AAnimationSystem() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;

	virtual bool PreCacheModel(const Toshi::TCString& name) = 0;
	virtual void DestroyAllModels() = 0;
	virtual AModelInstanceData* InstantiateNewModel(AAnimatableObjectCreateData& data, Toshi::TResource* parent) = 0;
	virtual AAnimatableObjectType* GetAnimationMapping(const Toshi::TCString& name) = 0;
	virtual bool DeInitialiseModel(AModelInstanceData* model) = 0;
	virtual void Render() = 0;

	virtual bool AddAnimationControlled(AAnimationRef& animation, AModelInstanceData* model) = 0;
	virtual bool RemoveAnimation(AAnimationRef& animation, AModelInstanceData* model) = 0;
	virtual bool StopAnimation(AAnimationRef& animation, AModelInstanceData* model) = 0;
	virtual bool ModifyAnimationParams(AAnimationRef& animation, AModelInstanceData* model) = 0;
	virtual bool SetAnimationParam(AAnimationRef& animation, ANIMATION_PARAM param, AModelInstanceData* model) = 0;
	virtual bool IsAnimationPlaying(AAnimationRef& animation, AModelInstanceData* model) = 0;
	virtual bool LockLastPose(bool isLocked, AAnimationRef* animation, AModelInstanceData* model);
	virtual bool GetLastLockedPose(AModelInstanceData* model, Toshi::TCString& name);
	virtual bool SetAnimTime(AModelInstanceData* model, AAnimationRef& animation, float time);
	virtual float GetAnimTime(AModelInstanceData* model, AAnimationRef& animation);    // -1 if unknown
	virtual float GetAnimMaxTime(AModelInstanceData* model, AAnimationRef& animation); // -1 if unknown
	virtual float GetAnimMaxTime(AModelInstanceData* model, unsigned int animation);   // -1 if unknown

	virtual void SetScaleDirect(AModelInstanceData* model, const Toshi::TVector3& scale) = 0;
	virtual void SetQuatDirect(AModelInstanceData* model, const Toshi::TQuaternion& rotation) = 0;
	virtual void SetEulerDirect(AModelInstanceData* model, const Toshi::TVector3& angles) = 0;
	virtual void SetTranslateDirect(AModelInstanceData* model, const Toshi::TVector3& position) = 0;
	virtual void SetFacingDirect(AModelInstanceData* model, const Toshi::TVector3& direction) = 0;
	virtual void SetVisible(AModelInstanceData* model, bool isVisible, bool) = 0;
	virtual void SetVisible(Toshi::TGFXFileInstanceObject* model, bool isVisible) = 0;
	virtual void GetTranslateDirect(AModelInstanceData* model, Toshi::TVector3& position);
	virtual void GetFacingDirect(AModelInstanceData* model, Toshi::TVector3& direction);

	virtual void AttachUnit(AModelInstanceData* parent, AModelInstanceData* child, ALocator* parentLocator,
	                        ALocator* childLocator, const Toshi::TTransformObject* transform);
	virtual bool DetachChildUnit(AModelInstanceData* parent, AModelInstanceData* child);
	virtual void SetNoTransformAttachedUnit(AModelInstanceData* model);
	virtual void UpdateAttachments();
	virtual void UpdateMaterial(AModelInstanceData* model);
	virtual void SetUpdateModel(AModelInstanceData* model, bool isUpdated);
	virtual void UpdateAllBones(AModelInstanceData* model) = 0;
	virtual const Toshi::TVector3& GetRootNodeOffset(AModel* model);
	virtual const Toshi::TVector3& GetRootNodeRotOffset(AModel* model);

	virtual AModelRepos* GetModelRepos() = 0;
	virtual AModel* LoadModel(const Toshi::TCString& name) = 0;
	virtual AModel* GetModel(const Toshi::TCString& name) = 0;
	virtual bool UnloadModel(const AModel* model) = 0;
	virtual bool LoadKeyFrameLibrary(int index);
	virtual bool UnLoadKeyFrameLibrary(int index);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
