#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TResource.h"

// Index buffers (TRenderInterface.dll); TRenderD3DInterface.dll implements both classes.
namespace Toshi
{

class TIndexPoolResourceInterface;

// Makes the pools; the renderer has one for each kind of mesh.
class TIndexFactoryResourceInterface : public TResource
{
	friend class TIndexPoolResourceInterface;

public:
	TIndexFactoryResourceInterface();
	~TIndexFactoryResourceInterface() override;

	TClass& GetClass() const override;
	virtual bool Create(unsigned short maxStatic, unsigned int flags);
	// Only counts the pool here, and returns null.
	virtual TIndexPoolResourceInterface* CreatePool(unsigned short count, unsigned int flags) = 0;
	using TResource::Create;

	unsigned int GetFlags();
	unsigned short GetMaxStaticIndices();

	TRENDER_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iNumPools;
	unsigned short m_uiMaxStatic;
	unsigned int m_uiFlags;
};

JPOG_ASSERT_SIZE(TIndexFactoryResourceInterface, 0x3C);

// A part of a buffer, with the indices of one mesh.
class TIndexPoolResourceInterface : public TResource
{
public:
	class LockBuffer;

	TIndexPoolResourceInterface();
	~TIndexPoolResourceInterface() override;

	TClass& GetClass() const override;
	virtual bool Lock(LockBuffer* buffer) = 0;
	virtual void Unlock(unsigned short count) = 0;

	TIndexFactoryResourceInterface* GetFactory();
	unsigned int GetFlags() const;
	unsigned int GetMaxIndices() const;
	unsigned int GetNumIndices() const;
	bool IsLocked() const;

	TRENDER_DATA static TClass m_sClass;

protected:
	virtual bool Create(TIndexFactoryResourceInterface* factory, unsigned int maxIndices, unsigned int flags);
	using TResource::Create;
	void OnDestroy() override;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TIndexFactoryResourceInterface* m_pFactory;
	unsigned short m_uiFlags;
	unsigned short m_uiMaxIndices;

protected: // Lock() and Unlock() change them
	unsigned short m_uiNumIndices;
	unsigned short m_uiLockCount;
};

JPOG_ASSERT_SIZE(TIndexPoolResourceInterface, 0x3C);

// What a lock gives to write to.
class TIndexPoolResourceInterface::LockBuffer
{
public:
	unsigned int uiOffset; // of the first index
	unsigned short* pIndices;
};

} // namespace Toshi
