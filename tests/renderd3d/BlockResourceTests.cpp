#include "renderd3d/D3DRenderer.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TVertexBlockResource.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

// What differs between vertex and index buffers.
struct Vertices
{
	using Factory = TVertexFactoryResource;
	using Pool = TVertexPoolResource;
	using Block = TVertexBlockResource;
	using LockBuffer = TVertexPoolResourceInterface::LockBuffer;

	static constexpr const char* FACTORY = "TVertexFactoryResource";
	static constexpr const char* BLOCK = "TVertexBlockResource";
	static constexpr const char* GET_HAL =
	    "?GetHAL@TVertexPoolResource@Toshi@@QAE_NPAVHALBuffer@TVertexBlockResource@2@@Z";
	static constexpr const char* LOCK_BLOCK =
	    "?Lock@TVertexBlockResource@Toshi@@QAE_NPAVLockBuffer@TVertexPoolResourceInterface@2@G@Z";
	static constexpr const char* UNLOCK_BLOCK = "?Unlock@TVertexBlockResource@Toshi@@QAEXXZ";
	static constexpr const char* CREATE_BLOCK =
	    "?Create@TVertexBlockResource@Toshi@@QAE_NPAVTVertexFactoryResource@2@GI@Z";

	static void CreateFactory(Factory* factory, InputGenerator& random, unsigned short maxStatic,
	                          unsigned int maxStreams)
	{
		TVertexFactoryFormat format = {};
		format.m_uiNumStreams = static_cast<unsigned int>(random.NextInt(1, static_cast<int>(maxStreams)));
		for (unsigned int i = 0; i < format.m_uiNumStreams; ++i)
			format.m_aStreams[i].uiVertexSize = static_cast<unsigned short>(random.NextInt(1, 9) * 4);
		static_cast<TVertexFactoryResourceInterface*>(factory)->Create(&format, maxStatic, 0);
	}
	static void Fill(Factory* factory, const LockBuffer& buffer, unsigned int count, InputGenerator& random)
	{
		Log("streams", buffer.uiNumStreams);
		for (unsigned int i = 0; i < buffer.uiNumStreams; ++i)
		{
			for (unsigned int j = 0; j < count * factory->GetVertexFormat()->m_aStreams[i].uiVertexSize; ++j)
				static_cast<unsigned char*>(buffer.apStreams[i])[j] =
				    static_cast<unsigned char>(random.NextInt(0, 255));
		}
	}
	static void LogHAL(const Block::HALBuffer& buffer)
	{
		Log("HAL", buffer.uiNumStreams, buffer.uiOffset);
		for (unsigned int i = 0; i < buffer.uiNumStreams; ++i)
			Log("stream", static_cast<FakeVertexBuffer*>(buffer.apStreams[i])->GetNumber());
	}
	static unsigned int GetCount(const Pool* pool) { return pool->GetNumVertices(); }
	static unsigned int GetUsed(const Block* block) { return block->GetVerticesUsed(); }
	static unsigned int GetMax(const Block* block) { return block->GetMaxVertices(); }
	static unsigned int GetPoolMax(const Pool* pool) { return pool->GetMaxVertices(); }
};

struct Indices
{
	using Factory = TIndexFactoryResource;
	using Pool = TIndexPoolResource;
	using Block = TIndexBlockResource;
	using LockBuffer = TIndexPoolResourceInterface::LockBuffer;

	static constexpr const char* FACTORY = "TIndexFactoryResource";
	static constexpr const char* BLOCK = "TIndexBlockResource";
	static constexpr const char* GET_HAL =
	    "?GetHAL@TIndexPoolResource@Toshi@@QAE_NPAVHALBuffer@TIndexBlockResource@2@@Z";
	static constexpr const char* LOCK_BLOCK =
	    "?Lock@TIndexBlockResource@Toshi@@QAE_NPAVLockBuffer@TIndexPoolResourceInterface@2@G@Z";
	static constexpr const char* UNLOCK_BLOCK = "?Unlock@TIndexBlockResource@Toshi@@QAEXXZ";
	static constexpr const char* CREATE_BLOCK =
	    "?Create@TIndexBlockResource@Toshi@@QAE_NPAVTIndexFactoryResource@2@GI@Z";

	static void CreateFactory(Factory* factory, InputGenerator&, unsigned short maxStatic, unsigned int)
	{
		static_cast<TIndexFactoryResourceInterface*>(factory)->Create(maxStatic, 0);
	}
	static void Fill(Factory*, const LockBuffer& buffer, unsigned int count, InputGenerator& random)
	{
		for (unsigned int i = 0; i < count; ++i)
			buffer.pIndices[i] = static_cast<unsigned short>(random.NextInt(0, 65535));
	}
	static void LogHAL(const Block::HALBuffer& buffer)
	{
		Log("HAL", buffer.uiOffset, static_cast<FakeIndexBuffer*>(buffer.pBuffer)->GetNumber());
	}
	static unsigned int GetCount(const Pool* pool) { return pool->GetNumIndices(); }
	static unsigned int GetUsed(const Block* block) { return block->GetIndicesUsed(); }
	static unsigned int GetMax(const Block* block) { return block->GetMaxIndices(); }
	static unsigned int GetPoolMax(const Pool* pool) { return pool->GetMaxIndices(); }
};

const TClass* FindClass(const D3DSide& side, const char* name, const TClass& ours)
{
	if (!side.IsOriginal())
		return &ours;
	using Find = const TClass*(__stdcall*)(const char*, const TClass*);
	const TClass* found = OriginalModule::Kernel().Get<Find>("?Find@TClass@Toshi@@SGPBV12@PBDPBV12@@Z")(name, nullptr);
	REQUIRE(found != nullptr);
	return found;
}

std::vector<TResource*> GetChildren(TResource* parent)
{
	std::vector<TResource*> children;
	TResource* const first = parent->Child();
	for (TResource* child = first; child != nullptr; child = child->Next() == first ? nullptr : child->Next())
		children.push_back(child);
	return children;
}

template <class Kind> void LogState(TResource* factory)
{
	for (TResource* child : GetChildren(factory))
	{
		const std::vector<TResource*> pools = GetChildren(child);
		if (std::string(child->GetClass().GetName()) == Kind::BLOCK)
		{
			auto* block = static_cast<typename Kind::Block*>(child);
			Log("block", Kind::GetUsed(block), Kind::GetMax(block), block->GetFlags(), int{block->IsValid()},
			    int{block->IsDying()}, int{block->IsLocked()}, pools.size());
		}
		for (TResource* pool : pools)
			Log("pool", Kind::GetCount(static_cast<typename Kind::Pool*>(pool)), int{pool->IsValid()});
	}
}

// Uses pools at random, in the original or in ours, and returns all device calls and states.
template <class Kind> std::vector<std::string> RunPools(const D3DSide& side, unsigned int seed)
{
	using Pool = typename Kind::Pool;
	InputGenerator random(seed);
	D3DRenderer renderer;
	renderer.CreateSystemResources();
	s_aLog.clear();
	auto* factory = static_cast<typename Kind::Factory*>(
	    renderer.CreateResource(FindClass(side, Kind::FACTORY, Kind::Factory::m_sClass), "factory", nullptr));
	Kind::CreateFactory(factory, random, static_cast<unsigned short>(random.NextInt(20, 100)), 3);

	std::vector<Pool*> pools;
	for (int step = 0; step < 60; ++step)
	{
		const int action = pools.empty() ? 0 : random.NextInt(0, 9);
		const std::size_t index =
		    pools.empty() ? 0 : static_cast<std::size_t>(random.NextInt(0, static_cast<int>(pools.size()) - 1));
		Pool* pool = pools.empty() ? nullptr : pools[index];
		Log("action", action);
		if (action <= 1)
		{
			constexpr unsigned int flags[] = {1, 1, 2, 4};
			pool = static_cast<Pool*>(
			    factory->CreatePool(static_cast<unsigned short>(random.NextInt(1, 20)), flags[random.NextInt(0, 3)]));
			pools.push_back(pool);
		}
		if (action <= 4)
		{
			typename Kind::LockBuffer buffer = {};
			REQUIRE(pool->Lock(&buffer));
			CHECK_FALSE(pool->Lock(&buffer));
			pool->Unlock(0);
			// A pool that has its place can't grow.
			const int max = static_cast<int>(pool->IsValid() ? Kind::GetCount(pool) : Kind::GetPoolMax(pool));
			const auto count = static_cast<unsigned short>(
			    random.NextInt(0, action <= 1 ? static_cast<int>(Kind::GetPoolMax(pool)) : max));
			Kind::Fill(factory, buffer, count, random);
			pool->Unlock(count);
		}
		else if (action <= 6)
		{
			typename Kind::Block::HALBuffer buffer = {};
			if (side.Call(&Pool::GetHAL, Kind::GET_HAL, pool, &buffer))
				Kind::LogHAL(buffer);
		}
		else if (action == 7)
		{
			pool->Invalidate();
		}
		else if (action == 8)
		{
			renderer.DestroyResource(pool);
			pools.erase(pools.begin() + static_cast<std::ptrdiff_t>(index));
			renderer.FlushDyingResources();
		}
		else
		{
			const std::vector<TResource*> children = GetChildren(factory);
			for (TResource* child : children)
				child->OnLostDevice();
			for (TResource* child : children)
				child->OnResetDevice();
		}
		LogState<Kind>(factory);
	}
	renderer.DestroyResource(factory);
	renderer.FlushDyingResources();
	return std::move(s_aLog);
}

// Locks a stream block again and again; pools never use that kind.
template <class Kind> std::vector<std::string> RunStream(const D3DSide& side, unsigned int seed)
{
	using Block = typename Kind::Block;
	InputGenerator random(seed);
	D3DRenderer renderer;
	renderer.CreateSystemResources();
	s_aLog.clear();
	auto* factory = static_cast<typename Kind::Factory*>(
	    renderer.CreateResource(FindClass(side, Kind::FACTORY, Kind::Factory::m_sClass), "factory", nullptr));
	Kind::CreateFactory(factory, random, 100, 1); // the original locks too much with more streams
	auto* block =
	    static_cast<Block*>(renderer.CreateResource(FindClass(side, Kind::BLOCK, Block::m_sClass), "block", factory));
	bool (Block::*create)(typename Kind::Factory*, unsigned short, unsigned int) = &Block::Create;
	side.Call(create, Kind::CREATE_BLOCK, block, factory, static_cast<unsigned short>(50),
	          static_cast<unsigned int>(Block::FLAG_STREAM));
	for (int i = 0; i < 20; ++i)
	{
		typename Kind::LockBuffer buffer = {};
		const auto count = static_cast<unsigned short>(random.NextInt(0, 25));
		CHECK(side.Call(&Block::Lock, Kind::LOCK_BLOCK, block, &buffer, count));
		Log("offset", buffer.uiOffset);
		Kind::Fill(factory, buffer, count, random);
		side.Call(&Block::Unlock, Kind::UNLOCK_BLOCK, block);
	}
	renderer.DestroyResource(factory);
	renderer.FlushDyingResources();
	return std::move(s_aLog);
}

template <class Kind> void ComparePools()
{
	for (unsigned int seed = 1; seed <= 300; ++seed)
	{
		INFO("seed ", seed);
		REQUIRE(RunPools<Kind>(D3DSide(true), seed) == RunPools<Kind>(D3DSide(false), seed));
		REQUIRE(RunStream<Kind>(D3DSide(true), seed) == RunStream<Kind>(D3DSide(false), seed));
	}
}

} // namespace

TEST_SUITE("BlockResource")
{
	TEST_CASE("static pools share a buffer")
	{
		D3DRenderer renderer;
		renderer.CreateSystemResources();
		auto* factory = static_cast<TIndexFactoryResource*>(
		    renderer.CreateResource(&TIndexFactoryResource::m_sClass, "factory", nullptr));
		static_cast<TIndexFactoryResourceInterface*>(factory)->Create(100, 0);
		TIndexPoolResource* pools[2];
		TIndexBlockResource::HALBuffer buffers[2];
		for (unsigned short i = 0; i < 2; ++i)
		{
			pools[i] = static_cast<TIndexPoolResource*>(factory->CreatePool(3, TIndexBlockResource::FLAG_STATIC));
			TIndexPoolResourceInterface::LockBuffer lock = {};
			REQUIRE(pools[i]->Lock(&lock));
			CHECK(pools[i]->GetManagedBuffer() == nullptr);
			std::fill_n(lock.pIndices, 3, i);
			pools[i]->Unlock(3);
		}
		CHECK(pools[0]->GetIndexBlock() == pools[1]->GetIndexBlock());
		CHECK(pools[0]->GetIndexBlock()->GetIndicesUsed() == 6);
		REQUIRE(pools[0]->GetHAL(&buffers[0]));
		REQUIRE(pools[1]->GetHAL(&buffers[1]));
		CHECK(buffers[0].pBuffer == buffers[1].pBuffer);
		CHECK(buffers[0].uiOffset == 0);
		CHECK(buffers[1].uiOffset == 3);
	}

	TEST_CASE("each stream is locked with its own size")
	{
		D3DRenderer renderer;
		renderer.CreateSystemResources();
		auto* factory = static_cast<TVertexFactoryResource*>(
		    renderer.CreateResource(&TVertexFactoryResource::m_sClass, "factory", nullptr));
		TVertexFactoryFormat format = {2, {{12, 0}, {8, 0}}};
		static_cast<TVertexFactoryResourceInterface*>(factory)->Create(&format, 100, 0);
		auto* block = static_cast<TVertexBlockResource*>(
		    renderer.CreateResource(&TVertexBlockResource::m_sClass, "block", factory));
		block->Create(factory, 50, TVertexBlockResource::FLAG_STREAM);
		TVertexPoolResourceInterface::LockBuffer buffer = {};
		block->Validate();
		s_aLog.clear();
		REQUIRE(block->Lock(&buffer, 10));
		REQUIRE(s_aLog.size() == 2);
		CHECK(s_aLog[0].find(" 0 120 ") != std::string::npos);
		CHECK(s_aLog[1].find(" 0 80 ") != std::string::npos);
		block->Unlock();
	}
}

TEST_SUITE("BlockResource (differential)" * doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
{
	TEST_CASE("vertex buffers")
	{
		ComparePools<Vertices>();
	}

	TEST_CASE("index buffers")
	{
		ComparePools<Indices>();
	}

	TEST_CASE("statistics")
	{
		const char* const names[] = {"?s_iCurrentNumHALCreated@TVertexBlockResource@Toshi@@2HA",
		                             "?s_iTotalNumHALCreated@TVertexBlockResource@Toshi@@2HA",
		                             "?s_iTotalNumHALDestroyed@TVertexBlockResource@Toshi@@2HA",
		                             "?s_iCurrentVertexBufferBytesAllocated@TVertexBlockResource@Toshi@@2HA",
		                             "?s_iTotalVertexBufferBytesAllocated@TVertexBlockResource@Toshi@@2HA"};
		const int* const ours[] = {
		    &TVertexBlockResource::s_iCurrentNumHALCreated, &TVertexBlockResource::s_iTotalNumHALCreated,
		    &TVertexBlockResource::s_iTotalNumHALDestroyed, &TVertexBlockResource::s_iCurrentVertexBufferBytesAllocated,
		    &TVertexBlockResource::s_iTotalVertexBufferBytesAllocated};
		for (int i = 0; i < 5; ++i)
		{
			const int* theirs = OriginalModule::TRenderD3DInterface().Get<const int*>(names[i]);
			const int before[] = {*theirs, *ours[i]};
			RunPools<Vertices>(D3DSide(true), 7);
			RunPools<Vertices>(D3DSide(false), 7);
			CHECK(*theirs - before[0] == *ours[i] - before[1]);
		}
	}
}
