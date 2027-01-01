#include "toshi/render/TSkeletonInstance.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSkeleton.h"

#include <initializer_list>

namespace Toshi
{

namespace
{

// The time within a sequence: repeated, or held at its ends.
float SequenceTime(float time, TSkeletonSequence& sequence, bool isManaged)
{
	const float length = sequence.GetLength();
	if (sequence.IsLooping() && !isManaged)
		return time - static_cast<float>(TMath::FloorToInt(time / length)) * length;
	if (!(time >= 0.0f))
		return 0.0f;
	return time > length ? length : time;
}

TVector3 ToVector3(const TAnimVector& key)
{
	return TVector3(key.x, key.y, key.z);
}

// The rotation and translation between two keys.
struct KeyPose
{
	KeyPose(TSkeletonSequenceBone& bone, TKeyframeLibraryInstance& library, float time, unsigned short& hint)
	{
		unsigned int from;
		unsigned int to;
		m_fT = bone.GetKeyPair(time, hint, from, to);
		const TAnimationTQKey& fromKey = bone.GetKey(static_cast<unsigned short>(from));
		const TAnimationTQKey& toKey = bone.GetKey(static_cast<unsigned short>(to));
		m_pFromQ = library.GetQ(fromKey.uiQuaternion);
		m_pToQ = library.GetQ(toKey.uiQuaternion);
		if (bone.IsTranslateAnimating())
		{
			m_pFromT = library.GetT(fromKey.uiTranslate);
			m_pToT = library.GetT(toKey.uiTranslate);
		}
	}

	void GetQuaternion(TQuaternion& quaternion) const { quaternion.Slerp(m_pFromQ->Get(), m_pToQ->Get(), m_fT); }
	bool HasTranslate() const { return m_pFromT != nullptr; }
	void GetTranslate(TVector3& translate) const { translate.Lerp(ToVector3(*m_pFromT), ToVector3(*m_pToT), m_fT); }

private:
	float m_fT;
	TAnimQuaternion* m_pFromQ;
	TAnimQuaternion* m_pToQ;
	TAnimVector* m_pFromT = nullptr;
	TAnimVector* m_pToT = nullptr;
};

} // namespace

// --- TAnimation and TAnimationBone ---

TAnimationBone& TAnimationBone::operator=(const TAnimationBone& other) = default;

TAnimation::TAnimation()
    : m_pInstance(nullptr), m_iSequence(0), m_uiFlags(0), m_uiUnknown10(0), m_eMode(MODE_BLEND_IN), m_fSpeed(0.0f),
      m_fWeight(0.0f), m_fDestWeight(0.0f), m_fTotalTime(0.0f), m_fSeqTime(0.0f), m_fBlendIn(0.0f), m_fBlendOut(0.0f)
{
}

TAnimation::~TAnimation()
{
	Remove();
}

TAnimation& TAnimation::operator=(const TAnimation& other) = default;

bool TAnimation::IsActive()
{
	return (m_uiFlags & FLAG_ACTIVE) != 0;
}

bool TAnimation::IsManaged()
{
	return (m_uiFlags & FLAG_MANAGED) != 0;
}

bool TAnimation::IsUpdateStateOnRemove()
{
	return (m_uiFlags & FLAG_UPDATE_STATE_ON_REMOVE) != 0;
}

unsigned short TAnimation::GetFlags()
{
	return m_uiFlags;
}

short TAnimation::GetSequence()
{
	return m_iSequence;
}

TSkeletonSequence* TAnimation::GetSequencePtr()
{
	return m_pInstance->GetSkeleton()->GetSequence(m_iSequence);
}

TAnimationBone* TAnimation::GetBones()
{
	return reinterpret_cast<TAnimationBone*>(this + 1);
}

TAnimationBone* TAnimation::GetBone(int index)
{
	return &GetBones()[index];
}

TAnimation::MODE TAnimation::GetMode()
{
	return m_eMode;
}

float TAnimation::GetWeight()
{
	return m_fWeight;
}

float TAnimation::GetDestWeight()
{
	return m_fDestWeight;
}

float TAnimation::GetBlendInSpeed()
{
	return m_fBlendIn;
}

float TAnimation::GetBlendOutSpeed()
{
	return m_fBlendOut;
}

float TAnimation::GetTotalTime()
{
	return m_fTotalTime;
}

float TAnimation::GetSeqTime()
{
	return m_fSeqTime;
}

float TAnimation::GetSpeed()
{
	return m_fSpeed;
}

void TAnimation::SetMode(MODE mode)
{
	m_eMode = mode;
}

float TAnimation::SetSpeed(float speed)
{
	const float old = m_fSpeed;
	m_fSpeed = speed;
	return old;
}

float TAnimation::SetWeight(float weight)
{
	const float old = m_fWeight;
	m_fWeight = weight;
	m_eMode = MODE_ON;
	return old;
}

float TAnimation::SetDestWeight(float weight, float blendIn)
{
	const float old = m_fDestWeight;
	m_fDestWeight = weight;
	m_fBlendIn = blendIn;
	if (blendIn > 0.0f)
	{
		m_eMode = MODE_BLEND_IN;
	}
	else
	{
		m_fWeight = weight;
		m_eMode = MODE_ON;
	}
	return old;
}

float TAnimation::SetTime(float time)
{
	const float old = m_fTotalTime;
	m_fTotalTime = time;
	m_fSeqTime = SequenceTime(time, *GetSequencePtr(), IsManaged());
	m_eMode = MODE_ON;
	return old;
}

bool TAnimation::SetUpdateStateOnRemove(bool enable)
{
	const bool old = IsUpdateStateOnRemove();
	m_uiFlags = static_cast<unsigned short>(enable ? m_uiFlags | FLAG_UPDATE_STATE_ON_REMOVE
	                                               : m_uiFlags & ~FLAG_UPDATE_STATE_ON_REMOVE);
	return old;
}

void TAnimation::ChangeToManaged(float blendOut)
{
	if (!IsActive() || IsManaged())
		return;
	const float length = GetSequencePtr()->GetLength();
	m_uiFlags |= FLAG_MANAGED;
	m_fBlendOut = blendOut;
	m_fSeqTime = m_fSeqTime - static_cast<float>(TMath::FloorToInt(m_fSeqTime / length)) * length;
	m_fTotalTime = m_fSeqTime;
}

void TAnimation::RemoveAnimation(float blendOut)
{
	if (m_pInstance != nullptr)
		m_pInstance->RemoveAnimation(this, blendOut);
}

bool TAnimation::UpdateTime(float deltaTime)
{
	TSkeletonSequence& sequence = *GetSequencePtr();
	m_fTotalTime = deltaTime * m_fSpeed + m_fTotalTime;
	m_fSeqTime = SequenceTime(m_fTotalTime, sequence, IsManaged());

	switch (m_eMode)
	{
	case MODE_BLEND_IN:
		m_fWeight = deltaTime / m_fBlendIn + m_fWeight;
		if (m_fWeight >= m_fDestWeight)
		{
			m_fWeight = m_fDestWeight;
			m_eMode = MODE_ON;
		}
		break;
	case MODE_ON:
		if (IsManaged() && m_fTotalTime >= sequence.GetLength())
			m_eMode = MODE_BLEND_OUT;
		break;
	case MODE_BLEND_OUT:
		m_fWeight = -deltaTime / m_fBlendOut + m_fWeight;
		if (!(m_fWeight > 0.0f))
		{
			const bool stays = IsUpdateStateOnRemove();
			m_pInstance->RemoveAnimation(this, 0.0f);
			return stays;
		}
		break;
	}
	return true;
}

// --- TSkeletonInstanceBone ---

TSkeletonInstanceBone::TSkeletonInstanceBone()
{
}

TSkeletonInstanceBone::TSkeletonInstanceBone(const TSkeletonInstanceBone& other) = default;
TSkeletonInstanceBone& TSkeletonInstanceBone::operator=(const TSkeletonInstanceBone& other) = default;

// --- TSkeletonInstance ---

TSkeletonInstance::TSkeletonInstance()
    : m_uiFlags(0), m_uiSize(0), m_pSkeleton(nullptr), m_uiBaseAnimationCount(0), m_uiOverlayAnimationCount(0),
      m_pBones(nullptr), m_pAnimations(nullptr), m_fTotalWeight(0.0f), m_uiLastTimeFrame(0), m_uiLastStateFrame(0)
{
}

TSkeletonInstance::~TSkeletonInstance() = default;

void TSkeletonInstance::Delete()
{
	--m_pSkeleton->m_iInstanceCount;
	tfree(this);
}

TAnimation* TSkeletonInstance::AddAnimation(short sequence, float weight, float blendIn)
{
	return AddAnimationFull(sequence, weight, blendIn, 0.0f, 0);
}

TAnimation* TSkeletonInstance::AddManagedAnimation(short sequence, float weight, float blendIn, float blendOut)
{
	return AddAnimationFull(sequence, weight, blendIn, blendOut, TAnimation::FLAG_MANAGED);
}

TAnimation* TSkeletonInstance::AddAnimationFull(short sequence, float weight, float blendIn, float blendOut,
                                                unsigned int flags)
{
	if (sequence >= m_pSkeleton->GetSequenceCount())
		return nullptr;
	TAnimation* animation = IsAnimating(sequence);
	if (animation == nullptr)
	{
		animation = GetFreeAnimation();
		if (animation == nullptr)
		{
			const TDList<TAnimation>& list = m_oBaseAnimations.IsEmpty() ? m_oOverlayAnimations : m_oBaseAnimations;
			animation = list.Head();
			if (animation == nullptr)
				return nullptr;
			for (TAnimation* other = list.Next(animation); other != nullptr; other = list.Next(other))
			{
				if (other->m_fWeight < animation->m_fWeight)
					animation = other;
			}
			// Leaves its count too high if it still has to update the state.
			animation->RemoveAnimation(0.0f);
		}
		TDList<TAnimation>::Remove(animation);
		if (m_pSkeleton->GetSequence(sequence)->IsOverlay())
		{
			m_oOverlayAnimations.InsertTail(animation);
			++m_uiOverlayAnimationCount;
		}
		else
		{
			m_oBaseAnimations.InsertTail(animation);
			++m_uiBaseAnimationCount;
		}
	}

	if (!(weight >= 0.0f))
		weight = 0.0f;
	if (weight > 1.0f)
		weight = 1.0f;
	animation->m_iSequence = sequence;
	animation->m_uiFlags = static_cast<unsigned short>(flags | TAnimation::FLAG_ACTIVE);
	animation->m_uiUnknown10 = 0;
	animation->m_fSpeed = 1.0f;
	animation->m_fDestWeight = weight;
	animation->m_fTotalTime = 0.0f;
	animation->m_fSeqTime = 0.0f;
	animation->m_fBlendIn = blendIn;
	animation->m_fBlendOut = blendOut;
	if (blendIn > 0.0f)
	{
		animation->m_fWeight = 0.0f;
		animation->m_eMode = TAnimation::MODE_BLEND_IN;
	}
	else
	{
		animation->m_fWeight = weight;
		animation->m_eMode = TAnimation::MODE_ON;
	}
	for (int i = 0; i < m_pSkeleton->GetAutoBoneCount(); ++i)
		animation->GetBones()[i].m_uiKeyHint = 0;
	animation->m_pInstance = this;
	return animation;
}

void TSkeletonInstance::RemoveAnimation(TAnimation* animation, float blendOut)
{
	if (animation == nullptr)
		return;
	if (blendOut > 0.0f)
	{
		animation->m_fBlendOut = blendOut;
		animation->m_fDestWeight = 0.0f;
		animation->m_eMode = TAnimation::MODE_BLEND_OUT;
		return;
	}
	if (animation->IsUpdateStateOnRemove())
	{
		// Stays for the state update, and is removed the next time.
		animation->SetUpdateStateOnRemove(false);
		animation->m_fWeight = 1.0f;
		animation->m_fBlendOut = 1.0f;
		animation->m_eMode = TAnimation::MODE_BLEND_OUT;
		m_uiFlags |= FLAG_UPDATE_STATE;
		return;
	}
	if (animation->GetSequencePtr()->IsOverlay())
		--m_uiOverlayAnimationCount;
	else
		--m_uiBaseAnimationCount;
	animation->m_uiFlags = 0;
	TDList<TAnimation>::Remove(animation);
	m_oFreeAnimations.InsertHead(animation);
}

TAnimation* TSkeletonInstance::IsAnimating(short sequence)
{
	for (const TDList<TAnimation>* list : {&m_oBaseAnimations, &m_oOverlayAnimations})
	{
		for (TAnimation* animation = list->Head(); animation != nullptr; animation = list->Next(animation))
		{
			if (animation->m_iSequence == sequence)
				return animation;
		}
	}
	return nullptr;
}

void TSkeletonInstance::UpdateTime(float deltaTime)
{
	const unsigned int frame = TRenderInterface::GetRenderer()->GetRenderFrameCount();
	if ((m_oBaseAnimations.IsEmpty() && m_oOverlayAnimations.IsEmpty()) || frame == m_uiLastTimeFrame)
		return;
	m_uiLastTimeFrame = frame;
	m_fTotalWeight = 0.0f;
	for (TAnimation* animation = m_oBaseAnimations.Head(); animation != nullptr;)
	{
		TAnimation* next = m_oBaseAnimations.Next(animation); // the update can remove it
		if (animation->UpdateTime(deltaTime))
			m_fTotalWeight = animation->m_fWeight + m_fTotalWeight;
		animation = next;
	}
	for (TAnimation* animation = m_oOverlayAnimations.Head(); animation != nullptr;)
	{
		TAnimation* next = m_oOverlayAnimations.Next(animation);
		animation->UpdateTime(deltaTime);
		animation = next;
	}
	if ((m_uiFlags & FLAG_UPDATE_STATE) != 0)
	{
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_UPDATE_STATE);
		UpdateState();
	}
}

void TSkeletonInstance::UpdateState()
{
	const unsigned int frame = TRenderInterface::GetRenderer()->GetRenderFrameCount();
	if ((m_oBaseAnimations.IsEmpty() && m_oOverlayAnimations.IsEmpty()) || frame == m_uiLastStateFrame)
		return;
	m_uiLastStateFrame = frame;

	static TMatrix44 s_aTransforms[TSkeleton::MAX_BONES]; // in model space
	TKeyframeLibraryInstance& library = m_pSkeleton->GetKeyLibraryInstance();
	const float scale = m_fTotalWeight > 1.0f ? 1.0f / m_fTotalWeight : 1.0f;
	float blendedWeight = 0.0f; // Quirk `skeleton-weight`: not reset for each bone in the original either
	for (int i = 0; i < m_pSkeleton->GetAutoBoneCount(); ++i)
	{
		const TSkeletonBone& basePose = *m_pSkeleton->GetBone(i);
		TSkeletonInstanceBone& pose = m_pBones[i];
		for (TAnimation* animation = m_oBaseAnimations.Head(); animation != nullptr;
		     animation = m_oBaseAnimations.Next(animation))
		{
			TSkeletonSequenceBone& bone = *animation->GetSequencePtr()->GetBone(i);
			const KeyPose key(bone, library, animation->m_fSeqTime, animation->GetBones()[i].m_uiKeyHint);
			const float weight = scale * animation->m_fWeight;
			if (!(weight > 0.0f))
				continue;
			if (animation == m_oBaseAnimations.Head())
			{
				blendedWeight = weight;
				key.GetQuaternion(pose.m_oQuaternion);
				if (key.HasTranslate())
					key.GetTranslate(pose.m_oTranslate);
				else
					pose.m_oTranslate = basePose.m_oTranslate;
				continue;
			}
			blendedWeight += weight;
			const float t = weight / blendedWeight;
			TQuaternion quaternion;
			key.GetQuaternion(quaternion);
			pose.m_oQuaternion.Slerp(pose.m_oQuaternion, quaternion, t);
			if (key.HasTranslate())
			{
				TVector3 translate;
				key.GetTranslate(translate);
				pose.m_oTranslate.Lerp(translate, t);
			}
			else
			{
				pose.m_oTranslate = basePose.m_oTranslate;
			}
		}
		for (TAnimation* animation = m_oOverlayAnimations.Head(); animation != nullptr;
		     animation = m_oOverlayAnimations.Next(animation))
		{
			TSkeletonSequenceBone& bone = *animation->GetSequencePtr()->GetBone(i);
			if (bone.IsLocked())
				continue;
			const KeyPose key(bone, library, animation->m_fSeqTime, animation->GetBones()[i].m_uiKeyHint);
			TQuaternion quaternion;
			key.GetQuaternion(quaternion);
			pose.m_oQuaternion.Slerp(pose.m_oQuaternion, quaternion, animation->m_fWeight);
			if (key.HasTranslate())
			{
				TVector3 translate;
				key.GetTranslate(translate);
				pose.m_oTranslate.Lerp(translate, animation->m_fWeight);
			}
			else
			{
				pose.m_oTranslate = basePose.m_oTranslate;
			}
		}

		TMatrix44 transform;
		transform.SetFromQuaternion(pose.m_oQuaternion);
		transform.SetTranslate(pose.m_oTranslate);
		if (basePose.m_iParent == -1)
			s_aTransforms[i] = transform;
		else
			s_aTransforms[i].Multiply(s_aTransforms[basePose.m_iParent], transform);
		pose.m_oTransform.Multiply(s_aTransforms[i], basePose.m_oTransformInv);
	}
}

void TSkeletonInstance::SetStateFromBasePose()
{
	for (int i = 0; i < m_pSkeleton->GetAutoBoneCount(); ++i)
	{
		const TSkeletonBone& basePose = *m_pSkeleton->GetBone(i);
		m_pBones[i].m_oQuaternion = basePose.m_oQuaternion;
		m_pBones[i].m_oTranslate = basePose.m_oTranslate;
		m_pBones[i].m_oTransform.Identity();
	}
}

TSkeleton* TSkeletonInstance::GetSkeleton()
{
	return m_pSkeleton;
}

unsigned int TSkeletonInstance::GetSize() const
{
	return m_uiSize;
}

TSkeletonInstanceBone* TSkeletonInstance::GetBones()
{
	return m_pBones;
}

TSkeletonInstanceBone* TSkeletonInstance::GetBone(int index)
{
	return &m_pBones[index];
}

TMatrix44& TSkeletonInstance::GetBoneTransformCurrent(int bone, TMatrix44& transform)
{
	const TSkeletonBone& basePose = *m_pSkeleton->GetBone(bone);
	if (bone < m_pSkeleton->GetAutoBoneCount())
		transform.Multiply(m_pBones[bone].m_oTransform, basePose.m_oTransform);
	else
		transform = basePose.m_oTransform;
	return transform;
}

const TMatrix44& TSkeletonInstance::GetBoneTransformCurrent(int bone)
{
	static TMatrix44 s_oTransform;
	return GetBoneTransformCurrent(bone, s_oTransform);
}

int TSkeletonInstance::GetBaseAnimationCount()
{
	return m_uiBaseAnimationCount;
}

int TSkeletonInstance::GetOverlayAnimationCount()
{
	return m_uiOverlayAnimationCount;
}

int TSkeletonInstance::GetActiveAnimationCount()
{
	return m_uiBaseAnimationCount + m_uiOverlayAnimationCount;
}

void TSkeletonInstance::DebugRender()
{
}

TAnimation* TSkeletonInstance::GetFreeAnimation()
{
	return m_oFreeAnimations.Head();
}

} // namespace Toshi
