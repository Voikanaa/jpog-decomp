#include "support/Differential.h"
#include "support/FloatCompare.h"
#include "support/OriginalModule.h"
#include "terrain/TerrainTestSupport.h"
#include "toshi/kernel/math/TAABox.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainDecalMesh.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainSection.h"

#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <iterator>
#include <new>
#include <string>
#include <vector>

using Toshi::TAABox;
using Toshi::THeightField;
using Toshi::TPlane;
using Toshi::TTerrainDecalMesh;
using Toshi::TTerrainInterface;
using Toshi::TTerrainSection;
using Toshi::TVector3;
using namespace jpog::test;

// ---------------------------------------------------------------------------------------------
// Unit tests (all platforms)
// ---------------------------------------------------------------------------------------------

TEST_SUITE("TTerrainSection")
{
	TEST_CASE("a new section is unlinked, without buffers and with empty bounds")
	{
		Memory memory(SECTION_SIZE);
		TTerrainSection* section = new (memory.Bytes()) TTerrainSection;
		signed char low = 0;
		signed char high = 0;
		section->GetBounds(low, high);
		CHECK(low == -1);
		CHECK(high == -1);
		CHECK(section->GetFlags() == 0);
		CHECK(section->GetLOD() == 0);
		CHECK(section->GetMeshList() == nullptr);
		CHECK(section->GetDecalMesh().GetExitMask() == 0);
	}

	TEST_CASE("flags: the dirty flag goes through the system flags")
	{
		Memory memory(SECTION_SIZE);
		TTerrainSection* section = new (memory.Bytes()) TTerrainSection;
		section->SetFlags(0x12340000);
		section->SetDirty(true);
		CHECK(section->GetFlags() == 0x12340200);
		section->SetGrass(true);
		CHECK(section->HasGrass());
		section->SetDirty(false);
		section->SetGrass(false);
		CHECK(section->GetFlags() == 0x12340000);
	}

#if defined(_M_IX86)
	TEST_CASE("the bounds cover the section's heights")
	{
		Terrain terrain(3, 2, 5);
		for (unsigned int i = 0; i < terrain.Count(); i++)
		{
			TTerrainSection* section = terrain.Section(i);
			unsigned int x = 0;
			unsigned int z = 0;
			section->GetPos(x, z);
			TAABox box;
			section->GetBox(box);
			// The box is in -y up: its centre is minus the middle of the heights (plus the margin).
			const float top = -box.GetCentre().y + box.GetBounds().y;
			for (unsigned int ez = z * 16; ez <= z * 16 + 16; ez++)
				for (unsigned int ex = x * 16; ex <= x * 16 + 16; ex++)
					CHECK(terrain.field.GetHeight(ex, ez) <= top);
			CHECK(box.GetCentre().x == static_cast<float>(x * 16 + 8));
			CHECK(box.GetBounds().x == 8.0f);
		}
	}

	TEST_CASE("a packed LOD holds the section's level and its neighbours'")
	{
		Terrain terrain(4, 4, 9);
		TVector3 eye(30.0f, -10.0f, 30.0f);
		TTerrainSection* section = terrain.Section(5);
		const unsigned short packed = section->ComputePackedLOD(terrain.Interface(), eye);
		CHECK(section->GetLOD() == (packed & 3));
		CHECK(section->GetHighestPossibleLOD() == (packed >> 10));
		CHECK(section->GetHighestCurrentLOD() <= section->GetLOD());
		// Cached until the counter moves on.
		CHECK(section->ComputePackedLOD(terrain.Interface(), eye) == (packed & 0x3ff));
		CHECK(section->IsLODUpdatedOthers());
		TTerrainSection::TickLODCounter(terrain.Interface());
		CHECK_FALSE(section->IsLODUpdatedSelf());
	}
#endif
}

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

template <typename T> T* OriginalData(const char* mangledName)
{
	T* data = static_cast<T*>(OriginalModule::TTerrainInterface().Find(mangledName));
	REQUIRE(data != nullptr);
	return data;
}

unsigned int& OriginalCounter()
{
	return *OriginalData<unsigned int>("?sm_ui32Counter@TTerrainSection@Toshi@@2IA");
}

// The level of detail settings, ours and the original's.
struct LODSetting
{
	float* ours;
	const char* original;
};

const LODSetting LOD_SETTINGS[] = {
    {&TTerrainInterface::sm_fLowLODDist, "?sm_fLowLODDist@TTerrainInterface@Toshi@@2MA"},
    {&TTerrainInterface::sm_fLev2LODDist, "?sm_fLev2LODDist@TTerrainInterface@Toshi@@2MA"},
    {&TTerrainInterface::sm_fLowMountLODDist, "?sm_fLowMountLODDist@TTerrainInterface@Toshi@@2MA"},
    {&TTerrainInterface::sm_fLev2MountLODDist, "?sm_fLev2MountLODDist@TTerrainInterface@Toshi@@2MA"},
    {&TTerrainInterface::sm_fMountainBounds, "?sm_fMountainBounds@TTerrainInterface@Toshi@@2MA"},
    {&TTerrainInterface::sm_fWaterHeight, "?sm_fWaterHeight@TTerrainInterface@Toshi@@2MA"},
    {&TTerrainInterface::sm_fLowLODHeightChange, "?sm_fLowLODHeightChange@TTerrainInterface@Toshi@@2MA"},
};

void SetLODSetting(const LODSetting& setting, float value)
{
	*setting.ours = value;
	*OriginalData<float>(setting.original) = value;
}

void SetCounter(unsigned int value)
{
	TTerrainSection::sm_ui32Counter = value;
	OriginalCounter() = value;
}

const auto& Fn()
{
	struct Functions
	{
		Method<void> construct = OriginalTerrain<Method<void>>("??0TTerrainSection@Toshi@@QAE@XZ");
		Method<void, unsigned int*, unsigned int*> getPos =
		    OriginalTerrain<Method<void, unsigned int*, unsigned int*>>("?GetPos@TTerrainSection@Toshi@@QBEXAAI0@Z");
		Method<void, unsigned int, unsigned int> setPos =
		    OriginalTerrain<Method<void, unsigned int, unsigned int>>("?SetPos@TTerrainSection@Toshi@@QAEXII@Z");
		Method<void, signed char*, signed char*> getBounds =
		    OriginalTerrain<Method<void, signed char*, signed char*>>("?GetBounds@TTerrainSection@Toshi@@QBEXAAC0@Z");
		Method<void, signed char, signed char> setBounds =
		    OriginalTerrain<Method<void, signed char, signed char>>("?SetBounds@TTerrainSection@Toshi@@QAEXCC@Z");
		Method<void, TAABox*> getBox =
		    OriginalTerrain<Method<void, TAABox*>>("?GetBox@TTerrainSection@Toshi@@QBEXAAVTAABox@2@@Z");
		Method<void, void*> computeBounds =
		    OriginalTerrain<Method<void, void*>>("?ComputeBounds@TTerrainSection@Toshi@@QAEXPAVTTerrainInterface@2@@Z");
		Method<int, TPlane*, unsigned int, int, int> frustum =
		    OriginalTerrain<Method<int, TPlane*, unsigned int, int, int>>(
		        "?SectionFrustumCheck@TTerrainSection@Toshi@@QAEHPAVTPlane@2@IHH@Z");
		Method<unsigned int> getFlags =
		    OriginalTerrain<Method<unsigned int>>("?GetFlags@TTerrainSection@Toshi@@QBEIXZ");
		Method<void, unsigned int> setFlags =
		    OriginalTerrain<Method<void, unsigned int>>("?SetFlags@TTerrainSection@Toshi@@QAEXI@Z");
		Method<void, unsigned int> addFlags =
		    OriginalTerrain<Method<void, unsigned int>>("?AddFlags@TTerrainSection@Toshi@@QAEXI@Z");
		Method<void, unsigned int> setSystemFlags =
		    OriginalTerrain<Method<void, unsigned int>>("?SetSystemFlags@TTerrainSection@Toshi@@AAEXI@Z");
		Method<void, bool> setDirty = OriginalTerrain<Method<void, bool>>("?SetDirty@TTerrainSection@Toshi@@QAEX_N@Z");
		Method<bool> hasGrass = OriginalTerrain<Method<bool>>("?HasGrass@TTerrainSection@Toshi@@QAE_NXZ");
		Method<void, bool> setGrass = OriginalTerrain<Method<void, bool>>("?SetGrass@TTerrainSection@Toshi@@QAEX_N@Z");
		Method<unsigned int> getTimeStamp =
		    OriginalTerrain<Method<unsigned int>>("?GetTimeStamp@TTerrainSection@Toshi@@QBEIXZ");
		Method<void, unsigned int> setTimeStamp =
		    OriginalTerrain<Method<void, unsigned int>>("?SetTimeStamp@TTerrainSection@Toshi@@QAEXI@Z");
		Method<void*> nextSection = OriginalTerrain<Method<void*>>("?NextSection@TTerrainSection@Toshi@@QBEPAV12@XZ");
		Method<void, void**> insertInList =
		    OriginalTerrain<Method<void, void**>>("?InsertInList@TTerrainSection@Toshi@@QAEXPAPAV12@@Z");
		Method<void*> getStrata =
		    OriginalTerrain<Method<void*>>("?GetStrataBuffer@TTerrainSection@Toshi@@QBEPAVTStrataFieldBuffer@2@XZ");
		Method<void, void*> setStrata = OriginalTerrain<Method<void, void*>>(
		    "?SetStrataBuffer@TTerrainSection@Toshi@@QAEXPAVTStrataFieldBuffer@2@@Z");
		Method<void*> getShadow =
		    OriginalTerrain<Method<void*>>("?GetShadowBuffer@TTerrainSection@Toshi@@QBEPAVTShadowFieldBuffer@2@XZ");
		Method<void, void*> setShadow = OriginalTerrain<Method<void, void*>>(
		    "?SetShadowBuffer@TTerrainSection@Toshi@@QAEXPAVTShadowFieldBuffer@2@@Z");
		Method<void*> getMeshList =
		    OriginalTerrain<Method<void*>>("?GetMeshList@TTerrainSection@Toshi@@QBEPAVTTerrainMeshEx@2@XZ");
		Method<void, void*> setMeshList =
		    OriginalTerrain<Method<void, void*>>("?SetMeshList@TTerrainSection@Toshi@@QAEXPAVTTerrainMeshEx@2@@Z");
		Method<void*> getGrassMesh =
		    OriginalTerrain<Method<void*>>("?GetGrassMesh@TTerrainSection@Toshi@@QBEPAVTTerrainGrassMesh@2@XZ");
		Method<void, void*> setGrassMesh =
		    OriginalTerrain<Method<void, void*>>("?SetGrassMesh@TTerrainSection@Toshi@@QAEXPAVTTerrainGrassMesh@2@@Z");
		Method<void*> getDecalMesh =
		    OriginalTerrain<Method<void*>>("?GetDecalMesh@TTerrainSection@Toshi@@QAEAAVTTerrainDecalMesh@2@XZ");
		Method<signed char> getLOD = OriginalTerrain<Method<signed char>>("?GetLOD@TTerrainSection@Toshi@@QAECXZ");
		Method<void, signed char> setLOD =
		    OriginalTerrain<Method<void, signed char>>("?SetLOD@TTerrainSection@Toshi@@QAEXC@Z");
		Method<signed char> getHighestPossible =
		    OriginalTerrain<Method<signed char>>("?GetHighestPossibleLOD@TTerrainSection@Toshi@@QAECXZ");
		Method<signed char> getHighestCurrent =
		    OriginalTerrain<Method<signed char>>("?GetHighestCurrentLOD@TTerrainSection@Toshi@@QAECXZ");
		Method<unsigned int> updatedSelf =
		    OriginalTerrain<Method<unsigned int>>("?IsLODUpdatedSelf@TTerrainSection@Toshi@@QBEIXZ");
		Method<unsigned int> updatedOthers =
		    OriginalTerrain<Method<unsigned int>>("?IsLODUpdatedOthers@TTerrainSection@Toshi@@QBEIXZ");
		Method<signed char, TVector3*, signed char*> computeLOD =
		    OriginalTerrain<Method<signed char, TVector3*, signed char*>>(
		        "?ComputeLOD@TTerrainSection@Toshi@@QAECAAVTVector3@2@AAC@Z");
		Method<unsigned short, void*, TVector3*> computePackedLOD =
		    OriginalTerrain<Method<unsigned short, void*, TVector3*>>(
		        "?ComputePackedLOD@TTerrainSection@Toshi@@QAEGAAVTTerrainInterface@2@AAVTVector3@2@@Z");
		void(__stdcall* tick)(void*) = OriginalTerrain<void(__stdcall*)(void*)>(
		    "?TickLODCounter@TTerrainSection@Toshi@@SGXAAVTTerrainInterface@2@@Z");
		void(__stdcall* reset)(void*) = OriginalTerrain<void(__stdcall*)(void*)>(
		    "?ResetCounter@TTerrainSection@Toshi@@SGXAAVTTerrainInterface@2@@Z");

		Method<void> constructDecalMesh = OriginalTerrain<Method<void>>("??0TTerrainDecalMesh@Toshi@@QAE@XZ");
		Method<void> destroyDecalMesh = OriginalTerrain<Method<void>>("??1TTerrainDecalMesh@Toshi@@QAE@XZ");
		Method<void*, const void*> assignDecalMesh =
		    OriginalTerrain<Method<void*, const void*>>("??4TTerrainDecalMesh@Toshi@@QAEAAV01@ABV01@@Z");
		Method<unsigned int> exitMask =
		    OriginalTerrain<Method<unsigned int>>("?GetExitMask@TTerrainDecalMesh@Toshi@@QAEIXZ");
		Method<unsigned char> blockMask =
		    OriginalTerrain<Method<unsigned char>>("?GetBlockMask@TTerrainDecalMesh@Toshi@@QAEEXZ");
		Method<void, unsigned int, unsigned char> setMasks =
		    OriginalTerrain<Method<void, unsigned int, unsigned char>>("?SetMasks@TTerrainDecalMesh@Toshi@@QAEXIE@Z");
	};
	static const Functions functions;
	return functions;
}

// Runs `original` and `ours` on the same memory from the same starting bytes and the same
// counter, and checks that they return the same and leave the same bytes and counter.
template <typename Original, typename Ours>
void Compare(Memory& memory, const Original& original, const Ours& ours, const char* what)
{
	const std::string name = what;
	CAPTURE(name);
	const std::vector<uint8_t> before = memory.Snapshot();
	const unsigned int counter = TTerrainSection::sm_ui32Counter;
	OriginalCounter() = counter;

	uint64_t originalResult = 0;
	{
		GamePrecisionScope precision;
		originalResult = original();
	}
	const std::vector<uint8_t> originalAfter = memory.Snapshot();
	const unsigned int originalCounter = OriginalCounter();

	memory.Restore(before);
	const uint64_t ourResult = ours();
	CHECK(ourResult == originalResult);
	CHECK(memory.Snapshot() == originalAfter);
	CHECK(TTerrainSection::sm_ui32Counter == originalCounter);
	OriginalCounter() = TTerrainSection::sm_ui32Counter;
}

uint64_t Bits(float value)
{
	uint32_t bits;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

uint64_t Address(const void* pointer)
{
	return reinterpret_cast<uintptr_t>(pointer);
}

// A section with random contents in every field: links, bounds, LOD state, flags and buffers.
void RandomSection(Memory& memory, InputGenerator& random)
{
	for (size_t i = 0; i < SECTION_SIZE; i += 4)
		memory.As<uint32_t>(i) = random.NextU32();
	memory.As<float>(0x08) = random.NextFloat(-80.0f, 40.0f);
	memory.As<float>(0x0c) = random.NextFloat(0.0f, 30.0f);
	memory.As<float>(0x10) = random.NextFloat(-60.0f, 60.0f);
}

} // namespace

TEST_SUITE("TTerrainSection differential" * doctest::skip(TerrainInterfaceMissing()))
{
	TEST_CASE("construction matches the original")
	{
		Memory memory(SECTION_SIZE);
		std::memset(memory.Bytes(), 0xcd, memory.Size());
		Compare(
		    memory, [&] { return Fn().construct(memory.Bytes()), uint64_t{0}; },
		    [&] { return new (memory.Bytes()) TTerrainSection, uint64_t{0}; }, "TTerrainSection()");

		Memory mesh(0x10);
		std::memset(mesh.Bytes(), 0xcd, mesh.Size());
		Compare(
		    mesh, [&] { return Fn().constructDecalMesh(mesh.Bytes()), uint64_t{0}; },
		    [&] { return new (mesh.Bytes()) TTerrainDecalMesh, uint64_t{0}; }, "TTerrainDecalMesh()");
	}

	TEST_CASE("accessors and flags match the original")
	{
		InputGenerator random(0x5ec7);
		Memory memory(SECTION_SIZE);
		void* const self = memory.Bytes();
		TTerrainSection& ours = memory.As<TTerrainSection>();
		for (int round = 0; round < 2000; round++)
		{
			RandomSection(memory, random);
			TTerrainSection::sm_ui32Counter = random.NextU32() & 0xfffff000;
			const unsigned int a = random.NextU32();
			const unsigned int b = random.NextU32();
			const bool flag = (a & 1) != 0;
			void* const pointer = reinterpret_cast<void*>(static_cast<uintptr_t>(b));
			unsigned int x = 0;
			unsigned int z = 0;
			signed char low = 0;
			signed char high = 0;
			TAABox box;

			Compare(
			    memory,
			    [&]
			    {
				    Fn().getPos(self, &x, &z);
				    return uint64_t{x} << 32 | z;
			    },
			    [&]
			    {
				    ours.GetPos(x, z);
				    return uint64_t{x} << 32 | z;
			    },
			    "GetPos");
			Compare(
			    memory, [&] { return Fn().setPos(self, a, b), uint64_t{0}; },
			    [&] { return ours.SetPos(a, b), uint64_t{0}; }, "SetPos");
			Compare(
			    memory,
			    [&]
			    {
				    Fn().getBounds(self, &low, &high);
				    return uint64_t(uint8_t(low)) << 8 | uint8_t(high);
			    },
			    [&]
			    {
				    ours.GetBounds(low, high);
				    return uint64_t(uint8_t(low)) << 8 | uint8_t(high);
			    },
			    "GetBounds");
			Compare(
			    memory, [&]
			    { return Fn().setBounds(self, static_cast<signed char>(a), static_cast<signed char>(b)), uint64_t{0}; },
			    [&] { return ours.SetBounds(static_cast<signed char>(a), static_cast<signed char>(b)), uint64_t{0}; },
			    "SetBounds");
			Compare(
			    memory,
			    [&]
			    {
				    Fn().getBox(self, &box);
				    return Bits(box.GetCentre().x) ^ Bits(box.GetCentre().y) << 1 ^ Bits(box.GetCentre().z) << 2 ^
				           Bits(box.GetBounds().x) << 3 ^ Bits(box.GetBounds().y) << 4 ^ Bits(box.GetBounds().z) << 5;
			    },
			    [&]
			    {
				    ours.GetBox(box);
				    return Bits(box.GetCentre().x) ^ Bits(box.GetCentre().y) << 1 ^ Bits(box.GetCentre().z) << 2 ^
				           Bits(box.GetBounds().x) << 3 ^ Bits(box.GetBounds().y) << 4 ^ Bits(box.GetBounds().z) << 5;
			    },
			    "GetBox");

			Compare(
			    memory, [&] { return uint64_t{Fn().getFlags(self)}; }, [&] { return uint64_t{ours.GetFlags()}; },
			    "GetFlags");
			Compare(
			    memory, [&] { return Fn().setFlags(self, a), uint64_t{0}; },
			    [&] { return ours.SetFlags(a), uint64_t{0}; }, "SetFlags");
			Compare(
			    memory, [&] { return Fn().addFlags(self, a), uint64_t{0}; },
			    [&] { return ours.AddFlags(a), uint64_t{0}; }, "AddFlags");
			Compare(
			    memory, [&] { return Fn().setDirty(self, flag), uint64_t{0}; },
			    [&] { return ours.SetDirty(flag), uint64_t{0}; }, "SetDirty");
			Compare(
			    memory, [&] { return uint64_t{Fn().hasGrass(self)}; }, [&] { return uint64_t{ours.HasGrass()}; },
			    "HasGrass");
			Compare(
			    memory, [&] { return Fn().setGrass(self, flag), uint64_t{0}; },
			    [&] { return ours.SetGrass(flag), uint64_t{0}; }, "SetGrass");

			Compare(
			    memory, [&] { return uint64_t{Fn().getTimeStamp(self)}; },
			    [&] { return uint64_t{ours.GetTimeStamp()}; }, "GetTimeStamp");
			Compare(
			    memory, [&] { return Fn().setTimeStamp(self, a), uint64_t{0}; },
			    [&] { return ours.SetTimeStamp(a), uint64_t{0}; }, "SetTimeStamp");
			Compare(
			    memory, [&] { return Address(Fn().nextSection(self)); }, [&] { return Address(ours.NextSection()); },
			    "NextSection");
			void* head = pointer;
			Compare(
			    memory,
			    [&]
			    {
				    head = pointer;
				    Fn().insertInList(self, &head);
				    return Address(head);
			    },
			    [&]
			    {
				    head = pointer;
				    ours.InsertInList(reinterpret_cast<TTerrainSection**>(&head));
				    return Address(head);
			    },
			    "InsertInList");

			Compare(
			    memory, [&] { return Address(Fn().getStrata(self)); }, [&] { return Address(ours.GetStrataBuffer()); },
			    "GetStrataBuffer");
			Compare(
			    memory, [&] { return Fn().setStrata(self, pointer), uint64_t{0}; },
			    [&] { return ours.SetStrataBuffer(static_cast<Toshi::TStrataFieldBuffer*>(pointer)), uint64_t{0}; },
			    "SetStrataBuffer");
			Compare(
			    memory, [&] { return Address(Fn().getShadow(self)); }, [&] { return Address(ours.GetShadowBuffer()); },
			    "GetShadowBuffer");
			Compare(
			    memory, [&] { return Fn().setShadow(self, pointer), uint64_t{0}; },
			    [&] { return ours.SetShadowBuffer(static_cast<Toshi::TShadowFieldBuffer*>(pointer)), uint64_t{0}; },
			    "SetShadowBuffer");
			Compare(
			    memory, [&] { return Address(Fn().getMeshList(self)); }, [&] { return Address(ours.GetMeshList()); },
			    "GetMeshList");
			Compare(
			    memory, [&] { return Fn().setMeshList(self, pointer), uint64_t{0}; }, [&]
			    { return ours.SetMeshList(static_cast<Toshi::TTerrainMeshEx*>(pointer)), uint64_t{0}; }, "SetMeshList");
			Compare(
			    memory, [&] { return Address(Fn().getGrassMesh(self)); }, [&] { return Address(ours.GetGrassMesh()); },
			    "GetGrassMesh");
			Compare(
			    memory, [&] { return Fn().setGrassMesh(self, pointer), uint64_t{0}; },
			    [&] { return ours.SetGrassMesh(static_cast<Toshi::TTerrainGrassMesh*>(pointer)), uint64_t{0}; },
			    "SetGrassMesh");
			Compare(
			    memory, [&] { return Address(Fn().getDecalMesh(self)); }, [&] { return Address(&ours.GetDecalMesh()); },
			    "GetDecalMesh");

			Compare(
			    memory, [&] { return uint64_t(uint8_t(Fn().getLOD(self))); },
			    [&] { return uint64_t(uint8_t(ours.GetLOD())); }, "GetLOD");
			Compare(
			    memory, [&] { return Fn().setLOD(self, static_cast<signed char>(a)), uint64_t{0}; },
			    [&] { return ours.SetLOD(static_cast<signed char>(a)), uint64_t{0}; }, "SetLOD");
			Compare(
			    memory, [&] { return uint64_t(uint8_t(Fn().getHighestPossible(self))); },
			    [&] { return uint64_t(uint8_t(ours.GetHighestPossibleLOD())); }, "GetHighestPossibleLOD");
			Compare(
			    memory, [&] { return uint64_t(uint8_t(Fn().getHighestCurrent(self))); },
			    [&] { return uint64_t(uint8_t(ours.GetHighestCurrentLOD())); }, "GetHighestCurrentLOD");
			Compare(
			    memory, [&] { return uint64_t{Fn().updatedSelf(self)}; },
			    [&] { return uint64_t{ours.IsLODUpdatedSelf()}; }, "IsLODUpdatedSelf");
			Compare(
			    memory, [&] { return uint64_t{Fn().updatedOthers(self)}; },
			    [&] { return uint64_t{ours.IsLODUpdatedOthers()}; }, "IsLODUpdatedOthers");
		}
	}

	TEST_CASE("the system flags change only their own bits, as in the original")
	{
		// SetSystemFlags is private: reached through SetDirty in the test above, and here
		// directly on the original to pin down the formula SetDirty relies on.
		InputGenerator random(0xf1a9);
		Memory memory(SECTION_SIZE);
		for (int round = 0; round < 2000; round++)
		{
			const unsigned int flags = random.NextU32();
			const unsigned int value = random.NextU32();
			memory.As<uint32_t>(0x1c) = flags;
			Fn().setSystemFlags(memory.Bytes(), value);
			CHECK(memory.As<uint32_t>(0x1c) == ((flags & ~0x3ffu) | (value & 0x3ffu)));
		}
	}

	TEST_CASE("frustum checks match the original")
	{
		InputGenerator random(0xf7c5);
		Memory memory(SECTION_SIZE);
		TTerrainSection& ours = memory.As<TTerrainSection>();
		std::vector<TPlane> planes(8);
		for (int round = 0; round < 5000; round++)
		{
			RandomSection(memory, random);
			memory.As<uint8_t>(0x32) = static_cast<uint8_t>(random.NextInt(0, 15));
			memory.As<uint8_t>(0x33) = static_cast<uint8_t>(random.NextInt(0, 15));
			for (TPlane& plane : planes)
			{
				TVector3 normal(random.NextFloat(-1.0f, 1.0f), random.NextFloat(-1.0f, 1.0f),
				                random.NextFloat(-1.0f, 1.0f));
				plane = TPlane(normal, random.NextFloat(-300.0f, 300.0f));
			}
			const unsigned int count = static_cast<unsigned int>(random.NextInt(0, 8));
			const int mask = static_cast<int>(random.NextU32());
			const int enabled = static_cast<int>(random.NextU32());
			Compare(
			    memory,
			    [&] { return uint64_t(uint32_t(Fn().frustum(memory.Bytes(), planes.data(), count, mask, enabled))); },
			    [&] { return uint64_t(uint32_t(ours.SectionFrustumCheck(planes.data(), count, mask, enabled))); },
			    "SectionFrustumCheck");
		}
	}

	TEST_CASE("bounds match the original")
	{
		for (uint32_t seed = 1; seed <= 6; seed++)
		{
			Terrain terrain(4, 3, seed);
			for (unsigned int i = 0; i < terrain.Count(); i++)
			{
				TTerrainSection* section = terrain.Section(i);
				Compare(
				    terrain.sections, [&] { return Fn().computeBounds(section, &terrain.Interface()), uint64_t{0}; },
				    [&] { return section->ComputeBounds(&terrain.Interface()), uint64_t{0}; }, "ComputeBounds");
			}
		}
	}

	TEST_CASE("levels of detail match the original")
	{
		InputGenerator random(0x10d5);
		const unsigned int savedCounter = TTerrainSection::sm_ui32Counter;
		float saved[std::size(LOD_SETTINGS)];
		for (size_t i = 0; i < std::size(LOD_SETTINGS); i++)
			saved[i] = *LOD_SETTINGS[i].ours;

		for (uint32_t seed = 1; seed <= 4; seed++)
		{
			const unsigned int width = static_cast<unsigned int>(random.NextInt(1, 6));
			const unsigned int depth = static_cast<unsigned int>(random.NextInt(1, 6));
			Terrain terrain(width, depth, seed);
			SetCounter(0x2000);
			for (int round = 0; round < 4000; round++)
			{
				// Now and then other settings, including distances of 0 or below and a counter
				// about to wrap around.
				if (random.NextInt(0, 99) == 0)
				{
					for (const LODSetting& setting : LOD_SETTINGS)
						SetLODSetting(setting, random.NextFloat(-20.0f, 200.0f));
				}
				if (random.NextInt(0, 299) == 0)
					SetCounter(0xffffe000u - 0x2000u * static_cast<unsigned int>(random.NextInt(0, 2)));

				TVector3 eye(random.NextFloat(-40.0f, width * 16.0f + 40.0f), random.NextFloat(-100.0f, 60.0f),
				             random.NextFloat(-40.0f, depth * 16.0f + 40.0f));
				TTerrainSection* section =
				    terrain.Section(static_cast<unsigned int>(random.NextInt(0, terrain.Count() - 1)));
				signed char highest = 0;
				switch (random.NextInt(0, 5))
				{
				case 0:
					Compare(
					    terrain.sections, [&]
					    { return uint64_t(uint8_t(Fn().computeLOD(section, &eye, &highest))) << 8 | uint8_t(highest); },
					    [&] { return uint64_t(uint8_t(section->ComputeLOD(eye, highest))) << 8 | uint8_t(highest); },
					    "ComputeLOD");
					break;
				case 1:
					Compare(
					    terrain.sections, [&] { return Fn().tick(&terrain.Interface()), uint64_t{0}; },
					    [&] { return TTerrainSection::TickLODCounter(terrain.Interface()), uint64_t{0}; },
					    "TickLODCounter");
					break;
				case 2:
					if (random.NextInt(0, 49) == 0)
					{
						Compare(
						    terrain.sections, [&] { return Fn().reset(&terrain.Interface()), uint64_t{0}; },
						    [&] { return TTerrainSection::ResetCounter(terrain.Interface()), uint64_t{0}; },
						    "ResetCounter");
					}
					break;
				default:
					Compare(
					    terrain.sections,
					    [&] { return uint64_t{Fn().computePackedLOD(section, &terrain.Interface(), &eye)}; }, [&]
					    { return uint64_t{section->ComputePackedLOD(terrain.Interface(), eye)}; }, "ComputePackedLOD");
					break;
				}
			}
		}

		SetCounter(savedCounter);
		for (size_t i = 0; i < std::size(LOD_SETTINGS); i++)
			SetLODSetting(LOD_SETTINGS[i], saved[i]);
	}

	TEST_CASE("decal mesh masks, copies and unlinking match the original")
	{
		InputGenerator random(0xdec1);
		// Three meshes linked in a ring; the third is the one operated on.
		Memory memory(0x30);
		TTerrainDecalMesh* meshes = &memory.As<TTerrainDecalMesh>();
		TTerrainDecalMesh& ours = meshes[2];
		void* const self = &meshes[2];
		for (int round = 0; round < 500; round++)
		{
			for (size_t i = 0; i < 0x30; i += 4)
				memory.As<uint32_t>(i) = random.NextU32();
			for (int i = 0; i < 3; i++)
			{
				memory.As<TTerrainDecalMesh*>(i * 0x10) = &meshes[(i + 1) % 3];
				memory.As<TTerrainDecalMesh*>(i * 0x10 + 4) = &meshes[(i + 2) % 3];
				// The original's operator= copies whole words, padding included.
				std::memset(memory.Bytes() + i * 0x10 + 0xd, 0, 3);
			}
			const unsigned int exit = random.NextU32();
			const unsigned char block = static_cast<unsigned char>(random.NextU32());

			Compare(
			    memory, [&] { return uint64_t{Fn().exitMask(self)}; }, [&] { return uint64_t{ours.GetExitMask()}; },
			    "GetExitMask");
			Compare(
			    memory, [&] { return uint64_t{Fn().blockMask(self)}; }, [&] { return uint64_t{ours.GetBlockMask()}; },
			    "GetBlockMask");
			Compare(
			    memory, [&] { return Fn().setMasks(self, exit, block), uint64_t{0}; },
			    [&] { return ours.SetMasks(exit, block), uint64_t{0}; }, "SetMasks");
			Compare(
			    memory, [&] { return Address(Fn().assignDecalMesh(self, &meshes[0])); },
			    [&] { return Address(&(ours = meshes[0])); }, "operator=");
			Compare(
			    memory, [&] { return Fn().destroyDecalMesh(self), uint64_t{0}; },
			    [&] { return ours.~TTerrainDecalMesh(), uint64_t{0}; }, "~TTerrainDecalMesh");
		}
	}

	TEST_CASE("interface accessors match the original")
	{
		const auto get = [](const char* name) { return OriginalTerrain<Method<void*>>(name); };
		const auto getUInt = [](const char* name) { return OriginalTerrain<Method<unsigned int>>(name); };
		const Method<void*, unsigned int, unsigned int> section =
		    OriginalTerrain<Method<void*, unsigned int, unsigned int>>(
		        "?GetSection@TTerrainInterface@Toshi@@QBEPAVTTerrainSection@2@II@Z");
		const Method<void, int, void*> setMaterial =
		    OriginalTerrain<Method<void, int, void*>>("?SetMaterial@TTerrainInterface@Toshi@@QAEXHPAVTMaterial@2@@Z");
		const Method<void, bool> enableEnvMap =
		    OriginalTerrain<Method<void, bool>>("?EnableRenderEnvMap@TTerrainInterface@Toshi@@QAEX_N@Z");
		const auto getInterface =
		    OriginalTerrain<void*(__stdcall*)()>("?GetTerrainInterface@TTerrainInterface@Toshi@@SGPAV12@XZ");
		const auto getLODDetail =
		    OriginalTerrain<int(__stdcall*)()>("?GetLODDetail@TTerrainInterface@Toshi@@SG?AW4TERRAINLOD@12@XZ");

		InputGenerator random(0x1f4c);
		Terrain terrain(5, 3, 3);
		Memory& memory = terrain.terrain;
		TTerrainInterface& ours = terrain.Interface();
		void* const self = &ours;
		for (int round = 0; round < 200; round++)
		{
			for (size_t i = 0; i < INTERFACE_SIZE; i += 4)
				memory.As<uint32_t>(i) = random.NextU32();
			memory.As<THeightField*>(0x28) = &terrain.field;
			const unsigned int x = static_cast<unsigned int>(random.NextInt(0, 4));
			const unsigned int z = static_cast<unsigned int>(random.NextInt(0, 2));
			const int index = random.NextInt(0, 6);
			void* const material = reinterpret_cast<void*>(static_cast<uintptr_t>(random.NextU32()));
			const bool flag = (random.NextU32() & 1) != 0;

			Compare(
			    memory,
			    [&] { return Address(get("?GetHeightField@TTerrainInterface@Toshi@@QBEPAVTHeightField@2@XZ")(self)); },
			    [&] { return Address(ours.GetHeightField()); }, "GetHeightField");
			Compare(
			    memory, [&] { return Address(section(self, x, z)); }, [&] { return Address(ours.GetSection(x, z)); },
			    "GetSection");
			Compare(
			    memory, [&] { return uint64_t{getUInt("?GetSizeX@TTerrainInterface@Toshi@@QBEIXZ")(self)}; },
			    [&] { return uint64_t{ours.GetSizeX()}; }, "GetSizeX");
			Compare(
			    memory, [&] { return uint64_t{getUInt("?GetSizeZ@TTerrainInterface@Toshi@@QBEIXZ")(self)}; },
			    [&] { return uint64_t{ours.GetSizeZ()}; }, "GetSizeZ");
			Compare(
			    memory, [&] { return Address(get("?GetHeightCache@TTerrainInterface@Toshi@@QAEPAMXZ")(self)); },
			    [&] { return Address(ours.GetHeightCache()); }, "GetHeightCache");
			Compare(
			    memory, [&] { return uint64_t{getUInt("?GetHeightCacheWidth@TTerrainInterface@Toshi@@QAEIXZ")(self)}; },
			    [&] { return uint64_t{ours.GetHeightCacheWidth()}; }, "GetHeightCacheWidth");
			Compare(
			    memory, [&] { return uint64_t{getUInt("?GetActiveMeshCount@TTerrainInterface@Toshi@@QAEHXZ")(self)}; },
			    [&] { return uint64_t(uint32_t(ours.GetActiveMeshCount())); }, "GetActiveMeshCount");
			Compare(
			    memory,
			    [&] { return Address(get("?GetRenderer@TTerrainInterface@Toshi@@QAEPAVTRenderInterface@2@XZ")(self)); },
			    [&] { return Address(ours.GetRenderer()); }, "GetRenderer");
			Compare(
			    memory, [&]
			    { return Address(get("?GetTerrainShader@TTerrainInterface@Toshi@@QAEPAVTTerrainShader@2@XZ")(self)); },
			    [&] { return Address(ours.GetTerrainShader()); }, "GetTerrainShader");
			Compare(
			    memory,
			    [&] { return Address(get("?GetGrassShader@TTerrainInterface@Toshi@@QAEPAVTGrassShader@2@XZ")(self)); },
			    [&] { return Address(ours.GetGrassShader()); }, "GetGrassShader");
			Compare(
			    memory,
			    [&] { return Address(get("?GetSunColour@TTerrainInterface@Toshi@@QBEABVTVector3@2@XZ")(self)); },
			    [&] { return Address(&ours.GetSunColour()); }, "GetSunColour");
			Compare(
			    memory,
			    [&] { return Address(get("?GetAmbientColour@TTerrainInterface@Toshi@@QBEABVTVector3@2@XZ")(self)); },
			    [&] { return Address(&ours.GetAmbientColour()); }, "GetAmbientColour");
			Compare(
			    memory,
			    [&] { return uint64_t{getUInt("?GetVertexCacheTStamp@TTerrainInterface@Toshi@@QBEIXZ")(self)}; },
			    [&] { return uint64_t{ours.GetVertexCacheTStamp()}; }, "GetVertexCacheTStamp");
			Compare(
			    memory, [&] { return setMaterial(self, index, material), uint64_t{0}; },
			    [&] { return ours.SetMaterial(index, static_cast<Toshi::TMaterial*>(material)), uint64_t{0}; },
			    "SetMaterial");
			Compare(
			    memory, [&] { return enableEnvMap(self, flag), uint64_t{0}; },
			    [&] { return ours.EnableRenderEnvMap(flag), uint64_t{0}; }, "EnableRenderEnvMap");
		}

		// No interface has been created by either side.
		CHECK(Address(getInterface()) == Address(TTerrainInterface::GetTerrainInterface()));
		CHECK(getLODDetail() == static_cast<int>(TTerrainInterface::GetLODDetail()));
	}
}

#endif
