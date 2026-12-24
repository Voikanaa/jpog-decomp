#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"

// Plays the sequences of a TSkeleton (TRenderInterface.dll).
namespace Toshi
{

class TSkeleton;
class TSkeletonInstance;
class TSkeletonSequence;

// What an animation remembers about a bone.
class TAnimationBone
{
	friend class TSkeletonInstance;

public:
	TAnimationBone& operator=(const TAnimationBone& other);

private:
	unsigned short m_uiKeyHint; // see TSkeletonSequenceBone::GetKeyPair
};

JPOG_ASSERT_SIZE(TAnimationBone, 2);

// A sequence that is being played; belongs to its TSkeletonInstance. A TAnimationBone for each bone that
// isn't manual follows the object in the same memory.
class TAnimation : public TGenericDList::TNode
{
	friend class TSkeletonInstance;

public:
	enum MODE : int // our names
	{
		MODE_BLEND_IN,
		MODE_ON,
		MODE_BLEND_OUT,
	};

	TAnimation();
	~TAnimation();
	TAnimation& operator=(const TAnimation& other); // without the bones

	bool IsActive();
	bool IsManaged(); // doesn't loop, and blends out at its end
	bool IsUpdateStateOnRemove();
	unsigned short GetFlags();
	short GetSequence();
	TSkeletonSequence* GetSequencePtr();
	TAnimationBone* GetBones();
	TAnimationBone* GetBone(int index);
	MODE GetMode();
	float GetWeight();
	float GetDestWeight();   // the weight after blending in
	float GetBlendInSpeed(); // both in seconds
	float GetBlendOutSpeed();
	float GetTotalTime();
	float GetSeqTime(); // within the sequence
	float GetSpeed();

	void SetMode(MODE mode);
	// These return the old value.
	float SetSpeed(float speed);
	float SetWeight(float weight);
	float SetDestWeight(float weight, float blendIn);
	float SetTime(float time);
	// The pose is updated once more with the full weight of this animation when it ends.
	bool SetUpdateStateOnRemove(bool enable);
	void ChangeToManaged(float blendOut);
	void RemoveAnimation(float blendOut);

	// Returns whether the animation still counts.
	bool UpdateTime(float deltaTime);

private:
	enum : unsigned short // our names; the first two are also the flags of AddAnimationFull
	{
		FLAG_ACTIVE = 1,
		FLAG_MANAGED = 2,
		FLAG_UPDATE_STATE_ON_REMOVE = 8,
	};

	TSkeletonInstance* m_pInstance;
	short m_iSequence;
	unsigned short m_uiFlags;
	unsigned short m_uiUnknown10; // always 0
	MODE m_eMode;
	float m_fSpeed;
	float m_fWeight;
	float m_fDestWeight;
	float m_fTotalTime;
	float m_fSeqTime;
	float m_fBlendIn;
	float m_fBlendOut;
};

JPOG_ASSERT_SIZE(TAnimation, 0x34);

// The current pose of a bone.
class TSkeletonInstanceBone
{
	friend class TSkeletonInstance;

public:
	TSkeletonInstanceBone();
	TSkeletonInstanceBone(const TSkeletonInstanceBone& other);
	TSkeletonInstanceBone& operator=(const TSkeletonInstanceBone& other);

private:
	TQuaternion m_oQuaternion; // relative to the parent
	TVector3 m_oTranslate;

public:
	TMatrix44 m_oTransform; // from the base pose to this one, in model space
};

JPOG_ASSERT_SIZE(TSkeletonInstanceBone, 0x5C);

// Made by TSkeleton::CreateInstance; the bones and the animations follow the object in the same memory.
class TSkeletonInstance
{
	friend class TSkeleton;

public:
	TSkeletonInstance();
	~TSkeletonInstance();

	void Delete();

	// Starts a sequence, or restarts it if it is already playing. If too many are playing, the one with the
	// smallest weight makes room. The times to blend in and out are in seconds. Null if there is no such
	// sequence. A managed animation plays once.
	TAnimation* AddAnimation(short sequence, float weight, float blendIn);
	TAnimation* AddManagedAnimation(short sequence, float weight, float blendIn, float blendOut);
	TAnimation* AddAnimationFull(short sequence, float weight, float blendIn, float blendOut, unsigned int flags);
	void RemoveAnimation(TAnimation* animation, float blendOut);
	TAnimation* IsAnimating(short sequence);

	// Each works only once per frame.
	void UpdateTime(float deltaTime);
	void UpdateState(); // the pose
	void SetStateFromBasePose();

	TSkeleton* GetSkeleton();
	unsigned int GetSize() const;
	TSkeletonInstanceBone* GetBones();
	TSkeletonInstanceBone* GetBone(int index);
	// In model space. The second returns a matrix that the next call overwrites.
	TMatrix44& GetBoneTransformCurrent(int bone, TMatrix44& transform);
	const TMatrix44& GetBoneTransformCurrent(int bone);
	int GetBaseAnimationCount();
	int GetOverlayAnimationCount();
	int GetActiveAnimationCount(); // both

	void DebugRender(); // empty

protected:
	TAnimation* GetFreeAnimation();

private:
	enum : unsigned int // our name
	{
		FLAG_UPDATE_STATE = 1,
	};

	unsigned int m_uiFlags;
	unsigned int m_uiSize;
	TSkeleton* m_pSkeleton;
	unsigned short m_uiBaseAnimationCount;
	unsigned short m_uiOverlayAnimationCount;
	TDList<TAnimation> m_oBaseAnimations;
	TDList<TAnimation> m_oOverlayAnimations;
	TDList<TAnimation> m_oFreeAnimations;
	TSkeletonInstanceBone* m_pBones;
	TAnimation* m_pAnimations;
	float m_fTotalWeight; // of the base animations
	unsigned int m_uiLastTimeFrame;
	unsigned int m_uiLastStateFrame;
};

JPOG_ASSERT_SIZE(TSkeletonInstance, 0x3C);

} // namespace Toshi
