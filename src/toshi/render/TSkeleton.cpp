#include "toshi/render/TSkeleton.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TDImp.h"
#include "toshi/render/TSkeletonInstance.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

using namespace Toshi;

namespace
{

// The skeleton in a `.tmd` file, up to its bones.
struct FileSkeleton
{
	std::int32_t iSize;
	std::int16_t iBoneCount;
	std::int16_t iManualBoneCount;
	std::int16_t iSequenceCount;
	std::int16_t iAnimationMaxCount;
	std::int16_t iInstanceCount;
	std::int16_t iPadding;
	std::uint32_t auiLibrary[10]; // empty
	std::uint32_t uiBones;
	std::uint32_t uiSequences;
};
static_assert(sizeof(FileSkeleton) == 0x40);

// Copies parts of the file, as long as they are inside it.
class FileReader
{
public:
	FileReader(const unsigned char* data, int size, std::uint32_t base) : m_pData(data), m_iSize(size), m_uiBase(base)
	{
	}

	bool Read(std::uint32_t pointer, void* target, std::size_t bytes) const
	{
		const std::uint32_t offset = pointer - m_uiBase;
		if (offset > static_cast<std::size_t>(m_iSize) || bytes > static_cast<std::size_t>(m_iSize) - offset)
			return false;
		if (bytes != 0)
			std::memcpy(target, m_pData + offset, bytes);
		return true;
	}

private:
	const unsigned char* m_pData;
	int m_iSize;
	std::uint32_t m_uiBase;
};

struct SequenceBonePart
{
	std::uint16_t auiHeader[2];
	std::vector<TAnimationTQKey> aKeys;
};

std::size_t RoundUp(std::size_t value, std::size_t alignment)
{
	return (value + alignment - 1) / alignment * alignment;
}

} // namespace

namespace jpog
{

TSkeleton* SkeletonLoader::Load(const unsigned char* data, int size, unsigned int base, int numT, int numQ)
{
	const FileReader file(data, size, base);
	FileSkeleton header;
	if (!file.Read(base, &header, sizeof(header)) || header.iBoneCount < 0 || header.iManualBoneCount < 0 ||
	    header.iManualBoneCount > header.iBoneCount || header.iBoneCount > TSkeleton::MAX_BONES ||
	    header.iSequenceCount < 0 || header.iAnimationMaxCount < 0)
		return nullptr;
	const auto numBones = static_cast<std::size_t>(header.iBoneCount);
	const auto numSequences = static_cast<std::size_t>(header.iSequenceCount);
	const std::size_t numAutoBones = numBones - static_cast<std::size_t>(header.iManualBoneCount);

	std::vector<TSkeletonBone> bones(numBones);
	for (std::size_t i = 0; i < numBones; ++i)
	{
		const auto pointer = static_cast<std::uint32_t>(header.uiBones + i * sizeof(TSkeletonBone));
		if (!file.Read(pointer, &bones[i], sizeof(TSkeletonBone)) || bones[i].GetParent() < -1 ||
		    bones[i].GetParent() >= static_cast<int>(i))
			return nullptr;
	}

	// The sequences, and the size of everything in memory.
	std::size_t bytes = sizeof(TSkeleton) + numBones * sizeof(TSkeletonBone);
	const std::size_t sequencesOffset = bytes = RoundUp(bytes, alignof(TSkeletonSequence*));
	bytes += numSequences * sizeof(TSkeletonSequence*);
	std::vector<TSkeletonSequence> sequences(numSequences);
	std::vector<SequenceBonePart> parts(numSequences * numBones);
	for (std::size_t i = 0; i < numSequences; ++i)
	{
		std::uint32_t pointer;
		if (!file.Read(static_cast<std::uint32_t>(header.uiSequences + i * sizeof(pointer)), &pointer,
		               sizeof(pointer)) ||
		    !file.Read(pointer, &sequences[i], sizeof(TSkeletonSequence)))
			return nullptr;
		bytes = RoundUp(bytes, alignof(TSkeletonSequenceBone*));
		bytes += sizeof(TSkeletonSequence) + numBones * sizeof(TSkeletonSequenceBone*);
		for (std::size_t j = 0; j < numBones; ++j)
		{
			SequenceBonePart& part = parts[i * numBones + j];
			std::uint32_t bone;
			if (!file.Read(static_cast<std::uint32_t>(pointer + sizeof(TSkeletonSequence) + j * sizeof(bone)), &bone,
			               sizeof(bone)) ||
			    !file.Read(bone, part.auiHeader, sizeof(part.auiHeader)))
				return nullptr;
			part.aKeys.resize(part.auiHeader[1]);
			const std::size_t keyBytes = part.aKeys.size() * sizeof(TAnimationTQKey);
			if (!file.Read(static_cast<std::uint32_t>(bone + sizeof(part.auiHeader)), part.aKeys.data(), keyBytes) ||
			    (j < numAutoBones && part.aKeys.empty()))
				return nullptr;
			for (const TAnimationTQKey& key : part.aKeys)
			{
				if (key.uiQuaternion >= numQ ||
				    ((part.auiHeader[0] & TSkeletonSequenceBone::FLAG_TRANSLATE) != 0 && key.uiTranslate >= numT))
					return nullptr;
			}
			bytes += sizeof(TSkeletonSequenceBone) + keyBytes;
		}
	}

	auto* memory = static_cast<unsigned char*>(tmalloc(static_cast<int>(bytes), nullptr, -1));
	if (memory == nullptr)
		return nullptr;
	auto* skeleton = new (memory) TSkeleton();
	skeleton->m_iSize = static_cast<int>(bytes);
	skeleton->m_iBoneCount = header.iBoneCount;
	skeleton->m_iManualBoneCount = header.iManualBoneCount;
	skeleton->m_iSequenceCount = header.iSequenceCount;
	skeleton->m_iAnimationMaxCount = header.iAnimationMaxCount;
	skeleton->m_pBones = reinterpret_cast<TSkeletonBone*>(memory + sizeof(TSkeleton));
	for (std::size_t i = 0; i < numBones; ++i)
		new (&skeleton->m_pBones[i]) TSkeletonBone(bones[i]);
	skeleton->m_apSequences = reinterpret_cast<TSkeletonSequence**>(memory + sequencesOffset);
	std::size_t offset = sequencesOffset + numSequences * sizeof(TSkeletonSequence*);
	for (std::size_t i = 0; i < numSequences; ++i)
	{
		offset = RoundUp(offset, alignof(TSkeletonSequenceBone*));
		auto* sequence = new (memory + offset) TSkeletonSequence(sequences[i]);
		skeleton->m_apSequences[i] = sequence;
		offset += sizeof(TSkeletonSequence) + numBones * sizeof(TSkeletonSequenceBone*);
		for (std::size_t j = 0; j < numBones; ++j)
		{
			const SequenceBonePart& part = parts[i * numBones + j];
			auto* bone = new (memory + offset) TSkeletonSequenceBone();
			sequence->GetBones()[j] = bone;
			bone->m_uiFlags = part.auiHeader[0];
			bone->m_uiKeyCount = part.auiHeader[1];
			offset += sizeof(TSkeletonSequenceBone);
			const std::size_t keyBytes = part.aKeys.size() * sizeof(TAnimationTQKey);
			if (keyBytes != 0)
				std::memcpy(memory + offset, part.aKeys.data(), keyBytes);
			offset += keyBytes;
		}
	}
	return skeleton;
}

} // namespace jpog

namespace Toshi
{

// --- TSkeletonSequenceBone ---

TSkeletonSequenceBone& TSkeletonSequenceBone::operator=(const TSkeletonSequenceBone& other) = default;

bool TSkeletonSequenceBone::IsTranslateAnimating()
{
	return (m_uiFlags & FLAG_TRANSLATE) != 0;
}

bool TSkeletonSequenceBone::IsLocked()
{
	return (m_uiFlags & FLAG_LOCKED) != 0;
}

unsigned short TSkeletonSequenceBone::GetKeyCount()
{
	return m_uiKeyCount;
}

TAnimationTQKey& TSkeletonSequenceBone::GetKey(unsigned short index)
{
	return reinterpret_cast<TAnimationTQKey*>(this + 1)[index];
}

float TSkeletonSequenceBone::GetKeyPair(float time, unsigned short& hint, unsigned int& from, unsigned int& to)
{
	const auto* keys = reinterpret_cast<const TAnimationTQKey*>(this + 1);
	// The original reads on without keys; nothing uses its result then.
	if (m_uiKeyCount == 0 || !(time > keys[0].fTime))
	{
		hint = 0;
		from = 0;
		to = 0;
		return 0.0f;
	}
	if (time >= keys[m_uiKeyCount - 1].fTime)
	{
		hint = static_cast<unsigned short>(m_uiKeyCount - 1);
		from = hint;
		to = hint;
		return 0.0f;
	}

	unsigned int key = hint;
	if (keys[key].fTime == time)
	{
		from = key;
		to = key;
		return 0.0f;
	}
	if (keys[key].fTime < time)
	{
		while (time >= keys[key + 1].fTime)
			++key;
		hint = static_cast<unsigned short>(key);
		from = key;
		to = key + 1;
	}
	else
	{
		while (time <= keys[key - 1].fTime)
			--key;
		hint = static_cast<unsigned short>(key);
		from = key - 1;
		to = key;
	}
	return (time - keys[from].fTime) / (keys[to].fTime - keys[from].fTime);
}

void TSkeletonSequenceBone::IntraBlend(TKeyframeLibraryInstance* library, float t, unsigned int& from, unsigned int& to,
                                       TQuaternion& quaternion, TVector4& translate)
{
	const TAnimationTQKey& fromKey = GetKey(static_cast<unsigned short>(from));
	const TAnimationTQKey& toKey = GetKey(static_cast<unsigned short>(to));
	quaternion.Slerp(library->GetQ(fromKey.uiQuaternion)->Get(), library->GetQ(toKey.uiQuaternion)->Get(), t);
	if (IsTranslateAnimating())
		translate.Lerp3(library->GetT(fromKey.uiTranslate)->Get(), library->GetT(toKey.uiTranslate)->Get(), t);
}

// --- TSkeletonSequence ---

TSkeletonSequence& TSkeletonSequence::operator=(const TSkeletonSequence& other) = default;

ResourceName& TSkeletonSequence::GetResourceName()
{
	return m_oName;
}

unsigned short TSkeletonSequence::GetFlags()
{
	return m_uiFlags;
}

bool TSkeletonSequence::IsOverlay()
{
	return (m_uiFlags & FLAG_OVERLAY) != 0;
}

TSkeletonSequence::LOOPMODE TSkeletonSequence::GetLoopMode()
{
	return m_eLoopMode;
}

bool TSkeletonSequence::IsLooping()
{
	return m_eLoopMode == LOOPMODE_LOOP;
}

unsigned int TSkeletonSequence::GetUsedBoneCount()
{
	return m_uiUsedBoneCount;
}

float TSkeletonSequence::GetLength()
{
	return m_fLength;
}

TSkeletonSequenceBone** TSkeletonSequence::GetBones()
{
	return reinterpret_cast<TSkeletonSequenceBone**>(this + 1);
}

TSkeletonSequenceBone* TSkeletonSequence::GetBone(int index)
{
	return GetBones()[index];
}

// --- TSkeletonBone ---

TSkeletonBone::TSkeletonBone()
{
}

TSkeletonBone::TSkeletonBone(const TSkeletonBone& other) = default;
TSkeletonBone& TSkeletonBone::operator=(const TSkeletonBone& other) = default;

ResourceName& TSkeletonBone::GetResourceName()
{
	return m_oName;
}

short TSkeletonBone::GetParent()
{
	return m_iParent;
}

unsigned short TSkeletonBone::GetFlags()
{
	return m_uiFlags;
}

bool TSkeletonBone::IsRoot()
{
	return m_iParent == -1;
}

bool TSkeletonBone::IsManual()
{
	return (m_uiFlags & FLAG_MANUAL) != 0;
}

// --- TSkeleton ---

TSkeleton::TSkeleton()
    : m_iSize(0), m_iBoneCount(0), m_iManualBoneCount(0), m_iSequenceCount(0), m_iAnimationMaxCount(0),
      m_iInstanceCount(0), m_pBones(nullptr), m_apSequences(nullptr)
{
}

TSkeleton::~TSkeleton() = default;
TSkeleton& TSkeleton::operator=(const TSkeleton& other) = default;

bool TSkeleton::Create(unsigned int base)
{
	if constexpr (sizeof(void*) != sizeof(std::uint32_t))
	{
		return false;
	}
	else
	{
		const auto relocate = [this, base](auto*& pointer)
		{
			std::uint32_t address;
			std::memcpy(&address, &pointer, sizeof(address));
			void* target = reinterpret_cast<unsigned char*>(this) + (address - base);
			std::memcpy(&pointer, &target, sizeof(address));
		};
		relocate(m_pBones);
		relocate(m_apSequences);
		for (int i = 0; i < m_iSequenceCount; ++i)
		{
			relocate(m_apSequences[i]);
			for (int j = 0; j < m_iBoneCount; ++j)
				relocate(m_apSequences[i]->GetBones()[j]);
		}
		return true;
	}
}

TSkeleton* TSkeleton::Create(TDImp* import, unsigned int alignment)
{
	TDImp::TSkeleton* importSkeleton = import->GetSkeleton();
	if (importSkeleton == nullptr)
		return nullptr;
	TNodeList<TDImp::TBone>& bones = *importSkeleton->GetBoneList();
	TNodeList<TDBase::TSequence>& sequences = *import->GetSequenceSet();
	const auto numBones = static_cast<std::size_t>(bones.Count());
	const auto numSequences = static_cast<std::size_t>(sequences.Count());
	const std::size_t sequenceHeader = sizeof(TSkeletonSequence) + numBones * sizeof(TSkeletonSequenceBone*);
	const auto sequenceSize = [&](TDBase::TSequence& sequence)
	{
		std::size_t bytes = sequenceHeader + numBones * sizeof(TSkeletonSequenceBone);
		TNodeList<TDBase::TKeySequence>& keySequences = sequence.GetKeySeqs();
		for (TDBase::TKeySequence* keys = keySequences.Begin(); keys != keySequences.End(); keys = keys->Next())
			bytes += static_cast<std::size_t>(keys->GetKeys().Count()) * sizeof(TAnimationTQKey);
		return RoundUp(bytes, alignof(TSkeletonSequenceBone*));
	};

	int numT = 0;
	int numQ = 0;
	std::size_t bytes = numBones * sizeof(TSkeletonBone) + numSequences * sizeof(TSkeletonSequence*);
	for (TDBase::TSequence* sequence = sequences.Begin(); sequence != sequences.End(); sequence = sequence->Next())
	{
		TNodeList<TDBase::TKeySequence>& keySequences = sequence->GetKeySeqs();
		if (keySequences.Count() != bones.Count())
			return nullptr;
		for (TDBase::TKeySequence* keys = keySequences.Begin(); keys != keySequences.End(); keys = keys->Next())
		{
			if (keys->GetKeys().Count() > 0xFFFF)
				return nullptr;
			numQ += keys->GetKeys().Count();
			numT += keys->IsTranslateAnimating() ? keys->GetKeys().Count() : 0;
		}
		bytes += sequenceSize(*sequence);
	}
	bytes += alignment == 0 ? sizeof(TSkeleton) : RoundUp(sizeof(TSkeleton), alignment);

	// The original doesn't reserve memory for the alignment itself, and can write past the end.
	auto* memory = static_cast<unsigned char*>(tmalloc(static_cast<int>(bytes + alignment), nullptr, -1));
	if (memory == nullptr)
		return nullptr;
	std::memset(memory, 0, bytes + alignment);
	auto* skeleton = new (memory) TSkeleton();
	skeleton->m_iSize = static_cast<int>(bytes);
	skeleton->m_iBoneCount = static_cast<short>(numBones);
	skeleton->m_iManualBoneCount = static_cast<short>(import->GetManualCount());
	skeleton->m_iSequenceCount = static_cast<short>(numSequences);
	skeleton->m_iAnimationMaxCount = static_cast<short>(std::min<std::size_t>(numSequences, 8));
	TKeyframeLibrary* library = TKeyframeLibrary::Create("Name", numT, numQ, 0);
	if (library == nullptr)
	{
		tfree(memory);
		return nullptr;
	}
	skeleton->m_oLibrary.Create(library);

	unsigned char* next = memory + sizeof(TSkeleton);
	if (alignment != 0)
		next += (alignment - reinterpret_cast<std::uintptr_t>(next) % alignment) % alignment;
	skeleton->m_pBones = reinterpret_cast<TSkeletonBone*>(next);
	next += numBones * sizeof(TSkeletonBone);
	short index = 0;
	for (TDImp::TBone* source = bones.Begin(); source != bones.End(); source = source->Next(), ++index)
	{
		auto* bone = new (&skeleton->m_pBones[index]) TSkeletonBone();
		const int parent = source->IsRootNode() ? -1 : skeleton->GetBoneID(source->GetParentName(), 0);
		bone->m_iParent = static_cast<short>(parent < index ? parent : -1);
		bone->m_uiFlags = source->IsManual() ? TSkeletonBone::FLAG_MANUAL : 0;
		bone->m_oName.SetName(source->GetName());
		source->GetPose(bone->m_oQuaternion, bone->m_oTranslate);
		TMatrix44 local;
		local.SetFromQuaternion(bone->m_oQuaternion);
		local.SetTranslate(bone->m_oTranslate);
		if (bone->m_iParent == -1)
			bone->m_oTransform = local;
		else
			bone->m_oTransform.Multiply(skeleton->m_pBones[bone->m_iParent].m_oTransform, local);
		bone->m_oTransformInv = bone->m_oTransform;
		bone->m_oTransformInv.InvertOrthogonal();
	}

	skeleton->m_apSequences = reinterpret_cast<TSkeletonSequence**>(next);
	next += numSequences * sizeof(TSkeletonSequence*);
	int nextT = 0;
	int nextQ = 0;
	TSkeletonSequence** nextSequence = skeleton->m_apSequences;
	for (TDBase::TSequence* source = sequences.Begin(); source != sequences.End(); source = source->Next())
	{
		auto* sequence = new (next) TSkeletonSequence();
		*nextSequence++ = sequence;
		sequence->m_oName.SetName(source->GetSeqName());
		sequence->m_uiFlags = 0;
		sequence->m_eLoopMode =
		    source->IsLooping() ? TSkeletonSequence::LOOPMODE_LOOP : TSkeletonSequence::LOOPMODE_ONCE;
		source->GetNumKeySeqs(sequence->m_uiUsedBoneCount);
		sequence->m_fLength = 0.0f;

		unsigned char* boneMemory = next + sequenceHeader;
		next += sequenceSize(*source);
		TNodeList<TDBase::TKeySequence>& keySequences = source->GetKeySeqs();
		for (TDBase::TKeySequence* keys = keySequences.Begin(); keys != keySequences.End(); keys = keys->Next())
		{
			auto* bone = new (boneMemory) TSkeletonSequenceBone();
			const int id = skeleton->GetBoneID(keys->GetAssociatedBoneName(), 0);
			if (id != -1)
				sequence->GetBones()[id] = bone;
			bone->m_uiFlags = keys->IsTranslateAnimating() ? TSkeletonSequenceBone::FLAG_TRANSLATE : 0;
			if (keys->IsLocked())
			{
				bone->m_uiFlags |= TSkeletonSequenceBone::FLAG_LOCKED;
				sequence->m_uiFlags |= TSkeletonSequence::FLAG_OVERLAY;
			}
			bone->m_uiKeyCount = 0;
			for (TDBase::TKeyFrame* key = keys->GetKeys().Begin(); key != keys->GetKeys().End(); key = key->Next())
			{
				TAnimationTQKey& target = bone->GetKey(bone->m_uiKeyCount++);
				target.fTime = key->GetTime();
				target.uiTranslate = 0;
				if (bone->IsTranslateAnimating())
				{
					target.uiTranslate = static_cast<unsigned short>(nextT);
					skeleton->m_oLibrary.GetT(nextT++)->Set(key->GetTranslation());
				}
				target.uiQuaternion = static_cast<unsigned short>(nextQ);
				skeleton->m_oLibrary.GetQ(nextQ++)->Set(key->GetRotation());
				sequence->m_fLength = std::max(sequence->m_fLength, target.fTime);
			}
			boneMemory += sizeof(TSkeletonSequenceBone) + bone->m_uiKeyCount * sizeof(TAnimationTQKey);
		}
		// Two bones with the same name: the second one has no keys.
		if (std::count(sequence->GetBones(), sequence->GetBones() + numBones, nullptr) != 0)
		{
			skeleton->Delete();
			library->Delete();
			return nullptr;
		}
	}
	return skeleton;
}

void TSkeleton::Delete()
{
	m_oLibrary.Destroy();
	tfree(this);
}

TSkeletonInstance* TSkeleton::CreateInstance(bool setBasePose)
{
	const int numBones = GetAutoBoneCount();
	const std::size_t bonesSize = static_cast<std::size_t>(numBones) * sizeof(TSkeletonInstanceBone);
	// The original doesn't align the animations.
	const std::size_t animationSize =
	    RoundUp(sizeof(TAnimation) + static_cast<std::size_t>(numBones) * sizeof(TAnimationBone), alignof(TAnimation));
	const std::size_t animationsOffset = RoundUp(sizeof(TSkeletonInstance) + bonesSize, alignof(TAnimation));
	const std::size_t bytes = animationsOffset + static_cast<std::size_t>(m_iAnimationMaxCount) * animationSize;
	auto* memory = static_cast<unsigned char*>(tmalloc(static_cast<int>(bytes), nullptr, -1));
	if (memory == nullptr)
		return nullptr;

	auto* instance = new (memory) TSkeletonInstance();
	instance->m_uiSize = static_cast<unsigned int>(bytes);
	instance->m_pSkeleton = this;
	instance->m_pBones = reinterpret_cast<TSkeletonInstanceBone*>(memory + sizeof(TSkeletonInstance));
	for (int i = 0; i < numBones; ++i)
		new (&instance->m_pBones[i]) TSkeletonInstanceBone();
	instance->m_pAnimations = reinterpret_cast<TAnimation*>(memory + animationsOffset);
	for (int i = 0; i < m_iAnimationMaxCount; ++i)
	{
		auto* animation = new (memory + animationsOffset + static_cast<std::size_t>(i) * animationSize) TAnimation();
		instance->m_oFreeAnimations.InsertHead(animation);
	}
	if (setBasePose)
		instance->SetStateFromBasePose();
	++m_iInstanceCount;
	return instance;
}

int TSkeleton::GetSize()
{
	return m_iSize;
}

short TSkeleton::GetBoneCount()
{
	return m_iBoneCount;
}

short TSkeleton::GetAutoBoneCount()
{
	return static_cast<short>(m_iBoneCount - m_iManualBoneCount);
}

short TSkeleton::GetManualBoneCount()
{
	return m_iManualBoneCount;
}

short TSkeleton::GetSequenceCount()
{
	return m_iSequenceCount;
}

short TSkeleton::GetAnimationMaxCount()
{
	return m_iAnimationMaxCount;
}

short TSkeleton::GetInstanceCount()
{
	return m_iInstanceCount;
}

TKeyframeLibraryInstance& TSkeleton::GetKeyLibraryInstance()
{
	return m_oLibrary;
}

TSkeletonBone* TSkeleton::GetBones()
{
	return m_pBones;
}

TSkeletonBone* TSkeleton::GetBone(int index)
{
	return &m_pBones[index];
}

TSkeletonBone* TSkeleton::GetBone(const char* name, int length)
{
	const int index = GetBoneID(name, length);
	return index < 0 ? nullptr : GetBone(index);
}

int TSkeleton::GetBoneID(const char* name, int length)
{
	if (length == 0)
		length = TSystem::StringLength(name);
	for (int i = 0; i < m_iBoneCount; ++i)
	{
		if (m_pBones[i].m_oName.Compare(name, length))
			return i;
	}
	return -1;
}

TSkeletonSequence** TSkeleton::GetSequences()
{
	return m_apSequences;
}

TSkeletonSequence* TSkeleton::GetSequence(int index)
{
	return m_apSequences[index];
}

TSkeletonSequence* TSkeleton::GetSequence(const char* name, int length)
{
	const int index = GetSequenceID(name, length);
	return index < 0 ? nullptr : GetSequence(index);
}

int TSkeleton::GetSequenceID(const char* name, int length)
{
	if (length == 0)
		length = TSystem::StringLength(name);
	for (int i = 0; i < m_iSequenceCount; ++i)
	{
		if (m_apSequences[i]->GetResourceName().Compare(name, length))
			return i;
	}
	return -1;
}

void TSkeleton::GetBoneTransform(int bone, int sequence, float time, TMatrix44& transform)
{
	const int parent = m_pBones[bone].m_iParent;
	if (parent == -1)
	{
		GetBoneTransformLocal(bone, sequence, time, 0, transform);
		return;
	}
	TMatrix44 parentTransform;
	TMatrix44 localTransform;
	GetBoneTransform(parent, sequence, time, parentTransform);
	GetBoneTransformLocal(bone, sequence, time, 0, localTransform);
	transform.Multiply(parentTransform, localTransform);
}

unsigned short TSkeleton::GetBoneTransformLocal(int bone, int sequence, float time, unsigned short hint,
                                                TMatrix44& transform)
{
	const TSkeletonBone& basePose = m_pBones[bone];
	TSkeletonSequenceBone* sequenceBone = m_apSequences[sequence]->GetBone(bone);
	unsigned int from;
	unsigned int to;
	const float t = sequenceBone->GetKeyPair(time, hint, from, to);
	if (sequenceBone->GetKeyCount() == 0)
	{
		transform.SetFromQuaternion(basePose.m_oQuaternion);
		transform.SetTranslate(basePose.m_oTranslate);
		return hint;
	}
	TQuaternion quaternion;
	TVector4 translate(basePose.m_oTranslate.x, basePose.m_oTranslate.y, basePose.m_oTranslate.z, 1.0f);
	sequenceBone->IntraBlend(&m_oLibrary, t, from, to, quaternion, translate);
	transform.SetFromQuaternion(quaternion);
	transform.SetTranslate(TVector3(translate.x, translate.y, translate.z));
	return hint;
}

void TSkeleton::DebugDump(bool)
{
}

} // namespace Toshi
