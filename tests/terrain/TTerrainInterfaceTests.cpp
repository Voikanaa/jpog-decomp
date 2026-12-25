#include "support/Differential.h"
#include "support/FloatCompare.h"
#include "support/OriginalModule.h"
#include "support/OurSymbol.h"
#include "terrain/TerrainTestSupport.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainDecalMesh.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainSection.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <limits>
#include <string>
#include <vector>

using Toshi::THeightFieldBuffer;
using Toshi::TMath;
using Toshi::TShadowFieldBuffer;
using Toshi::TStrataFieldBuffer;
using Toshi::TTerrainVertexCache;
using Toshi::TVector2;
using Toshi::TVector3;
using namespace jpog::test;

// ---------------------------------------------------------------------------------------------
// Unit tests (all platforms)
// ---------------------------------------------------------------------------------------------

TEST_SUITE("TTerrainInterface")
{
	TEST_CASE("the field buffers keep the original's layout")
	{
		CHECK(TStrataFieldBuffer::SIZE * TStrataFieldBuffer::SIZE == 289);
		CHECK(sizeof(TTerrainVertexCache) == 6 * sizeof(unsigned int));
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

JPOG_OUR_SYMBOL(ourTStamp, "?s_ui32TStamp@TTerrainInterface@Toshi@@0IA")
JPOG_OUR_SYMBOL(ourVertexCache, "?s_oTTerrainVertexCache@TTerrainInterface@Toshi@@0PAVTTerrainVertexCache@2@A")
JPOG_OUR_SYMBOL(ourTerrainInterface, "?ms_pTerrainInterface@TTerrainInterface@Toshi@@0PAV12@A")
JPOG_OUR_SYMBOL(ourAltMaterial, "?sm_pAltMaterial@TTerrainDecalMesh@Toshi@@0PAVTMaterial@2@A")
JPOG_OUR_SYMBOL(ourNormMaterial, "?sm_pNormMaterial@TTerrainDecalMesh@Toshi@@0PAVTMaterial@2@A")
JPOG_OUR_SYMBOL(ourVRemapTable, "?GetVRemapTable@TTerrainInterface@Toshi@@IAEPAGXZ")
JPOG_OUR_SYMBOL(ourInitialiseStatic, "?InitialiseStatic@TTerrainInterface@Toshi@@CGXXZ")
JPOG_OUR_SYMBOL(ourDeinitialiseStatic, "?DeinitialiseStatic@TTerrainInterface@Toshi@@CGXXZ")

namespace
{

constexpr size_t VERTEX_CACHE_ENTRIES = 2023;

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

// The vtable of the interfaces in these tests: GetShadow(unsigned int, unsigned int) (slot 10)
// logs its arguments; CullTerrain (slot 15) returns every section.
std::vector<unsigned int> g_shadowCalls;
Terrain* g_terrain = nullptr;

float __fastcall FakeGetShadow(void*, void*, unsigned int x, unsigned int z)
{
	g_shadowCalls.push_back(x);
	g_shadowCalls.push_back(z);
	return 0.25f;
}

void __fastcall FakeCullTerrain(void*, void*, void*, unsigned int, Toshi::TTerrainSection** sections, unsigned int,
                                void*, int)
{
	Toshi::TTerrainSection* head = nullptr;
	for (unsigned int i = 0; i < g_terrain->Count(); i++)
		g_terrain->Section(i)->InsertInList(&head);
	*sections = head;
}

void* const FAKE_VTABLE[16] = {nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               reinterpret_cast<void*>(&FakeGetShadow),
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               reinterpret_cast<void*>(&FakeCullTerrain)};

// Random LOD levels (and the rest of the LOD state) for every section.
void RandomiseLOD(Terrain& terrain, InputGenerator& random)
{
	for (unsigned int i = 0; i < terrain.Count(); i++)
		*reinterpret_cast<unsigned int*>(reinterpret_cast<uint8_t*>(terrain.Section(i)) + 0x18) = random.NextU32();
}

float Coordinate(InputGenerator& random, float size)
{
	switch (random.NextInt(0, 15))
	{
	case 0:
		return 0.0f;
	case 1:
		return static_cast<float>(random.NextInt(0, static_cast<int>(size) - 1));
	case 2:
		return size - TMath::FLOATEPSILON * random.NextFloat(0.0f, 2.0f);
	default:
		return random.NextFloat(0.0f, size - 0.001f);
	}
}

} // namespace

TEST_SUITE("TTerrainInterface differential" * doctest::skip(TerrainInterfaceMissing()))
{
	TEST_CASE("heights match the original")
	{
		const auto heightInt = Theirs<Method<float, int, int>>("?GetHeight@TTerrainInterface@Toshi@@QBEMHH@Z");
		const auto heightUInt =
		    Theirs<Method<float, unsigned int, unsigned int>>("?GetHeight@TTerrainInterface@Toshi@@QBEMII@Z");
		const auto heightFloat = Theirs<Method<float, float, float>>("?GetHeight@TTerrainInterface@Toshi@@QBEMMM@Z");
		const auto heightVector =
		    Theirs<Method<void, TVector3*>>("?GetHeight@TTerrainInterface@Toshi@@QBEXAAVTVector3@2@@Z");
		const auto lodHeight = Theirs<Method<float, float, float>>("?GetLODHeight@TTerrainInterface@Toshi@@QBEMMM@Z");
		const auto lodHeightVector =
		    Theirs<Method<void, TVector3*>>("?GetLODHeight@TTerrainInterface@Toshi@@QBEXAAVTVector3@2@@Z");

		InputGenerator random(0x4e16);
		for (int field = 0; field < 6; field++)
		{
			Terrain terrain(4, 3, 100 + field);
			RandomiseLOD(terrain, random);
			const Toshi::TTerrainInterface& ours = terrain.Interface();
			const void* self = &terrain.Interface();
			const float sizeX = static_cast<float>(ours.GetSizeX());
			const float sizeZ = static_cast<float>(ours.GetSizeZ());
			for (int round = 0; round < 4000; round++)
			{
				CAPTURE(field);
				CAPTURE(round);
				const int ix = random.NextInt(-2, static_cast<int>(sizeX) + 2);
				const int iz = random.NextInt(-2, static_cast<int>(sizeZ) + 2);
				float x = Coordinate(random, sizeX);
				float z = Coordinate(random, sizeZ);
				if (random.NextInt(0, 49) == 0)
					x = std::numeric_limits<float>::quiet_NaN();
				// On the far edge both read past the end of the sections.
				const float lodX = x == sizeX ? std::nextafter(sizeX, 0.0f) : x;
				const float lodZ = z == sizeZ ? std::nextafter(sizeZ, 0.0f) : z;
				float theirs[4];
				TVector3 theirVector(1.0f, 2.0f, 3.0f), theirLODVector(lodX, 5.0f, lodZ);
				{
					GamePrecisionScope precision;
					theirs[0] = heightInt(self, ix, iz);
					theirs[1] = heightUInt(self, static_cast<unsigned int>(ix), static_cast<unsigned int>(iz));
					theirs[2] = heightFloat(self, std::isnan(x) ? 1.0f : x, z);
					theirs[3] = lodHeight(self, lodX, lodZ);
					theirVector = TVector3(std::isnan(x) ? 1.0f : x, 7.0f, z);
					heightVector(self, &theirVector);
					lodHeightVector(self, &theirLODVector);
				}
				CHECK(Bits(theirs[0]) == Bits(ours.GetHeight(ix, iz)));
				CHECK(Bits(theirs[1]) ==
				      Bits(ours.GetHeight(static_cast<unsigned int>(ix), static_cast<unsigned int>(iz))));
				CHECK(Bits(theirs[2]) == Bits(ours.GetHeight(std::isnan(x) ? 1.0f : x, z)));
				CHECK(Bits(theirs[3]) == Bits(ours.GetLODHeight(lodX, lodZ)));
				TVector3 ourVector(std::isnan(x) ? 1.0f : x, 7.0f, z), ourLODVector(lodX, 5.0f, lodZ);
				ours.GetHeight(ourVector);
				ours.GetLODHeight(ourLODVector);
				CHECK(Bits(theirVector.y) == Bits(ourVector.y));
				CHECK(Bits(theirLODVector.y) == Bits(ourLODVector.y));
			}
		}
	}

	TEST_CASE("safe heights match the original")
	{
		const auto safe =
		    Theirs<Method<bool, TVector3*>>("?SafeGetHeight@TTerrainInterface@Toshi@@QBE_NAAVTVector3@2@@Z");
		const auto positionSet =
		    Theirs<Method<void, TVector3*>>("?SafeGetHeightPositionSet@TTerrainInterface@Toshi@@QBEXAAVTVector3@2@@Z");

		InputGenerator random(0x5afe);
		Terrain terrain(3, 4, 7);
		const Toshi::TTerrainInterface& ours = terrain.Interface();
		const float size[2] = {static_cast<float>(ours.GetSizeX()), static_cast<float>(ours.GetSizeZ())};
		const auto pick = [&](int axis)
		{
			switch (random.NextInt(0, 9))
			{
			case 0:
				return std::numeric_limits<float>::quiet_NaN();
			case 1:
				return -0.0f;
			case 2:
				return size[axis] - TMath::FLOATEPSILON;
			case 3:
				return size[axis] - TMath::FLOATEPSILON * 2.0f;
			case 4:
				return size[axis];
			default:
				return random.NextFloat(-10.0f, size[axis] + 10.0f);
			}
		};
		for (int round = 0; round < 20000; round++)
		{
			const TVector3 start(pick(0), random.NextFloat(-5.0f, 5.0f), pick(1));
			TVector3 theirs = start, ours1 = start;
			TVector3 theirSet = start, ours2 = start;
			bool theirResult;
			{
				GamePrecisionScope precision;
				theirResult = safe(&terrain.Interface(), &theirs);
				positionSet(&terrain.Interface(), &theirSet);
			}
			CAPTURE(round);
			CHECK(theirResult == ours.SafeGetHeight(ours1));
			ours.SafeGetHeightPositionSet(ours2);
			CHECK(std::memcmp(&theirs, &ours1, sizeof(TVector3)) == 0);
			CHECK(std::memcmp(&theirSet, &ours2, sizeof(TVector3)) == 0);
		}
	}

	TEST_CASE("the height cache matches the original")
	{
		const auto cacheHeights =
		    Theirs<Method<void, unsigned int, unsigned int>>("?CacheSectionHeights@TTerrainInterface@Toshi@@QAEXII@Z");
		const auto fromCache =
		    Theirs<Method<float, float, float>>("?GetLODHeightFromCache@TTerrainInterface@Toshi@@QAEMMM@Z");

		InputGenerator random(0xcac4e);
		Terrain terrain(4, 4, 11);
		RandomiseLOD(terrain, random);
		Memory cache(19 * 19 * sizeof(float));
		Memory& self = terrain.terrain;
		self.As<float*>(0x70) = reinterpret_cast<float*>(cache.Bytes());
		self.As<unsigned int>(0x74) = 19;
		self.As<unsigned int>(0x68) = 0xffffffff;
		self.As<unsigned int>(0x6c) = 0xffffffff;
		self.As<int>(0x78) = 0;
		Toshi::TTerrainInterface& ours = terrain.Interface();
		for (int round = 0; round < 3000; round++)
		{
			CAPTURE(round);
			// A section, sometimes the one already cached.
			const unsigned int sx = random.NextInt(0, 3) == 0 ? self.As<unsigned int>(0x68) % 4 : random.NextInt(0, 3);
			const unsigned int sz = random.NextInt(0, 3) == 0 ? self.As<unsigned int>(0x6c) % 4 : random.NextInt(0, 3);
			const std::vector<uint8_t> before = self.Snapshot();
			const std::vector<uint8_t> cacheBefore = cache.Snapshot();
			{
				GamePrecisionScope precision;
				cacheHeights(self.Bytes(), sx, sz);
			}
			const std::vector<uint8_t> theirs = self.Snapshot();
			const std::vector<uint8_t> theirCache = cache.Snapshot();
			self.Restore(before);
			cache.Restore(cacheBefore);
			ours.CacheSectionHeights(sx, sz);
			REQUIRE(self.Snapshot() == theirs);
			REQUIRE(cache.Snapshot() == theirCache);

			for (int point = 0; point < 20; point++)
			{
				const float x = static_cast<float>(sx * 16) + random.NextFloat(0.0f, 15.999f);
				const float z = static_cast<float>(sz * 16) + random.NextFloat(0.0f, 15.999f);
				float theirHeight;
				{
					GamePrecisionScope precision;
					theirHeight = fromCache(self.Bytes(), x, z);
				}
				CHECK(Bits(theirHeight) == Bits(ours.GetLODHeightFromCache(x, z)));
			}
		}
	}

	TEST_CASE("small members match the original")
	{
		const auto stata = Theirs<Method<unsigned int, float>>("?StataFromTexture@TTerrainInterface@Toshi@@QBEIM@Z");
		const auto shadowAt =
		    Theirs<Method<float, unsigned int, unsigned int>>("?GetShadow@TTerrainInterface@Toshi@@UBEMII@Z");
		const auto shadow = Theirs<Method<float, float, float>>("?GetShadow@TTerrainInterface@Toshi@@UBEMMM@Z");
		const auto getFlags = Theirs<Method<unsigned int, unsigned int, unsigned int>>(
		    "?GetSectionFlags@TTerrainInterface@Toshi@@QBEIII@Z");
		const auto setFlags = Theirs<Method<void, unsigned int, unsigned int, unsigned int>>(
		    "?SetSectionFlags@TTerrainInterface@Toshi@@QAEXIII@Z");
		const auto addFlags = Theirs<Method<void, unsigned int, unsigned int, unsigned int>>(
		    "?AddSectionFlags@TTerrainInterface@Toshi@@QAEXIII@Z");
		const auto setUV =
		    Theirs<Method<void, void*, int>>("?SetUVMatrix@TTerrainInterface@Toshi@@QAEXPAVTMatrix44@2@H@Z");
		const auto getUV =
		    Theirs<Method<void, void*, int>>("?GetUVMatrix@TTerrainInterface@Toshi@@QAEXPAVTMatrix44@2@H@Z");
		const auto compileUV = Theirs<Method<void>>("?CompileUVMatrices@TTerrainInterface@Toshi@@QAEXXZ");
		const auto roadDecal = Theirs<Method<void, unsigned char, unsigned char, void*>>(
		    "?AddRoadDecal@TTerrainInterface@Toshi@@QAEXEEPAVTMaterial@2@@Z");
		const auto auxBuffer =
		    Theirs<Method<void, unsigned int, unsigned int>>("?ComputeAuxBuffer@TTerrainInterface@Toshi@@UAEXII@Z");
		const auto grassMask = Theirs<Method<unsigned int, void*>>(
		    "?ComputeGrassMask@TTerrainInterface@Toshi@@UAEIPAVTTerrainSection@2@@Z");
		const auto strata = Theirs<Method<void, void*, unsigned int, unsigned int, unsigned int, unsigned int>>(
		    "?ComputeStrataBuffer@TTerrainInterface@Toshi@@UAEXAAVTStrataFieldBuffer@2@IIII@Z");
		const auto shadowBuffer = Theirs<Method<void, void*, unsigned int, unsigned int, unsigned int, unsigned int>>(
		    "?ComputeShadowBuffer@TTerrainInterface@Toshi@@UAEXAAVTShadowFieldBuffer@2@IIII@Z");
		const auto thrashedShadow = Theirs<Method<int>>("?GetNumThrashedShadow@TTerrainInterface@Toshi@@QAEHXZ");
		const auto thrashedStrata = Theirs<Method<int>>("?GetNumThrashedStrata@TTerrainInterface@Toshi@@QAEHXZ");
		const auto remap = Theirs<Method<unsigned short*>>("?GetVRemapTable@TTerrainInterface@Toshi@@IAEPAGXZ");
		const auto initialise = OriginalTerrain<void(__stdcall*)()>("?InitialiseStatic@TTerrainInterface@Toshi@@CGXXZ");
		const auto deinitialise =
		    OriginalTerrain<void(__stdcall*)()>("?DeinitialiseStatic@TTerrainInterface@Toshi@@CGXXZ");

		Terrain terrain(3, 3, 21);
		Memory& self = terrain.terrain;
		self.As<void* const*>(0) = FAKE_VTABLE;
		Toshi::TTerrainInterface& ours = terrain.Interface();
		Memory buffers(sizeof(TShadowFieldBuffer));
		InputGenerator random(0x5a11);

		// Each step runs on the same memory for both, compared with a snapshot.
		const auto compare = [&](const char* what, auto theirCall, auto ourCall)
		{
			CAPTURE(std::string(what));
			const std::vector<uint8_t> before = self.Snapshot();
			const std::vector<uint8_t> sectionsBefore = terrain.sections.Snapshot();
			const std::vector<uint8_t> buffersBefore = buffers.Snapshot();
			g_shadowCalls.clear();
			uint64_t theirResult;
			{
				GamePrecisionScope precision;
				theirResult = theirCall();
			}
			const std::vector<unsigned int> theirCalls = g_shadowCalls;
			const std::vector<uint8_t> after = self.Snapshot();
			const std::vector<uint8_t> sectionsAfter = terrain.sections.Snapshot();
			const std::vector<uint8_t> buffersAfter = buffers.Snapshot();
			self.Restore(before);
			terrain.sections.Restore(sectionsBefore);
			buffers.Restore(buffersBefore);
			g_shadowCalls.clear();
			CHECK(ourCall() == theirResult);
			CHECK(g_shadowCalls == theirCalls);
			CHECK(self.Snapshot() == after);
			CHECK(terrain.sections.Snapshot() == sectionsAfter);
			CHECK(buffers.Snapshot() == buffersAfter);
		};

		for (int round = 0; round < 2000; round++)
		{
			CAPTURE(round);
			float value = random.NextFloat(-100000.0f, 100000.0f);
			switch (random.NextInt(0, 5))
			{
			case 0:
				value = std::numeric_limits<float>::quiet_NaN();
				break;
			case 1:
				value = random.NextFloat(-1e20f, 1e20f);
				break;
			case 2:
				value = random.NextFloat(-3.0f, 3.0f);
				break;
			default:
				break;
			}
			const float other = random.NextFloat(-50.0f, 50.0f);
			const unsigned int x = random.NextInt(0, 2);
			const unsigned int z = random.NextInt(0, 2);
			const unsigned int flags = random.NextU32();
			const int index = random.NextInt(0, 3);
			float matrix[16];
			for (float& element : matrix)
				element = random.NextFloat(-10.0f, 10.0f);
			for (size_t i = 0; i < buffers.Size(); i += 4)
				buffers.As<uint32_t>(i) = random.NextU32();
			void* const buffer = buffers.Bytes();
			const unsigned int bx = random.NextInt(0, 2);
			const unsigned int bz = random.NextInt(0, 2);

			compare(
			    "StataFromTexture", [&] { return uint64_t{stata(self.Bytes(), value)}; },
			    [&] { return uint64_t{ours.StataFromTexture(value)}; });
			compare(
			    "GetShadow(x, z)", [&] { return uint64_t{Bits(shadowAt(self.Bytes(), x, z))}; },
			    [&] { return uint64_t{Bits(ours.Toshi::TTerrainInterface::GetShadow(x, z))}; });
			compare(
			    "GetShadow(float, float)", [&] { return uint64_t{Bits(shadow(self.Bytes(), value, other))}; },
			    [&] { return uint64_t{Bits(ours.Toshi::TTerrainInterface::GetShadow(value, other))}; });
			compare(
			    "SetSectionFlags", [&] { return setFlags(self.Bytes(), x, z, flags), uint64_t{0}; },
			    [&] { return ours.SetSectionFlags(x, z, flags), uint64_t{0}; });
			compare(
			    "AddSectionFlags", [&] { return addFlags(self.Bytes(), x, z, flags), uint64_t{0}; },
			    [&] { return ours.AddSectionFlags(x, z, flags), uint64_t{0}; });
			compare(
			    "GetSectionFlags", [&] { return uint64_t{getFlags(self.Bytes(), x, z)}; },
			    [&] { return uint64_t{ours.GetSectionFlags(x, z)}; });
			compare(
			    "SetUVMatrix", [&] { return setUV(self.Bytes(), matrix, index), uint64_t{0}; },
			    [&] { return ours.SetUVMatrix(reinterpret_cast<Toshi::TMatrix44*>(matrix), index), uint64_t{0}; });
			compare(
			    "GetUVMatrix", [&] { return getUV(self.Bytes(), buffer, index), uint64_t{0}; },
			    [&] { return ours.GetUVMatrix(static_cast<Toshi::TMatrix44*>(buffer), index), uint64_t{0}; });
			compare(
			    "CompileUVMatrices", [&] { return compileUV(self.Bytes()), uint64_t{0}; },
			    [&] { return ours.CompileUVMatrices(), uint64_t{0}; });
			compare(
			    "AddRoadDecal", [&] { return roadDecal(self.Bytes(), 1, 2, buffer), uint64_t{0}; },
			    [&] { return ours.AddRoadDecal(1, 2, static_cast<Toshi::TMaterial*>(buffer)), uint64_t{0}; });
			compare(
			    "ComputeAuxBuffer", [&] { return auxBuffer(self.Bytes(), x, z), uint64_t{0}; },
			    [&] { return ours.Toshi::TTerrainInterface::ComputeAuxBuffer(x, z), uint64_t{0}; });
			compare(
			    "ComputeGrassMask", [&] { return uint64_t{grassMask(self.Bytes(), buffer)}; },
			    [&]
			    {
				    return uint64_t{
				        ours.Toshi::TTerrainInterface::ComputeGrassMask(static_cast<Toshi::TTerrainSection*>(buffer))};
			    });
			compare(
			    "ComputeStrataBuffer", [&] { return strata(self.Bytes(), buffer, bx, bz, 0, 0), uint64_t{0}; },
			    [&]
			    {
				    return ours.Toshi::TTerrainInterface::ComputeStrataBuffer(*static_cast<TStrataFieldBuffer*>(buffer),
				                                                              bx, bz, 0, 0),
				           uint64_t{0};
			    });
			compare(
			    "ComputeShadowBuffer", [&] { return shadowBuffer(self.Bytes(), buffer, bx, bz, 0, 0), uint64_t{0}; },
			    [&]
			    {
				    return ours.Toshi::TTerrainInterface::ComputeShadowBuffer(*static_cast<TShadowFieldBuffer*>(buffer),
				                                                              bx, bz, 0, 0),
				           uint64_t{0};
			    });
			compare(
			    "GetNumThrashedShadow", [&] { return uint64_t(thrashedShadow(self.Bytes())); },
			    [&] { return uint64_t(ours.GetNumThrashedShadow()); });
			compare(
			    "GetNumThrashedStrata", [&] { return uint64_t(thrashedStrata(self.Bytes())); },
			    [&] { return uint64_t(ours.GetNumThrashedStrata()); });
		}

		// The remap table and the static set-up.
		const unsigned short* theirTable = remap(self.Bytes());
		const unsigned short* ourTable = Method<unsigned short*>{&ourVRemapTable}(self.Bytes());
		CHECK(std::memcmp(theirTable, ourTable, 289 * sizeof(unsigned short)) == 0);
		initialise();
		deinitialise();
		reinterpret_cast<void(__stdcall*)()>(&ourInitialiseStatic)();
		reinterpret_cast<void(__stdcall*)()>(&ourDeinitialiseStatic)();
	}

	TEST_CASE("locking a section goes to the height field like the original")
	{
		const auto lock = Theirs<Method<void*, unsigned int, unsigned int>>(
		    "?LockBuffer@TTerrainInterface@Toshi@@QAEPAVTHeightFieldBuffer@2@II@Z");
		const auto originalFree = Original<void(__stdcall*)(void*)>("?tfree@@YGXPAX@Z");
		Terrain theirs(2, 2, 31);
		Terrain ours(2, 2, 31);
		for (unsigned int sz = 0; sz < 2; sz++)
		{
			for (unsigned int sx = 0; sx < 2; sx++)
			{
				auto* theirBuffer = static_cast<THeightFieldBuffer*>(lock(theirs.terrain.Bytes(), sx, sz));
				THeightFieldBuffer* ourBuffer = ours.Interface().LockBuffer(sx, sz);
				REQUIRE(theirBuffer != nullptr);
				REQUIRE(ourBuffer != nullptr);
				CHECK(theirBuffer->m_uiSectionX == ourBuffer->m_uiSectionX);
				CHECK(theirBuffer->m_uiSectionZ == ourBuffer->m_uiSectionZ);
				CHECK(std::memcmp(theirBuffer->m_afHeights, ourBuffer->m_afHeights, sizeof(ourBuffer->m_afHeights)) ==
				      0);
				// The original's buffer came from its allocator.
				theirBuffer->List()->Remove(theirBuffer);
				originalFree(theirBuffer);
			}
		}
	}

	TEST_CASE("the vertex cache stamp matches the original")
	{
		const auto increase =
		    Theirs<Method<unsigned int>>("?IncreaseVertexCacheTStamp@TTerrainInterface@Toshi@@QAEIXZ");
		const auto getStamp = Theirs<Method<unsigned int>>("?GetVertexCacheTStamp@TTerrainInterface@Toshi@@QBEIXZ");
		unsigned int* theirStamp = TheirData<unsigned int>("?s_ui32TStamp@TTerrainInterface@Toshi@@0IA");
		auto* theirCache = TheirData<TTerrainVertexCache>(
		    "?s_oTTerrainVertexCache@TTerrainInterface@Toshi@@0PAVTTerrainVertexCache@2@A");
		unsigned int* ourStamp = OurSymbol<unsigned int>(ourTStamp);
		TTerrainVertexCache* ourCache = OurSymbol<TTerrainVertexCache>(ourVertexCache);
		const unsigned int savedTheirs = *theirStamp;
		const unsigned int savedOurs = *ourStamp;

		Memory self(INTERFACE_SIZE);
		Toshi::TTerrainInterface& ours = self.As<Toshi::TTerrainInterface>();
		InputGenerator random(0x57a);
		for (int round = 0; round < 200; round++)
		{
			CAPTURE(round);
			const unsigned int start =
			    random.NextInt(0, 1) == 0 ? 0xffffffffu - random.NextInt(0, 3) : random.NextU32();
			*theirStamp = *ourStamp = start;
			for (size_t i = 0; i < VERTEX_CACHE_ENTRIES; i++)
			{
				for (int slot = 0; slot < 3; slot++)
				{
					theirCache[i].m_aSlots[slot] = {random.NextU32(), random.NextU32()};
					ourCache[i].m_aSlots[slot] = theirCache[i].m_aSlots[slot];
				}
			}
			for (int step = 0; step < 6; step++)
			{
				CHECK(increase(self.Bytes()) == ours.IncreaseVertexCacheTStamp());
				CHECK(*theirStamp == *ourStamp);
				CHECK(getStamp(self.Bytes()) == ours.GetVertexCacheTStamp());
			}
			CHECK(std::memcmp(theirCache, ourCache, VERTEX_CACHE_ENTRIES * sizeof(TTerrainVertexCache)) == 0);
		}
		*theirStamp = savedTheirs;
		*ourStamp = savedOurs;
	}

	TEST_CASE("decal mesh materials and section activation match the original")
	{
		const auto setMaterials = OriginalTerrain<void(__stdcall*)(void*, void*)>(
		    "?SetMaterials@TTerrainDecalMesh@Toshi@@SGXPAVTMaterial@2@0@Z");
		void** theirAlt = TheirData<void*>("?sm_pAltMaterial@TTerrainDecalMesh@Toshi@@0PAVTMaterial@2@A");
		void** theirNorm = TheirData<void*>("?sm_pNormMaterial@TTerrainDecalMesh@Toshi@@0PAVTMaterial@2@A");
		InputGenerator random(0x3a7);
		for (int round = 0; round < 50; round++)
		{
			auto* normal = reinterpret_cast<Toshi::TMaterial*>(uintptr_t{random.NextU32()});
			auto* alternative = reinterpret_cast<Toshi::TMaterial*>(uintptr_t{random.NextU32()});
			setMaterials(normal, alternative);
			Toshi::TTerrainDecalMesh::SetMaterials(normal, alternative);
			CHECK(*theirNorm == *OurSymbol<void*>(ourNormMaterial));
			CHECK(*theirAlt == *OurSymbol<void*>(ourAltMaterial));
		}
		setMaterials(nullptr, nullptr);
		Toshi::TTerrainDecalMesh::SetMaterials(nullptr, nullptr);

		const auto isActivated = Theirs<Method<bool>>("?IsActivated@TTerrainSection@Toshi@@QBE_NXZ");
		void** theirInterface = TheirData<void*>("?ms_pTerrainInterface@TTerrainInterface@Toshi@@0PAV12@A");
		void** ourInterface = OurSymbol<void*>(ourTerrainInterface);
		Terrain terrain(3, 2, 41);
		*theirInterface = *ourInterface = terrain.terrain.Bytes();
		for (int round = 0; round < 200; round++)
		{
			terrain.terrain.As<unsigned int>(4) = random.NextInt(0, 3);
			for (unsigned int i = 0; i < terrain.Count(); i++)
			{
				terrain.Section(i)->SetTimeStamp(random.NextInt(0, 3));
				CHECK(isActivated(terrain.Section(i)) == terrain.Section(i)->IsActivated());
			}
		}
		*theirInterface = *ourInterface = nullptr;
	}

	TEST_CASE("deactivating sections and taking meshes match the original")
	{
		const auto deactivate = Theirs<Method<void, void*>>(
		    "?DeactivateTerrainSection@TTerrainInterface@Toshi@@QAEXPAVTTerrainSection@2@@Z");
		const auto deactivateMesh = Theirs<Method<void, void*>>(
		    "?DeactivateTerrainSectionMesh@TTerrainInterface@Toshi@@QAEXPAVTTerrainSection@2@@Z");
		const auto deactivateStrata = Theirs<Method<void, void*>>(
		    "?DeactivateTerrainSectionStrata@TTerrainInterface@Toshi@@QAEXPAVTTerrainSection@2@@Z");
		const auto deactivateShadow = Theirs<Method<void, void*>>(
		    "?DeactivateTerrainSectionShadow@TTerrainInterface@Toshi@@QAEXPAVTTerrainSection@2@@Z");
		const auto reset = Theirs<Method<void>>("?ResetSections@TTerrainInterface@Toshi@@QAEXXZ");
		const auto freeMesh = Theirs<Method<void*>>("?GetFreeMesh@TTerrainInterface@Toshi@@QAEPAVTTerrainMeshEx@2@XZ");
		const auto setLOD =
		    OriginalTerrain<void(__stdcall*)(int)>("?SetLODDetail@TTerrainInterface@Toshi@@SGXW4TERRAINLOD@12@@Z");
		void** theirInterface = TheirData<void*>("?ms_pTerrainInterface@TTerrainInterface@Toshi@@0PAV12@A");
		void** ourInterface = OurSymbol<void*>(ourTerrainInterface);

		// The level of detail settings, original and ours, saved and compared after SetLODDetail.
		struct Setting
		{
			const char* name;
			void* ours;
		};
		using TI = Toshi::TTerrainInterface;
		const Setting settings[] = {
		    {"?sm_eLOD@TTerrainInterface@Toshi@@2W4TERRAINLOD@12@A", &TI::sm_eLOD},
		    {"?sm_fLowLODDist@TTerrainInterface@Toshi@@2MA", &TI::sm_fLowLODDist},
		    {"?sm_fLev2LODDist@TTerrainInterface@Toshi@@2MA", &TI::sm_fLev2LODDist},
		    {"?sm_fLev1LODDist@TTerrainInterface@Toshi@@2MA", &TI::sm_fLev1LODDist},
		    {"?sm_fLowMountLODDist@TTerrainInterface@Toshi@@2MA", &TI::sm_fLowMountLODDist},
		    {"?sm_fLev2MountLODDist@TTerrainInterface@Toshi@@2MA", &TI::sm_fLev2MountLODDist},
		    {"?sm_fLev1MountLODDist@TTerrainInterface@Toshi@@2MA", &TI::sm_fLev1MountLODDist},
		    {"?sm_fMountainBounds@TTerrainInterface@Toshi@@2MA", &TI::sm_fMountainBounds},
		    {"?sm_fWaterHeight@TTerrainInterface@Toshi@@2MA", &TI::sm_fWaterHeight},
		    {"?sm_fLowLODHeightChange@TTerrainInterface@Toshi@@2MA", &TI::sm_fLowLODHeightChange},
		};
		std::vector<uint32_t> savedTheirs, savedOurs;
		for (const Setting& setting : settings)
		{
			savedTheirs.push_back(*TheirData<uint32_t>(setting.name));
			savedOurs.push_back(*static_cast<uint32_t*>(setting.ours));
		}

		constexpr size_t STRATA = 0x20, SHADOW = 0x20, MESH = 0x20, GRASS = 0x10;
		constexpr int BUFFERS = 24, MESHES = 48, GRASSES = 12;
		Memory extras(BUFFERS * (STRATA + SHADOW) + MESHES * MESH + GRASSES * GRASS);
		uint8_t* const strataAt = extras.Bytes();
		uint8_t* const shadowAt = strataAt + BUFFERS * STRATA;
		uint8_t* const meshAt = shadowAt + BUFFERS * SHADOW;
		uint8_t* const grassAt = meshAt + MESHES * MESH;

		InputGenerator random(0xdeac);
		int meshesTaken = 0;
		int changed = 0;
		for (int round = 0; round < 400; round++)
		{
			CAPTURE(round);
			Terrain terrain(3, 3, 50 + round % 4);
			uint8_t* const self = terrain.terrain.Bytes();
			g_terrain = &terrain;
			std::memset(extras.Bytes(), 0xcd, extras.Size());
			for (size_t root = 0x40; root <= 0x58; root += 8)
				InitRoot(self + root);
			for (size_t root = 0x90; root <= 0xb8; root += 8)
				InitRoot(self + root);
			int strata = 0, shadow = 0, mesh = 0, grass = 0;
			const auto take = [](uint8_t* at, int& used, int count, size_t size)
			{ return used < count ? at + size * used++ : nullptr; };
			// Some free buffers and meshes.
			for (int i = random.NextInt(0, 3); i > 0; i--)
				LinkTail(self + 0x40, take(strataAt, strata, BUFFERS, STRATA));
			for (int i = random.NextInt(0, 3); i > 0; i--)
				LinkTail(self + 0x50, take(shadowAt, shadow, BUFFERS, SHADOW));
			for (int i = random.NextInt(0, 3); i > 0; i--)
				LinkTail(self + 0x90, take(meshAt, mesh, MESHES, MESH));
			unsigned int usedStrata = 0, usedShadow = 0;
			for (unsigned int i = 0; i < terrain.Count(); i++)
			{
				uint8_t* section = reinterpret_cast<uint8_t*>(terrain.Section(i));
				*reinterpret_cast<unsigned int*>(section + 0x20) = random.NextU32();
				if (random.NextInt(0, 2) != 0)
				{
					if (uint8_t* buffer = take(strataAt, strata, BUFFERS, STRATA))
					{
						LinkTail(self + 0x48, buffer);
						buffer[10] = static_cast<uint8_t>(random.NextInt(0, 3));
						Link(buffer + 0xc) = section;
						Link(section + 0x24) = buffer;
						usedStrata++;
					}
				}
				if (random.NextInt(0, 2) != 0)
				{
					if (uint8_t* buffer = take(shadowAt, shadow, BUFFERS, SHADOW))
					{
						LinkTail(self + 0x58, buffer);
						buffer[10] = static_cast<uint8_t>(random.NextInt(0, 3));
						Link(buffer + 0xc) = section;
						Link(section + 0x28) = buffer;
						usedShadow++;
					}
				}
				// The meshes: chained through the section, each in the (unknown) mesh list.
				uint8_t* previous = nullptr;
				for (int count = random.NextInt(0, 3); count > 0; count--)
				{
					uint8_t* node = take(meshAt, mesh, MESHES, MESH);
					if (node == nullptr)
						break;
					LinkTail(self + 0x98, node);
					Link(node + 0x10) = nullptr;
					if (previous == nullptr)
						Link(section + 0x2c) = node;
					else
						Link(previous + 0x10) = node;
					previous = node;
				}
				if (random.NextInt(0, 3) == 0)
				{
					if (uint8_t* node = take(grassAt, grass, GRASSES, GRASS))
					{
						Link(node + 0xc) = section;
						Link(section + 0x3c) = node;
					}
				}
				const int list = random.NextInt(0, 3);
				if (list < 3)
					LinkTail(self + 0xa0 + list * 8, section);
			}
			terrain.terrain.As<unsigned int>(0x60) = usedStrata;
			terrain.terrain.As<unsigned int>(0x64) = usedShadow;

			struct State
			{
				std::vector<uint8_t> self, sections, extras;
				bool operator==(const State&) const = default;
			};
			const auto snapshot = [&]
			{ return State{terrain.terrain.Snapshot(), terrain.sections.Snapshot(), extras.Snapshot()}; };
			const auto restore = [&](const State& state)
			{
				terrain.terrain.Restore(state.self);
				terrain.sections.Restore(state.sections);
				extras.Restore(state.extras);
			};

			// A few operations in a row, the same for both.
			std::vector<std::pair<int, unsigned int>> operations;
			for (int i = random.NextInt(1, 4); i > 0; i--)
				operations.emplace_back(random.NextInt(0, 7), random.NextInt(0, terrain.Count() - 1));
			Toshi::TTerrainInterface& ours = terrain.Interface();
			const State before = snapshot();
			std::vector<uintptr_t> results[2];
			std::vector<uint32_t> lodSettings[2];
			State after[2];
			for (int side = 0; side < 2; side++)
			{
				restore(before);
				*theirInterface = *ourInterface = self;
				for (const auto& [operation, index] : operations)
				{
					void* section = terrain.Section(index);
					uintptr_t result = 0;
					switch (operation)
					{
					case 0:
						side == 0 ? deactivate(self, section) : ours.DeactivateTerrainSection(terrain.Section(index));
						break;
					case 1:
						side == 0 ? deactivateMesh(self, section)
						          : ours.DeactivateTerrainSectionMesh(terrain.Section(index));
						break;
					case 2:
						side == 0 ? deactivateStrata(self, section)
						          : ours.DeactivateTerrainSectionStrata(terrain.Section(index));
						break;
					case 3:
						side == 0 ? deactivateShadow(self, section)
						          : ours.DeactivateTerrainSectionShadow(terrain.Section(index));
						break;
					case 4:
						side == 0 ? reset(self) : ours.ResetSections();
						break;
					case 5:
					case 6:
						result = side == 0 ? reinterpret_cast<uintptr_t>(freeMesh(self))
						                   : reinterpret_cast<uintptr_t>(ours.GetFreeMesh());
						break;
					default:
						side == 0 ? setLOD(static_cast<int>(index % 4))
						          : TI::SetLODDetail(static_cast<TI::TERRAINLOD>(index % 4));
						break;
					}
					results[side].push_back(result);
				}
				for (const Setting& setting : settings)
					lodSettings[side].push_back(side == 0 ? *TheirData<uint32_t>(setting.name)
					                                      : *static_cast<uint32_t*>(setting.ours));
				after[side] = snapshot();
			}
			*theirInterface = *ourInterface = nullptr;
			g_terrain = nullptr;
			CHECK(results[0] == results[1]);
			CHECK(lodSettings[0] == lodSettings[1]);
			CHECK(after[0].self == after[1].self);
			CHECK(after[0].sections == after[1].sections);
			CHECK(after[0].extras == after[1].extras);
			for (uintptr_t result : results[0])
				meshesTaken += result != 0;
			changed += !(after[0] == before);
		}

		// The operations did something.
		CHECK(meshesTaken > 50);
		CHECK(changed > 300);
		for (size_t i = 0; i < std::size(settings); i++)
		{
			*TheirData<uint32_t>(settings[i].name) = savedTheirs[i];
			*static_cast<uint32_t*>(settings[i].ours) = savedOurs[i];
		}
	}

	TEST_CASE("decals made by the interface match the original")
	{
		using PolygonSun = Method<void*, int, TVector2*, TVector2*, unsigned int, void*, int, float, void*>;
		using Polygon =
		    Method<void*, int, TVector2*, TVector2*, unsigned int, void*, const TVector3*, int, float, void*>;
		using Rectangle =
		    Method<void*, int, const TVector2*, const TVector2*, void*, const TVector3*, int, float, void*>;
		const auto polygonSun = Theirs<PolygonSun>("?CreateDecal@TTerrainInterface@Toshi@@QAEPAVTTerrainDecal@2@"
		                                           "HPAVTVector2@2@0IPAVTMaterial@2@HMPAVTLightingNode@"
		                                           "2@@Z");
		const auto polygon = Theirs<Polygon>(
		    "?CreateDecal@TTerrainInterface@Toshi@@QAEPAVTTerrainDecal@2@HPAVTVector2@2@0IPAVTMaterial@2@ABVTVector3@2@"
		    "HMPAVTLightingNode@2@@Z");
		const auto rectangle = Theirs<Rectangle>(
		    "?CreateDecal@TTerrainInterface@Toshi@@QAEPAVTTerrainDecal@2@HABVTVector2@2@0PAVTMaterial@2@ABVTVector3@2@"
		    "HMPAVTLightingNode@2@@Z");
		const auto destroy =
		    Theirs<Method<void, void*>>("?DestroyDecal@TTerrainInterface@Toshi@@QAEXPAVTTerrainDecal@2@@Z");

		InputGenerator random(0xdec4);
		for (int round = 0; round < 300; round++)
		{
			CAPTURE(round);
			Terrain terrain(4, 3, 60 + round % 3);
			terrain.terrain.As<void* const*>(0) = FAKE_VTABLE;
			for (int i = 0; i < 3; i++)
				terrain.terrain.As<float>(0x10 + i * 4) = random.NextFloat(0.0f, 1.0f);
			g_terrain = &terrain;
			Toshi::TTerrainInterface& ours = terrain.Interface();
			const std::vector<uint8_t> sectionsBefore = terrain.sections.Snapshot();

			const int kind = random.NextInt(0, 2);
			const int flags = static_cast<int>((static_cast<unsigned int>(random.NextInt(0, 4)) << 28) |
			                                   (random.NextU32() & 0x8fffffff));
			void* const material = reinterpret_cast<void*>(uintptr_t{random.NextU32() | 1});
			const TVector3 colour(random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f),
			                      random.NextFloat(0.0f, 1.0f));
			const int bias = random.NextInt(-8, 8);
			const float alpha = random.NextFloat(0.0f, 1.0f);
			void* const lighting = reinterpret_cast<void*>(uintptr_t{random.NextU32()});
			const int count = random.NextInt(3, 8);
			std::vector<TVector2> positions, uvs;
			const TVector2 centre(random.NextFloat(-10.0f, 74.0f), random.NextFloat(-10.0f, 58.0f));
			for (int i = 0; i < count; i++)
			{
				const float angle = 6.2831853f * static_cast<float>(i) / static_cast<float>(count);
				positions.emplace_back(centre.x + 12.0f * std::cos(angle), centre.y + 12.0f * std::sin(angle));
				uvs.emplace_back(random.NextFloat(0.0f, 1.0f), random.NextFloat(0.0f, 1.0f));
			}
			const TVector2 size(random.NextFloat(0.5f, 30.0f), random.NextFloat(0.5f, 30.0f));

			std::vector<uint8_t> descriptions[2];
			for (int side = 0; side < 2; side++)
			{
				terrain.sections.Restore(sectionsBefore);
				uint8_t* decal = nullptr;
				{
					GamePrecisionScope precision;
					if (side == 0)
					{
						decal =
						    static_cast<uint8_t*>(kind == 0   ? polygonSun(&ours, flags, positions.data(), uvs.data(),
						                                                   count, material, bias, alpha, lighting)
						                          : kind == 1 ? polygon(&ours, flags, positions.data(), uvs.data(),
						                                                count, material, &colour, bias, alpha, lighting)
						                                      : rectangle(&ours, flags, &centre, &size, material,
						                                                  &colour, bias, alpha, lighting));
					}
					else
					{
						auto* typedMaterial = static_cast<Toshi::TMaterial*>(material);
						auto* typedLighting = static_cast<Toshi::TLightingNode*>(lighting);
						decal = reinterpret_cast<uint8_t*>(
						    kind == 0   ? ours.CreateDecal(flags, positions.data(), uvs.data(), count, typedMaterial,
						                                   bias, alpha, typedLighting)
						    : kind == 1 ? ours.CreateDecal(flags, positions.data(), uvs.data(), count, typedMaterial,
						                                   colour, bias, alpha, typedLighting)
						                : ours.CreateDecal(flags, centre, size, typedMaterial, colour, bias, alpha,
						                                   typedLighting));
					}
				}
				REQUIRE(decal != nullptr);
				std::vector<uint8_t>& description = descriptions[side];
				// What the constructor sets (the decal is fresh heap memory): the point count without its
				// padding, the settings and bounds, the UV matrix for rectangles and the triangle count
				// for polygons.
				description.push_back(decal[8]);
				description.insert(description.end(), decal + 0xc, decal + 0x40);
				if (kind == 2)
					description.insert(description.end(), decal + 0x40, decal + 0x80);
				else
					description.insert(description.end(), decal + 0x8c, decal + 0x90);
				if (const uint8_t* points = Link(decal); points != nullptr)
					description.insert(description.end(), points, points + decal[8] * 16);
				int sections = 0;
				for (uint8_t* node = Link(decal + 0x80); node != nullptr; node = Link(node + 8))
					sections++;
				description.push_back(static_cast<uint8_t>(sections));
				side == 0 ? destroy(&ours, decal) : ours.DestroyDecal(reinterpret_cast<Toshi::TTerrainDecal*>(decal));
				const std::vector<uint8_t> sectionsAfter = terrain.sections.Snapshot();
				description.insert(description.end(), sectionsAfter.begin(), sectionsAfter.end());
			}
			// DestroyDecal ignores null.
			destroy(&ours, nullptr);
			ours.DestroyDecal(nullptr);
			g_terrain = nullptr;
			CAPTURE(kind);
			CHECK(descriptions[0] == descriptions[1]);
		}
	}
}

#endif
