#include "toshi/render/TDImp.h"

#include "toshi/kernel/TDebug.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TAABox.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TRenderInterface.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace Toshi
{

namespace
{

// Indices into TDBase::s_BlockNames.
enum BLOCK : int
{
	BLOCK_SKINMESH, // SMSH
	BLOCK_BONE,
	BLOCK_KEY, // KEYF
	BLOCK_KEYSEQUENCE,
	BLOCK_SEQUENCE,
	BLOCK_SEQUENCESET,
	BLOCK_MATERIAL,
	BLOCK_SUBMESH, // IAUX
	BLOCK_SKELETON,
	BLOCK_MESHSET,
	BLOCK_SKINMESH_BONENUMBERS, // SMPX
	BLOCK_SUBMESH_BONENUMBERS,  // IAPX
	BLOCK_SEQUENCE1,
	BLOCK_KEYSEQUENCE1,
	BLOCK_KEY1,
	BLOCK_KEY_ROTATION, // QKEY
	BLOCK_SEQUENCE2,
	BLOCK_KEYSEQUENCE2,
	BLOCK_KEYS,          // PKEY
	BLOCK_KEYS_ROTATION, // PQKE
	BLOCK_MESHSET2,
	BLOCK_NONE = -1,
};

constexpr int NAME_SIZE = 15; // of bones and sequences, with the end
constexpr unsigned int BONES_PER_VERTEX = 4;
constexpr unsigned int NO_BONE = 0xFFFFFFFF;

// A vertex of a sub mesh with more than four bones.
struct BoneNumberVertex
{
	TDBase::SkinVertex oVertex;
	unsigned char auiBones[BONES_PER_VERTEX];
};
static_assert(sizeof(BoneNumberVertex) == 0x34);

struct PackedQuaternion
{
	std::int16_t x, y, z, w; // in 1/16384
};

bool Read(TFile* file, void* target, unsigned int bytes)
{
	return file->Read(target, static_cast<int>(bytes)) == static_cast<int>(bytes);
}

template <class T> bool Read(TFile* file, T& target)
{
	return Read(file, &target, sizeof(T));
}

BLOCK ReadBlock(TFile* file)
{
	char name[5];
	if (!Read(file, name))
		return BLOCK_NONE;
	for (int i = 0; i < static_cast<int>(sizeof(TDBase::s_BlockNames) / sizeof(TDBase::s_BlockNames[0])); ++i)
	{
		if (std::memcmp(name, TDBase::s_BlockNames[i], sizeof(name)) == 0)
			return static_cast<BLOCK>(i);
	}
	return BLOCK_NONE;
}

// The original doesn't make sure that the name ends.
bool ReadName(TFile* file, char (&name)[NAME_SIZE])
{
	const bool read = Read(file, name);
	name[NAME_SIZE - 1] = '\0';
	return read;
}

// Allocates and reads an array, unless the file is too short for it.
template <class T>
bool ReadArray(TFile* file, T*& target, unsigned int count, std::size_t elementSize, void* (*allocate)(int))
{
	const std::uint64_t bytes = static_cast<std::uint64_t>(count) * elementSize;
	if (bytes > static_cast<std::uint64_t>(std::max(file->GetSize() - file->Tell(), 0)))
		return false;
	target = static_cast<T*>(allocate(static_cast<int>(bytes)));
	return target != nullptr && Read(file, target, static_cast<unsigned int>(bytes));
}

void* Allocate(int bytes)
{
	return tmalloc(std::max(bytes, 1), nullptr, -1);
}

// The keys of the later formats. The translation is in the key too, unless `translation` gives it.
bool ReadPackedKey(TFile* file, float sequenceLength, const tag_TShortVector3* translation, TDBase::TKeyFrame& key)
{
	constexpr float TIME_SCALE = 1.0f / 32768.0f;
	constexpr float ROTATION_SCALE = 1.0f / 16384.0f;
	constexpr float TRANSLATION_SCALE = 1.0f / 256.0f;
	std::uint16_t time;
	PackedQuaternion rotation;
	tag_TShortVector3 position;
	if (!Read(file, time) || !Read(file, rotation))
		return false;
	if (translation != nullptr)
		position = *translation;
	else if (!Read(file, position))
		return false;
	key.Set(
	    static_cast<float>(time) * sequenceLength * TIME_SCALE,
	    TQuaternion(static_cast<float>(rotation.x) * ROTATION_SCALE, static_cast<float>(rotation.y) * ROTATION_SCALE,
	                static_cast<float>(rotation.z) * ROTATION_SCALE, static_cast<float>(rotation.w) * ROTATION_SCALE),
	    TVector4(static_cast<float>(position.x) * TRANSLATION_SCALE, static_cast<float>(position.y) * TRANSLATION_SCALE,
	             static_cast<float>(position.z) * TRANSLATION_SCALE, 1.0f));
	return true;
}

bool EqualNames(const char* a, const char* b)
{
	return TSystem::StringCompareNoCase(a, b, -1) == 0;
}

TDBase::TKeySequence* FindKeySequence(TDBase::TSequence& sequence, const char* bone)
{
	TNodeList<TDBase::TKeySequence>& keySequences = sequence.GetKeySeqs();
	for (TDBase::TKeySequence* keys = keySequences.Begin(); keys != keySequences.End(); keys = keys->Next())
	{
		if (EqualNames(keys->GetAssociatedBoneName(), bone))
			return keys;
	}
	return nullptr;
}

} // namespace

// --- TBone ---

TDImp::TBone::TBone()
    : m_uiIndex(0), m_uiIndex2(0), m_pParent(nullptr), m_eType(TYPE_BONE), m_szName(), m_szParentName(),
      m_oRotation(TQuaternion::IDENTITY), m_oTranslation(TVector4::VEC_ZERO), m_oRotationC(TQuaternion::IDENTITY),
      m_oTranslationC(TVector4::VEC_ZERO), m_bManual(false), m_bPathHook(false), m_bHasChildren(false)
{
}

TDImp::TBone::TBone(TDImp* import) : TBone()
{
	FileRead(import);
}

TDImp::TBone::TBone(const TBone& other) = default;
TDImp::TBone::~TBone() = default;
TDImp::TBone& TDImp::TBone::operator=(const TBone& other) = default;

bool TDImp::TBone::FileRead(TDImp* import)
{
	if (import == nullptr || ReadBlock(import->m_pFile) != BLOCK_BONE)
		return false;
	TFile* file = import->m_pFile;
	if (!Read(file, m_eType) || !ReadName(file, m_szName) || !ReadName(file, m_szParentName) ||
	    !Read(file, m_oRotation) || !Read(file, &m_oTranslation, 3 * sizeof(float)))
		return false;
	m_oTranslation.w = 1.0f;
	return true;
}

const char* TDImp::TBone::GetName() const
{
	return m_szName;
}

const char* TDImp::TBone::GetParentName() const
{
	return m_szParentName;
}

TDImp::TBone::TYPE TDImp::TBone::GetType()
{
	return m_eType;
}

bool TDImp::TBone::IsBoneNode()
{
	return m_eType == TYPE_BONE;
}

bool TDImp::TBone::IsTransformNode()
{
	return m_eType == TYPE_TRANSFORM;
}

bool TDImp::TBone::IsRootNode()
{
	return m_eType == TYPE_ROOT;
}

bool TDImp::TBone::IsBadBoneName()
{
	return m_szName[0] == '@' && m_szName[1] == '@';
}

bool TDImp::TBone::IsBadBone()
{
	return IsBadBoneName() && m_oRotation == TQuaternion::IDENTITY && m_oTranslation.IsEqual(TVector4::VEC_ZERO);
}

unsigned int TDImp::TBone::GetIndex()
{
	return m_uiIndex;
}

void TDImp::TBone::SetIndex(unsigned int index)
{
	m_uiIndex = index;
}

unsigned int TDImp::TBone::GetIndex2()
{
	return m_uiIndex2;
}

void TDImp::TBone::SetIndex2(unsigned int index)
{
	m_uiIndex2 = index;
}

TDImp::TBone* TDImp::TBone::GetParent()
{
	return m_pParent;
}

void TDImp::TBone::SetParent(TBone* parent)
{
	m_pParent = parent;
}

bool TDImp::TBone::HasChildren()
{
	return m_bHasChildren;
}

void TDImp::TBone::SetHasChildren(bool children)
{
	m_bHasChildren = children;
}

bool TDImp::TBone::IsManual()
{
	return m_bManual;
}

void TDImp::TBone::SetManual(bool manual)
{
	m_bManual = manual;
}

bool TDImp::TBone::IsPathHook()
{
	return m_bPathHook;
}

void TDImp::TBone::GetPose(TQuaternion& rotation, TVector3& translation)
{
	rotation = m_oRotation;
	translation = TVector3(m_oTranslation.x, m_oTranslation.y, m_oTranslation.z);
}

void TDImp::TBone::GetPose(TQuaternion& rotation, TVector4& translation)
{
	rotation = m_oRotation;
	translation = m_oTranslation;
}

void TDImp::TBone::SetPose(TQuaternion& rotation, TVector4& translation)
{
	m_oRotation = rotation;
	m_oTranslation = translation;
}

void TDImp::TBone::GetPoseC(TQuaternion& rotation, TVector3& translation)
{
	rotation = m_oRotationC;
	translation = TVector3(m_oTranslationC.x, m_oTranslationC.y, m_oTranslationC.z);
}

void TDImp::TBone::GetPoseC(TQuaternion& rotation, TVector4& translation)
{
	rotation = m_oRotationC;
	translation = m_oTranslationC;
}

void TDImp::TBone::ComposeWithParent()
{
	if (m_pParent == nullptr)
	{
		m_oRotationC = m_oRotation;
		m_oTranslationC = m_oTranslation;
		return;
	}
	TQuaternion::Multiply(m_oRotationC, m_oRotation, m_pParent->m_oRotationC);
	TQuaternion::RotateVector(m_oTranslationC, m_oRotation, m_pParent->m_oTranslationC);
	m_oTranslationC.Add(m_oTranslation);
}

bool TDImp::TBone::ComputeManualAndHook(TDImp* import, TVector4& translation, TQuaternion& rotation)
{
	constexpr float MAX_ROTATION = 0.001f;
	constexpr float MAX_TRANSLATION = 0.01f;

	TVector4 firstTranslation = m_oTranslation;
	TQuaternion firstRotation = m_oRotation;
	std::string name(m_szName);
	std::transform(name.begin(), name.end(), name.begin(),
	               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	m_bPathHook = name.find("pathhook") != std::string::npos;
	if (!m_bPathHook)
	{
		// All keys must be like the first one.
		bool first = true;
		TNodeList<TSequence>& sequences = import->m_oSequences;
		for (TSequence* sequence = sequences.Begin(); sequence != sequences.End(); sequence = sequence->Next())
		{
			TKeySequence* keySequence = FindKeySequence(*sequence, m_szName);
			if (keySequence == nullptr)
				continue;
			TNodeList<TKeyFrame>& keys = keySequence->GetKeys();
			for (TKeyFrame* key = keys.Begin(); key != keys.End(); key = key->Next())
			{
				if (first)
				{
					first = false;
					firstTranslation = key->GetTranslation();
					firstRotation = key->GetRotation();
					continue;
				}
				const TQuaternion turn = key->GetRotation() - firstRotation;
				const TVector4 move = key->GetTranslation() - firstTranslation;
				if (TMath::Sqrt(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z + turn.w * turn.w) > MAX_ROTATION ||
				    move.Magnitude() > MAX_TRANSLATION)
				{
					m_bManual = false;
					return false;
				}
			}
		}
	}
	translation = firstTranslation;
	rotation = firstRotation;
	m_bManual = true;
	return true;
}

void TDImp::TBone::ReorderKeySeqs(TDImp* import)
{
	if (!m_bManual)
		return;
	TNodeList<TSequence>& sequences = import->m_oSequences;
	for (TSequence* sequence = sequences.Begin(); sequence != sequences.End(); sequence = sequence->Next())
	{
		if (TKeySequence* keys = FindKeySequence(*sequence, m_szName))
		{
			sequence->GetKeySeqs().Remove(keys);
			sequence->GetKeySeqs().InsertTail(keys);
		}
	}
}

// --- TSkeleton ---

TDImp::TSkeleton::TSkeleton() : m_uiNumBones(0)
{
}

TDImp::TSkeleton::TSkeleton(TDImp* import) : TSkeleton()
{
	FileRead(import);
}

TDImp::TSkeleton::~TSkeleton()
{
	DeleteResources();
}

bool TDImp::TSkeleton::FileRead(TDImp* import)
{
	DeleteResources();
	return import != nullptr && ReadBlock(import->m_pFile) == BLOCK_SKELETON && Read(import->m_pFile, m_uiNumBones);
}

bool TDImp::TSkeleton::FileReadBones(TDImp* import)
{
	for (unsigned int i = 0; i < m_uiNumBones; ++i)
	{
		auto* bone = new TBone();
		if (!bone->FileRead(import))
		{
			delete bone;
			return false;
		}
		m_oBones.InsertTail(bone);
	}
	return true;
}

void TDImp::TSkeleton::GetDimensions(unsigned int& numBones)
{
	numBones = static_cast<unsigned int>(m_oBones.Count());
}

TNodeList<TDImp::TBone>* TDImp::TSkeleton::GetBoneList()
{
	return &m_oBones;
}

void TDImp::TSkeleton::DebugDump()
{
}

void TDImp::TSkeleton::DeleteResources()
{
	m_oBones.DeleteAll();
}

// --- TDImpMaterial ---

TDImp::TDImpMaterial::TDImpMaterial()
    : m_uiFlags(0), m_uiImageFormat(0), m_uiWidth(0), m_uiHeight(0), m_uiCodebookFormat(0), m_uiCodebookSize(0),
      m_uiImageBytes(0), m_uiCodebookBytes(0), m_pImage(nullptr), m_pCodebook(nullptr), m_pMaterial(nullptr), m_szName()
{
}

TDImp::TDImpMaterial::TDImpMaterial(TDImp* import) : TDImpMaterial()
{
	FileRead(import);
}

TDImp::TDImpMaterial::TDImpMaterial(const TDImpMaterial& other) = default;

TDImp::TDImpMaterial::~TDImpMaterial()
{
	DeleteResources();
}

TDImp::TDImpMaterial& TDImp::TDImpMaterial::operator=(const TDImpMaterial& other) = default;

bool TDImp::TDImpMaterial::FileRead(TDImp* import)
{
	// Instead of the width of an image.
	constexpr unsigned int IMAGE_WITH_FORMAT = 0x80000000;
	constexpr unsigned int LIBRARY_MATERIAL = 0x80000001;

	DeleteResources();
	unsigned int start;
	if (import == nullptr || ReadBlock(import->m_pFile) != BLOCK_MATERIAL || !Read(import->m_pFile, start))
		return false;
	TFile* file = import->m_pFile;
	m_uiFlags = 0;
	m_uiImageFormat = 0;
	m_uiWidth = 0;
	m_uiHeight = 0;
	m_uiCodebookFormat = 0;
	m_uiCodebookSize = 0;
	if (start == IMAGE_WITH_FORMAT)
	{
		if (!Read(file, m_uiImageFormat) || !Read(file, m_uiWidth) || !Read(file, m_uiHeight) ||
		    !Read(file, m_uiCodebookFormat) || !Read(file, m_uiCodebookSize))
			return false;
	}
	else if (start == LIBRARY_MATERIAL)
	{
		m_uiFlags = 1;
		if (!Read(file, m_szName))
			return false;
		m_szName[sizeof(m_szName) - 1] = '\0';
		if (TRenderInterface* renderer = TRenderInterface::GetRenderer())
			m_pMaterial = renderer->GetMaterialLibraryManager()->GetMaterial(m_szName);
	}
	else
	{
		m_uiImageFormat = 2;
		m_uiWidth = start;
		if (!Read(file, m_uiHeight))
			return false;
	}

	m_uiCodebookBytes = m_uiCodebookFormat <= 2 ? m_uiCodebookSize * (4 - m_uiCodebookFormat) : 0;
	const unsigned int pixels = m_uiWidth * m_uiHeight;
	switch (m_uiImageFormat)
	{
	case 0:
	case 1:
	case 2:
		m_uiImageBytes = pixels * (4 - m_uiImageFormat);
		break;
	case 3:
	case 12:
		m_uiImageBytes = pixels;
		break;
	case 4:
	case 13:
		m_uiImageBytes = (pixels + 1) / 2;
		break;
	case 5: // one byte for 2 x 2 pixels, and four colours for each value
		m_uiImageBytes = (m_uiWidth / 2) * (m_uiHeight / 2);
		m_uiCodebookBytes *= 4;
		break;
	default:
		m_uiImageBytes = 0;
	}
	if (m_uiImageBytes != 0 && !ReadArray(file, m_pImage, m_uiImageBytes, 1, &Allocate))
		return false;
	return m_uiCodebookBytes == 0 || ReadArray(file, m_pCodebook, m_uiCodebookBytes, 1, &Allocate);
}

unsigned int TDImp::TDImpMaterial::GetFlags() const
{
	return m_uiFlags;
}

TMaterial* TDImp::TDImpMaterial::GetToshiMaterial() const
{
	return m_pMaterial;
}

const char* TDImp::TDImpMaterial::GetName()
{
	return m_szName;
}

unsigned int TDImp::TDImpMaterial::GetImageFormat() const
{
	return m_uiImageFormat;
}

unsigned int TDImp::TDImpMaterial::GetWidth() const
{
	return m_uiWidth;
}

unsigned int TDImp::TDImpMaterial::GetHeight() const
{
	return m_uiHeight;
}

unsigned int TDImp::TDImpMaterial::GetImageBytes() const
{
	return m_uiImageBytes;
}

void* TDImp::TDImpMaterial::GetImage() const
{
	return m_pImage;
}

unsigned int TDImp::TDImpMaterial::GetCodebookFormat() const
{
	return m_uiCodebookFormat;
}

unsigned int TDImp::TDImpMaterial::GetCodebookSize() const
{
	return m_uiCodebookSize;
}

unsigned int TDImp::TDImpMaterial::GetCodebookBytes() const
{
	return m_uiCodebookBytes;
}

void* TDImp::TDImpMaterial::GetCodebook() const
{
	return m_pCodebook;
}

void TDImp::TDImpMaterial::DeleteResources()
{
	tfree(m_pImage);
	tfree(m_pCodebook);
	m_pImage = nullptr;
	m_pCodebook = nullptr;
}

// --- TSubMesh ---

TDImp::TSubMesh::TSubMesh()
    : m_uiNumIndices(0), m_uiNumVertices(0), m_uiNumBones(0), m_puiBones(nullptr), m_pVertices(nullptr),
      m_puiIndices(nullptr), m_uiNumUsedVertices(1)
{
}

TDImp::TSubMesh::TSubMesh(TDImp* import) : TSubMesh()
{
	FileRead(import);
}

TDImp::TSubMesh::TSubMesh(const TSubMesh& other) = default;

TDImp::TSubMesh::~TSubMesh()
{
	DeleteResources();
}

TDImp::TSubMesh& TDImp::TSubMesh::operator=(const TSubMesh& other) = default;

bool TDImp::TSubMesh::FileRead(TDImp* import)
{
	DeleteResources();
	if (import == nullptr)
		return false;
	TFile* file = import->m_pFile;
	const BLOCK block = ReadBlock(file);
	if ((block != BLOCK_SUBMESH && block != BLOCK_SUBMESH_BONENUMBERS) || !Read(file, m_uiNumIndices) ||
	    !Read(file, m_uiNumVertices))
		return false;
	m_uiNumBones = BONES_PER_VERTEX;
	if (block == BLOCK_SUBMESH_BONENUMBERS && !Read(file, m_uiNumBones))
		return false;
	const std::size_t vertexSize = block == BLOCK_SUBMESH ? sizeof(SkinVertex) : sizeof(BoneNumberVertex);
	if (!ReadArray(file, m_puiBones, m_uiNumBones, sizeof(*m_puiBones), &Allocate) ||
	    !ReadArray(file, m_puiIndices, m_uiNumIndices, sizeof(*m_puiIndices), &Allocate) ||
	    !ReadArray(file, m_pVertices, m_uiNumVertices, vertexSize, &Allocate))
		return false;
	m_uiNumUsedVertices = 1;
	for (unsigned int i = 0; i < m_uiNumIndices; ++i)
		m_uiNumUsedVertices = std::max(m_uiNumUsedVertices, m_puiIndices[i] + 1u);
	return true;
}

void TDImp::TSubMesh::DeleteResources()
{
	tfree(m_pVertices);
	tfree(m_puiIndices);
	tfree(m_puiBones);
	m_pVertices = nullptr;
	m_puiIndices = nullptr;
	m_puiBones = nullptr;
}

void TDImp::TSubMesh::GetDimensions(unsigned int& numIndices, unsigned int& numVertices, unsigned int* const bones)
{
	numIndices = m_uiNumIndices;
	numVertices = m_uiNumVertices;
	if (bones != nullptr && m_puiBones != nullptr)
		std::copy_n(m_puiBones, std::min(m_uiNumBones, BONES_PER_VERTEX), bones);
}

unsigned short* TDImp::TSubMesh::GetIndices()
{
	return m_puiIndices;
}

TDBase::SkinVertex* TDImp::TSubMesh::GetVertices()
{
	return m_pVertices;
}

// --- TSkinMesh ---

TDImp::TSkinMesh::TSkinMesh()
    : m_pMaterial(nullptr), m_eMeshType(), m_uiNumSubMeshes(0), m_uiUnknown28(0), m_uiUnknown2C(0), m_uiNumBones(0),
      m_szBoneNames(nullptr)
{
}

TDImp::TSkinMesh::TSkinMesh(TDImp* import) : TSkinMesh()
{
	FileRead(import);
}

TDImp::TSkinMesh::~TSkinMesh()
{
	DeleteResources();
}

bool TDImp::TSkinMesh::FileRead(TDImp* import)
{
	DeleteResources();
	if (import == nullptr)
		return false;
	TFile* file = import->m_pFile;
	const BLOCK block = ReadBlock(file);
	return (block == BLOCK_SKINMESH || block == BLOCK_SKINMESH_BONENUMBERS) && Read(file, m_eMeshType) &&
	       Read(file, m_uiNumSubMeshes) && Read(file, m_uiUnknown28) && Read(file, m_uiUnknown2C) &&
	       Read(file, m_uiNumBones) && ReadArray(file, m_szBoneNames, m_uiNumBones, NAME_SIZE, &Allocate);
}

bool TDImp::TSkinMesh::FileReadSubMeshes(TDImp* import)
{
	for (unsigned int i = 0; i < m_uiNumSubMeshes; ++i)
	{
		auto* subMesh = new TSubMesh();
		if (!subMesh->FileRead(import))
		{
			delete subMesh;
			return false;
		}
		m_oSubMeshes.InsertTail(subMesh);
	}
	return true;
}

void TDImp::TSkinMesh::GetDimensions(unsigned int& numSubMeshes, unsigned int& unknown28, unsigned int& unknown2C,
                                     unsigned int& numBones)
{
	numSubMeshes = m_uiNumSubMeshes;
	unknown28 = m_uiUnknown28;
	unknown2C = m_uiUnknown2C;
	numBones = m_uiNumBones;
}

TDBase::TMeshType TDImp::TSkinMesh::GetMeshType()
{
	return m_eMeshType;
}

unsigned int TDImp::TSkinMesh::GetNumBones()
{
	return m_uiNumBones;
}

const char* TDImp::TSkinMesh::GetBoneNames()
{
	return m_szBoneNames;
}

const char* TDImp::TSkinMesh::GetRigidBoneName()
{
	return m_szBoneNames;
}

TDImp::TDImpMaterial* TDImp::TSkinMesh::GetMaterial()
{
	return m_pMaterial;
}

void TDImp::TSkinMesh::SetMaterial(TDImpMaterial* material)
{
	m_pMaterial = material;
}

TNodeList<TDImp::TSubMesh>* TDImp::TSkinMesh::GetSubMeshList()
{
	return &m_oSubMeshes;
}

void TDImp::TSkinMesh::DeleteResources()
{
	m_oSubMeshes.DeleteAll();
	tfree(m_szBoneNames);
	m_szBoneNames = nullptr;
}

// --- TDImp ---

TDImp::TDImp()
    : m_oBoundingCenter(TVector3::VEC_ZERO), m_fBoundingRadius(0.0f), m_uiLODCount(0), m_pSkeleton(nullptr),
      m_uiManualCount(0), m_puiManualRemapTable(nullptr), m_puiManualRemapTableInverse(nullptr),
      m_fSequenceLength(0.0f), m_oSeqShortTranslation()
{
}

TDImp::TDImp(const char* path) : TDImp()
{
	Create(path);
}

TDImp::~TDImp()
{
	tfree(m_puiManualRemapTableInverse);
	tfree(m_puiManualRemapTable);
	delete m_pSkeleton;
}

bool TDImp::Create(const char* path)
{
	m_pFile = TFile::Create(TCString(path), 1);
	if (m_pFile == nullptr)
		return false;

	const auto readMesh = [this]
	{
		char unusedName[5];
		if (!Read(m_pFile, unusedName) || !Read(m_pFile, m_uiLODCount) || m_uiLODCount > MAX_LODS)
			return false;
		for (unsigned int lod = 0; lod < m_uiLODCount; ++lod)
		{
			auto* material = new TDImpMaterial();
			m_aMaterials[lod].InsertTail(material);
			auto* mesh = new TSkinMesh();
			m_aSkinMeshes[lod].InsertTail(mesh);
			mesh->SetMaterial(material);
			if (!material->FileRead(this) || !mesh->FileRead(this) || !mesh->FileReadSubMeshes(this))
				return false;
		}
		return true;
	};
	const auto read = [this, &readMesh]
	{
		unsigned int numMeshes, numMoreMeshes;
		if (!ImportMeshSet(numMeshes, numMoreMeshes, this))
			return false;
		for (unsigned int i = 0; i < numMeshes + numMoreMeshes; ++i)
		{
			if (!readMesh())
				return false;
		}
		m_pSkeleton = new TSkeleton();
		return m_pSkeleton->FileRead(this) && m_pSkeleton->FileReadBones(this);
	};
	const bool complete = read();
	if (complete)
	{
		ImportSequenceSet(m_oSequences, this); // a model doesn't need any
		MarkMeshSet();
	}
	TFile::Destroy(m_pFile);
	m_pFile = nullptr;
	if (complete)
		BoneRemap();
	return complete;
}

unsigned int TDImp::GetLODCount() const
{
	return m_uiLODCount;
}

TNodeList<TDImp::TSkinMesh>* TDImp::GetSkinMeshList(unsigned int lod)
{
	return &m_aSkinMeshes[lod];
}

TDImp::TSkeleton* TDImp::GetSkeleton()
{
	return m_pSkeleton;
}

TNodeList<TDBase::TSequence>* TDImp::GetSequenceSet()
{
	return &m_oSequences;
}

TVector3 TDImp::GetBoundingCenter()
{
	return m_oBoundingCenter;
}

void TDImp::SetBoundingCenter(float x, float y, float z)
{
	m_oBoundingCenter = TVector3(x, y, z);
}

float TDImp::GetBoundingRadius()
{
	return m_fBoundingRadius;
}

void TDImp::SetBoundingRadius(float radius)
{
	m_fBoundingRadius = radius;
}

unsigned int TDImp::GetManualCount() const
{
	return m_uiManualCount;
}

unsigned int* TDImp::GetManualRemapTable()
{
	return m_puiManualRemapTable;
}

unsigned int* TDImp::GetManualRemapTableInverse()
{
	return m_puiManualRemapTableInverse;
}

void TDImp::BoneSpaceTransform(TBone* bone, TVector3& vertex, TAABox& box, bool& started)
{
	TQuaternion rotation;
	TVector3 translation;
	bone->GetPoseC(rotation, translation);
	TVector3 position;
	TQuaternion::RotateVector(position, rotation, vertex);
	position.Add(translation);
	TAABox point(position, TVector3::VEC_ZERO);
	if (started)
		box.BoxUnion(&point, 1);
	else
		box = point;
}

bool TDImp::ComputeBoneBox(TDImp*, TBone*, bool boneNumbers)
{
	struct BoneBox
	{
		TBone* pBone;
		TAABox oBox;
		bool bStarted;
	};
	std::vector<BoneBox> boxes;
	TNodeList<TBone>& bones = *m_pSkeleton->GetBoneList();
	for (TBone* bone = bones.Begin(); bone != bones.End(); bone = bone->Next())
		boxes.push_back({bone, TAABox(TVector3::VEC_ZERO, TVector3::VEC_ZERO), false});

	for (TNodeList<TSkinMesh>& meshes : m_aSkinMeshes)
	{
		for (TSkinMesh* mesh = meshes.Begin(); mesh != meshes.End(); mesh = mesh->Next())
		{
			TNodeList<TSubMesh>& subMeshes = *mesh->GetSubMeshList();
			for (TSubMesh* subMesh = subMeshes.Begin(); subMesh != subMeshes.End(); subMesh = subMesh->Next())
			{
				const auto* data = reinterpret_cast<const unsigned char*>(subMesh->m_pVertices);
				for (unsigned int i = 0; i < subMesh->m_uiNumVertices; ++i)
				{
					BoneNumberVertex vertex = {{}, {0, 1, 2, 3}};
					const std::size_t size = boneNumbers ? sizeof(vertex) : sizeof(vertex.oVertex);
					std::memcpy(&vertex, data + i * size, size);
					TVector3 position(vertex.oVertex.afPosition[0], vertex.oVertex.afPosition[1],
					                  vertex.oVertex.afPosition[2]);
					for (unsigned int j = 0; j < BONES_PER_VERTEX; ++j)
					{
						if (!(vertex.oVertex.afWeights[j] > 0.0f) || vertex.auiBones[j] >= subMesh->m_uiNumBones)
							continue;
						const unsigned int bone = subMesh->m_puiBones[vertex.auiBones[j]];
						if (bone >= boxes.size())
							continue;
						// The original only keeps the last vertex.
						bool started = false;
						TAABox parts[2] = {boxes[bone].oBox, boxes[bone].oBox};
						BoneSpaceTransform(boxes[bone].pBone, position, parts[1], started);
						if (boxes[bone].bStarted)
							boxes[bone].oBox.BoxUnion(parts, 2);
						else
							boxes[bone].oBox = parts[1];
						boxes[bone].bStarted = true;
					}
				}
			}
		}
	}

	for (const BoneBox& box : boxes)
	{
		TQuaternion rotation;
		TVector3 position;
		box.pBone->GetPoseC(rotation, position);
		const TVector3& centre = box.oBox.GetCentre();
		const TVector3& bounds = box.oBox.GetBounds();
		TDebug_Message(TDebug::MSGLEVEL_0,
		               "Bone=[%s], Pos[%3.2f,%3.2f,%3.2f] Q[%3.2f,%3.2f,%3.2f,%3.2f]\n"
		               "Centre[%3.2f,%3.2f,%3.2f] Bound[%3.2f,%3.2f,%3.2f] [%s]\n\n",
		               box.pBone->GetName(), position.x, position.y, position.z, rotation.x, rotation.y, rotation.z,
		               rotation.w, centre.x, centre.y, centre.z, bounds.x, bounds.y, bounds.z,
		               box.bStarted ? "Vertices" : "No Vertices");
	}
	return true;
}

bool TDImp::ImportMeshSet(unsigned int& numMeshes, unsigned int& numMoreMeshes, TDImp* import)
{
	if (import == nullptr)
		return false;
	TFile* file = import->m_pFile;
	const BLOCK block = ReadBlock(file);
	if (block != BLOCK_MESHSET && block != BLOCK_MESHSET2)
		return false;
	m_oBoundingCenter = TVector3::VEC_ZERO;
	if (block == BLOCK_MESHSET2 && !Read(file, m_oBoundingCenter))
		return false;
	return Read(file, m_fBoundingRadius) && Read(file, numMeshes) && Read(file, numMoreMeshes);
}

bool TDImp::ImportSequenceSet(TNodeList<TSequence>& sequences, TDImp* import)
{
	unsigned int count;
	if (import == nullptr || ReadBlock(import->m_pFile) != BLOCK_SEQUENCESET || !Read(import->m_pFile, count))
		return false;
	for (unsigned int i = 0; i < count; ++i)
	{
		auto* sequence = new TSequence();
		if (!ImportSequence(*sequence, import))
		{
			delete sequence;
			return false;
		}
		sequences.InsertTail(sequence);
	}
	return true;
}

bool TDImp::ImportSequence(TSequence& sequence, TDImp* import)
{
	if (import == nullptr)
		return false;
	TFile* file = import->m_pFile;
	const BLOCK block = ReadBlock(file);
	if (block != BLOCK_SEQUENCE && block != BLOCK_SEQUENCE1 && block != BLOCK_SEQUENCE2)
		return false;
	char name[NAME_SIZE];
	unsigned short flags = 0;
	unsigned int count;
	float length;
	if (!ReadName(file, name) || (block == BLOCK_SEQUENCE2 && !Read(file, flags)) || !Read(file, count))
		return false;
	if (block != BLOCK_SEQUENCE)
	{
		if (!Read(file, length))
			return false;
		SetSequenceLength(length);
	}
	sequence.SetFlag(flags);
	sequence.SetNumKeySeqs(count);
	sequence.SetSeqName(name);
	for (unsigned int i = 0; i < count; ++i)
	{
		auto* keys = new TKeySequence();
		if (!ImportKeySequence(*keys, import))
		{
			delete keys;
			return false;
		}
		sequence.GetKeySeqs().InsertTail(keys);
	}
	return true;
}

bool TDImp::ImportKeySequence(TKeySequence& keys, TDImp* import)
{
	if (import == nullptr)
		return false;
	TFile* file = import->m_pFile;
	const BLOCK block = ReadBlock(file);
	if (block != BLOCK_KEYSEQUENCE && block != BLOCK_KEYSEQUENCE1 && block != BLOCK_KEYSEQUENCE2)
		return false;
	char name[NAME_SIZE];
	unsigned int count;
	unsigned char locked;
	tag_TShortVector3 translation; // of the keys that only have a rotation
	if (!ReadName(file, name) || !Read(file, count) || !Read(file, locked) ||
	    (block != BLOCK_KEYSEQUENCE && !Read(file, translation)))
		return false;
	keys.SetAssociatedBoneName(name);
	keys.SetNumKeys(count);
	keys.SetLocked(locked != 0);
	if (block == BLOCK_KEYSEQUENCE1)
		SetSeqShortTranslation(translation);

	// The latest format has one block for all keys, the others one for each.
	BLOCK keyBlock = BLOCK_NONE;
	if (block == BLOCK_KEYSEQUENCE2)
	{
		keyBlock = ReadBlock(file);
		if (keyBlock != BLOCK_KEYS && keyBlock != BLOCK_KEYS_ROTATION)
			return false;
	}
	for (unsigned int i = 0; i < count; ++i)
	{
		auto* key = new TKeyFrame();
		const bool read = block == BLOCK_KEYSEQUENCE2
		                      ? ReadPackedKey(file, GetSequenceLength(),
		                                      keyBlock == BLOCK_KEYS_ROTATION ? &translation : nullptr, *key)
		                      : ImportKey(*key, import);
		if (!read)
		{
			delete key;
			return false;
		}
		keys.GetKeys().InsertTail(key);
	}
	return true;
}

bool TDImp::ImportKey(TKeyFrame& key, TDImp* import)
{
	if (import == nullptr)
		return false;
	TFile* file = import->m_pFile;
	switch (ReadBlock(file))
	{
	case BLOCK_KEY:
	{
		float time;
		TQuaternion rotation;
		TVector4 translation;
		if (!Read(file, time) || !Read(file, rotation) || !Read(file, &translation, 3 * sizeof(float)))
			return false;
		translation.w = 1.0f;
		key.Set(time, rotation, translation);
		return true;
	}
	case BLOCK_KEY1:
		return ReadPackedKey(file, GetSequenceLength(), nullptr, key);
	case BLOCK_KEY_ROTATION:
		return ReadPackedKey(file, GetSequenceLength(), GetSeqShortTranslation(), key);
	default:
		return false;
	}
}

float TDImp::GetSequenceLength()
{
	return m_fSequenceLength;
}

void TDImp::SetSequenceLength(float length)
{
	m_fSequenceLength = length;
}

tag_TShortVector3* TDImp::GetSeqShortTranslation()
{
	return &m_oSeqShortTranslation;
}

void TDImp::SetSeqShortTranslation(tag_TShortVector3& translation)
{
	m_oSeqShortTranslation = translation;
}

void TDImp::MarkMeshSet()
{
	constexpr float MAX = std::numeric_limits<float>::max();

	// The bones that move in any sequence.
	std::vector<const char*> moving;
	const auto isMoving = [&moving](const char* bone)
	{ return std::any_of(moving.begin(), moving.end(), [bone](const char* name) { return EqualNames(name, bone); }); };
	for (TSequence* sequence = m_oSequences.Begin(); sequence != m_oSequences.End(); sequence = sequence->Next())
	{
		TNodeList<TKeySequence>& keySequences = sequence->GetKeySeqs();
		for (TKeySequence* keys = keySequences.Begin(); keys != keySequences.End(); keys = keys->Next())
		{
			// The first key doesn't count for the range.
			TVector4 low(MAX, MAX, MAX, 1.0f);
			TVector4 high(-MAX, -MAX, -MAX, 1.0f);
			const TKeyFrame* end = keys->GetKeys().End();
			for (TKeyFrame* key = keys->GetKeys().Begin(); key != end && key->Next() != end; key = key->Next())
			{
				const TVector4& position = key->Next()->GetTranslation();
				low.x = std::min(low.x, position.x);
				low.y = std::min(low.y, position.y);
				low.z = std::min(low.z, position.z);
				high.x = std::max(high.x, position.x);
				high.y = std::max(high.y, position.y);
				high.z = std::max(high.z, position.z);
				if ((position - key->GetTranslation()).Magnitude() > s_fDeltaTransEpsilon ||
				    (high - low).Magnitude() > s_fDeltaTransDeviation)
				{
					if (!isMoving(keys->GetAssociatedBoneName()))
						moving.push_back(keys->GetAssociatedBoneName());
					break;
				}
			}
		}
	}

	for (TSequence* sequence = m_oSequences.Begin(); sequence != m_oSequences.End(); sequence = sequence->Next())
	{
		TNodeList<TKeySequence>& keySequences = sequence->GetKeySeqs();
		for (TKeySequence* keys = keySequences.Begin(); keys != keySequences.End(); keys = keys->Next())
			keys->TranslateAnimating(isMoving(keys->GetAssociatedBoneName()));
	}
}

void TDImp::BoneRemap()
{
	TNodeList<TBone>& bones = *m_pSkeleton->GetBoneList();

	// Renames the bones of all sub meshes.
	const auto remapSubMeshes = [this](const std::vector<unsigned int>& remap)
	{
		for (TNodeList<TSkinMesh>& meshes : m_aSkinMeshes)
		{
			for (TSkinMesh* mesh = meshes.Begin(); mesh != meshes.End(); mesh = mesh->Next())
			{
				TNodeList<TSubMesh>& subMeshes = *mesh->GetSubMeshList();
				for (TSubMesh* subMesh = subMeshes.Begin(); subMesh != subMeshes.End(); subMesh = subMesh->Next())
				{
					for (unsigned int i = 0; i < subMesh->m_uiNumBones; ++i)
					{
						unsigned int& bone = subMesh->m_puiBones[i];
						bone = bone < remap.size() ? remap[bone] : NO_BONE;
					}
				}
			}
		}
	};
	const auto findParent = [&bones](TBone* child) -> TBone*
	{
		for (TBone* bone = bones.Begin(); bone != child; bone = bone->Next())
		{
			if (EqualNames(bone->GetName(), child->GetParentName()))
				return bone;
		}
		return nullptr;
	};

	// The bad bones give their vertices to their parents.
	std::vector<unsigned int> remap;
	unsigned int numBones = 0;
	for (TBone* bone = bones.Begin(); bone != bones.End(); bone = bone->Next())
	{
		bone->SetIndex(static_cast<unsigned int>(remap.size()));
		if (bone->IsBadBone())
		{
			TBone* parent = findParent(bone);
			remap.push_back(parent != nullptr ? remap[parent->GetIndex()] : NO_BONE);
		}
		else
		{
			remap.push_back(numBones++);
		}
	}
	remapSubMeshes(remap);
	for (TBone *bone = bones.Begin(), *next; bone != bones.End(); bone = next)
	{
		next = bone->Next();
		if (bone->IsBadBone())
		{
			bones.Remove(bone);
			delete bone;
		}
	}
	BuildImpParentChildHierarchy();

	// So do the manual bones, whose keys aren't needed.
	remap.clear();
	std::vector<TBone*> manualBones;
	for (TBone* bone = bones.Begin(); bone != bones.End(); bone = bone->Next())
	{
		const auto index = static_cast<unsigned int>(remap.size());
		bone->SetIndex(index);
		bone->SetIndex2(index);
		TVector4 translation;
		TQuaternion rotation;
		if (bone->ComputeManualAndHook(this, translation, rotation))
		{
			if (bone->IsBadBoneName() || IsManualRestricted(bone))
			{
				bone->SetManual(false);
			}
			else
			{
				if (!bone->IsPathHook())
					CollapseSequences(bone, translation, rotation);
				if (TBone* parent = findParent(bone))
					bone->SetIndex2(parent->GetIndex2());
				manualBones.push_back(bone);
			}
		}
		remap.push_back(bone->GetIndex2());
	}
	ReorderAllKeySeqs(); // still in the order of the file

	m_uiManualCount = static_cast<unsigned int>(manualBones.size());
	for (TBone* bone : manualBones)
	{
		bones.Remove(bone);
		bones.InsertTail(bone);
	}
	tfree(m_puiManualRemapTable);
	tfree(m_puiManualRemapTableInverse);
	const auto tableSize = static_cast<int>(numBones * sizeof(unsigned int));
	m_puiManualRemapTable = static_cast<unsigned int*>(Allocate(tableSize));
	m_puiManualRemapTableInverse = static_cast<unsigned int*>(Allocate(tableSize));
	unsigned int place = 0;
	for (TBone* bone = bones.Begin(); bone != bones.End(); bone = bone->Next(), ++place)
	{
		m_puiManualRemapTable[place] = bone->GetIndex();
		m_puiManualRemapTableInverse[bone->GetIndex()] = place;
	}
	for (unsigned int& bone : remap)
		bone = m_puiManualRemapTableInverse[bone];
	remapSubMeshes(remap);
}

void TDImp::BuildImpParentChildHierarchy()
{
	TNodeList<TBone>& bones = *m_pSkeleton->GetBoneList();
	for (TBone* bone = bones.Begin(); bone != bones.End(); bone = bone->Next())
	{
		bone->SetHasChildren(false);
		for (TBone* child = bones.Begin(); child != bones.End(); child = child->Next())
		{
			if (EqualNames(bone->GetName(), child->GetParentName()))
			{
				bone->SetHasChildren(true);
				child->SetParent(bone);
				break;
			}
		}
		// Like the original, which only tells the first child, and forgets the parent of bones without children.
		if (!bone->HasChildren())
			bone->SetParent(nullptr);
	}
}

void TDImp::ComposeHierarchy()
{
	TNodeList<TBone>& bones = *m_pSkeleton->GetBoneList();
	for (TBone* bone = bones.Begin(); bone != bones.End(); bone = bone->Next())
		bone->ComposeWithParent();
}

void TDImp::CollapseSequences(TBone* bone, TVector4& translation, TQuaternion& rotation)
{
	bone->SetPose(rotation, translation);
	for (TSequence* sequence = m_oSequences.Begin(); sequence != m_oSequences.End(); sequence = sequence->Next())
	{
		TKeySequence* keySequence = FindKeySequence(*sequence, bone->GetName());
		if (keySequence == nullptr)
			continue;
		// The original skips every other key, and goes on from the start after deleting the last one. A few can be
		// left.
		TNodeList<TKeyFrame>& keys = keySequence->GetKeys();
		for (TKeyFrame* key = keys.Begin(); key != keys.End();)
		{
			TKeyFrame* next = key->Next();
			keys.Remove(key);
			delete key;
			key = next != keys.End() ? next->Next() : keys.Begin();
		}
		keySequence->SetNumKeys(0);
	}
}

void TDImp::ReorderAllKeySeqs()
{
	TNodeList<TBone>& bones = *m_pSkeleton->GetBoneList();
	for (TSequence* sequence = m_oSequences.Begin(); sequence != m_oSequences.End(); sequence = sequence->Next())
	{
		// One for each bone, in the same order.
		std::vector<TKeySequence*> ordered;
		TNodeList<TKeySequence>& keySequences = sequence->GetKeySeqs();
		for (TBone* bone = bones.Begin(); bone != bones.End(); bone = bone->Next())
		{
			TKeySequence* keys = FindKeySequence(*sequence, bone->GetName());
			if (keys != nullptr)
			{
				keySequences.Remove(keys);
			}
			else
			{
				keys = new TKeySequence();
				keys->SetAssociatedBoneName(bone->GetName());
				TQuaternion rotation;
				TVector4 translation;
				bone->GetPose(rotation, translation);
				auto* key = new TKeyFrame();
				key->Set(0.0f, rotation, translation);
				keys->GetKeys().InsertTail(key);
			}
			keys->SetNumKeys(static_cast<unsigned int>(keys->GetKeys().Count()));
			ordered.push_back(keys);
		}
		keySequences.DeleteAll();
		for (TKeySequence* keys : ordered)
			keySequences.InsertTail(keys);
	}
}

bool TDImp::IsManualRestricted(TBone* bone)
{
	return bone->HasChildren();
}

} // namespace Toshi
