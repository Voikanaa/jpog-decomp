#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TResource.h"

// Vertex buffers (TRenderInterface.dll); TRenderD3DInterface.dll implements both classes.
namespace Toshi
{

class TVertexPoolResourceInterface;

// The streams of a vertex: the size of its part in each (member names are ours).
class TVertexFactoryFormat
{
public:
	struct Stream
	{
		unsigned short uiVertexSize;
		unsigned int uiUnknown4;
	};

	unsigned int m_uiNumStreams;
	Stream m_aStreams[8];
};

JPOG_ASSERT_SIZE(TVertexFactoryFormat, 0x44);

// Makes the pools; the renderer has one for each kind of mesh.
class TVertexFactoryResourceInterface : public TResource
{
	friend class TVertexPoolResourceInterface;

public:
	TVertexFactoryResourceInterface();
	~TVertexFactoryResourceInterface() override;

	TClass& GetClass() const override;
	virtual bool Create(TVertexFactoryFormat* format, unsigned short maxStatic, unsigned int flags);
	// Only counts the pool here, and returns null.
	virtual TVertexPoolResourceInterface* CreatePool(unsigned short count, unsigned int flags) = 0;
	using TResource::Create;

	unsigned int GetFlags();
	unsigned short GetMaxStaticVertices();
	TVertexFactoryFormat* GetVertexFormat();

	TRENDER_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iNumPools;
	TVertexFactoryFormat m_oFormat;
	unsigned short m_uiMaxStatic;
	unsigned int m_uiFlags;
};

JPOG_ASSERT_SIZE(TVertexFactoryResourceInterface, 0x80);

// A part of a buffer, with the vertices of one mesh.
class TVertexPoolResourceInterface : public TResource
{
public:
	class LockBuffer;

	TVertexPoolResourceInterface();
	~TVertexPoolResourceInterface() override;

	TClass& GetClass() const override;
	virtual bool Lock(LockBuffer* buffer) = 0;
	virtual void Unlock(unsigned short count) = 0;

	TVertexFactoryResourceInterface* GetFactory();
	unsigned int GetFlags() const;
	unsigned int GetMaxVertices() const;
	unsigned int GetNumVertices() const;
	bool IsLocked() const;

	TRENDER_DATA static TClass m_sClass;

protected:
	virtual bool Create(TVertexFactoryResourceInterface* factory, unsigned int maxVertices, unsigned int flags);
	using TResource::Create;
	void OnDestroy() override;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TVertexFactoryResourceInterface* m_pFactory;
	unsigned short m_uiFlags;
	unsigned short m_uiMaxVertices;

protected: // Lock() and Unlock() change them
	unsigned short m_uiNumVertices;
	unsigned short m_uiLockCount;
};

JPOG_ASSERT_SIZE(TVertexPoolResourceInterface, 0x3C);

// What a lock gives to write to.
class TVertexPoolResourceInterface::LockBuffer
{
public:
	unsigned int uiNumStreams;
	unsigned int uiOffset; // of the first vertex
	void* apStreams[8];
};

} // namespace Toshi
