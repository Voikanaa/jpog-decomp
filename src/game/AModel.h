#pragma once

#include "common/layout.h"
#include "game/AAttachedTransform.h"
#include "game/AFadeDist.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

class ALocatorSet;
struct AModel;

namespace Toshi
{
class TGFXFileInstanceObject;
class TGFXFileObject;
class TMatrix44;
class TResource;
} // namespace Toshi

// What AModelRepos keeps of the models (SimJP.exe). Our names for the members.

struct AModelReposInitData
{
	AModelReposInitData() = default;
	AModelReposInitData(const AModelReposInitData& other) = default;
	AModelReposInitData& operator=(const AModelReposInitData& other);
};

// An instance of a model in the scene.
struct AInstanceObj : Toshi::TNodeList<AInstanceObj>::TNode
{
	AInstanceObj();
	AInstanceObj(const AInstanceObj& other) = default;
	AInstanceObj& operator=(const AInstanceObj& other);
	~AInstanceObj();

	Toshi::TGFXFileInstanceObject* m_pInstance;
	Toshi::TNodeList<AInstanceObj>* m_pInstanceList; // the model's list it is in; null for the main instance
};

// One user of a model. Users that aren't visible share the model's main instance.
struct AInstanceNode
{
	AInstanceNode() = default; // leaves the members unset
	AInstanceNode(const AInstanceNode& other) = default;
	AInstanceNode& operator=(const AInstanceNode& other);

	Toshi::TGFXFileInstanceObject* GetInstance();
	bool IsVisible();

	AInstanceObj* m_pInstanceObj;
	Toshi::TResource* m_pParent;
	AModel* m_pModel;
};

struct AModel : Toshi::TNodeList<AModel>::TNode
{
	AModel();
	~AModel();

	Toshi::TGFXFileObject* m_pFile;
	AInstanceObj* m_pMainInstance;
	Toshi::TNodeList<AInstanceObj> m_oVisibleInstances;
	Toshi::TNodeList<AInstanceObj> m_oFreeInstances;
	int m_iUserCount;
	unsigned int m_uiID;
	Toshi::TCString m_sName;
	Toshi::TVector3* m_pRootNodeOffset;
	Toshi::TVector3 m_oRootNodeRotOffset;
};

// The state of an animated object's model.
struct AModelInstanceData : Toshi::TNodeList<AModelInstanceData>::TNode
{
	AModelInstanceData();
	AModelInstanceData(const AModelInstanceData& other);
	AModelInstanceData& operator=(const AModelInstanceData& other);
	~AModelInstanceData();

	// The position, direction and size as a matrix; the model stands upright.
	void GetAsMatrix(Toshi::TMatrix44& matrix);
	Toshi::TGFXFileInstanceObject* GetSequence();

	enum : unsigned int // our names
	{
		FLAG_NO_IDLE_LOCK = 8,      // no animation keeps the object from moving
		FLAG_RENDERED = 0x200,      // may be shown at all
		FLAG_OWN_TRANSFORM = 0x400, // doesn't follow the position and direction below
		FLAG_BONES_UPDATED = 0x800, // for what is attached
		FLAG_NOT_MOVED_BY_PARENT = 0x1000,
		FLAG_NOT_UPDATED = 0x10000,
		FLAG_VISIBLE = 0x40000,
		FLAG_HAS_INSTANCE = 0x80000, // of its own
		FLAG_CACHED = 0x100000,      // has one only while it is visible
	};

	// The original leaves all of these unset.
	AInstanceNode* m_pInstanceNode = nullptr;
	ALocatorSet* m_pLocators = nullptr;
	Toshi::TVector3 m_oPosition = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	Toshi::TVector3 m_oDirection = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	float m_fModelSize = 0.0f;
	float m_fMoveSpeed = 0.0f;
	float m_fWalkAnimSpeed = 0.0f;
	float m_fRunAnimSpeed = 0.0f;
	int m_iMoveBlend = 0;
	unsigned int m_uiFlags = 0;
	int m_iSeekState = 0; // an OBJECT_ANIM_STATES
	float m_fSeekHorizontal = 0.0f;
	float m_fSeekVertical = 0.0f;
	float m_fSeekHorizontalTarget = 0.0f;
	float m_fSeekVerticalTarget = 0.0f;
	float m_fSeekSpeed = 0.0f;
	int m_iLastLockedPose = 0;
	AAttachedTransform m_oAttachedTransform;
	AFadeDist::Type m_eFadeType = AFadeDist::TYPE_TREE;
	signed char m_iMaterial = 0; // one more than its number
};

JPOG_ASSERT_SIZE(AInstanceObj, 0x14);
JPOG_ASSERT_SIZE(AInstanceNode, 0xC);
JPOG_ASSERT_SIZE(AModel, 0x54);
JPOG_ASSERT_SIZE(AModelInstanceData, 0x70);
JPOG_ASSERT_OFFSET(AModelInstanceData, m_oAttachedTransform, 0x60);
