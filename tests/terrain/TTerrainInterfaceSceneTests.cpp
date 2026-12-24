// Differential tests of the TTerrainInterface members that drive the shaders, the strata and
// shadow caches, section sets, activation, device loss, the start of a scene and Destroy. The
// shaders, meshes and the interface's own virtuals are fakes that log their calls.

#include "support/Differential.h"
#include "support/FloatCompare.h"
#include "support/OriginalModule.h"
#include "support/OurSymbol.h"
#include "terrain/TerrainTestSupport.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainDecalMesh.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainQuadTree.h"
#include "toshi/terrain/TTerrainSection.h"

#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <new>
#include <vector>

#if JPOG_HAS_ORIGINAL_MODULES

using Toshi::TTerrainSectionSetElem;
using Toshi::TVector2;
using Toshi::TVector3;
using namespace jpog::test;

JPOG_OUR_SYMBOL(ourSceneTerrainInterface, "?ms_pTerrainInterface@TTerrainInterface@Toshi@@0PAV12@A")
JPOG_OUR_SYMBOL(ourBeginScene, "?BeginSceneCallback@TTerrainInterface@Toshi@@CG_NPAV12@PAVTRenderInterface@2@"
                               "PAVBeginSceneEvent@32@@Z")
JPOG_OUR_SYMBOL(ourOutputIndex, "?OutputIndex@TTerrainInterface@Toshi@@AAEXPAVTTPatchStrip@2@AAIPAVTTerrainSection@2@"
                                "EEEEEEE@Z")
JPOG_OUR_SYMBOL(ourDecalMeshCreated, "?sm_bCreated@TTerrainDecalMesh@Toshi@@0_NA")
JPOG_OUR_SYMBOL(ourDecalMeshes, "?sm_apMeshes@TTerrainDecalMesh@Toshi@@0PAPAVTSysMesh@2@A")
JPOG_OUR_SYMBOL(ourDecalAlt, "?sm_pAltMaterial@TTerrainDecalMesh@Toshi@@0PAVTMaterial@2@A")
JPOG_OUR_SYMBOL(ourDecalNorm, "?sm_pNormMaterial@TTerrainDecalMesh@Toshi@@0PAVTMaterial@2@A")

namespace
{

template <typename M> M Theirs(const char* name)
{
	return OriginalTerrain<M>(name);
}

template <typename T> T* TheirData(const char* name)
{
	T* data = static_cast<T*>(OriginalModule::TTerrainInterface().Find(name));
	REQUIRE_MESSAGE(data != nullptr, "export not found: " << doctest::String(name));
	return data;
}

uint32_t Bits(float value)
{
	uint32_t bits;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

uint8_t*& Link(uint8_t* at)
{
	return *reinterpret_cast<uint8_t**>(at);
}

void InitRoot(uint8_t* root)
{
	Link(root) = root;
	Link(root + 4) = root;
}

void LinkTail(uint8_t* root, uint8_t* node)
{
	uint8_t* last = Link(root + 4);
	Link(node) = root;
	Link(node + 4) = last;
	Link(last) = node;
	Link(root + 4) = node;
}

// The calls the fakes received: a tag, then the arguments.
std::vector<uint32_t> g_calls;
bool g_highEnd = false;

void Log(std::initializer_list<uint32_t> values)
{
	g_calls.insert(g_calls.end(), values);
}

void LogVector(uint32_t tag, const float* v)
{
	Log({tag, Bits(v[0]), Bits(v[1]), Bits(v[2])});
}

// The terrain shader.
void __fastcall ShaderLightColours(void*, void*, float* sun, float* ambient)
{
	Log({15, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sun)),
	     static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ambient))});
	LogVector(15, sun);
	LogVector(15, ambient);
}
void __fastcall ShaderModulate(void*, void*, float scale)
{
	Log({16, Bits(scale)});
}
void __fastcall ShaderWaterHeight(void*, void*, float height)
{
	Log({17, Bits(height)});
}
bool __fastcall ShaderHighEnd(void*, void*)
{
	Log({51});
	return g_highEnd;
}
void __fastcall ShaderWaterDepth(void*, void*, unsigned int index, float depth)
{
	Log({69, index, Bits(depth)});
}

// Resources: meshes, materials, the grass shader.
void __fastcall DestroyResource(void* self, void*)
{
	Log({6, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self))});
}
void __fastcall MeshUnknown11(void* self, void*, unsigned int flags, float* position)
{
	Log({11, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self)), flags});
	LogVector(11, position);
}

// The grass shader's meshes come from a pool of fakes.
void* const* g_meshVTable = nullptr;
std::vector<void*>* g_meshPool = nullptr;
size_t g_meshPoolNext = 0;

void* __fastcall GrassCreateMesh(void*, void*, const char* name)
{
	Log({17, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(name))});
	return (*g_meshPool)[g_meshPoolNext++];
}
void __fastcall GrassAmbient(void*, void*, float* colour)
{
	LogVector(32, colour);
}
void __fastcall GrassSun(void*, void*, float* colour)
{
	LogVector(33, colour);
}

// The interface's own virtuals.
void* __fastcall FakeActivate(void* self, void*, unsigned int x, unsigned int z, uint8_t* section, void* eye)
{
	Log({7, x, z, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(section)),
	     static_cast<uint32_t>(reinterpret_cast<uintptr_t>(eye)), *reinterpret_cast<uint32_t*>(section + 0xc)});
	return static_cast<uint8_t*>(self) + x * 16 + z;
}

// Buffers are logged by index into the extras or the heap (see Heap).
uint32_t (*g_bufferId)(const void*) = nullptr;

void __fastcall FakeComputeStrata(void*, void*, void* buffer, unsigned int x, unsigned int z, unsigned int lod,
                                  unsigned int old)
{
	Log({110, g_bufferId(buffer), x, z, lod, old});
}
void __fastcall FakeComputeShadow(void*, void*, void* buffer, unsigned int x, unsigned int z, unsigned int lod,
                                  unsigned int old)
{
	Log({120, g_bufferId(buffer), x, z, lod, old});
}

void __fastcall FieldDelete(void* self, void*, unsigned int flags)
{
	Log({2, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self)), flags});
}

struct VTable
{
	void* slots[80] = {};
	template <typename F> VTable& Set(int slot, F function)
	{
		slots[slot] = reinterpret_cast<void*>(function);
		return *this;
	}
};

VTable MakeShaderVTable()
{
	VTable table;
	table.Set(6, &DestroyResource)
	    .Set(15, &ShaderLightColours)
	    .Set(16, &ShaderModulate)
	    .Set(17, &ShaderWaterHeight)
	    .Set(51, &ShaderHighEnd)
	    .Set(69, &ShaderWaterDepth);
	return table;
}

VTable MakeGrassVTable()
{
	VTable table;
	table.Set(6, &DestroyResource).Set(17, &GrassCreateMesh).Set(32, &GrassAmbient).Set(33, &GrassSun);
	return table;
}

VTable MakeResourceVTable()
{
	VTable table;
	table.Set(6, &DestroyResource).Set(11, &MeshUnknown11);
	return table;
}

VTable MakeInterfaceVTable()
{
	VTable table;
	table.Set(7, &FakeActivate).Set(11, &FakeComputeStrata).Set(12, &FakeComputeShadow);
	return table;
}

// A fake object: its vtable pointer and some room for members.
struct Fake
{
	void* const* vtable;
	uint32_t members[0x20];
};

// Heap blocks made by either implementation: pointers to them are replaced by their index (in
// the order they were first seen), the same for both.
struct Heap
{
	std::vector<const uint8_t*> blocks;
	const uint8_t* knownBase = nullptr; // memory of the test's own, not heap blocks
	size_t knownSize = 0;

	uint32_t Map(uint32_t value) const
	{
		for (size_t i = 0; i < blocks.size(); i++)
		{
			if (value == static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blocks[i])))
				return 0xE0000000u | static_cast<uint32_t>(i);
		}
		return value;
	}
	// Adds a block the first time it is seen.
	uint32_t Track(const void* pointer)
	{
		const auto* bytes = static_cast<const uint8_t*>(pointer);
		const bool known = bytes == nullptr || (bytes >= knownBase && bytes < knownBase + knownSize);
		if (!known &&
		    Map(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bytes))) == reinterpret_cast<uintptr_t>(bytes))
			blocks.push_back(bytes);
		return Map(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bytes)));
	}
	std::vector<uint32_t> Normalise(const uint8_t* bytes, size_t size) const
	{
		std::vector<uint32_t> out(size / 4);
		for (size_t i = 0; i < out.size(); i++)
		{
			uint32_t value;
			std::memcpy(&value, bytes + i * 4, 4);
			out[i] = Map(value);
		}
		return out;
	}
};

Heap* g_heap = nullptr;

uint32_t BufferId(const void* buffer)
{
	return g_heap->Track(buffer);
}

const auto g_originalMalloc = [] { return Original<void*(__stdcall*)(int, char*, int)>("?tmalloc@@YGPAXHPADH@Z"); };
const auto g_originalFree = [] { return Original<void(__stdcall*)(void*)>("?tfree@@YGXPAX@Z"); };

} // namespace

TEST_SUITE("TTerrainInterface scene differential" * doctest::skip(TerrainInterfaceMissing()))
{
	TEST_CASE("the colour and water setters drive the shaders like the original")
	{
		const auto lights = Theirs<Method<void, const TVector3*, const TVector3*>>(
		    "?SetLightColours@TTerrainInterface@Toshi@@QAEXABVTVector3@2@0@Z");
		const auto ambient =
		    Theirs<Method<void, const TVector3*>>("?SetAmbientColour@TTerrainInterface@Toshi@@QAEXABVTVector3@2@@Z");
		const auto sun =
		    Theirs<Method<void, const TVector3*>>("?SetSunColour@TTerrainInterface@Toshi@@QAEXABVTVector3@2@@Z");
		const auto water = Theirs<Method<void, float>>("?SetWaterHeight@TTerrainInterface@Toshi@@QAEXM@Z");
		const auto modulate = Theirs<Method<void, float>>("?SetGrassModulateScale@TTerrainInterface@Toshi@@QAEXM@Z");
		const auto waterDepth = Theirs<Method<void>>("?UpdateWaterDepth@TTerrainInterface@Toshi@@QAEXXZ");

		const VTable shaderTable = MakeShaderVTable();
		const VTable grassTable = MakeGrassVTable();
		Fake shader{shaderTable.slots, {}};
		Fake grass{grassTable.slots, {}};
		InputGenerator random(0xc010);
		for (int round = 0; round < 300; round++)
		{
			CAPTURE(round);
			Terrain terrain(3 + round % 3, 3 + round % 2, 70 + round);
			Memory& self = terrain.terrain;
			self.As<void*>(0xd8) = &shader;
			self.As<void*>(0x500) = random.NextInt(0, 3) == 0 ? nullptr : &grass;
			for (int i = 0; i < 6; i++)
				self.As<float>(0x10 + i * 4) = random.NextFloat(0.0f, 1.0f);
			Toshi::TTerrainInterface& ours = terrain.Interface();
			const TVector3 a(random.NextFloat(-2.0f, 2.0f), random.NextFloat(-2.0f, 2.0f),
			                 random.NextFloat(-2.0f, 2.0f));
			const TVector3 b(random.NextFloat(-2.0f, 2.0f), random.NextFloat(-2.0f, 2.0f),
			                 random.NextFloat(-2.0f, 2.0f));
			const float value = random.NextFloat(-10.0f, 10.0f);
			// The arguments may be the interface's own colours.
			const TVector3* first = random.NextInt(0, 4) == 0 ? &self.As<TVector3>(0x10) : &a;
			const TVector3* second = random.NextInt(0, 4) == 0 ? &self.As<TVector3>(0x1c) : &b;
			const std::vector<uint8_t> before = self.Snapshot();
			std::vector<uint32_t> calls[2];
			std::vector<uint8_t> after[2];
			for (int side = 0; side < 2; side++)
			{
				self.Restore(before);
				g_calls.clear();
				{
					GamePrecisionScope precision;
					switch (round % 6)
					{
					case 0:
						side == 0 ? lights(self.Bytes(), first, second) : ours.SetLightColours(*first, *second);
						break;
					case 1:
						side == 0 ? ambient(self.Bytes(), first) : ours.SetAmbientColour(*first);
						break;
					case 2:
						side == 0 ? sun(self.Bytes(), second) : ours.SetSunColour(*second);
						break;
					case 3:
						side == 0 ? water(self.Bytes(), value) : ours.SetWaterHeight(value);
						break;
					case 4:
						side == 0 ? modulate(self.Bytes(), value) : ours.SetGrassModulateScale(value);
						break;
					default:
						side == 0 ? waterDepth(self.Bytes()) : ours.UpdateWaterDepth();
						break;
					}
				}
				calls[side] = g_calls;
				after[side] = self.Snapshot();
			}
			CHECK(calls[0] == calls[1]);
			CHECK(after[0] == after[1]);
			CHECK(!calls[0].empty());
		}
	}

	TEST_CASE("the strata and shadow caches match the original")
	{
		using Cache = Method<void*, unsigned int, unsigned int, void*>;
		const auto cacheStrata = Theirs<Cache>(
		    "?CacheStrataBuffer@TTerrainInterface@Toshi@@QAEPAVTStrataFieldBuffer@2@IIPAVTTerrainSection@2@@Z");
		const auto cacheShadow = Theirs<Cache>(
		    "?CacheShadowBuffer@TTerrainInterface@Toshi@@QAEPAVTShadowFieldBuffer@2@IIPAVTTerrainSection@2@@Z");
		const auto thrashedShadow = Theirs<Method<int>>("?GetNumThrashedShadow@TTerrainInterface@Toshi@@QAEHXZ");
		const auto thrashedStrata = Theirs<Method<int>>("?GetNumThrashedStrata@TTerrainInterface@Toshi@@QAEHXZ");
		const auto originalFree = g_originalFree();

		const VTable shaderTable = MakeShaderVTable();
		const VTable interfaceTable = MakeInterfaceVTable();
		Fake shader{shaderTable.slots, {}};
		constexpr size_t BUFFER = 0x20;
		constexpr int BUFFERS = 32;
		Memory extras(BUFFERS * 2 * BUFFER);
		uint8_t* const strataAt = extras.Bytes();
		uint8_t* const shadowAt = strataAt + BUFFERS * BUFFER;
		Heap heap;
		heap.knownBase = extras.Bytes();
		heap.knownSize = extras.Size();
		g_heap = &heap;
		g_bufferId = &BufferId;

		InputGenerator random(0xcac8);
		int allocated = 0, thrashed = 0, reused = 0;
		for (int round = 0; round < 500; round++)
		{
			CAPTURE(round);
			Terrain terrain(3, 3, 80 + round % 5);
			uint8_t* const self = terrain.terrain.Bytes();
			terrain.terrain.As<void* const*>(0) = interfaceTable.slots;
			terrain.terrain.As<void*>(0xd8) = &shader;
			std::memset(extras.Bytes(), 0xcd, extras.Size());
			for (size_t root = 0x40; root <= 0x58; root += 8)
				InitRoot(self + root);
			g_highEnd = random.NextInt(0, 1) == 0;
			int strata = 0, shadow = 0;
			for (int i = random.NextInt(0, 2); i > 0; i--)
			{
				uint8_t* buffer = strataAt + BUFFER * strata++;
				LinkTail(self + 0x40, buffer);
				buffer[10] = 0xff;
			}
			for (int i = random.NextInt(0, 2); i > 0; i--)
			{
				uint8_t* buffer = shadowAt + BUFFER * shadow++;
				LinkTail(self + 0x50, buffer);
				buffer[10] = 0xff;
			}
			unsigned int usedStrata = 0, usedShadow = 0;
			for (unsigned int i = 0; i < terrain.Count(); i++)
			{
				uint8_t* section = reinterpret_cast<uint8_t*>(terrain.Section(i));
				*reinterpret_cast<unsigned int*>(section + 0x18) = random.NextU32();
				*reinterpret_cast<unsigned int*>(section + 0x1c) = random.NextU32();
				if (random.NextInt(0, 2) == 0)
				{
					uint8_t* buffer = strataAt + BUFFER * strata++;
					LinkTail(self + 0x48, buffer);
					buffer[10] = static_cast<uint8_t>(random.NextInt(0, 3));
					Link(buffer + 0xc) = section;
					Link(section + 0x24) = buffer;
					usedStrata++;
				}
				if (random.NextInt(0, 2) == 0)
				{
					uint8_t* buffer = shadowAt + BUFFER * shadow++;
					LinkTail(self + 0x58, buffer);
					buffer[10] = static_cast<uint8_t>(random.NextInt(0, 3));
					Link(buffer + 0xc) = section;
					Link(section + 0x28) = buffer;
					usedShadow++;
				}
			}
			// A full cache must have a buffer to take.
			terrain.terrain.As<unsigned int>(0x60) = usedStrata;
			terrain.terrain.As<unsigned int>(0x64) = usedShadow;
			terrain.terrain.As<unsigned int>(0x34) = usedStrata + random.NextInt(usedStrata == 0 ? 1 : 0, 2);
			terrain.terrain.As<unsigned int>(0x38) = usedShadow + random.NextInt(usedShadow == 0 ? 1 : 0, 2);

			std::vector<std::pair<int, unsigned int>> operations;
			for (int i = random.NextInt(1, 6); i > 0; i--)
				operations.emplace_back(random.NextInt(0, 1), random.NextInt(0, terrain.Count() - 1));
			Toshi::TTerrainInterface& ours = terrain.Interface();
			const std::vector<uint8_t> selfBefore = terrain.terrain.Snapshot();
			const std::vector<uint8_t> sectionsBefore = terrain.sections.Snapshot();
			const std::vector<uint8_t> extrasBefore = extras.Snapshot();
			struct Outcome
			{
				std::vector<uint32_t> calls, results, self, sections, extras, blocks;
				int strataThrashed = 0, shadowThrashed = 0;
				bool operator==(const Outcome&) const = default;
			};
			Outcome outcome[2];
			for (int side = 0; side < 2; side++)
			{
				terrain.terrain.Restore(selfBefore);
				terrain.sections.Restore(sectionsBefore);
				extras.Restore(extrasBefore);
				heap.blocks.clear();
				g_calls.clear();
				Outcome& out = outcome[side];
				const int strataStart = side == 0 ? thrashedStrata(self) : ours.GetNumThrashedStrata();
				const int shadowStart = side == 0 ? thrashedShadow(self) : ours.GetNumThrashedShadow();
				for (const auto& [kind, index] : operations)
				{
					Toshi::TTerrainSection* section = terrain.Section(index);
					const unsigned int x = index % 3, z = index / 3;
					const auto track = [&](void* result) { out.results.push_back(heap.Track(result)); };
					if (kind == 0)
						track(side == 0 ? cacheStrata(self, x, z, section) : ours.CacheStrataBuffer(x, z, section));
					else
						track(side == 0 ? cacheShadow(self, x, z, section) : ours.CacheShadowBuffer(x, z, section));
				}
				out.strataThrashed = (side == 0 ? thrashedStrata(self) : ours.GetNumThrashedStrata()) - strataStart;
				out.shadowThrashed = (side == 0 ? thrashedShadow(self) : ours.GetNumThrashedShadow()) - shadowStart;
				out.calls = g_calls;
				out.self = heap.Normalise(self, terrain.terrain.Size());
				out.sections = heap.Normalise(terrain.sections.Bytes(), terrain.sections.Size());
				out.extras = heap.Normalise(extras.Bytes(), extras.Size());
				for (const uint8_t* block : heap.blocks)
				{
					// The header (links, position, level, section) is all either one sets; byte 11 is padding.
					std::vector<uint32_t> header = heap.Normalise(block, 0x10);
					header[2] &= 0x00ffffffu;
					out.blocks.insert(out.blocks.end(), header.begin(), header.end());
				}
				for (const uint8_t* block : heap.blocks)
					side == 0 ? originalFree(const_cast<uint8_t*>(block)) : tfree(const_cast<uint8_t*>(block));
				allocated += static_cast<int>(heap.blocks.size());
			}
			thrashed += outcome[0].strataThrashed + outcome[0].shadowThrashed;
			for (uint32_t result : outcome[0].results)
				reused += result != 0 && (result & 0xE0000000u) != 0xE0000000u;
			CHECK(outcome[0].calls == outcome[1].calls);
			CHECK(outcome[0].results == outcome[1].results);
			CHECK(outcome[0].self == outcome[1].self);
			CHECK(outcome[0].sections == outcome[1].sections);
			CHECK(outcome[0].extras == outcome[1].extras);
			CHECK(outcome[0].blocks == outcome[1].blocks);
			CHECK(outcome[0].strataThrashed == outcome[1].strataThrashed);
			CHECK(outcome[0].shadowThrashed == outcome[1].shadowThrashed);
		}
		g_heap = nullptr;
		// Every path was taken.
		CHECK(allocated > 100);
		CHECK(thrashed > 100);
		CHECK(reused > 100);
	}

	TEST_CASE("section sets match the original")
	{
		using Sphere = Method<void, TVector3*, float, TVector3*, TVector2*, void*>;
		const auto sphere = Theirs<Sphere>(
		    "?GetSectionSetSphere@TTerrainInterface@Toshi@@UAEXAAVTVector3@2@M0AAVTVector2@2@AAV?$TQList@"
		    "VTTerrainSectionSetElem@Toshi@@@2@@Z");
		const auto discard = Theirs<Method<void, void*>>(
		    "?DiscardSectionList@TTerrainInterface@Toshi@@UAEXAAV?$TQList@VTTerrainSectionSetElem@Toshi@@@2@@Z");
		const auto originalFree = g_originalFree();

		constexpr size_t ELEM = 0x10;
		constexpr int ELEMS = 40;
		Memory extras(ELEMS * ELEM);
		Heap heap;
		InputGenerator random(0x5e75);
		int inSets = 0, allocated = 0;
		for (int round = 0; round < 1500; round++)
		{
			CAPTURE(round);
			const unsigned int sectionsX = 3 + round % 4, sectionsZ = 3 + round % 3;
			Terrain terrain(sectionsX, sectionsZ, 90 + round % 7);
			uint8_t* const self = terrain.terrain.Bytes();
			InitRoot(self + 0x98);
			std::memset(extras.Bytes(), 0xcd, extras.Size());
			for (int i = random.NextInt(0, 3) == 0 ? ELEMS : random.NextInt(0, 6); i > 0; i--)
				LinkTail(self + 0x98, extras.Bytes() + ELEM * (i - 1));
			// The caller's list: a root and a count the functions never touch.
			Memory list(0xc);
			InitRoot(list.Bytes());
			list.As<int>(8) = 12345;

			const float sizeX = static_cast<float>(sectionsX * 16), sizeZ = static_cast<float>(sectionsZ * 16);
			TVector3 centre(random.NextFloat(-20.0f, sizeX + 20.0f), random.NextFloat(-5.0f, 5.0f),
			                random.NextFloat(-20.0f, sizeZ + 20.0f));
			const float radius = random.NextInt(0, 9) == 0 ? 0.0f : random.NextFloat(0.0f, 40.0f);
			float height = random.NextFloat(0.5f, 60.0f);
			if (random.NextInt(0, 1) == 0)
				height = -height;
			TVector3 eye(random.NextFloat(-30.0f, 30.0f), height, random.NextFloat(-30.0f, 30.0f));
			TVector2 direction(random.NextFloat(-1.0f, 1.0f), random.NextFloat(-1.0f, 1.0f));
			if (random.NextInt(0, 20) == 0)
				eye.y = 0.0f;

			Toshi::TTerrainInterface& ours = terrain.Interface();
			const std::vector<uint8_t> selfBefore = terrain.terrain.Snapshot();
			const std::vector<uint8_t> extrasBefore = extras.Snapshot();
			std::vector<uint32_t> outcome[2];
			for (int side = 0; side < 2; side++)
			{
				terrain.terrain.Restore(selfBefore);
				extras.Restore(extrasBefore);
				InitRoot(list.Bytes());
				heap.blocks.clear();
				auto& typedList = list.As<Toshi::TQList<TTerrainSectionSetElem>>();
				{
					GamePrecisionScope precision;
					side == 0
					    ? sphere(self, &centre, radius, &eye, &direction, list.Bytes())
					    : ours.Toshi::TTerrainInterface::GetSectionSetSphere(centre, radius, eye, direction, typedList);
				}
				// The set, element by element: where it came from, its weight and section.
				std::vector<uint32_t>& out = outcome[side];
				for (uint8_t* node = Link(list.Bytes()); node != list.Bytes(); node = Link(node))
				{
					const bool spare = node >= extras.Bytes() && node < extras.Bytes() + extras.Size();
					out.push_back(spare ? static_cast<uint32_t>(node - extras.Bytes()) : 0xffffffffu);
					out.push_back(*reinterpret_cast<uint32_t*>(node + 8));
					out.push_back(static_cast<uint32_t>(Link(node + 0xc) - terrain.sections.Bytes()));
					if (!spare)
						heap.blocks.push_back(node);
					inSets++;
				}
				out.push_back(static_cast<uint32_t>(list.As<int>(8)));
				const std::vector<uint32_t> selfAfter = heap.Normalise(self, terrain.terrain.Size());
				out.insert(out.end(), selfAfter.begin(), selfAfter.end());
				allocated += static_cast<int>(heap.blocks.size());

				// Then back to the spares: the heap ones go first, so they are not in the snapshot.
				for (const uint8_t* block : heap.blocks)
				{
					auto* node = const_cast<uint8_t*>(block);
					Link(Link(node + 4)) = Link(node);
					Link(Link(node) + 4) = Link(node + 4);
					side == 0 ? originalFree(node) : tfree(node);
				}
				side == 0 ? discard(self, list.Bytes()) : ours.Toshi::TTerrainInterface::DiscardSectionList(typedList);
				const std::vector<uint8_t> selfDiscarded = terrain.terrain.Snapshot();
				const std::vector<uint8_t> extrasDiscarded = extras.Snapshot();
				out.insert(out.end(), selfDiscarded.begin(), selfDiscarded.end());
				out.insert(out.end(), extrasDiscarded.begin(), extrasDiscarded.end());
				out.push_back(Link(list.Bytes()) == list.Bytes());
				out.push_back(static_cast<uint32_t>(list.As<int>(8)));
			}
			CHECK(outcome[0] == outcome[1]);
		}
		CHECK(inSets > 5000);
		CHECK(allocated > 500);
	}

	TEST_CASE("activation through the vtable matches the original")
	{
		const auto activate = Theirs<Method<void*, void*, void*>>(
		    "?ActivateTerrainSection@TTerrainInterface@Toshi@@UAEPAVTTerrainSection@2@PAV32@PAVTVector3@2@@Z");
		const auto temp = Theirs<Method<void*, void*>>(
		    "?ActivateTempSection@TTerrainInterface@Toshi@@UAEPAVTTerrainSection@2@PAVTVector3@2@@Z");
		const VTable interfaceTable = MakeInterfaceVTable();
		InputGenerator random(0xac71);
		for (int round = 0; round < 400; round++)
		{
			CAPTURE(round);
			Terrain terrain(4, 3, 100 + round % 3);
			uint8_t* const self = terrain.terrain.Bytes();
			terrain.terrain.As<void* const*>(0) = interfaceTable.slots;
			for (size_t root = 0xa0; root <= 0xb0; root += 8)
				InitRoot(self + root);
			for (unsigned int i = 0; i < terrain.Count(); i++)
			{
				const int list = random.NextInt(0, 5);
				if (list < 3)
					LinkTail(self + 0xa0 + list * 8, reinterpret_cast<uint8_t*>(terrain.Section(i)));
			}
			Toshi::TTerrainInterface& ours = terrain.Interface();
			Toshi::TTerrainSection* section = terrain.Section(random.NextInt(0, terrain.Count() - 1));
			TVector3 eye(1.0f, 2.0f, 3.0f);
			const std::vector<uint8_t> selfBefore = terrain.terrain.Snapshot();
			const std::vector<uint8_t> sectionsBefore = terrain.sections.Snapshot();
			std::vector<uint32_t> outcome[2];
			for (int side = 0; side < 2; side++)
			{
				terrain.terrain.Restore(selfBefore);
				terrain.sections.Restore(sectionsBefore);
				g_calls.clear();
				void* results[2];
				results[0] = side == 0 ? activate(self, section, &eye)
				                       : ours.Toshi::TTerrainInterface::ActivateTerrainSection(section, &eye);
				results[1] = side == 0 ? temp(self, &eye) : ours.Toshi::TTerrainInterface::ActivateTempSection(&eye);
				std::vector<uint32_t>& out = outcome[side];
				out = g_calls;
				for (void* result : results)
					out.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(result)));
				const std::vector<uint8_t> sections = terrain.sections.Snapshot();
				out.insert(out.end(), sections.begin(), sections.end());
			}
			CHECK(outcome[0] == outcome[1]);
		}
	}

	TEST_CASE("device loss, scene start and strip output match the original")
	{
		const auto lost = Theirs<Method<bool>>("?OnLostDevice@TTerrainInterface@Toshi@@QAE_NXZ");
		const auto reset = Theirs<Method<bool>>("?OnResetDevice@TTerrainInterface@Toshi@@QAE_NXZ");
		const auto beginScene = OriginalTerrain<bool(__stdcall*)(void*, void*, void*)>(
		    "?BeginSceneCallback@TTerrainInterface@Toshi@@CG_NPAV12@PAVTRenderInterface@2@PAVBeginSceneEvent@32@@Z");
		using Output = Method<void, void*, unsigned int*, void*, unsigned char, unsigned char, unsigned char,
		                      unsigned char, unsigned char, unsigned char, unsigned char>;
		const auto output = Theirs<Output>(
		    "?OutputIndex@TTerrainInterface@Toshi@@AAEXPAVTTPatchStrip@2@AAIPAVTTerrainSection@2@EEEEEEE@Z");
		const auto ourBeginSceneCallback = reinterpret_cast<bool(__stdcall*)(void*, void*, void*)>(&ourBeginScene);
		const Output ourOutput{static_cast<void*>(&ourOutputIndex)};
		void** theirInterface = TheirData<void*>("?ms_pTerrainInterface@TTerrainInterface@Toshi@@0PAV12@A");
		void** ourInterface = OurSymbol<void*>(ourSceneTerrainInterface);
		unsigned int* theirGrassCacheSize =
		    TheirData<unsigned int>("?s_ui32DefaultGrassMeshCacheSize@TTerrainInterface@Toshi@@2IA");
		const unsigned int savedTheirs = *theirGrassCacheSize;
		const unsigned int savedOurs = Toshi::TTerrainInterface::s_ui32DefaultGrassMeshCacheSize;
		const auto thrashedStrata = Theirs<Method<int>>("?GetNumThrashedStrata@TTerrainInterface@Toshi@@QAEHXZ");

		const VTable grassTable = MakeGrassVTable();
		const VTable resourceTable = MakeResourceVTable();
		Fake grass{grassTable.slots, {}};
		constexpr int GRASSES = 10;
		std::vector<Fake> meshes(40, Fake{resourceTable.slots, {}});
		std::vector<void*> pool;
		for (Fake& mesh : meshes)
			pool.push_back(&mesh);
		g_meshPool = &pool;
		Memory grassCache(GRASSES * 0x14);
		Memory strips(64 * 7);

		InputGenerator random(0xde71);
		for (int round = 0; round < 300; round++)
		{
			CAPTURE(round);
			Terrain terrain(3, 4, 110 + round % 4);
			uint8_t* const self = terrain.terrain.Bytes();
			terrain.terrain.As<void*>(0x500) = &grass;
			terrain.terrain.As<uint8_t*>(0xc4) = grassCache.Bytes();
			for (size_t root = 0x40; root <= 0x58; root += 8)
				InitRoot(self + root);
			for (size_t root = 0x90; root <= 0xb8; root += 8)
				InitRoot(self + root);
			for (unsigned int i = 0; i < terrain.Count(); i++)
			{
				*reinterpret_cast<unsigned int*>(reinterpret_cast<uint8_t*>(terrain.Section(i)) + 0x20) =
				    random.NextU32();
				const int list = random.NextInt(0, 3);
				if (list < 3)
					LinkTail(self + 0xa0 + list * 8, reinterpret_cast<uint8_t*>(terrain.Section(i)));
			}
			for (int i = 0; i < GRASSES; i++)
			{
				uint8_t* entry = grassCache.Bytes() + i * 0x14;
				std::memset(entry, 0, 0x14);
				InitRoot(entry);
				Link(entry + 8) = random.NextInt(0, 1) == 0 ? nullptr : reinterpret_cast<uint8_t*>(&meshes[i]);
				*reinterpret_cast<uint32_t*>(entry + 0x10) = random.NextU32();
				if (random.NextInt(0, 1) == 0)
					LinkTail(self + 0xb8, entry);
			}
			*theirGrassCacheSize = Toshi::TTerrainInterface::s_ui32DefaultGrassMeshCacheSize =
			    random.NextInt(0, GRASSES);
			// Near the wrap of the activation stamp, sometimes.
			terrain.terrain.As<unsigned int>(4) = random.NextInt(0, 1) == 0 ? 0xffffffffu : random.NextU32();
			terrain.terrain.As<int>(8) = random.NextInt(0, 100);
			terrain.terrain.As<uint8_t>(0xc) = 1;
			const int operation = round % 4;
			unsigned char bytes[7];
			for (unsigned char& byte : bytes)
				byte = static_cast<unsigned char>(random.NextU32());
			unsigned int count = random.NextInt(0, 60);
			const bool noInterface = random.NextInt(0, 5) == 0;

			Toshi::TTerrainInterface& ours = terrain.Interface();
			const std::vector<uint8_t> selfBefore = terrain.terrain.Snapshot();
			const std::vector<uint8_t> sectionsBefore = terrain.sections.Snapshot();
			const std::vector<uint8_t> grassBefore = grassCache.Snapshot();
			const std::vector<uint8_t> stripsBefore = strips.Snapshot();
			const unsigned int countBefore = count;
			std::vector<uint32_t> outcome[2];
			for (int side = 0; side < 2; side++)
			{
				terrain.terrain.Restore(selfBefore);
				terrain.sections.Restore(sectionsBefore);
				grassCache.Restore(grassBefore);
				strips.Restore(stripsBefore);
				count = countBefore;
				g_calls.clear();
				g_meshPoolNext = 20;
				*theirInterface = *ourInterface = noInterface ? nullptr : self;
				uint32_t result = 0;
				switch (operation)
				{
				case 0:
					result = side == 0 ? lost(self) : ours.OnLostDevice();
					break;
				case 1:
					result = side == 0 ? reset(self) : ours.OnResetDevice();
					break;
				case 2:
					result =
					    side == 0 ? beginScene(self, nullptr, nullptr) : ourBeginSceneCallback(self, nullptr, nullptr);
					// The thrash counters are cleared.
					CHECK((side == 0 ? thrashedStrata(self) : ours.GetNumThrashedStrata()) == 0);
					break;
				default:
					(side == 0 ? output : ourOutput)(self, strips.Bytes(), &count, nullptr, bytes[0], bytes[1],
					                                 bytes[2], bytes[3], bytes[4], bytes[5], bytes[6]);
					break;
				}
				std::vector<uint32_t>& out = outcome[side];
				out = g_calls;
				out.push_back(result);
				out.push_back(count);
				for (const std::vector<uint8_t>& memory : {terrain.terrain.Snapshot(), terrain.sections.Snapshot(),
				                                           grassCache.Snapshot(), strips.Snapshot()})
					out.insert(out.end(), memory.begin(), memory.end());
			}
			*theirInterface = *ourInterface = nullptr;
			CAPTURE(operation);
			CHECK(outcome[0] == outcome[1]);
		}
		g_meshPool = nullptr;
		*theirGrassCacheSize = savedTheirs;
		Toshi::TTerrainInterface::s_ui32DefaultGrassMeshCacheSize = savedOurs;
	}

	TEST_CASE("destroying the decal meshes matches the original")
	{
		const auto destroy = OriginalTerrain<void(__stdcall*)()>("?Destroy@TTerrainDecalMesh@Toshi@@SGXXZ");
		bool* theirCreated = TheirData<bool>("?sm_bCreated@TTerrainDecalMesh@Toshi@@0_NA");
		void*** theirMeshes = TheirData<void**>("?sm_apMeshes@TTerrainDecalMesh@Toshi@@0PAPAVTSysMesh@2@A");
		void** theirAlt = TheirData<void*>("?sm_pAltMaterial@TTerrainDecalMesh@Toshi@@0PAVTMaterial@2@A");
		void** theirNorm = TheirData<void*>("?sm_pNormMaterial@TTerrainDecalMesh@Toshi@@0PAVTMaterial@2@A");
		bool* ourCreated = OurSymbol<bool>(ourDecalMeshCreated);
		void*** ourMeshes = OurSymbol<void**>(ourDecalMeshes);
		void** ourAlt = OurSymbol<void*>(ourDecalAlt);
		void** ourNorm = OurSymbol<void*>(ourDecalNorm);
		const auto originalMalloc = g_originalMalloc();

		const VTable resourceTable = MakeResourceVTable();
		std::vector<Fake> meshes(16, Fake{resourceTable.slots, {}});
		for (int round = 0; round < 4; round++)
		{
			const bool created = round % 2 == 0;
			std::vector<uint32_t> outcome[2];
			for (int side = 0; side < 2; side++)
			{
				bool* flag = side == 0 ? theirCreated : ourCreated;
				void*** array = side == 0 ? theirMeshes : ourMeshes;
				*flag = created;
				*array = static_cast<void**>(side == 0 ? originalMalloc(16 * sizeof(void*), nullptr, -1)
				                                       : tmalloc(16 * sizeof(void*), nullptr, -1));
				for (int i = 0; i < 16; i++)
					(*array)[i] = &meshes[(i * 7 + round) % 16];
				(side == 0 ? theirAlt : ourAlt)[0] = &meshes[0];
				(side == 0 ? theirNorm : ourNorm)[0] = &meshes[1];
				void** const allocatedArray = *array;
				g_calls.clear();
				side == 0 ? destroy() : Toshi::TTerrainDecalMesh::Destroy();
				outcome[side] = g_calls;
				outcome[side].push_back(*flag);
				outcome[side].push_back(*array == nullptr);
				outcome[side].push_back((side == 0 ? theirAlt : ourAlt)[0] == nullptr);
				outcome[side].push_back((side == 0 ? theirNorm : ourNorm)[0] == nullptr);
				if (!created)
				{
					// Nothing was freed.
					side == 0 ? g_originalFree()(allocatedArray) : tfree(allocatedArray);
				}
				*array = nullptr;
				*flag = false;
				(side == 0 ? theirAlt : ourAlt)[0] = nullptr;
				(side == 0 ? theirNorm : ourNorm)[0] = nullptr;
			}
			CAPTURE(round);
			CHECK(outcome[0] == outcome[1]);
		}
	}

	TEST_CASE("Destroy releases everything like the original")
	{
		const auto destroy = Theirs<Method<void>>("?Destroy@TTerrainInterface@Toshi@@UAEXXZ");
		const auto build = Method<void*, void*>{
		    static_cast<uint8_t*>(OriginalModule::TTerrainInterface().Find(
		        "?CullTerrain@TTerrainInterface@Toshi@@UAEXPAVTPlane@2@IPAPAVTTerrainSection@2@I0H@Z")) -
		    0xb410 + 0x79b0};
		const auto originalMalloc = g_originalMalloc();
		using TI = Toshi::TTerrainInterface;
		unsigned int* theirMeshCacheSize =
		    TheirData<unsigned int>("?s_ui32DefaultMeshBufferCacheSize@TTerrainInterface@Toshi@@2IA");
		unsigned int* theirGrassCacheSize =
		    TheirData<unsigned int>("?s_ui32DefaultGrassMeshCacheSize@TTerrainInterface@Toshi@@2IA");
		const unsigned int saved[4] = {*theirMeshCacheSize, *theirGrassCacheSize, TI::s_ui32DefaultMeshBufferCacheSize,
		                               TI::s_ui32DefaultGrassMeshCacheSize};

		const VTable shaderTable = MakeShaderVTable();
		const VTable grassTable = MakeGrassVTable();
		const VTable resourceTable = MakeResourceVTable();
		VTable fieldTable;
		fieldTable.Set(2, &FieldDelete);
		constexpr int MESHES = 8, GRASSES = 6;
		InputGenerator random(0xd357);
		for (int round = 0; round < 40; round++)
		{
			CAPTURE(round);
			const unsigned int sectionsX = 3 + round % 3, sectionsZ = 3 + round % 2;
			*theirMeshCacheSize = TI::s_ui32DefaultMeshBufferCacheSize = random.NextInt(0, MESHES);
			*theirGrassCacheSize = TI::s_ui32DefaultGrassMeshCacheSize = random.NextInt(0, GRASSES);
			std::vector<uint32_t> outcome[2];
			for (int side = 0; side < 2; side++)
			{
				const auto allocate = [&](size_t size)
				{
					return static_cast<uint8_t*>(side == 0 ? originalMalloc(static_cast<int>(size), nullptr, -1)
					                                       : tmalloc(static_cast<int>(size), nullptr, -1));
				};
				InputGenerator sideRandom(round);
				Terrain terrain(sectionsX, sectionsZ, 120 + round);
				uint8_t* const self = terrain.terrain.Bytes();
				Fake shader{shaderTable.slots, {}};
				shader.members[0x60 / 4 - 1] = 0x1234;
				Fake grass{grassTable.slots, {}};
				std::vector<Fake> resources(MESHES + GRASSES + 7, Fake{resourceTable.slots, {}});
				Memory meshCache(MESHES * 0x14), grassCache(GRASSES * 0x14);
				for (size_t root = 0x40; root <= 0x58; root += 8)
					InitRoot(self + root);
				for (size_t root = 0x90; root <= 0xb8; root += 8)
					InitRoot(self + root);
				new (self + 0x7c)
				    Toshi::TListener<TI, Toshi::TRenderInterface, Toshi::TRenderInterface::BeginSceneEvent>;
				terrain.terrain.As<void*>(0xd8) = &shader;
				terrain.terrain.As<void*>(0x500) = sideRandom.NextInt(0, 3) == 0 ? nullptr : &grass;
				terrain.terrain.As<uint8_t*>(0xc0) = meshCache.Bytes();
				terrain.terrain.As<uint8_t*>(0xc4) = grassCache.Bytes();
				for (int i = 0; i < MESHES; i++)
				{
					uint8_t* entry = meshCache.Bytes() + i * 0x14;
					InitRoot(entry);
					Link(entry + 0xc) =
					    sideRandom.NextInt(0, 2) == 0 ? nullptr : reinterpret_cast<uint8_t*>(&resources[i]);
					if (sideRandom.NextInt(0, 1) == 0)
						LinkTail(self + 0x90, entry);
				}
				for (int i = 0; i < GRASSES; i++)
				{
					uint8_t* entry = grassCache.Bytes() + i * 0x14;
					InitRoot(entry);
					Link(entry + 8) =
					    sideRandom.NextInt(0, 2) == 0 ? nullptr : reinterpret_cast<uint8_t*>(&resources[MESHES + i]);
					if (sideRandom.NextInt(0, 1) == 0)
						LinkTail(self + 0xb8, entry);
				}
				for (int i = 0; i < 7; i++)
					terrain.terrain.As<void*>(0xdc + i * 4) = &resources[MESHES + GRASSES + i];
				// Buffers and section set elements from this side's allocator.
				const size_t sizes[5] = {sizeof(Toshi::TStrataFieldBuffer), sizeof(Toshi::TStrataFieldBuffer),
				                         sizeof(Toshi::TShadowFieldBuffer), sizeof(Toshi::TShadowFieldBuffer), 0x10};
				const size_t roots[5] = {0x40, 0x48, 0x50, 0x58, 0x98};
				for (int list = 0; list < 5; list++)
				{
					for (int i = sideRandom.NextInt(0, 3); i > 0; i--)
						LinkTail(self + roots[list], allocate(sizes[list]));
				}
				terrain.terrain.As<unsigned int>(0x60) = 5;
				terrain.terrain.As<unsigned int>(0x64) = 6;
				// The sections as Create makes them: an array with its count before it.
				uint8_t* array = allocate(4 + terrain.Count() * SECTION_SIZE);
				*reinterpret_cast<uint32_t*>(array) = terrain.Count();
				for (unsigned int i = 0; i < terrain.Count(); i++)
				{
					auto* section = new (array + 4 + i * SECTION_SIZE) Toshi::TTerrainSection;
					section->SetPos(i % sectionsX, i / sectionsX);
					const int list = sideRandom.NextInt(0, 4);
					if (list < 3)
						LinkTail(self + 0xa0 + list * 8, reinterpret_cast<uint8_t*>(section));
				}
				terrain.terrain.As<uint8_t*>(0x30) = array + 4;
				// The quad tree, built by this side.
				uint8_t* tree = nullptr;
				if (sideRandom.NextInt(0, 3) != 0)
				{
					tree = allocate(0xc);
					if (side == 0)
						build(tree, self);
					else
						new (tree) jpog::TerrainQuadTree(&terrain.Interface());
				}
				terrain.terrain.As<uint8_t*>(0x2c) = tree;
				// The height field gets a fake vtable for its deletion.
				void* const* fieldVTable = *reinterpret_cast<void* const**>(&terrain.field);
				*reinterpret_cast<void* const**>(&terrain.field) = fieldTable.slots;

				g_calls.clear();
				side == 0 ? destroy(self) : terrain.Interface().Toshi::TTerrainInterface::Destroy();
				*reinterpret_cast<void* const**>(&terrain.field) = fieldVTable;

				std::vector<uint32_t>& out = outcome[side];
				// Fake addresses differ between the sides: they are logged by index.
				for (size_t i = 0; i < g_calls.size(); i++)
				{
					uint32_t value = g_calls[i];
					for (size_t r = 0; r < resources.size(); r++)
						value = value == reinterpret_cast<uintptr_t>(&resources[r])
						            ? 0xF0000000u + static_cast<uint32_t>(r)
						            : value;
					value = value == reinterpret_cast<uintptr_t>(&grass) ? 0xF1000000u : value;
					value = value == reinterpret_cast<uintptr_t>(&terrain.field) ? 0xF2000000u : value;
					out.push_back(value);
				}
				for (size_t offset = 0; offset < terrain.terrain.Size(); offset += 4)
				{
					uint32_t value = terrain.terrain.As<uint32_t>(offset);
					const uint32_t base = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self));
					if (offset == 0xd8 || offset == 0x500 || offset == 0xc0 || offset == 0xc4)
						continue; // the fakes and caches of each side
					if (value >= base && value < base + terrain.terrain.Size())
						value = 0xE0000000u + (value - base);
					out.push_back(value);
				}
				out.push_back(shader.members[0x60 / 4 - 1]);
				const std::vector<uint8_t> meshes = meshCache.Snapshot();
				const std::vector<uint8_t> grasses = grassCache.Snapshot();
				for (size_t offset = 0; offset < meshes.size(); offset += 0x14)
					out.push_back(*reinterpret_cast<const uint32_t*>(&meshes[offset + 0xc]) != 0);
				for (size_t offset = 0; offset < grasses.size(); offset += 0x14)
					out.push_back(*reinterpret_cast<const uint32_t*>(&grasses[offset + 8]) != 0);
			}
			CHECK(outcome[0] == outcome[1]);
		}
		*theirMeshCacheSize = saved[0];
		*theirGrassCacheSize = saved[1];
		TI::s_ui32DefaultMeshBufferCacheSize = saved[2];
		TI::s_ui32DefaultGrassMeshCacheSize = saved[3];
	}
}

#endif
