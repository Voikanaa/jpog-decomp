// Differential tests of the terrain's culling quad tree: our jpog::TerrainQuadTree against the
// original's internal construction (reached by its address) and the exported members that use it
// (CullTerrain, UpdateQuadTree, UnlockBuffer). Each side gets its own terrain, built the same way.

#include "support/Differential.h"
#include "support/FloatCompare.h"
#include "support/OriginalModule.h"
#include "terrain/TerrainTestSupport.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainQuadTree.h"
#include "toshi/terrain/TTerrainSection.h"

#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <new>
#include <vector>

#if JPOG_HAS_ORIGINAL_MODULES

using Toshi::THeightFieldBuffer;
using Toshi::TPlane;
using namespace jpog::test;

namespace
{

constexpr uint32_t CULL_RVA = 0xb410;  // TTerrainInterface::CullTerrain
constexpr uint32_t BUILD_RVA = 0x79b0; // the quad tree's constructor (internal)

uint8_t*& Link(uint8_t* at)
{
	return *reinterpret_cast<uint8_t**>(at);
}

void InitRoot(uint8_t* root)
{
	Link(root) = root;
	Link(root + 4) = root;
}

// One terrain with its quad tree, built by the original (theirs) or by us.
struct TreeTerrain
{
	TreeTerrain(unsigned int sectionsX, unsigned int sectionsZ, uint32_t seed, bool theirs)
	    : terrain(sectionsX, sectionsZ, seed), theirs(theirs)
	{
		uint8_t* const self = terrain.terrain.Bytes();
		for (size_t root = 0x40; root <= 0x58; root += 8)
			InitRoot(self + root);
		for (size_t root = 0x90; root <= 0xb8; root += 8)
			InitRoot(self + root);
		if (theirs)
		{
			const auto build = Method<void*, void*>{
			    static_cast<uint8_t*>(OriginalModule::TerrainInterface().Find(
			        "?CullTerrain@TTerrainInterface@Toshi@@UAEXPAVTPlane@2@IPAPAVTTerrainSection@2@I0H@Z")) -
			    CULL_RVA + BUILD_RVA};
			GamePrecisionScope precision;
			build(tree, self);
		}
		else
		{
			new (tree) jpog::TerrainQuadTree(&terrain.Interface());
		}
		terrain.terrain.As<void*>(0x2c) = tree;
	}
	~TreeTerrain()
	{
		void* nodes = Nodes();
		if (!theirs)
		{
			tfree(nodes);
			return;
		}
		const auto originalFree = Original<void(__stdcall*)(void*)>("?tfree@@YGXPAX@Z");
		originalFree(nodes);
		// The height field's spare buffers came from the original's allocator.
		auto& spare =
		    *reinterpret_cast<Toshi::TNodeList<THeightFieldBuffer>*>(reinterpret_cast<uint8_t*>(&terrain.field) + 0xc);
		while (!spare.IsEmpty())
		{
			THeightFieldBuffer* buffer = spare.Begin();
			Toshi::TNodeList<THeightFieldBuffer>::Remove(*buffer);
			originalFree(buffer);
		}
	}

	uint32_t NodeCount() { return *reinterpret_cast<uint32_t*>(tree); }
	uint8_t* Nodes() { return *reinterpret_cast<uint8_t**>(tree + 8); }

	// The tree with its pointers as indices: nodes, then sections.
	std::vector<uint32_t> Describe()
	{
		std::vector<uint32_t> out;
		out.push_back(NodeCount());
		out.push_back(*reinterpret_cast<uint32_t*>(tree + 4) ==
		              static_cast<uint32_t>(reinterpret_cast<uintptr_t>(terrain.terrain.Bytes())));
		uint8_t* const nodes = Nodes();
		const auto index = [&](uint8_t* pointer)
		{
			if (pointer == nullptr)
				return 0xffffffffu;
			if (pointer >= nodes && pointer < nodes + NodeCount() * 0x30)
				return static_cast<uint32_t>(pointer - nodes) | 0x10000000u;
			if (pointer >= terrain.sections.Bytes() && pointer < terrain.sections.Bytes() + terrain.sections.Size())
				return static_cast<uint32_t>(pointer - terrain.sections.Bytes()) | 0x20000000u;
			return 0xeeeeeeeeu;
		};
		for (uint32_t i = 0; i < NodeCount(); i++)
		{
			uint8_t* node = nodes + i * 0x30;
			for (size_t offset = 0; offset < 0x1c; offset += 4)
				out.push_back(*reinterpret_cast<uint32_t*>(node + offset));
			// The parent of the nodes below the root's children points outside the array in the original.
			uint8_t* parent = Link(node + 0x1c);
			out.push_back(parent == nullptr ? 0xffffffffu : index(parent));
			for (size_t offset = 0x20; offset < 0x30; offset += 4)
				out.push_back(index(Link(node + offset)));
		}
		return out;
	}

	// The sections, with their pointers made relative.
	std::vector<uint32_t> Sections()
	{
		std::vector<uint32_t> out;
		const auto base = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(terrain.sections.Bytes()));
		for (size_t offset = 0; offset < terrain.sections.Size(); offset += 4)
		{
			uint32_t value = terrain.sections.As<uint32_t>(offset);
			// The other members (heights, flags, position...) can have any value, also one that looks like a pointer.
			const size_t member = offset % SECTION_SIZE;
			const bool isPointer = member < 8 || member == 0x14 || (member >= 0x24 && member != 0x30);
			if (isPointer && value >= base && value < base + terrain.sections.Size())
				value = 0xE0000000u | (value - base);
			out.push_back(value);
		}
		return out;
	}

	Terrain terrain;
	bool theirs;
	uint32_t treeWords[3] = {};
	uint8_t* const tree = reinterpret_cast<uint8_t*>(treeWords);
};

void RandomPlane(InputGenerator& random, TPlane& plane, float sizeX, float sizeZ)
{
	plane.x = random.NextFloat(-1.0f, 1.0f);
	plane.y = random.NextFloat(-1.0f, 1.0f);
	plane.z = random.NextFloat(-1.0f, 1.0f);
	// Through a point around the terrain.
	const float px = random.NextFloat(-10.0f, sizeX + 10.0f);
	const float py = random.NextFloat(-60.0f, 60.0f);
	const float pz = random.NextFloat(-10.0f, sizeZ + 10.0f);
	plane.d = plane.x * px + plane.y * py + plane.z * pz;
}

} // namespace

TEST_SUITE("TTerrainQuadTree differential" * doctest::skip(TerrainInterfaceMissing()))
{
	TEST_CASE("the quad tree is built like the original's")
	{
		const unsigned int sizes[][2] = {{3, 3}, {4, 3}, {2, 5}, {5, 2},  {1, 7},
		                                 {7, 1}, {8, 8}, {9, 6}, {16, 3}, {13, 17}};
		for (const auto& size : sizes)
		{
			CAPTURE(size[0]);
			CAPTURE(size[1]);
			TreeTerrain theirs(size[0], size[1], 200 + size[0], true);
			TreeTerrain ours(size[0], size[1], 200 + size[0], false);
			CHECK(theirs.Describe() == ours.Describe());
			CHECK(theirs.Sections() == ours.Sections());
		}
	}

	TEST_CASE("culling matches the original")
	{
		const auto cull = OriginalTerrain<Method<void, TPlane*, unsigned int, void*, unsigned int, TPlane*, int>>(
		    "?CullTerrain@TTerrainInterface@Toshi@@UAEXPAVTPlane@2@IPAPAVTTerrainSection@2@I0H@Z");
		InputGenerator random(0xc011);
		int found = 0, empty = 0;
		for (int field = 0; field < 8; field++)
		{
			const unsigned int sectionsX = 3 + field * 2, sectionsZ = 3 + field % 4 * 3;
			TreeTerrain theirs(sectionsX, sectionsZ, 300 + field, true);
			TreeTerrain ours(sectionsX, sectionsZ, 300 + field, false);
			const float sizeX = static_cast<float>(sectionsX * 16), sizeZ = static_cast<float>(sectionsZ * 16);
			for (int round = 0; round < 400; round++)
			{
				CAPTURE(field);
				CAPTURE(round);
				TPlane planes[6], extra[6];
				const unsigned int count = random.NextInt(0, 6);
				for (unsigned int i = 0; i < count; i++)
				{
					RandomPlane(random, planes[i], sizeX, sizeZ);
					RandomPlane(random, extra[i], sizeX, sizeZ);
				}
				unsigned int mask = random.NextU32();
				if (random.NextInt(0, 4) == 0)
					mask = 0;
				else if (random.NextInt(0, 2) == 0)
					mask = 0xffffffffu;
				const int extraMask = random.NextInt(0, 2) == 0 ? 0 : static_cast<int>(random.NextU32());
				for (unsigned int i = 0; i < theirs.terrain.Count(); i++)
				{
					const unsigned int flags = random.NextU32();
					theirs.terrain.Section(i)->SetFlags(flags);
					ours.terrain.Section(i)->SetFlags(flags);
				}
				Toshi::TTerrainSection* theirList = reinterpret_cast<Toshi::TTerrainSection*>(1);
				Toshi::TTerrainSection* ourList = reinterpret_cast<Toshi::TTerrainSection*>(1);
				{
					GamePrecisionScope precision;
					cull(theirs.terrain.terrain.Bytes(), planes, count, &theirList, mask, extra, extraMask);
				}
				ours.terrain.Interface().Toshi::TTerrainInterface::CullTerrain(planes, count, &ourList, mask, extra,
				                                                               extraMask);
				std::vector<uint32_t> lists[2];
				for (Toshi::TTerrainSection* section = theirList; section != nullptr; section = section->NextSection())
					lists[0].push_back(
					    static_cast<uint32_t>(reinterpret_cast<uint8_t*>(section) - theirs.terrain.sections.Bytes()));
				for (Toshi::TTerrainSection* section = ourList; section != nullptr; section = section->NextSection())
					lists[1].push_back(
					    static_cast<uint32_t>(reinterpret_cast<uint8_t*>(section) - ours.terrain.sections.Bytes()));
				CHECK(lists[0] == lists[1]);
				CHECK(theirs.Sections() == ours.Sections());
				found += static_cast<int>(lists[0].size());
				empty += lists[0].empty();
			}
		}
		CHECK(found > 20000);
		CHECK(empty > 100);
	}

	TEST_CASE("updates and unlocked buffers match the original")
	{
		const auto update = OriginalTerrain<Method<void, unsigned int, unsigned int, unsigned int, unsigned int>>(
		    "?UpdateQuadTree@TTerrainInterface@Toshi@@QAEXIIII@Z");
		const auto lock = OriginalTerrain<Method<void*, unsigned int, unsigned int>>(
		    "?LockBuffer@TTerrainInterface@Toshi@@QAEPAVTHeightFieldBuffer@2@II@Z");
		const auto unlock = OriginalTerrain<Method<void, void*>>(
		    "?UnlockBuffer@TTerrainInterface@Toshi@@QAEXPAVTHeightFieldBuffer@2@@Z");
		// The original's own height field functions keep its field's buffers in its allocator.
		const auto fieldLock = OriginalTerrain<Method<THeightFieldBuffer*, unsigned int, unsigned int>>(
		    "?LockBuffer@THeightField@Toshi@@QAEPAVTHeightFieldBuffer@2@II@Z");
		const auto fieldUnlock = OriginalTerrain<Method<void, THeightFieldBuffer*>>(
		    "?UnlockBuffer@THeightField@Toshi@@QAEXPAVTHeightFieldBuffer@2@@Z");
		InputGenerator random(0x0bd8);
		for (int field = 0; field < 6; field++)
		{
			const unsigned int sectionsX = 3 + field, sectionsZ = 4 + field % 3;
			TreeTerrain theirs(sectionsX, sectionsZ, 400 + field, true);
			TreeTerrain ours(sectionsX, sectionsZ, 400 + field, false);
			for (int round = 0; round < 120; round++)
			{
				CAPTURE(field);
				CAPTURE(round);
				const unsigned int sx = random.NextInt(0, sectionsX - 1), sz = random.NextInt(0, sectionsZ - 1);
				if (round % 2 == 0)
				{
					// New heights for a section, through the interface.
					auto* theirBuffer = static_cast<THeightFieldBuffer*>(lock(theirs.terrain.terrain.Bytes(), sx, sz));
					THeightFieldBuffer* ourBuffer = ours.terrain.Interface().LockBuffer(sx, sz);
					REQUIRE(theirBuffer != nullptr);
					REQUIRE(ourBuffer != nullptr);
					for (unsigned int i = 0; i < THeightFieldBuffer::SIZE * THeightFieldBuffer::SIZE; i++)
					{
						const float height = theirBuffer->m_afHeights[i] + random.NextFloat(-6.0f, 6.0f);
						theirBuffer->m_afHeights[i] = height;
						ourBuffer->m_afHeights[i] = height;
					}
					{
						GamePrecisionScope precision;
						unlock(theirs.terrain.terrain.Bytes(), theirBuffer);
					}
					ours.terrain.Interface().UnlockBuffer(ourBuffer);
				}
				else
				{
					// The same heights edited behind the tree's back, then a region updated.
					THeightFieldBuffer* theirBuffer = fieldLock(&theirs.terrain.field, sx, sz);
					THeightFieldBuffer* ourBuffer = ours.terrain.field.LockBuffer(sx, sz);
					for (unsigned int i = 0; i < THeightFieldBuffer::SIZE * THeightFieldBuffer::SIZE; i++)
					{
						const float height = theirBuffer->m_afHeights[i] + random.NextFloat(-6.0f, 6.0f);
						theirBuffer->m_afHeights[i] = height;
						ourBuffer->m_afHeights[i] = height;
					}
					{
						GamePrecisionScope precision;
						fieldUnlock(&theirs.terrain.field, theirBuffer);
					}
					ours.terrain.field.UnlockBuffer(ourBuffer);
					const unsigned int x0 = random.NextInt(0, sectionsX - 1), z0 = random.NextInt(0, sectionsZ - 1);
					const unsigned int x1 = random.NextInt(x0, sectionsX), z1 = random.NextInt(z0, sectionsZ);
					{
						GamePrecisionScope precision;
						update(theirs.terrain.terrain.Bytes(), x0, z0, x1, z1);
					}
					ours.terrain.Interface().UpdateQuadTree(x0, z0, x1, z1);
				}
				CHECK(theirs.Describe() == ours.Describe());
				CHECK(theirs.Sections() == ours.Sections());
				for (unsigned int z = 0; z < theirs.terrain.field.GetFieldSizeZ(); z += 3)
				{
					for (unsigned int x = 0; x < theirs.terrain.field.GetFieldSizeX(); x += 3)
						CHECK(theirs.terrain.field.GetHeight(x, z) == ours.terrain.field.GetHeight(x, z));
				}
			}
		}
	}
}

#endif
