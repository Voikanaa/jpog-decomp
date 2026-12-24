#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TCString;
class TMatrix44;
class TQuaternion;
class TSkeletonBone;
class TVector3;
} // namespace Toshi

struct AModelInstanceData;

// A bone of an object's model that others can be attached to (SimJP.exe), such as a seat. Someone who uses it locks it.
class ALocator : public Toshi::TNodeList<ALocator>::TNode
{
public:
	enum : unsigned int // our names
	{
		FLAG_LOCKED = 1,
		FLAG_POSITIVE_X = 2, // on this side of the model
		FLAG_POINT = 4       // a place to stand or sit
	};

	ALocator();
	ALocator(const ALocator& other);
	ALocator& operator=(const ALocator& other);
	virtual ~ALocator();

	void SetLocator(AModelInstanceData* model, int bone);
	int GetID() const; // the bone
	const char* GetName() const;

	void SetFlags(unsigned int flags); // the others stay
	unsigned int GetFlags();
	void SetLocked(bool locked);
	bool IsLocked() const;
	void ReleaseLocator(); // unlocks it in the model's set

	// In the world. Without a model they give no translation and the axes.
	void GetTranslate(Toshi::TVector3& translate);
	void GetForward(Toshi::TVector3& forward);
	void GetForwardX(Toshi::TVector3& forward);
	void GetForwardY(Toshi::TVector3& forward); // against the bone's y axis
	void GetForwardZ(Toshi::TVector3& forward);
	// These need a model.
	void GetTranslateTest(Toshi::TVector3& translate);
	void GetQuaternion(Toshi::TQuaternion& quaternion);
	void GetEuler(Toshi::TVector3& angles);

	void GetLocalMatrix(Toshi::TMatrix44& matrix); // in the model
	void ForceBoneUpdate();                        // of all bones

private:
	virtual const Toshi::TMatrix44& GetUpdatedBoneTransform();

	int m_iID;
	unsigned int m_uiFlags;
	Toshi::TSkeletonBone* m_pBone;
	AModelInstanceData* m_pModel;
};

// All locators of a model. This class owns them.
class ALocatorSet : public Toshi::TNodeList<ALocatorSet>::TNode
{
public:
	enum : unsigned int // our name
	{
		FLAG_HAS_POINTS = 1
	};

	ALocatorSet();
	virtual ~ALocatorSet();

	bool AddLocator(ALocator& locator);  // makes it free
	bool LockLocator(ALocator& locator); // false if it already is
	void ReleaseLocator(ALocator& locator);

	// These give null if there is none.
	ALocator* GetLocator(int id);
	ALocator* GetLocator(const Toshi::TCString& name);
	ALocator* GetFreeLocator();
	ALocator* GetClosestFreeLocator(const Toshi::TVector3& position, unsigned int flags); // with all of the flags
	ALocator* GetClosestLocator(const Toshi::TVector3& position);

	Toshi::TNodeList<ALocator>& GetFreeLocatorList();
	int GetNumFreeLocators();
	int GetNumLocators();
	bool AreAnyLocatorsLocked();

	void SetFlags(unsigned int flags);
	void ClearFlags(unsigned int flags);
	bool GetFlags(unsigned int flags); // whether all of them are set

private:
	unsigned int m_uiFlags;
	Toshi::TNodeList<ALocator> m_oLocked;
	Toshi::TNodeList<ALocator> m_oFree;
};

JPOG_ASSERT_SIZE(ALocator, 0x20);
JPOG_ASSERT_SIZE(ALocatorSet, 0x34);
