#include "toshi/render/TKeyframeLibrary.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/kernel/strings/TCString.h"

#include <algorithm>
#include <new>

// The Windows headers define a macro with this name.
#undef LoadLibrary

namespace Toshi
{

namespace
{

struct FileHeader
{
	unsigned int uiMagic; // "TPKL", not checked
	unsigned int uiUnknown4;
	unsigned int uiSize; // of the rest
	char szName[16];
	int iTCount;
	int iQCount;
	int iSCount;
	int iTSize; // 12, 16 and 4, not checked
	int iQSize;
	int iSSize;
	int iKeyBytes;
};
static_assert(sizeof(FileHeader) == 0x38);

} // namespace

// --- TAnimVector and TAnimQuaternion ---

TAnimVector::TAnimVector()
{
}

TAnimVector::TAnimVector(const TAnimVector& other) = default;
TAnimVector& TAnimVector::operator=(const TAnimVector& other) = default;

void TAnimVector::Set(const TVector4& vector)
{
	x = vector.x;
	y = vector.y;
	z = vector.z;
}

void TAnimVector::Get(TVector4& vector)
{
	vector.x = x;
	vector.y = y;
	vector.z = z;
	vector.w = 1.0f;
}

TVector4& TAnimVector::Get()
{
	return *reinterpret_cast<TVector4*>(this);
}

TAnimQuaternion::TAnimQuaternion()
{
}

TAnimQuaternion::TAnimQuaternion(const TAnimQuaternion& other) = default;
TAnimQuaternion& TAnimQuaternion::operator=(const TAnimQuaternion& other) = default;

void TAnimQuaternion::Set(const TQuaternion& quaternion)
{
	x = quaternion.x;
	y = quaternion.y;
	z = quaternion.z;
	w = quaternion.w;
}

void TAnimQuaternion::Get(TQuaternion& quaternion)
{
	quaternion.x = x;
	quaternion.y = y;
	quaternion.z = z;
	quaternion.w = w;
}

TQuaternion& TAnimQuaternion::Get()
{
	return *reinterpret_cast<TQuaternion*>(this);
}

// --- TKeyframeLibrary ---

TKeyframeLibrary::TKeyframeLibrary()
    : m_iReferenceCount(0), m_iTCount(0), m_iQCount(0), m_iSCount(0), m_aUnknown28(), m_pTKeys(nullptr),
      m_pQKeys(nullptr), m_pSKeys(nullptr)
{
	m_oName.SetName("");
}

TKeyframeLibrary::~TKeyframeLibrary()
{
	Remove();
}

TKeyframeLibrary& TKeyframeLibrary::operator=(const TKeyframeLibrary& other) = default;

TKeyframeLibrary* TKeyframeLibrary::Create(const char* name, int numT, int numQ, int numS)
{
	const std::size_t bytes = numT * sizeof(TAnimVector) + numQ * sizeof(TAnimQuaternion) + numS * sizeof(float);
	void* memory = tmalloc(static_cast<int>(sizeof(TKeyframeLibrary) + bytes), nullptr, -1);
	if (memory == nullptr)
		return nullptr;
	auto* library = new (memory) TKeyframeLibrary();
	library->m_oName.SetName(name);
	library->m_iTCount = numT;
	library->m_iQCount = numQ;
	library->m_iSCount = numS;
	library->m_pTKeys = static_cast<TAnimVector*>(library->GetKeyMemoryBase());
	library->m_pQKeys = reinterpret_cast<TAnimQuaternion*>(library->m_pTKeys + numT);
	library->m_pSKeys = reinterpret_cast<float*>(library->m_pQKeys + numQ);
	return library;
}

void TKeyframeLibrary::Delete()
{
	tfree(this);
}

void TKeyframeLibrary::DebugDump(bool)
{
}

ResourceName& TKeyframeLibrary::GetResourceName()
{
	return m_oName;
}

void* TKeyframeLibrary::GetKeyMemoryBase()
{
	return this + 1;
}

TAnimVector* TKeyframeLibrary::GetTKeys()
{
	return m_pTKeys;
}

TAnimQuaternion* TKeyframeLibrary::GetQKeys()
{
	return m_pQKeys;
}

float* TKeyframeLibrary::GetSKeys()
{
	return m_pSKeys;
}

TAnimVector* TKeyframeLibrary::GetT(int index)
{
	return m_pTKeys + index;
}

TAnimQuaternion* TKeyframeLibrary::GetQ(int index)
{
	return m_pQKeys + index;
}

float TKeyframeLibrary::GetS(int index)
{
	return m_pSKeys[index];
}

int TKeyframeLibrary::GetTCount()
{
	return m_iTCount;
}

int TKeyframeLibrary::GetQCount()
{
	return m_iQCount;
}

int TKeyframeLibrary::GetSCount()
{
	return m_iSCount;
}

int TKeyframeLibrary::GetReferenceCount()
{
	return m_iReferenceCount;
}

// --- TKeyframeLibraryInstance ---

TKeyframeLibraryInstance::TKeyframeLibraryInstance()
    : m_pLibrary(nullptr), m_iTBaseIndex(0), m_iQBaseIndex(0), m_iSBaseIndex(0), m_iTCount(0), m_iQCount(0),
      m_iSCount(0), m_pTKeys(nullptr), m_pQKeys(nullptr), m_pSKeys(nullptr)
{
}

TKeyframeLibraryInstance::~TKeyframeLibraryInstance()
{
	Destroy();
}

TKeyframeLibraryInstance& TKeyframeLibraryInstance::operator=(const TKeyframeLibraryInstance& other) = default;

TKeyframeLibrary* TKeyframeLibraryInstance::Create(TKeyframeLibrary* library)
{
	return CreateEx(library, library->m_iTCount, library->m_iQCount, library->m_iSCount, 0, 0, 0);
}

TKeyframeLibrary* TKeyframeLibraryInstance::CreateEx(TKeyframeLibrary* library, int countT, int countQ, int countS,
                                                     int baseT, int baseQ, int baseS)
{
	TKeyframeLibrary* previous = m_pLibrary;
	Destroy();
	m_pLibrary = library;
	if (library != nullptr)
	{
		++library->m_iReferenceCount;
		m_iTBaseIndex = baseT;
		m_iQBaseIndex = baseQ;
		m_iSBaseIndex = baseS;
		m_iTCount = countT;
		m_iQCount = countQ;
		m_iSCount = countS;
		m_pTKeys = library->m_pTKeys + baseT;
		m_pQKeys = library->m_pQKeys + baseQ;
		m_pSKeys = library->m_pSKeys + baseS;
	}
	return previous;
}

void TKeyframeLibraryInstance::Destroy()
{
	if (m_pLibrary != nullptr)
	{
		--m_pLibrary->m_iReferenceCount;
		m_pLibrary = nullptr;
	}
}

TKeyframeLibrary* TKeyframeLibraryInstance::GetLibrary()
{
	return m_pLibrary;
}

TAnimVector* TKeyframeLibraryInstance::GetT(int index)
{
	return m_pTKeys + index;
}

TAnimQuaternion* TKeyframeLibraryInstance::GetQ(int index)
{
	return m_pQKeys + index;
}

float TKeyframeLibraryInstance::GetS(int index)
{
	return m_pSKeys[index];
}

int TKeyframeLibraryInstance::GetTBaseIndex()
{
	return m_iTBaseIndex;
}

int TKeyframeLibraryInstance::GetQBaseIndex()
{
	return m_iQBaseIndex;
}

int TKeyframeLibraryInstance::GetSBaseIndex()
{
	return m_iSBaseIndex;
}

int TKeyframeLibraryInstance::GetTCount()
{
	return m_iTCount;
}

int TKeyframeLibraryInstance::GetQCount()
{
	return m_iQCount;
}

int TKeyframeLibraryInstance::GetSCount()
{
	return m_iSCount;
}

void TKeyframeLibraryInstance::SetTBaseIndex(int index)
{
	m_iTBaseIndex = index;
}

void TKeyframeLibraryInstance::SetQBaseIndex(int index)
{
	m_iQBaseIndex = index;
}

void TKeyframeLibraryInstance::SetSBaseIndex(int index)
{
	m_iSBaseIndex = index;
}

void TKeyframeLibraryInstance::SetTCount(int count)
{
	m_iTCount = count;
}

void TKeyframeLibraryInstance::SetQCount(int count)
{
	m_iQCount = count;
}

void TKeyframeLibraryInstance::SetSCount(int count)
{
	m_iSCount = count;
}

// --- TKeyframeLibraryManager ---

TKeyframeLibraryManager::TKeyframeLibraryManager() = default;

TKeyframeLibraryManager::~TKeyframeLibraryManager()
{
	m_oLibraries.UnlinkAll();
}

// The original doesn't check any of the sizes it reads.
TKeyframeLibrary* TKeyframeLibraryManager::LoadLibrary(const char* path)
{
	TFile* file = TFile::Create(TCString(path), 1);
	if (file == nullptr)
		return nullptr;
	TKeyframeLibrary* library = nullptr;
	FileHeader header;
	if (file->Read(&header, sizeof(header)) == static_cast<int>(sizeof(header)) && header.iTCount >= 0 &&
	    header.iQCount >= 0 && header.iSCount >= 0)
	{
		header.szName[sizeof(header.szName) - 1] = '\0';
		library = TKeyframeLibrary::Create(header.szName, header.iTCount, header.iQCount, header.iSCount);
	}
	if (library != nullptr)
	{
		const int bytes = static_cast<int>(header.iTCount * sizeof(TAnimVector) +
		                                   header.iQCount * sizeof(TAnimQuaternion) + header.iSCount * sizeof(float));
		file->Read(library->GetKeyMemoryBase(), std::clamp(header.iKeyBytes, 0, bytes));
		m_oLibraries.PushFront(library);
		++m_iNumLibraries;
	}
	TFile::Destroy(file);
	return library;
}

void TKeyframeLibraryManager::UnloadLibrary(TKeyframeLibrary* library)
{
	m_oLibraries.Remove(library);
	--m_iNumLibraries;
	library->Delete();
}

TKeyframeLibrary* TKeyframeLibraryManager::GetLibrary(const char* name)
{
	for (auto library = m_oLibraries.Begin(); library != m_oLibraries.End(); ++library)
	{
		if (library->m_oName.Compare(name))
			return library.Get();
	}
	return nullptr;
}

int TKeyframeLibraryManager::GetLibraryCount()
{
	return m_iNumLibraries;
}

TQList<TKeyframeLibrary>& TKeyframeLibraryManager::GetLibraryList()
{
	return m_oLibraries;
}

void TKeyframeLibraryManager::DebugDump(bool verbose)
{
	for (auto library = m_oLibraries.Begin(); library != m_oLibraries.End(); ++library)
		library->DebugDump(verbose);
}

} // namespace Toshi
