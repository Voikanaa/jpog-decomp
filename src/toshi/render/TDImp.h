#pragma once

#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/TDBase.h"

namespace Toshi
{

class TAABox;
class TMaterial;

struct tag_TShortVector3
{
	short x, y, z; // in 1/256
};

// Reads the files of the studio's model exporter (TRenderInterface.dll): materials and skinned meshes for every
// LOD, a skeleton and its animations. None come with the game. The format is in docs/formats/README.md.
class TDImp : public TDBase
{
public:
	class TBone : public TNodeList<TBone>::TNode
	{
	public:
		enum TYPE : int // our names
		{
			TYPE_BONE,
			TYPE_TRANSFORM,
			TYPE_ROOT,
		};

		TBone();
		explicit TBone(TDImp* import);
		TBone(const TBone& other);
		~TBone();
		TBone& operator=(const TBone& other);

		bool FileRead(TDImp* import);

		const char* GetName() const;
		const char* GetParentName() const;
		TYPE GetType();
		bool IsBoneNode();
		bool IsTransformNode();
		bool IsRootNode();
		bool IsBadBoneName();    // starts with "@@"
		bool IsBadBone();        // and doesn't move anything: BoneRemap drops it
		unsigned int GetIndex(); // in the file, without the bad bones
		void SetIndex(unsigned int index);
		unsigned int GetIndex2(); // of the bone whose vertices it takes: its parent if it is manual
		void SetIndex2(unsigned int index);
		TBone* GetParent(); // null also for bones without children
		void SetParent(TBone* parent);
		bool HasChildren();
		void SetHasChildren(bool children);
		bool IsManual(); // never animated
		void SetManual(bool manual);
		bool IsPathHook();

		// Relative to the parent, and in model space (only after TDImp::ComposeHierarchy).
		void GetPose(TQuaternion& rotation, TVector3& translation);
		void GetPose(TQuaternion& rotation, TVector4& translation);
		void SetPose(TQuaternion& rotation, TVector4& translation);
		void GetPoseC(TQuaternion& rotation, TVector3& translation);
		void GetPoseC(TQuaternion& rotation, TVector4& translation);
		void ComposeWithParent();

		// Whether no sequence moves the bone; then also returns its pose.
		bool ComputeManualAndHook(TDImp* import, TVector4& translation, TQuaternion& rotation);
		// Moves the keys of a manual bone to the end of every sequence.
		void ReorderKeySeqs(TDImp* import);

	private:
		unsigned int m_uiIndex;
		unsigned int m_uiIndex2;
		TBone* m_pParent;
		TYPE m_eType;
		char m_szName[15];
		char m_szParentName[15];
		TQuaternion m_oRotation;
		TVector4 m_oTranslation;
		TQuaternion m_oRotationC;
		TVector4 m_oTranslationC;
		bool m_bManual;
		bool m_bPathHook;
		bool m_bHasChildren;
	};

	class TSkeleton
	{
	public:
		TSkeleton();
		explicit TSkeleton(TDImp* import);
		~TSkeleton();

		bool FileRead(TDImp* import); // only the number of bones
		bool FileReadBones(TDImp* import);
		void GetDimensions(unsigned int& numBones);
		TNodeList<TBone>* GetBoneList();
		void DebugDump(); // empty

	private:
		void DeleteResources();

		unsigned int m_uiNumBones; // in the file
		TNodeList<TBone> m_oBones;
	};

	// The copies of a material share its image.
	class TDImpMaterial : public TNodeList<TDImpMaterial>::TNode
	{
	public:
		TDImpMaterial();
		explicit TDImpMaterial(TDImp* import);
		TDImpMaterial(const TDImpMaterial& other);
		~TDImpMaterial();
		TDImpMaterial& operator=(const TDImpMaterial& other);

		bool FileRead(TDImp* import);

		unsigned int GetFlags() const; // 1 for a material of a library, 0 for an image
		TMaterial* GetToshiMaterial() const;
		const char* GetName();
		unsigned int GetImageFormat() const;
		unsigned int GetWidth() const;
		unsigned int GetHeight() const;
		unsigned int GetImageBytes() const;
		void* GetImage() const;
		unsigned int GetCodebookFormat() const; // of the colours an image with a palette uses
		unsigned int GetCodebookSize() const;
		unsigned int GetCodebookBytes() const;
		void* GetCodebook() const;

	private:
		void DeleteResources();

		unsigned int m_uiFlags;
		unsigned int m_uiImageFormat;
		unsigned int m_uiWidth;
		unsigned int m_uiHeight;
		unsigned int m_uiCodebookFormat;
		unsigned int m_uiCodebookSize;
		unsigned int m_uiImageBytes;
		unsigned int m_uiCodebookBytes;
		void* m_pImage;
		void* m_pCodebook;
		TMaterial* m_pMaterial;
		char m_szName[32];
	};

	// Part of a mesh that uses a few bones only. The copies share its vertices and indices.
	class TSubMesh : public TNodeList<TSubMesh>::TNode
	{
		friend class TDImp;

	public:
		TSubMesh();
		explicit TSubMesh(TDImp* import);
		TSubMesh(const TSubMesh& other);
		~TSubMesh();
		TSubMesh& operator=(const TSubMesh& other);

		bool FileRead(TDImp* import);
		void DeleteResources();
		// `bones` may be null, otherwise it takes the first four.
		void GetDimensions(unsigned int& numIndices, unsigned int& numVertices, unsigned int* const bones);
		unsigned short* GetIndices();
		// If the sub mesh has more than four bones, every vertex is followed by the numbers of its own four.
		SkinVertex* GetVertices();

	private:
		unsigned int m_uiNumIndices;
		unsigned int m_uiNumVertices;
		unsigned int m_uiNumBones;
		unsigned int* m_puiBones; // indices into the skeleton, or -1
		SkinVertex* m_pVertices;
		unsigned short* m_puiIndices;
		unsigned int m_uiNumUsedVertices; // the highest index + 1
	};

	class TSkinMesh : public TNodeList<TSkinMesh>::TNode
	{
	public:
		TSkinMesh();
		explicit TSkinMesh(TDImp* import);
		~TSkinMesh();

		bool FileRead(TDImp* import);
		bool FileReadSubMeshes(TDImp* import);
		// What the second and the third number count isn't known.
		void GetDimensions(unsigned int& numSubMeshes, unsigned int& unknown28, unsigned int& unknown2C,
		                   unsigned int& numBones);
		TMeshType GetMeshType();
		unsigned int GetNumBones();
		const char* GetBoneNames(); // 15 characters each
		const char* GetRigidBoneName();
		TDImpMaterial* GetMaterial();
		void SetMaterial(TDImpMaterial* material);
		TNodeList<TSubMesh>* GetSubMeshList();

	private:
		void DeleteResources();

		TDImpMaterial* m_pMaterial;
		TNodeList<TSubMesh> m_oSubMeshes;
		TMeshType m_eMeshType;
		unsigned int m_uiNumSubMeshes;
		unsigned int m_uiUnknown28;
		unsigned int m_uiUnknown2C;
		unsigned int m_uiNumBones;
		char* m_szBoneNames;
	};

	static constexpr unsigned int MAX_LODS = 20;

	TDImp();
	explicit TDImp(const char* path);
	~TDImp();

	// Reads a file. False if it doesn't exist or is broken (the original only checks the former).
	bool Create(const char* path);

	unsigned int GetLODCount() const;
	TNodeList<TSkinMesh>* GetSkinMeshList(unsigned int lod);
	TSkeleton* GetSkeleton();
	TNodeList<TSequence>* GetSequenceSet();
	TVector3 GetBoundingCenter();
	void SetBoundingCenter(float x, float y, float z);
	float GetBoundingRadius();
	void SetBoundingRadius(float radius);

	// The skeleton has the manual bones last. The tables lead from the place there to TBone::GetIndex and back.
	unsigned int GetManualCount() const;
	unsigned int* GetManualRemapTable();
	unsigned int* GetManualRemapTableInverse();

	// Makes `box` the point where the bone's pose (GetPoseC) moves the vertex to. `started` hardly matters, because
	// TAABox::BoxUnion doesn't keep the box itself.
	void BoneSpaceTransform(TBone* bone, TVector3& vertex, TAABox& box, bool& started);
	// Prints the boxes of all bones. `boneNumbers`: whether the vertices have the numbers of their bones.
	bool ComputeBoneBox(TDImp* unused, TBone* unusedBone, bool boneNumbers);

private:
	bool ImportMeshSet(unsigned int& numMeshes, unsigned int& numMoreMeshes, TDImp* import);
	bool ImportSequenceSet(TNodeList<TSequence>& sequences, TDImp* import);
	bool ImportSequence(TSequence& sequence, TDImp* import);
	bool ImportKeySequence(TKeySequence& keys, TDImp* import);
	bool ImportKey(TKeyFrame& key, TDImp* import);
	float GetSequenceLength();
	void SetSequenceLength(float length);
	tag_TShortVector3* GetSeqShortTranslation();
	void SetSeqShortTranslation(tag_TShortVector3& translation);

	void MarkMeshSet(); // which key sequences move their bone
	// Drops the bad bones and puts the manual ones last.
	void BoneRemap();
	void BuildImpParentChildHierarchy();
	void ComposeHierarchy();
	void CollapseSequences(TBone* bone, TVector4& translation, TQuaternion& rotation);
	void ReorderAllKeySeqs();
	bool IsManualRestricted(TBone* bone);

	TVector3 m_oBoundingCenter;
	float m_fBoundingRadius;
	unsigned int m_uiLODCount;
	TNodeList<TDImpMaterial> m_aMaterials[MAX_LODS];
	TNodeList<TSkinMesh> m_aSkinMeshes[MAX_LODS];
	TSkeleton* m_pSkeleton;
	TNodeList<TSequence> m_oSequences;
	unsigned int m_uiManualCount;
	unsigned int* m_puiManualRemapTable;
	unsigned int* m_puiManualRemapTableInverse;
	float m_fSequenceLength;
	tag_TShortVector3 m_oSeqShortTranslation;
};

JPOG_ASSERT_SIZE(tag_TShortVector3, 6);
JPOG_ASSERT_SIZE(TDImp::TBone, 0x80);
JPOG_ASSERT_SIZE(TDImp::TSkeleton, 0x14);
JPOG_ASSERT_SIZE(TDImp::TDImpMaterial, 0x58);
JPOG_ASSERT_SIZE(TDImp::TSubMesh, 0x28);
JPOG_ASSERT_SIZE(TDImp::TSkinMesh, 0x38);
JPOG_ASSERT_SIZE(TDImp, 0x2C4);

} // namespace Toshi
