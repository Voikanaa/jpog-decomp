#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/TKeyframeLibrary.h"
#include "toshi/render/TResourceNameMap.h"

namespace Toshi
{
class TMatrix44;
class TSkeleton;
class TSkeletonBone;
} // namespace Toshi

namespace jpog
{

struct SkeletonLoader
{
	// Reads the skeleton part of a `.tmd` file, whose pointers are 32-bit addresses relative to `base`.
	// Null if it isn't valid; `numT` and `numQ` are the sizes of the model's range of the keyframe library.
	static Toshi::TSkeleton* Load(const unsigned char* data, int size, unsigned int base, int numT, int numQ);
};

// Of the base pose, in the model.
const Toshi::TMatrix44& GetBaseTransform(const Toshi::TSkeletonBone& bone);
const Toshi::TVector3& GetBaseTranslation(const Toshi::TSkeletonBone& bone);

} // namespace jpog

// The bones of a model and its animation sequences (TRenderInterface.dll), a part of `.tmd` files.
// The keys themselves are in the keyframe library the model names.
namespace Toshi
{

class TDImp;
class TSkeletonInstance;
class TVector4;

struct TAnimationTQKey
{
	float fTime;
	unsigned short uiTranslate; // indices into the keyframe library
	unsigned short uiQuaternion;
};

JPOG_ASSERT_SIZE(TAnimationTQKey, 8);

// How a sequence moves one bone; the keys follow the object in the same memory.
class TSkeletonSequenceBone
{
	friend class TSkeleton;
	friend struct jpog::SkeletonLoader;

public:
	TSkeletonSequenceBone& operator=(const TSkeletonSequenceBone& other); // without the keys

	bool IsTranslateAnimating(); // otherwise only the rotation is animated
	bool IsLocked();             // overlays leave the bone alone
	unsigned short GetKeyCount();
	TAnimationTQKey& GetKey(unsigned short index);

	// Finds the keys around `time` and returns the position between them (0 to 1). `hint` is the key found
	// last time.
	float GetKeyPair(float time, unsigned short& hint, unsigned int& from, unsigned int& to);
	// Blends two keys. `translate` only changes if it is animated.
	void IntraBlend(TKeyframeLibraryInstance* library, float t, unsigned int& from, unsigned int& to,
	                TQuaternion& quaternion, TVector4& translate);

private:
	enum : unsigned short // our names
	{
		FLAG_TRANSLATE = 1,
		FLAG_LOCKED = 2,
	};

	unsigned short m_uiFlags;
	unsigned short m_uiKeyCount;
};

JPOG_ASSERT_SIZE(TSkeletonSequenceBone, 4);

// One animation, for example "walk_Lp"; pointers to its bones follow the object in the same memory.
class TSkeletonSequence
{
	friend class TSkeleton;
	friend struct jpog::SkeletonLoader;

public:
	enum LOOPMODE : int // our names
	{
		LOOPMODE_LOOP,
		LOOPMODE_ONCE,
	};

	TSkeletonSequence() = default;
	TSkeletonSequence(const TSkeletonSequence& other) = default;
	TSkeletonSequence& operator=(const TSkeletonSequence& other); // without the bones

	ResourceName& GetResourceName();
	unsigned short GetFlags();
	bool IsOverlay(); // played on top of the others
	LOOPMODE GetLoopMode();
	bool IsLooping();
	unsigned int GetUsedBoneCount();
	float GetLength(); // in seconds
	TSkeletonSequenceBone** GetBones();
	TSkeletonSequenceBone* GetBone(int index);

private:
	enum : unsigned short // our name
	{
		FLAG_OVERLAY = 1,
	};

	ResourceName m_oName;
	unsigned short m_uiFlags;
	LOOPMODE m_eLoopMode;
	unsigned int m_uiUsedBoneCount;
	float m_fLength;
};

JPOG_ASSERT_SIZE(TSkeletonSequence, 0x20);

class TSkeletonBone
{
	friend const TMatrix44& ::jpog::GetBaseTransform(const TSkeletonBone& bone);
	friend const TVector3& ::jpog::GetBaseTranslation(const TSkeletonBone& bone);

	friend class TSkeleton;
	friend class TSkeletonInstance;

public:
	TSkeletonBone();
	TSkeletonBone(const TSkeletonBone& other);
	TSkeletonBone& operator=(const TSkeletonBone& other);

	ResourceName& GetResourceName();
	short GetParent(); // always comes before its children; -1 for a root
	unsigned short GetFlags();
	bool IsRoot();
	bool IsManual(); // not animated; these come after all the others

private:
	enum : unsigned short // our name
	{
		FLAG_MANUAL = 1,
	};

	TQuaternion m_oQuaternion; // the base pose, relative to the parent
	TMatrix44 m_oTransform;    // the base pose in model space, and its inverse
	TMatrix44 m_oTransformInv;
	ResourceName m_oName;
	short m_iParent;
	unsigned short m_uiFlags;
	TVector3 m_oTranslate;
};

JPOG_ASSERT_SIZE(TSkeletonBone, 0xB0);

// The bones and sequences follow the object in the same memory.
class TSkeleton
{
	friend class TSkeletonInstance;
	friend struct jpog::SkeletonLoader;

public:
	static constexpr int MAX_BONES = 256; // our limit for SkeletonLoader; the game's models have up to 115

	~TSkeleton();
	TSkeleton& operator=(const TSkeleton& other);

	// Turns the 32-bit file pointers into real ones, for a skeleton that was read straight into memory.
	// Fails in 64-bit builds: models use SkeletonLoader.
	bool Create(unsigned int base);
	// Builds a skeleton with its own keyframe library from an imported model. `alignment`, a power of two or 0, is
	// for the bones. Null if the import failed.
	static TSkeleton* TSTDCALL Create(TDImp* import, unsigned int alignment);
	void Delete();
	TSkeletonInstance* CreateInstance(bool setBasePose);

	int GetSize();
	short GetBoneCount();
	short GetAutoBoneCount(); // all but the manual ones
	short GetManualBoneCount();
	short GetSequenceCount();
	short GetAnimationMaxCount(); // how many an instance can play at the same time
	short GetInstanceCount();
	TKeyframeLibraryInstance& GetKeyLibraryInstance();

	// The names ignore case; a length of 0 means the whole string. For an unknown name GetBoneID and
	// GetSequenceID return -1, and GetBone and GetSequence null (the original's point outside the array).
	TSkeletonBone* GetBones();
	TSkeletonBone* GetBone(int index);
	TSkeletonBone* GetBone(const char* name, int length);
	int GetBoneID(const char* name, int length);
	TSkeletonSequence** GetSequences();
	TSkeletonSequence* GetSequence(int index);
	TSkeletonSequence* GetSequence(const char* name, int length);
	int GetSequenceID(const char* name, int length);

	// The transform of a bone at a time of a sequence, in model space or relative to its parent. The
	// latter takes and returns the key hint.
	void GetBoneTransform(int bone, int sequence, float time, TMatrix44& transform);
	unsigned short GetBoneTransformLocal(int bone, int sequence, float time, unsigned short hint, TMatrix44& transform);

	void DebugDump(bool verbose); // empty

protected:
	TSkeleton();

private:
	int m_iSize;
	short m_iBoneCount;
	short m_iManualBoneCount;
	short m_iSequenceCount;
	short m_iAnimationMaxCount;
	short m_iInstanceCount;
	TKeyframeLibraryInstance m_oLibrary;
	TSkeletonBone* m_pBones;
	TSkeletonSequence** m_apSequences;
};

JPOG_ASSERT_SIZE(TSkeleton, 0x40);

} // namespace Toshi

inline const Toshi::TMatrix44& jpog::GetBaseTransform(const Toshi::TSkeletonBone& bone)
{
	return bone.m_oTransform;
}

inline const Toshi::TVector3& jpog::GetBaseTranslation(const Toshi::TSkeletonBone& bone)
{
	return bone.m_oTranslate;
}
