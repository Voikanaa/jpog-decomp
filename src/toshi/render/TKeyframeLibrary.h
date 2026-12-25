#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TQList.h"
#include "toshi/render/TResourceNameMap.h"

// The keys of skeletal animations (TRenderInterface.dll), loaded from `.tkl` files and shared by all
// models that name the library.
namespace Toshi
{

class TQuaternion;
class TVector4;

// A translation key.
struct TAnimVector
{
	TAnimVector();
	TAnimVector(const TAnimVector& other);
	TAnimVector& operator=(const TAnimVector& other);

	void Set(const TVector4& vector);
	void Get(TVector4& vector); // with w = 1
	TVector4& Get();            // only x, y and z belong to the key

	float x, y, z;
};

// A rotation key.
struct TAnimQuaternion
{
	TAnimQuaternion();
	TAnimQuaternion(const TAnimQuaternion& other);
	TAnimQuaternion& operator=(const TAnimQuaternion& other);

	void Set(const TQuaternion& quaternion);
	void Get(TQuaternion& quaternion);
	TQuaternion& Get();

	float x, y, z, w;
};

JPOG_ASSERT_SIZE(TAnimVector, 0xC);
JPOG_ASSERT_SIZE(TAnimQuaternion, 0x10);

// Translation (T), rotation (Q) and scale (S) keys; they follow the object in the same memory.
class TKeyframeLibrary : public TQList<TKeyframeLibrary>::TNode
{
	friend class TKeyframeLibraryInstance;
	friend class TKeyframeLibraryManager;

public:
	TKeyframeLibrary& operator=(const TKeyframeLibrary& other);

	static TKeyframeLibrary* TSTDCALL Create(const char* name, int numT, int numQ, int numS);
	void Delete();
	void DebugDump(bool verbose); // empty

	ResourceName& GetResourceName();
	void* GetKeyMemoryBase();
	TAnimVector* GetTKeys();
	TAnimQuaternion* GetQKeys();
	float* GetSKeys();
	TAnimVector* GetT(int index);
	TAnimQuaternion* GetQ(int index);
	float GetS(int index);
	int GetTCount();
	int GetQCount();
	int GetSCount();
	// How many instances use it.
	int GetReferenceCount();

protected:
	TKeyframeLibrary();
	~TKeyframeLibrary();

private:
	ResourceName m_oName;
	int m_iReferenceCount;
	int m_iTCount;
	int m_iQCount;
	int m_iSCount;
	int m_aUnknown28[3];
	TAnimVector* m_pTKeys;
	TAnimQuaternion* m_pQKeys;
	float* m_pSKeys;
};

JPOG_ASSERT_SIZE(TKeyframeLibrary, 0x40);

// A range of a library's keys.
class TKeyframeLibraryInstance
{
public:
	TKeyframeLibraryInstance();
	~TKeyframeLibraryInstance();
	// Copies the pointer without counting it.
	TKeyframeLibraryInstance& operator=(const TKeyframeLibraryInstance& other);

	// Uses the whole library, or a range of it. Return the library used before.
	TKeyframeLibrary* Create(TKeyframeLibrary* library);
	TKeyframeLibrary* CreateEx(TKeyframeLibrary* library, int countT, int countQ, int countS, int baseT, int baseQ,
	                           int baseS);
	void Destroy();

	TKeyframeLibrary* GetLibrary();
	TAnimVector* GetT(int index);
	TAnimQuaternion* GetQ(int index);
	float GetS(int index);
	int GetTBaseIndex();
	int GetQBaseIndex();
	int GetSBaseIndex();
	int GetTCount();
	int GetQCount();
	int GetSCount();
	// These only change the numbers: GetT, GetQ and GetS keep the range from CreateEx.
	void SetTBaseIndex(int index);
	void SetQBaseIndex(int index);
	void SetSBaseIndex(int index);
	void SetTCount(int count);
	void SetQCount(int count);
	void SetSCount(int count);

private:
	TKeyframeLibrary* m_pLibrary;
	int m_iTBaseIndex;
	int m_iQBaseIndex;
	int m_iSBaseIndex;
	int m_iTCount;
	int m_iQCount;
	int m_iSCount;
	TAnimVector* m_pTKeys;
	TAnimQuaternion* m_pQKeys;
	float* m_pSKeys;
};

JPOG_ASSERT_SIZE(TKeyframeLibraryInstance, 0x28);

// The loaded libraries, a member of TRenderInterface (+0x150).
class TKeyframeLibraryManager
{
public:
	TKeyframeLibraryManager();
	~TKeyframeLibraryManager(); // leaves the libraries allocated

	// Loads a `.tkl` file; null if it doesn't exist.
	TKeyframeLibrary* LoadLibrary(const char* path);
	void UnloadLibrary(TKeyframeLibrary* library);
	// By the name in the file, ignoring case; null if there is none.
	TKeyframeLibrary* GetLibrary(const char* name);
	int GetLibraryCount();
	TQList<TKeyframeLibrary>& GetLibraryList();
	void DebugDump(bool verbose);

private:
	TQList<TKeyframeLibrary> m_oLibraries;
	int m_iNumLibraries = 0;
};

JPOG_ASSERT_SIZE(TKeyframeLibraryManager, 0xC);

} // namespace Toshi
