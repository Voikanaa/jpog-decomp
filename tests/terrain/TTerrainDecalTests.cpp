#include "support/Differential.h"
#include "support/FloatCompare.h"
#include "support/OriginalModule.h"
#include "support/OurSymbol.h"
#include "terrain/TerrainTestSupport.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/terrain/TTerrainDecal.h"
#include "toshi/terrain/TTerrainDecalSection.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <limits>
#include <vector>

using Toshi::TPlane;
using Toshi::TTerrainDecal;
using Toshi::TTerrainDecalSection;
using Toshi::TVector2;
using Toshi::TVector3;
using namespace jpog::test;

// ---------------------------------------------------------------------------------------------
// Unit tests (all platforms)
// ---------------------------------------------------------------------------------------------

TEST_SUITE("TTerrainDecalSection")
{
	TEST_CASE("clipping a square to a half plane keeps the inside")
	{
		TVector2 positions[4] = {TVector2(0, 0), TVector2(2, 0), TVector2(2, 2), TVector2(0, 2)};
		TVector2 uvs[4] = {TVector2(0, 0), TVector2(1, 0), TVector2(1, 1), TVector2(0, 1)};
		TVector2 outPositions[16];
		TVector2 outUVs[16];
		signed char count = 0;
		TVector3 plane(1.0f, 0.0f, 1.0f); // x >= 1
		REQUIRE(TTerrainDecalSection::ClipPolygon2D(positions, uvs, 4, outPositions, outUVs, count, &plane, 1));
		CHECK(count == 4);
		for (int i = 0; i < count; i++)
		{
			CHECK(outPositions[i].x >= 1.0f);
			CHECK(outUVs[i].x == doctest::Approx(outPositions[i].x / 2.0f));
		}

		TVector3 outside(1.0f, 0.0f, 5.0f); // x >= 5: nothing left
		CHECK_FALSE(TTerrainDecalSection::ClipPolygon2D(positions, uvs, 4, outPositions, outUVs, count, &outside, 1));
		CHECK(count == 0);
	}

	TEST_CASE("the distance to a 2D plane")
	{
		TVector2 point(3.0f, 4.0f);
		TVector3 plane(0.0f, 1.0f, 1.0f);
		CHECK(TTerrainDecalSection::DistPointTo2DPlane(&point, &plane) == 3.0f);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

JPOG_OUR_SYMBOL(ourGeomBuffer, "?s_avGeomBuffer@TTerrainDecalSection@Toshi@@0PAVTVector2@2@A")
JPOG_OUR_SYMBOL(ourUVBuffer, "?s_avUVBuffer@TTerrainDecalSection@Toshi@@0PAVTVector2@2@A")
JPOG_OUR_SYMBOL(ourAddClipped, "?AddClippedPolyToBuffer@TTerrainDecalSection@Toshi@@AAEXAAF0C@Z")
JPOG_OUR_SYMBOL(ourBuildFromPolyList, "?BuildMeshesFromPolyList@TTerrainDecalSection@Toshi@@AAEXXZ")
JPOG_OUR_SYMBOL(ourSortByMaterial, "?SortDecalsByMaterial@TTerrainDecalSection@Toshi@@AAEXXZ")
JPOG_OUR_SYMBOL(ourSectionConstruct, "??0TTerrainDecalSection@Toshi@@IAE@PAVTTerrainSection@1@PAVTTerrainDecal@1@@Z")
JPOG_OUR_SYMBOL(ourSectionInvalidate, "?Invalidate@TTerrainDecalSection@Toshi@@IAEXXZ")
JPOG_OUR_SYMBOL(ourSectionGetDecal, "?GetDecal@TTerrainDecalSection@Toshi@@IAEPAVTTerrainDecal@2@XZ")
JPOG_OUR_SYMBOL(ourSectionGetMaterial, "?GetMaterial@TTerrainDecalSection@Toshi@@IAEPAVTMaterial@2@XZ")
JPOG_OUR_SYMBOL(ourPolyFreeList, "?m_oPolyFreeList@TTerrainDecal@Toshi@@0V?$TQList@VAPoly@TTerrainDecal@Toshi@@@2@A")
JPOG_OUR_SYMBOL(ourDecalPolygon,
                "??0TTerrainDecal@Toshi@@IAE@PAVTTerrainInterface@1@IPAVTVector2@1@1CPAVTMaterial@1@ABVTVector3@1@"
                "HMPAVTLightingNode@1@@Z")
JPOG_OUR_SYMBOL(ourDecalRectangle,
                "??0TTerrainDecal@Toshi@@IAE@PAVTTerrainInterface@1@IABVTVector2@1@1PAVTMaterial@1@ABVTVector3@"
                "1@HMPAVTLightingNode@1@@Z")
JPOG_OUR_SYMBOL(ourDecalDestroy, "??1TTerrainDecal@Toshi@@IAE@XZ")

namespace
{

constexpr size_t DECAL_SECTION_SIZE = 0x2c;
constexpr size_t DECAL_SIZE = 0x90;

using Allocate = void*(__stdcall*)(int, char*, int);
using Free = void(__stdcall*)(void*);

// Memory for the side being tested: freed by that side's code, so it comes from its allocator.
struct Allocator
{
	Allocate allocate;
	Free free;

	void* operator()(size_t bytes) const { return allocate(static_cast<int>(bytes), nullptr, -1); }
};

Allocator OriginalAllocator()
{
	return {Original<Allocate>("?tmalloc@@YGPAXHPADH@Z"), Original<Free>("?tfree@@YGXPAX@Z")};
}

Allocator OurAllocator()
{
	return {&::tmalloc, &::tfree};
}

template <typename M> M Ours(char& alias)
{
	return M{&alias};
}

template <typename M> M Theirs(const char* name)
{
	return OriginalTerrain<M>(name);
}

// Meshes whose DestroyResource (vtable slot 6) logs their id.
struct FakeMesh
{
	void* const* vtable;
	int id;
};

std::vector<int> g_destroyedMeshes;

void __fastcall FakeDestroyResource(FakeMesh* self, void*)
{
	g_destroyedMeshes.push_back(self->id);
}

void* const FAKE_MESH_VTABLE[8] = {
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void*>(&FakeDestroyResource), nullptr};

// A terrain whose CullTerrain (vtable slot 15) logs its arguments and returns every section.
struct CullCall
{
	std::vector<uint8_t> planes;
	unsigned int count;
	unsigned int mask;
	const void* extra;
	int flags;

	bool operator==(const CullCall& other) const
	{
		return planes == other.planes && count == other.count && mask == other.mask && extra == other.extra &&
		       flags == other.flags;
	}
};

std::vector<CullCall> g_cullCalls;
Terrain* g_cullTerrain = nullptr;

void __fastcall FakeCullTerrain(void*, void*, TPlane* planes, unsigned int count, TTerrainSection** sections,
                                unsigned int mask, TPlane* extra, int flags)
{
	const uint8_t* bytes = reinterpret_cast<const uint8_t*>(planes);
	g_cullCalls.push_back({std::vector<uint8_t>(bytes, bytes + count * sizeof(TPlane)), count, mask, extra, flags});
	TTerrainSection* head = nullptr;
	for (unsigned int i = 0; i < g_cullTerrain->Count(); i++)
		g_cullTerrain->Section(i)->InsertInList(&head);
	*sections = head;
}

void* const FAKE_TERRAIN_VTABLE[16] = {
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void*>(&FakeCullTerrain)};

uint32_t Bits(float value)
{
	uint32_t bits;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

// The nodes of a TQList, as (count field, the 0x3c bytes after each node's links).
std::vector<uint8_t> DescribeList(const uint8_t* root)
{
	std::vector<uint8_t> out(root + 8, root + 12);
	for (const uint8_t* node = *reinterpret_cast<uint8_t* const*>(root); node != root;
	     node = *reinterpret_cast<uint8_t* const*>(node))
		out.insert(out.end(), node + 8, node + 0x44);
	return out;
}

size_t ListLength(const uint8_t* root)
{
	size_t length = 0;
	for (const uint8_t* node = *reinterpret_cast<uint8_t* const*>(root); node != root;
	     node = *reinterpret_cast<uint8_t* const*>(node))
		length++;
	return length;
}

TVector2 RandomPoint(InputGenerator& random, float extent)
{
	return TVector2(random.NextFloat(-extent, extent), random.NextFloat(-extent, extent));
}

// A convex polygon, counter-clockwise, around `centre`.
std::vector<TVector2> ConvexPolygon(InputGenerator& random, int count, const TVector2& centre, float radius)
{
	std::vector<float> angles(count);
	for (float& angle : angles)
		angle = random.NextFloat(0.0f, 6.2831853f);
	std::sort(angles.begin(), angles.end());
	std::vector<TVector2> points;
	for (float angle : angles)
		points.emplace_back(centre.x + radius * std::cos(angle), centre.y + radius * std::sin(angle));
	return points;
}

} // namespace

TEST_SUITE("TTerrainDecalSection differential" * doctest::skip(TerrainInterfaceMissing()))
{
	TEST_CASE("plane distances and polygon clipping match the original")
	{
		using Distance = float(__stdcall*)(TVector2*, TVector3*);
		using Clip = bool(__stdcall*)(TVector2*, TVector2*, signed char, TVector2*, TVector2*, signed char*, TVector3*,
		                              signed char);
		const auto distance = OriginalTerrain<Distance>(
		    "?DistPointTo2DPlane@TTerrainDecalSection@Toshi@@SGMPAVTVector2@2@PAVTVector3@2@@Z");
		const auto clip = OriginalTerrain<Clip>(
		    "?ClipPolygon2D@TTerrainDecalSection@Toshi@@SG_NPAVTVector2@2@0C00AACPAVTVector3@2@C@Z");

		InputGenerator random(0xc11b);
		for (int round = 0; round < 20000; round++)
		{
			const int count = random.NextInt(0, 8);
			const TVector2 centre = RandomPoint(random, 50.0f);
			const float radius = random.NextFloat(0.5f, 20.0f);
			std::vector<TVector2> positions = ConvexPolygon(random, count, centre, radius);
			std::vector<TVector2> uvs;
			for (int i = 0; i < count; i++)
				uvs.push_back(RandomPoint(random, 2.0f));
			int planeCount = random.NextInt(0, 4);
			// A point on a plane, a repeated point, or a NaN now and then.
			const int special = random.NextInt(0, 19);
			if (special == 0 && count > 1)
				positions[1] = positions[0];
			if (special == 1 && count > 0)
			{
				positions[0].x = std::numeric_limits<float>::quiet_NaN();
				planeCount = random.NextInt(0, 1);
			}
			TVector3 planes[4];
			for (TVector3& plane : planes)
			{
				const float angle = random.NextFloat(0.0f, 6.2831853f);
				plane = TVector3(std::cos(angle), std::sin(angle), 0.0f);
				plane.z = plane.x * centre.x + plane.y * centre.y + random.NextFloat(-radius, radius);
				if (special == 2 && count > 0)
					plane.z = plane.x * positions[0].x + plane.y * positions[0].y;
			}

			for (int i = 0; i < count; i++)
			{
				TVector2 point = positions[i];
				GamePrecisionScope precision;
				const float theirs = distance(&point, &planes[0]);
				CHECK(Bits(theirs) == Bits(TTerrainDecalSection::DistPointTo2DPlane(&point, &planes[0])));
			}

			TVector2 theirPositions[16], theirUVs[16], ourPositions[16], ourUVs[16];
			std::memset(theirPositions, 0x5a, sizeof(theirPositions));
			std::memset(theirUVs, 0x5a, sizeof(theirUVs));
			std::memcpy(ourPositions, theirPositions, sizeof(ourPositions));
			std::memcpy(ourUVs, theirUVs, sizeof(ourUVs));
			signed char theirCount = 99;
			signed char ourCount = 99;
			bool theirs;
			{
				GamePrecisionScope precision;
				theirs = clip(positions.data(), uvs.data(), static_cast<signed char>(count), theirPositions, theirUVs,
				              &theirCount, planes, static_cast<signed char>(planeCount));
			}
			const bool ours = TTerrainDecalSection::ClipPolygon2D(
			    positions.data(), uvs.data(), static_cast<signed char>(count), ourPositions, ourUVs, ourCount, planes,
			    static_cast<signed char>(planeCount));
			CAPTURE(round);
			CHECK(theirs == ours);
			CHECK(theirCount == ourCount);
			CHECK(std::memcmp(theirPositions, ourPositions, sizeof(ourPositions)) == 0);
			CHECK(std::memcmp(theirUVs, ourUVs, sizeof(ourUVs)) == 0);
		}
	}

	TEST_CASE("fans in the clip buffers match the original")
	{
		const auto theirs = Theirs<Method<void, short*, short*, signed char>>(
		    "?AddClippedPolyToBuffer@TTerrainDecalSection@Toshi@@AAEXAAF0C@Z");
		const auto ours = Ours<Method<void, short*, short*, signed char>>(ourAddClipped);
		TVector2* theirGeom = static_cast<TVector2*>(
		    OriginalModule::TTerrainInterface().Find("?s_avGeomBuffer@TTerrainDecalSection@Toshi@@0PAVTVector2@2@A"));
		TVector2* theirUV = static_cast<TVector2*>(
		    OriginalModule::TTerrainInterface().Find("?s_avUVBuffer@TTerrainDecalSection@Toshi@@0PAVTVector2@2@A"));
		REQUIRE(theirGeom != nullptr);
		REQUIRE(theirUV != nullptr);
		TVector2* ourGeom = OurSymbol<TVector2>(ourGeomBuffer);
		TVector2* ourUV = OurSymbol<TVector2>(ourUVBuffer);

		InputGenerator random(0xfa11);
		constexpr int USED = 256;
		for (int round = 0; round < 3000; round++)
		{
			for (int i = 0; i < USED; i++)
			{
				theirGeom[i] = ourGeom[i] = RandomPoint(random, 100.0f);
				theirUV[i] = ourUV[i] = RandomPoint(random, 1.0f);
			}
			// The original's fan holds 4 triangles: at most 6 points.
			const signed char count = static_cast<signed char>(random.NextInt(0, 6));
			short theirPositions = static_cast<short>(random.NextInt(0, 200));
			short theirUVs = static_cast<short>(random.NextInt(0, 200));
			short ourPositions = theirPositions;
			short ourUVs = theirUVs;
			int self = 0;
			theirs(&self, &theirPositions, &theirUVs, count);
			ours(&self, &ourPositions, &ourUVs, count);
			CHECK(theirPositions == ourPositions);
			CHECK(theirUVs == ourUVs);
			CHECK(std::memcmp(theirGeom, ourGeom, USED * sizeof(TVector2)) == 0);
			CHECK(std::memcmp(theirUV, ourUV, USED * sizeof(TVector2)) == 0);
		}
	}

	TEST_CASE("decal sections: construction, invalidation and destruction match the original")
	{
		struct Side
		{
			Method<void, void*, void*> construct;
			Method<void> destroy;
			Method<void> invalidate;
			Method<void> buildFromPolyList;
			Method<void> sortByMaterial;
			Method<void*> getDecal;
			Method<void*> getMaterial;
			Allocator allocator;
		};
		const Side theirs = {
		    Theirs<Method<void, void*, void*>>(
		        "??0TTerrainDecalSection@Toshi@@IAE@PAVTTerrainSection@1@PAVTTerrainDecal@1@@Z"),
		    Theirs<Method<void>>("??1TTerrainDecalSection@Toshi@@QAE@XZ"),
		    Theirs<Method<void>>("?Invalidate@TTerrainDecalSection@Toshi@@IAEXXZ"),
		    Theirs<Method<void>>("?BuildMeshesFromPolyList@TTerrainDecalSection@Toshi@@AAEXXZ"),
		    Theirs<Method<void>>("?SortDecalsByMaterial@TTerrainDecalSection@Toshi@@AAEXXZ"),
		    Theirs<Method<void*>>("?GetDecal@TTerrainDecalSection@Toshi@@IAEPAVTTerrainDecal@2@XZ"),
		    Theirs<Method<void*>>("?GetMaterial@TTerrainDecalSection@Toshi@@IAEPAVTMaterial@2@XZ"),
		    OriginalAllocator(),
		};
		const Side ours = {
		    Ours<Method<void, void*, void*>>(ourSectionConstruct),
		    Method<void>{nullptr},
		    Ours<Method<void>>(ourSectionInvalidate),
		    Ours<Method<void>>(ourBuildFromPolyList),
		    Ours<Method<void>>(ourSortByMaterial),
		    Ours<Method<void*>>(ourSectionGetDecal),
		    Ours<Method<void*>>(ourSectionGetMaterial),
		    OurAllocator(),
		};

		// Memory: the decal section, two neighbours in its section's list, a decal and a section.
		Memory memory(DECAL_SECTION_SIZE * 3 + DECAL_SIZE + SECTION_SIZE);
		uint8_t* const self = memory.Bytes();
		uint8_t* const neighbours = self + DECAL_SECTION_SIZE;
		uint8_t* const decal = neighbours + DECAL_SECTION_SIZE * 2;
		uint8_t* const section = decal + DECAL_SIZE;
		std::vector<FakeMesh> meshes(8);
		for (int i = 0; i < 8; i++)
			meshes[i] = {FAKE_MESH_VTABLE, i};

		InputGenerator random(0xde5c);
		size_t destroyedTotal = 0;
		for (int round = 0; round < 500; round++)
		{
			const uint32_t seed = random.NextU32();
			const int operation = random.NextInt(0, 5);
			std::vector<uint8_t> results[2];
			std::vector<int> destroyed[2];
			for (int side = 0; side < 2; side++)
			{
				const Side& tested = side == 0 ? theirs : ours;
				InputGenerator setup(seed);
				std::memset(memory.Bytes(), 0xcd, memory.Size());
				memory.As<void*>(DECAL_SECTION_SIZE * 3 + 0xc) = reinterpret_cast<void*>(uintptr_t{setup.NextU32()});
				memory.As<uint32_t>(DECAL_SECTION_SIZE * 3 + DECAL_SIZE + 0x18) = setup.NextU32();
				tested.construct(self, section, decal);
				// Some meshes and mesh nodes, from the allocator of the side that frees them.
				const int meshCount = setup.NextInt(0, 4);
				if (meshCount > 0)
				{
					void** array = static_cast<void**>(tested.allocator(meshCount * sizeof(void*)));
					for (int i = 0; i < meshCount; i++)
						array[i] = &meshes[i];
					memory.As<signed char>(0x14) = static_cast<signed char>(meshCount);
					memory.As<void**>(0x18) = array;
				}
				const int nodeCount = setup.NextInt(0, 3);
				for (int i = 0; i < nodeCount; i++)
				{
					uint8_t* node = static_cast<uint8_t*>(tested.allocator(0x4c));
					uint8_t* root = self + 0x24;
					uint8_t* last = *reinterpret_cast<uint8_t**>(root + 4);
					*reinterpret_cast<uint8_t**>(node) = root;
					*reinterpret_cast<uint8_t**>(node + 4) = last;
					*reinterpret_cast<uint8_t**>(last) = node;
					*reinterpret_cast<uint8_t**>(root + 4) = node;
					*reinterpret_cast<void**>(node + 8) = setup.NextInt(0, 1) == 0 ? nullptr : &meshes[4 + i];
				}
				memory.As<bool>(0xc) = true;
				// Linked between two neighbours.
				uint8_t* first = neighbours;
				uint8_t* second = neighbours + DECAL_SECTION_SIZE;
				*reinterpret_cast<uint8_t**>(first) = self;
				*reinterpret_cast<uint8_t**>(self + 4) = first;
				*reinterpret_cast<uint8_t**>(self) = second;
				*reinterpret_cast<uint8_t**>(second + 4) = self;
				*reinterpret_cast<uint8_t**>(second) = first;
				*reinterpret_cast<uint8_t**>(first + 4) = second;

				g_destroyedMeshes.clear();
				uint64_t result = 0;
				switch (operation)
				{
				case 0:
					tested.invalidate(self);
					break;
				case 1:
					tested.buildFromPolyList(self);
					break;
				case 2:
					tested.sortByMaterial(self);
					break;
				case 3:
					result = reinterpret_cast<uintptr_t>(tested.getDecal(self));
					break;
				case 4:
					result = reinterpret_cast<uintptr_t>(tested.getMaterial(self));
					break;
				default:
					if (side == 0)
						tested.destroy(self);
					else
						reinterpret_cast<TTerrainDecalSection*>(self)->~TTerrainDecalSection();
					break;
				}
				destroyed[side] = g_destroyedMeshes;
				results[side] = memory.Snapshot();
				// Pointers to memory from either allocator: only whether they are null or the list root.
				for (size_t offset : {size_t{0x18}, size_t{0x24}, size_t{0x28}})
				{
					const uint8_t* pointer = memory.As<uint8_t*>(offset);
					const uint32_t kind = pointer == nullptr ? 0 : pointer == self + 0x24 ? 1 : 2;
					std::memcpy(results[side].data() + offset, &kind, sizeof(kind));
				}
				results[side].insert(results[side].end(), reinterpret_cast<uint8_t*>(&result),
				                     reinterpret_cast<uint8_t*>(&result) + sizeof(result));
				// Whatever is still allocated is freed by its own side.
				if (void** array = memory.As<void**>(0x18); array != nullptr)
					tested.allocator.free(array);
				for (uint8_t* node = *reinterpret_cast<uint8_t**>(self + 0x24); node != self + 0x24;)
				{
					uint8_t* next = *reinterpret_cast<uint8_t**>(node);
					tested.allocator.free(node);
					node = next;
				}
			}
			CAPTURE(operation);
			CHECK(results[0] == results[1]);
			CHECK(destroyed[0] == destroyed[1]);
			destroyedTotal += destroyed[0].size();
		}
		CHECK(destroyedTotal > 100);
	}
}

TEST_SUITE("TTerrainDecal differential" * doctest::skip(TerrainInterfaceMissing()))
{
	TEST_CASE("decal settings match the original")
	{
		const auto getType = Theirs<Method<unsigned int>>("?GetType@TTerrainDecal@Toshi@@QAEIXZ");
		const auto getFlags = Theirs<Method<unsigned int>>("?GetFlags@TTerrainDecal@Toshi@@QAEIXZ");
		const auto getAlpha = Theirs<Method<float>>("?GetAlpha@TTerrainDecal@Toshi@@QAEMXZ");
		const auto setAlpha = Theirs<Method<void, float>>("?SetAlpha@TTerrainDecal@Toshi@@QAEXM@Z");
		const auto setZBias = Theirs<Method<void, int>>("?SetZBias@TTerrainDecal@Toshi@@QAEXH@Z");
		const auto setColour =
		    Theirs<Method<void, const TVector3*>>("?SetColour@TTerrainDecal@Toshi@@QAEXABVTVector3@2@@Z");
		const auto setMaterial = Theirs<Method<void, void*>>("?SetMaterial@TTerrainDecal@Toshi@@QAEXPAVTMaterial@2@@Z");
		const auto setLighting =
		    Theirs<Method<void, void*>>("?SetLightingNode@TTerrainDecal@Toshi@@QAEXPAVTLightingNode@2@@Z");
		const auto invalidate = Theirs<Method<void>>("?Invalidate@TTerrainDecal@Toshi@@QAEXXZ");
		const auto getNumPolys = Theirs<Method<unsigned int>>("?GetNumPolys@TTerrainDecal@Toshi@@QAEIXZ");
		const auto getPolyList =
		    Theirs<Method<void*>>("?GetPolyList@TTerrainDecal@Toshi@@QAEAAV?$TQList@VAPoly@TTerrainDecal@Toshi@@@2@XZ");

		// A decal with two decal sections that have no meshes.
		Memory memory(DECAL_SIZE + DECAL_SECTION_SIZE * 2);
		uint8_t* const self = memory.Bytes();
		TTerrainDecal& ours = memory.As<TTerrainDecal>();
		InputGenerator random(0xdeca);
		for (int round = 0; round < 2000; round++)
		{
			for (size_t i = 0; i < memory.Size(); i += 4)
				memory.As<uint32_t>(i) = random.NextU32();
			memory.As<float>(0x20) = random.NextFloat(0.0f, 1.0f);
			uint8_t* first = self + DECAL_SIZE;
			uint8_t* second = first + DECAL_SECTION_SIZE;
			memory.As<uint8_t*>(0x80) = first;
			*reinterpret_cast<uint8_t**>(first + 8) = second;
			*reinterpret_cast<uint8_t**>(second + 8) = nullptr;
			for (uint8_t* decalSection : {first, second})
			{
				*reinterpret_cast<signed char*>(decalSection + 0x14) = 0;
				*reinterpret_cast<void**>(decalSection + 0x18) = nullptr;
				*reinterpret_cast<uint8_t**>(decalSection + 0x24) = decalSection + 0x24;
				*reinterpret_cast<uint8_t**>(decalSection + 0x28) = decalSection + 0x24;
			}
			const float alpha = random.NextFloat(0.0f, 1.0f);
			const int bias = static_cast<int>(random.NextU32());
			const TVector3 colour(random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f),
			                      random.NextFloat(0.0f, 1.0f));
			void* const pointer = reinterpret_cast<void*>(uintptr_t{random.NextU32()});

			const auto compare = [&](const char* what, auto theirCall, auto ourCall)
			{
				CAPTURE(what);
				const std::vector<uint8_t> before = memory.Snapshot();
				uint64_t theirResult;
				{
					GamePrecisionScope precision;
					theirResult = theirCall();
				}
				const std::vector<uint8_t> theirAfter = memory.Snapshot();
				memory.Restore(before);
				CHECK(ourCall() == theirResult);
				CHECK(memory.Snapshot() == theirAfter);
			};
			compare("GetType", [&] { return uint64_t{getType(self)}; }, [&] { return uint64_t{ours.GetType()}; });
			compare("GetFlags", [&] { return uint64_t{getFlags(self)}; }, [&] { return uint64_t{ours.GetFlags()}; });
			compare(
			    "GetAlpha", [&] { return uint64_t{Bits(getAlpha(self))}; },
			    [&] { return uint64_t{Bits(ours.GetAlpha())}; });
			compare(
			    "SetAlpha", [&] { return setAlpha(self, alpha), uint64_t{0}; },
			    [&] { return ours.SetAlpha(alpha), uint64_t{0}; });
			compare(
			    "SetZBias", [&] { return setZBias(self, bias), uint64_t{0}; },
			    [&] { return ours.SetZBias(bias), uint64_t{0}; });
			compare(
			    "SetColour", [&] { return setColour(self, &colour), uint64_t{0}; },
			    [&] { return ours.SetColour(colour), uint64_t{0}; });
			compare(
			    "SetMaterial", [&] { return setMaterial(self, pointer), uint64_t{0}; },
			    [&] { return ours.SetMaterial(static_cast<Toshi::TMaterial*>(pointer)), uint64_t{0}; });
			compare(
			    "SetLightingNode", [&] { return setLighting(self, pointer), uint64_t{0}; },
			    [&] { return ours.SetLightingNode(static_cast<Toshi::TLightingNode*>(pointer)), uint64_t{0}; });
			compare(
			    "Invalidate", [&] { return invalidate(self), uint64_t{0}; },
			    [&] { return ours.Invalidate(), uint64_t{0}; });
			compare(
			    "GetNumPolys", [&] { return uint64_t{getNumPolys(self)}; },
			    [&] { return uint64_t{ours.GetNumPolys()}; });
			compare(
			    "GetPolyList", [&] { return uint64_t{reinterpret_cast<uintptr_t>(getPolyList(self))}; },
			    [&] { return uint64_t{reinterpret_cast<uintptr_t>(&ours.GetPolyList())}; });
		}
	}

	TEST_CASE("triangle lists and their free list match the original")
	{
		const auto add = Theirs<Method<void, TVector2*, TVector2*, TVector2*, TVector2*, TVector2*, TVector2*,
		                               unsigned int, unsigned int, unsigned int>>(
		    "?AddTriangeToPolyList@TTerrainDecal@Toshi@@QAEXAAVTVector2@2@00000III@Z");
		const auto remove =
		    Theirs<Method<void, TVector2*>>("?RemoveTrisWithMatchingPos2@TTerrainDecal@Toshi@@QAEXAAVTVector2@2@@Z");
		const auto clear = Theirs<Method<void>>("?ClearPolyList@TTerrainDecal@Toshi@@QAEXXZ");
		const auto clearFree = OriginalTerrain<void(__stdcall*)()>("?ClearPolyFreeList@TTerrainDecal@Toshi@@SGXXZ");
		const uint8_t* theirFreeList = static_cast<const uint8_t*>(OriginalModule::TTerrainInterface().Find(
		    "?m_oPolyFreeList@TTerrainDecal@Toshi@@0V?$TQList@VAPoly@TTerrainDecal@Toshi@@@2@A"));
		REQUIRE(theirFreeList != nullptr);
		const uint8_t* ourFreeList = OurSymbol<uint8_t>(ourPolyFreeList);

		// Two decals without sections, one per side.
		Memory theirMemory(DECAL_SIZE);
		Memory ourMemory(DECAL_SIZE);
		for (Memory* memory : {&theirMemory, &ourMemory})
		{
			memory->As<uint8_t*>(0x84) = memory->Bytes() + 0x84;
			memory->As<uint8_t*>(0x88) = memory->Bytes() + 0x84;
		}
		TTerrainDecal& ours = ourMemory.As<TTerrainDecal>();

		InputGenerator random(0x9017);
		TVector2 shared[4];
		for (TVector2& point : shared)
			point = RandomPoint(random, 50.0f);
		const auto pick = [&]
		{ return random.NextInt(0, 3) == 0 ? RandomPoint(random, 50.0f) : shared[random.NextInt(0, 3)]; };
		for (int round = 0; round < 4000; round++)
		{
			const int operation = random.NextInt(0, 19);
			if (operation < 12)
			{
				TVector2 v[6] = {pick(), pick(), pick(), pick(), pick(), pick()};
				const unsigned int a = random.NextU32(), b = random.NextU32(), c = random.NextU32();
				add(theirMemory.Bytes(), &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], a, b, c);
				ours.AddTriangeToPolyList(v[0], v[1], v[2], v[3], v[4], v[5], a, b, c);
			}
			else if (operation < 17)
			{
				TVector2 position = pick();
				remove(theirMemory.Bytes(), &position);
				ours.RemoveTrisWithMatchingPos2(position);
			}
			else if (operation < 19)
			{
				clear(theirMemory.Bytes());
				ours.ClearPolyList();
			}
			else
			{
				clearFree();
				TTerrainDecal::ClearPolyFreeList();
			}
			CAPTURE(round);
			CHECK(DescribeList(theirMemory.Bytes() + 0x84) == DescribeList(ourMemory.Bytes() + 0x84));
			CHECK(ListLength(theirFreeList) == ListLength(ourFreeList));
			CHECK(std::memcmp(theirFreeList + 8, ourFreeList + 8, 4) == 0);
		}
		clear(theirMemory.Bytes());
		ours.ClearPolyList();
		clearFree();
		TTerrainDecal::ClearPolyFreeList();
	}

	TEST_CASE("decals over the terrain match the original")
	{
		using Polygon = Method<void, void*, unsigned int, TVector2*, TVector2*, signed char, void*, const TVector3*,
		                       int, float, void*>;
		using Rectangle = Method<void, void*, unsigned int, const TVector2*, const TVector2*, void*, const TVector3*,
		                         int, float, void*>;
		struct Side
		{
			Polygon polygon;
			Rectangle rectangle;
			Method<void> destroy;
			Method<void*, void*> createDecalSection;
			Method<void*, void*> decalWithMaterial;
			Method<void> invalidateDecals;
			Method<void> destroySection;
		};
		const Side theirs = {
		    Theirs<Polygon>(
		        "??0TTerrainDecal@Toshi@@IAE@PAVTTerrainInterface@1@IPAVTVector2@1@1CPAVTMaterial@1@ABVTVector3@1@"
		        "HMPAVTLightingNode@1@@Z"),
		    Theirs<Rectangle>(
		        "??0TTerrainDecal@Toshi@@IAE@PAVTTerrainInterface@1@IABVTVector2@1@1PAVTMaterial@1@ABVTVector3@"
		        "1@HMPAVTLightingNode@1@@Z"),
		    Theirs<Method<void>>("??1TTerrainDecal@Toshi@@IAE@XZ"),
		    Theirs<Method<void*, void*>>(
		        "?CreateDecalSection@TTerrainSection@Toshi@@QAEPAVTTerrainDecalSection@2@PAVTTerrainDecal@2@@Z"),
		    Theirs<Method<void*, void*>>(
		        "?GetDecalWithMaterial@TTerrainSection@Toshi@@QAEPAVTTerrainDecal@2@PAVTMaterial@2@@Z"),
		    Theirs<Method<void>>("?InvalidateDecals@TTerrainSection@Toshi@@QAEXXZ"),
		    Theirs<Method<void>>("??1TTerrainSection@Toshi@@QAE@XZ"),
		};
		const Side ours = {
		    Ours<Polygon>(ourDecalPolygon), Ours<Rectangle>(ourDecalRectangle), Ours<Method<void>>(ourDecalDestroy),
		    Method<void*, void*>{nullptr},  Method<void*, void*>{nullptr},      Method<void>{nullptr},
		    Method<void>{nullptr},
		};

		InputGenerator random(0x7e44);
		size_t decalSections = 0;
		size_t rejected = 0;
		for (int round = 0; round < 300; round++)
		{
			const uint32_t seed = random.NextU32();
			const bool rectangle = random.NextInt(0, 2) == 0;
			const bool destroySections = random.NextInt(0, 3) == 0;
			Terrain terrain(4, 3, 1 + round % 5);
			terrain.terrain.As<void* const*>(0) = FAKE_TERRAIN_VTABLE;
			g_cullTerrain = &terrain;
			const std::vector<uint8_t> sectionsBefore = terrain.sections.Snapshot();

			std::vector<uint8_t> descriptions[2];
			std::vector<CullCall> calls[2];
			for (int side = 0; side < 2; side++)
			{
				const Side& tested = side == 0 ? theirs : ours;
				terrain.sections.Restore(sectionsBefore);
				InputGenerator setup(seed);
				Memory decal(DECAL_SIZE);
				uint8_t* const self = decal.Bytes();
				std::vector<uint8_t>& description = descriptions[side];
				g_cullCalls.clear();

				const unsigned int flags =
				    (static_cast<unsigned int>(setup.NextInt(0, 4)) << 28) | (setup.NextU32() & 0x8fffffff);
				void* const material = reinterpret_cast<void*>(uintptr_t{setup.NextU32() | 1});
				const TVector3 colour(setup.NextFloat(0.0f, 1.0f), setup.NextFloat(0.0f, 1.0f),
				                      setup.NextFloat(0.0f, 1.0f));
				const int bias = setup.NextInt(-8, 8);
				const float alpha = setup.NextFloat(0.0f, 1.0f);
				void* const lighting = reinterpret_cast<void*>(uintptr_t{setup.NextU32()});
				{
					GamePrecisionScope precision;
					if (rectangle)
					{
						const TVector2 centre(setup.NextFloat(-10.0f, 74.0f), setup.NextFloat(-10.0f, 58.0f));
						const TVector2 size(setup.NextFloat(0.5f, 30.0f), setup.NextFloat(0.5f, 30.0f));
						tested.rectangle(self, &terrain.Interface(), flags, &centre, &size, material, &colour, bias,
						                 alpha, lighting);
					}
					else
					{
						const int count = setup.NextInt(3, 8);
						const TVector2 centre(setup.NextFloat(-10.0f, 74.0f), setup.NextFloat(-10.0f, 58.0f));
						std::vector<TVector2> positions =
						    ConvexPolygon(setup, count, centre, setup.NextFloat(1.0f, 25.0f));
						std::vector<TVector2> uvs;
						for (int i = 0; i < count; i++)
							uvs.push_back(RandomPoint(setup, 1.0f));
						tested.polygon(self, &terrain.Interface(), flags, positions.data(), uvs.data(),
						               static_cast<signed char>(count), material, &colour, bias, alpha, lighting);
					}
				}
				calls[side] = g_cullCalls;

				// The decal, without its allocation-dependent pointers.
				description.insert(description.end(), self + 8, self + 0x80);
				description.insert(description.end(), self + 0x8c, self + 0x90);
				const signed char count = decal.As<signed char>(8);
				const uint8_t* points = decal.As<uint8_t*>(0);
				if (points != nullptr)
					description.insert(description.end(), points, points + count * 16);
				// Each section's decal sections, in order: their place in the decal's list and their bytes.
				std::vector<uint8_t*> chain;
				for (uint8_t* decalSection = decal.As<uint8_t*>(0x80); decalSection != nullptr;
				     decalSection = *reinterpret_cast<uint8_t**>(decalSection + 8))
					chain.push_back(decalSection);
				for (unsigned int i = 0; i < terrain.Count(); i++)
				{
					uint8_t* section = reinterpret_cast<uint8_t*>(terrain.Section(i));
					for (uint8_t* node = *reinterpret_cast<uint8_t**>(section + 0x34); node != section + 0x34;
					     node = *reinterpret_cast<uint8_t**>(node))
					{
						description.push_back(
						    static_cast<uint8_t>(std::find(chain.begin(), chain.end(), node) - chain.begin()));
						description.push_back(static_cast<uint8_t>(i));
						// Built, meshes, LOD and the mesh-node list (the padding is not initialised).
						description.push_back(node[0xc]);
						CHECK(*reinterpret_cast<uint8_t**>(node + 0x10) == section);
						description.push_back(node[0x14]);
						description.push_back(*reinterpret_cast<void**>(node + 0x18) == nullptr);
						CHECK(*reinterpret_cast<uint8_t**>(node + 0x1c) == self);
						description.push_back(node[0x20]);
						description.push_back(*reinterpret_cast<uint8_t**>(node + 0x24) == node + 0x24);
					}
					// Then the section's own decal functions.
					void* const asked = setup.NextInt(0, 1) == 0 ? material : nullptr;
					void* found;
					if (side == 0)
					{
						found = theirs.decalWithMaterial(section, asked);
						theirs.invalidateDecals(section);
					}
					else
					{
						found = terrain.Section(i)->GetDecalWithMaterial(static_cast<Toshi::TMaterial*>(asked));
						terrain.Section(i)->InvalidateDecals();
					}
					description.push_back(found == nullptr ? 0 : found == self ? 1 : 2);
				}
				description.push_back(static_cast<uint8_t>(chain.size()));
				if (side == 0)
				{
					decalSections += chain.size();
					rejected += terrain.Count() - chain.size();
				}

				if (destroySections)
				{
					// The sections free their decal sections; the decal then has none left.
					for (unsigned int i = 0; i < terrain.Count(); i++)
					{
						if (side == 0)
							theirs.destroySection(terrain.Section(i));
						else
							terrain.Section(i)->~TTerrainSection();
					}
					decal.As<void*>(0x80) = nullptr;
				}
				tested.destroy(self);
				// The sections afterwards (their decal lists are empty again).
				const std::vector<uint8_t> sectionsAfter = terrain.sections.Snapshot();
				description.insert(description.end(), sectionsAfter.begin(), sectionsAfter.end());
			}
			CAPTURE(round);
			CAPTURE(rectangle);
			CHECK(calls[0] == calls[1]);
			CHECK(descriptions[0] == descriptions[1]);
		}
		g_cullTerrain = nullptr;
		// Both paths of CreateDecalSection were taken.
		CHECK(decalSections > 300);
		CHECK(rejected > 300);
	}
}

#endif
