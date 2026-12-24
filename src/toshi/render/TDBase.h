#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TResource.h"

// What the studio's model exporter and importer share (TRenderInterface.dll): animations as lists of keys.
// The game itself loads `.tmd` models instead (TModel).
namespace Toshi
{

class TFile;

class TDBase
{
public:
	enum TMeshType : int; // values unknown

	struct SkinVertex
	{
		float afPosition[3];
		float afNormal[3];
		float afUV[2];
		float afWeights[4]; // of the four bones of the sub mesh, or of the vertex (TDImp::TSubMesh)
	};

	class TKeyFrame : public TNodeList<TKeyFrame>::TNode
	{
	public:
		TKeyFrame();
		TKeyFrame(const TKeyFrame& other);
		~TKeyFrame();
		TKeyFrame& operator=(const TKeyFrame& other); // stays in its own list

		void Get(float& time, TQuaternion& rotation, TVector4& translation);
		void Set(const float& time, const TQuaternion& rotation, const TVector4& translation);
		float GetTime() const;
		void SetTime(float time);
		TQuaternion& GetRotation();
		TVector4& GetTranslation();
		bool IsInTimeRange(float from, float to);          // including both ends
		bool IsInExclusiveTimeRange(float from, float to); // without them
		// The state at `time` between two keys, whose rotations it also turns into their principal form.
		static void TSTDCALL GetInterpolate(TKeyFrame& result, TKeyFrame& from, TKeyFrame& to, float time);

	private:
		float m_fTime;
		TQuaternion m_oRotation;
		TVector4 m_oTranslation;
	};

	// The keys of one bone in a sequence, ordered by time.
	class TKeySequence : public TNodeList<TKeySequence>::TNode
	{
	public:
		TKeySequence();
		~TKeySequence();
		TKeySequence& operator=(TKeySequence& other); // only the bone's name

		const char* GetAssociatedBoneName();
		void SetAssociatedBoneName(const char* name);
		unsigned int GetNumKeys();
		void GetNumKeys(unsigned int& count);
		void SetNumKeys(unsigned int count); // only the number
		TNodeList<TKeyFrame>& GetKeys();
		bool IsLocked() const;
		void SetLocked(bool locked);
		unsigned int GetBoneDepth() const;
		void SetBoneDepth(unsigned int depth);
		bool IsTranslateAnimating() const;
		void TranslateAnimating(bool animating);

		// The state at `time`: before the first and after the last key that key, and the identity without keys.
		void GenerateKey(TKeyFrame& key, float time);            // between keys, interpolated
		void GenerateCloseKey(TKeyFrame& key, float time);       // the same, but a key itself if it is close enough
		void GenerateExportCloseKey(TKeyFrame& key, float time); // always the closest key

	private:
		void DeleteData();

		char m_szBoneName[16];
		unsigned int m_uiNumKeys;
		bool m_bLocked;
		TNodeList<TKeyFrame> m_oKeys;
		unsigned int m_uiBoneDepth;
		float m_fCloseTime;
		bool m_bTranslateAnimating;
	};

	// One animation.
	class TSequence : public TNodeList<TSequence>::TNode
	{
	public:
		TSequence();
		~TSequence();

		const char* GetSeqName();
		void SetSeqName(const char* name);
		void GetNumKeySeqs(unsigned int& count);
		void SetNumKeySeqs(unsigned int count); // only the number
		TNodeList<TKeySequence>& GetKeySeqs();
		void SetFlag(unsigned short flags);
		bool IsLooping();

	private:
		enum : unsigned short // our name
		{
			FLAG_ONCE = 1,
		};

		void DeleteData();

		unsigned short m_uiFlags;
		unsigned int m_uiNumKeySeqs;
		char m_szName[16];
		TNodeList<TKeySequence> m_oKeySeqs;
	};

	TDBase();
	TDBase& operator=(const TDBase& other);

	// How far a bone may move from key to key, and in total, and still count as only rotating.
	float GetTransEpsilon();
	void SetTransEpsilon(float epsilon);
	float GetTransDeviation();
	void SetTransDeviation(float deviation);

	TRENDER_DATA static char s_BlockNames[22][5]; // the names that start the blocks of a file
	TRENDER_DATA static float s_fDeltaTransEpsilon;
	TRENDER_DATA static float s_fDeltaTransDeviation;

protected:
	TFile* m_pFile;
};

JPOG_ASSERT_SIZE(TDBase::SkinVertex, 0x30);
JPOG_ASSERT_SIZE(TDBase::TKeyFrame, 0x30);
JPOG_ASSERT_SIZE(TDBase::TKeySequence, 0x40);
JPOG_ASSERT_SIZE(TDBase::TSequence, 0x34);
JPOG_ASSERT_SIZE(TDBase, 4);

} // namespace Toshi
