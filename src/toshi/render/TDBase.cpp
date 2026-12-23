#include "toshi/render/TDBase.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"

namespace Toshi
{

namespace
{

// The keys around a time: the last one that isn't later and the first one that isn't earlier.
struct KeyPair
{
	TDBase::TKeyFrame* pPrevious = nullptr;
	TDBase::TKeyFrame* pNext = nullptr;
};

KeyPair FindKeys(const TNodeList<TDBase::TKeyFrame>& keys, float time)
{
	KeyPair pair;
	for (TDBase::TKeyFrame* key = keys.Begin(); key != keys.End(); key = key->Next())
	{
		if (key->GetTime() <= time)
			pair.pPrevious = key;
		if (key->GetTime() >= time)
		{
			pair.pNext = key;
			break;
		}
	}
	return pair;
}

// Without a key on both sides; false if there are both.
bool GenerateEndKey(const KeyPair& pair, TDBase::TKeyFrame& key, float time)
{
	if (pair.pPrevious != nullptr && pair.pNext != nullptr)
		return false;
	const TDBase::TKeyFrame* end = pair.pNext != nullptr ? pair.pNext : pair.pPrevious;
	if (end == nullptr)
	{
		key.Set(time, TQuaternion::IDENTITY, TVector4::VEC_ZERO);
		return true;
	}
	key = *end;
	key.GetRotation().MakePrincple();
	return true;
}

} // namespace

char TDBase::s_BlockNames[22][5] = {"SMSH", "BONE", "KEYF", "SKEY", "ASEQ", "SSET", "MATL", "IAUX",
                                    "SKEL", "MSET", "SMPX", "IAPX", "ASE1", "SKE1", "KEY1", "QKEY",
                                    "ASE2", "SKE2", "PKEY", "PQKE", "MSE2", "PRMS"};
float TDBase::s_fDeltaTransEpsilon = 0.01f;
float TDBase::s_fDeltaTransDeviation = 0.05f;

// --- TKeyFrame ---

TDBase::TKeyFrame::TKeyFrame() : m_fTime(0.0f)
{
}

TDBase::TKeyFrame::TKeyFrame(const TKeyFrame& other) = default;
TDBase::TKeyFrame::~TKeyFrame() = default;

TDBase::TKeyFrame& TDBase::TKeyFrame::operator=(const TKeyFrame& other)
{
	m_fTime = other.m_fTime;
	m_oRotation = other.m_oRotation;
	m_oTranslation = other.m_oTranslation;
	return *this;
}

void TDBase::TKeyFrame::Get(float& time, TQuaternion& rotation, TVector4& translation)
{
	time = m_fTime;
	rotation = m_oRotation;
	translation = m_oTranslation;
}

void TDBase::TKeyFrame::Set(const float& time, const TQuaternion& rotation, const TVector4& translation)
{
	m_fTime = time;
	m_oRotation = rotation;
	m_oTranslation = translation;
}

float TDBase::TKeyFrame::GetTime() const
{
	return m_fTime;
}

void TDBase::TKeyFrame::SetTime(float time)
{
	m_fTime = time;
}

TQuaternion& TDBase::TKeyFrame::GetRotation()
{
	return m_oRotation;
}

TVector4& TDBase::TKeyFrame::GetTranslation()
{
	return m_oTranslation;
}

bool TDBase::TKeyFrame::IsInTimeRange(float from, float to)
{
	return m_fTime >= from && m_fTime <= to;
}

bool TDBase::TKeyFrame::IsInExclusiveTimeRange(float from, float to)
{
	return m_fTime > from && m_fTime < to;
}

void TDBase::TKeyFrame::GetInterpolate(TKeyFrame& result, TKeyFrame& from, TKeyFrame& to, float time)
{
	const float length = to.m_fTime - from.m_fTime;
	if (length == 0.0f)
	{
		result = from;
	}
	else
	{
		const float t = (time - from.m_fTime) / length;
		from.m_oRotation.MakePrincple();
		to.m_oRotation.MakePrincple();
		result.m_oRotation.Slerp(from.m_oRotation, to.m_oRotation, t);
		result.m_oTranslation.Lerp(from.m_oTranslation, to.m_oTranslation, t);
		result.m_fTime = time;
	}
	result.m_oRotation.MakePrincple();
}

// --- TKeySequence ---

TDBase::TKeySequence::TKeySequence()
    : m_szBoneName(), m_uiNumKeys(0), m_bLocked(false), m_uiBoneDepth(0), m_fCloseTime(1.0f / 60.0f),
      m_bTranslateAnimating(false)
{
}

TDBase::TKeySequence::~TKeySequence()
{
	DeleteData();
}

TDBase::TKeySequence& TDBase::TKeySequence::operator=(TKeySequence& other)
{
	if (this != &other)
		SetAssociatedBoneName(other.m_szBoneName);
	return *this;
}

const char* TDBase::TKeySequence::GetAssociatedBoneName()
{
	return m_szBoneName;
}

void TDBase::TKeySequence::SetAssociatedBoneName(const char* name)
{
	TSystem::StringCopy(m_szBoneName, name, sizeof(m_szBoneName) - 1);
}

unsigned int TDBase::TKeySequence::GetNumKeys()
{
	return m_uiNumKeys;
}

void TDBase::TKeySequence::GetNumKeys(unsigned int& count)
{
	count = m_uiNumKeys;
}

void TDBase::TKeySequence::SetNumKeys(unsigned int count)
{
	m_uiNumKeys = count;
}

TNodeList<TDBase::TKeyFrame>& TDBase::TKeySequence::GetKeys()
{
	return m_oKeys;
}

bool TDBase::TKeySequence::IsLocked() const
{
	return m_bLocked;
}

void TDBase::TKeySequence::SetLocked(bool locked)
{
	m_bLocked = locked;
}

unsigned int TDBase::TKeySequence::GetBoneDepth() const
{
	return m_uiBoneDepth;
}

void TDBase::TKeySequence::SetBoneDepth(unsigned int depth)
{
	m_uiBoneDepth = depth;
}

bool TDBase::TKeySequence::IsTranslateAnimating() const
{
	return m_bTranslateAnimating;
}

void TDBase::TKeySequence::TranslateAnimating(bool animating)
{
	m_bTranslateAnimating = animating;
}

void TDBase::TKeySequence::GenerateKey(TKeyFrame& key, float time)
{
	const KeyPair pair = FindKeys(m_oKeys, time);
	if (!GenerateEndKey(pair, key, time))
		TKeyFrame::GetInterpolate(key, *pair.pPrevious, *pair.pNext, time);
}

void TDBase::TKeySequence::GenerateCloseKey(TKeyFrame& key, float time)
{
	const KeyPair pair = FindKeys(m_oKeys, time);
	if (GenerateEndKey(pair, key, time))
		return;
	if (TMath::Abs(pair.pPrevious->GetTime() - time) <= m_fCloseTime)
		key = *pair.pPrevious;
	else if (TMath::Abs(pair.pNext->GetTime() - time) < m_fCloseTime)
		key = *pair.pNext;
	else
		TKeyFrame::GetInterpolate(key, *pair.pPrevious, *pair.pNext, time);
}

void TDBase::TKeySequence::GenerateExportCloseKey(TKeyFrame& key, float time)
{
	const KeyPair pair = FindKeys(m_oKeys, time);
	if (GenerateEndKey(pair, key, time))
		return;
	const bool next = TMath::Abs(pair.pNext->GetTime() - time) < TMath::Abs(pair.pPrevious->GetTime() - time);
	key = next ? *pair.pNext : *pair.pPrevious;
}

void TDBase::TKeySequence::DeleteData()
{
	m_oKeys.DeleteAll();
}

// --- TSequence ---

TDBase::TSequence::TSequence() : m_uiFlags(0), m_uiNumKeySeqs(0), m_szName()
{
}

TDBase::TSequence::~TSequence()
{
	DeleteData();
}

const char* TDBase::TSequence::GetSeqName()
{
	return m_szName;
}

void TDBase::TSequence::SetSeqName(const char* name)
{
	TSystem::StringCopy(m_szName, name, sizeof(m_szName) - 1);
}

void TDBase::TSequence::GetNumKeySeqs(unsigned int& count)
{
	count = m_uiNumKeySeqs;
}

void TDBase::TSequence::SetNumKeySeqs(unsigned int count)
{
	m_uiNumKeySeqs = count;
}

TNodeList<TDBase::TKeySequence>& TDBase::TSequence::GetKeySeqs()
{
	return m_oKeySeqs;
}

void TDBase::TSequence::SetFlag(unsigned short flags)
{
	m_uiFlags = flags;
}

bool TDBase::TSequence::IsLooping()
{
	return (m_uiFlags & FLAG_ONCE) == 0;
}

void TDBase::TSequence::DeleteData()
{
	m_oKeySeqs.DeleteAll();
}

// --- TDBase ---

TDBase::TDBase() : m_pFile(nullptr)
{
}

TDBase& TDBase::operator=(const TDBase& other) = default;

float TDBase::GetTransEpsilon()
{
	return s_fDeltaTransEpsilon;
}

void TDBase::SetTransEpsilon(float epsilon)
{
	s_fDeltaTransEpsilon = epsilon;
}

float TDBase::GetTransDeviation()
{
	return s_fDeltaTransDeviation;
}

void TDBase::SetTransDeviation(float deviation)
{
	s_fDeltaTransDeviation = deviation;
}

} // namespace Toshi
