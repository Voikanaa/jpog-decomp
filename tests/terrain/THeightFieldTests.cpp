#include "support/Differential.h"
#include "support/FloatCompare.h"
#include "support/OriginalModule.h"
#include "terrain/TerrainTestSupport.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/Truncation.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <limits>
#include <vector>

using Toshi::TFile;
using Toshi::THeightField;
using Toshi::THeightFieldBuffer;
using Toshi::THeightFieldElement;
using namespace jpog::test;

// ---------------------------------------------------------------------------------------------
// Unit tests (all platforms)
// ---------------------------------------------------------------------------------------------

TEST_SUITE("THeightField")
{
	TEST_CASE("elements store offsets from the section base in eighths")
	{
		THeightFieldElement element;
		CHECK(element.SetHeight(10.0f, 12.5f));
		CHECK(element.GetRawOffset() == 20);
		CHECK(element.GetHeight(10.0f) == 12.5f);
		CHECK(element.SetHeight(0.0f, -0.0625f)); // rounds down
		CHECK(element.GetRawOffset() == -1);
		CHECK_FALSE(element.SetHeight(0.0f, 100.0f));
		CHECK(element.GetRawOffset() == 127);
		CHECK_FALSE(element.SetHeight(0.0f, -100.0f));
		CHECK(element.GetRawOffset() == -128);
		CHECK_FALSE(element.SetHeight(0.0f, std::numeric_limits<float>::quiet_NaN()));
		CHECK(element.GetRawOffset() == -128);
	}

	TEST_CASE("a deserialised field answers heights and round-trips")
	{
		const std::vector<uint8_t> stream = RandomField(3, 2, 7);
		BufferFile in(stream);
		THeightField field;
		REQUIRE(field.Deserialise(&in));
		CHECK(field.GetFieldSectionsX() == 3);
		CHECK(field.GetFieldSectionsZ() == 2);
		CHECK(field.GetFieldSizeX() == 48);
		CHECK(field.GetFieldSizeZ() == 32);

		// At the grid points the interpolated height is the element's (up to rounding).
		for (unsigned int z = 0; z < 31; z++)
			for (unsigned int x = 0; x < 47; x++)
				CHECK(field.GetHeight(static_cast<float>(x), static_cast<float>(z)) ==
				      doctest::Approx(field.GetHeight(x, z)).epsilon(1e-5));
		// Coordinates beyond the field clamp to its edge.
		CHECK(field.GetHeight(100u, 5u) == field.GetHeight(47u, 5u));
		CHECK(field.GetSection(48, 0) == nullptr);

		BufferFile out;
		CHECK(field.Serialise(&out));
		CHECK(out.data == stream);
	}

	TEST_CASE("an unlocked buffer keeps its heights to an eighth")
	{
		BufferFile in(RandomField(2, 2, 11));
		THeightField field;
		REQUIRE(field.Deserialise(&in));
		THeightFieldBuffer* buffer = field.LockBuffer(1, 0);
		REQUIRE(buffer != nullptr);
		std::vector<float> before(buffer->m_afHeights, buffer->m_afHeights + 256);
		field.UnlockBuffer(buffer);
		for (unsigned int z = 0; z < 16; z++)
			for (unsigned int x = 0; x < 16; x++)
				CHECK(std::fabs(field.GetHeight(16 + x, z) - before[z * 16 + x]) <= 16.0f); // clamped offsets
		CHECK(field.LockBuffer(0, 1) == buffer);                                            // reused from the free list
		field.UnlockBuffer(buffer);
	}

	// The same on every processor: a plain conversion would give other results on ARM.
	TEST_CASE("numbers that no integer can hold are truncated like on x86")
	{
		constexpr float INFINITE = std::numeric_limits<float>::infinity();
		constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();
		CHECK(jpog::TruncateLow32(3.9f) == 3);
		CHECK(jpog::TruncateLow32(-3.9f) == 0xFFFFFFFDu);
		CHECK(jpog::TruncateLow32(4294967296.0f + 512.0f) == 512); // the low half
		for (const float value : {1e20f, -1e20f, INFINITE, -INFINITE, NOT_A_NUMBER})
			CHECK(jpog::TruncateLow32(value) == 0);
		CHECK(jpog::TruncateThroughDouble(3.9f) == 3);
		CHECK(jpog::TruncateThroughDouble(-3.9f) == -3);
		CHECK(jpog::TruncateThroughDouble(0.9f) == 0);

		BufferFile in(RandomField(3, 2, 12));
		THeightField field;
		REQUIRE(field.Deserialise(&in));
		for (const float value : {1e20f, INFINITE, NOT_A_NUMBER})
		{
			CHECK(std::isfinite(field.GetHeight(value, 1.0f)) == std::isfinite(value));
			field.GetRawOffset(value, value);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Differential tests against TTerrainInterface.dll (x86 only)
// ---------------------------------------------------------------------------------------------

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

// An original THeightField in raw memory, built and destroyed by the original's own code.
class OriginalField
{
public:
	OriginalField() { OriginalTerrain<Method<void>>("??0THeightField@Toshi@@QAE@XZ")(m_memory); }
	~OriginalField()
	{
		OriginalModule::TTerrainInterface().Get<Method<void>>("??1THeightField@Toshi@@UAE@XZ")(m_memory);
	}
	void* Self() { return m_memory; }
	const uint8_t* Elements() const { return *reinterpret_cast<uint8_t* const*>(m_memory + 4); }
	const uint8_t* Sections() const { return *reinterpret_cast<uint8_t* const*>(m_memory + 8); }

private:
	alignas(8) uint8_t m_memory[0x40] = {};
};

const auto& Fn()
{
	struct Functions
	{
		Method<bool, TFile*> deserialise =
		    OriginalTerrain<Method<bool, TFile*>>("?Deserialise@THeightField@Toshi@@QAE_NPAVTFile@2@@Z");
		Method<bool, TFile*> serialise =
		    OriginalTerrain<Method<bool, TFile*>>("?Serialise@THeightField@Toshi@@QBE_NPAVTFile@2@@Z");
		Method<unsigned int> sectionsX =
		    OriginalTerrain<Method<unsigned int>>("?GetFieldSectionsX@THeightField@Toshi@@QBEIXZ");
		Method<unsigned int> sectionsZ =
		    OriginalTerrain<Method<unsigned int>>("?GetFieldSectionsZ@THeightField@Toshi@@QBEIXZ");
		Method<unsigned int> sizeX = OriginalTerrain<Method<unsigned int>>("?GetFieldSizeX@THeightField@Toshi@@QBEIXZ");
		Method<unsigned int> sizeZ = OriginalTerrain<Method<unsigned int>>("?GetFieldSizeZ@THeightField@Toshi@@QBEIXZ");
		Method<float, unsigned int, unsigned int> heightAt =
		    OriginalTerrain<Method<float, unsigned int, unsigned int>>("?GetHeight@THeightField@Toshi@@QBEMII@Z");
		Method<float, float, float> heightBetween =
		    OriginalTerrain<Method<float, float, float>>("?GetHeight@THeightField@Toshi@@QBEMMM@Z");
		Method<signed char, unsigned int, unsigned int> rawAt =
		    OriginalTerrain<Method<signed char, unsigned int, unsigned int>>(
		        "?GetRawOffset@THeightField@Toshi@@QBECII@Z");
		Method<signed char, float, float> rawBetween =
		    OriginalTerrain<Method<signed char, float, float>>("?GetRawOffset@THeightField@Toshi@@QBECMM@Z");
		Method<void, unsigned int, unsigned int, unsigned int, unsigned int, float*, unsigned int> region =
		    OriginalTerrain<Method<void, unsigned int, unsigned int, unsigned int, unsigned int, float*, unsigned int>>(
		        "?GetRegionHeights@THeightField@Toshi@@QBEXIIIIPAMI@Z");
		Method<void, unsigned int, unsigned int, float*, signed char*> sectionData =
		    OriginalTerrain<Method<void, unsigned int, unsigned int, float*, signed char*>>(
		        "?GetSectionDataRaw@THeightField@Toshi@@QBEXIIAAMPAC@Z");
		Method<void*, unsigned int, unsigned int> section = OriginalTerrain<Method<void*, unsigned int, unsigned int>>(
		    "?GetSection@THeightField@Toshi@@QBEPAVTHeightFieldSection@2@II@Z");
		Method<const void*, int, int> elements = OriginalTerrain<Method<const void*, int, int>>(
		    "?GetHeightElems@THeightField@Toshi@@QBEPBVTHeightFieldElement@2@HH@Z");
		Method<void*, unsigned int, unsigned int> lock = OriginalTerrain<Method<void*, unsigned int, unsigned int>>(
		    "?LockBuffer@THeightField@Toshi@@QAEPAVTHeightFieldBuffer@2@II@Z");
		Method<void, void*> unlock =
		    OriginalTerrain<Method<void, void*>>("?UnlockBuffer@THeightField@Toshi@@QAEXPAVTHeightFieldBuffer@2@@Z");
	};
	static const Functions functions;
	return functions;
}

std::vector<uint8_t> SerialiseOriginal(OriginalField& field)
{
	BufferFile out;
	CHECK(Fn().serialise(field.Self(), &out));
	return out.data;
}

std::vector<uint8_t> SerialiseOurs(const THeightField& field)
{
	BufferFile out;
	CHECK(field.Serialise(&out));
	return out.data;
}

} // namespace

TEST_SUITE("THeightField differential" * doctest::skip(TerrainInterfaceMissing()))
{
	TEST_CASE("element heights match the original")
	{
		const auto setHeight =
		    OriginalTerrain<Method<bool, float, float>>("?SetHeight@THeightFieldElement@Toshi@@QAE_NMM@Z");
		const auto getHeight = OriginalTerrain<Method<float, float>>("?GetHeight@THeightFieldElement@Toshi@@QAEMM@Z");
		const auto getRaw = OriginalTerrain<Method<signed char>>("?GetRawOffset@THeightFieldElement@Toshi@@QBECXZ");
		const auto assign = OriginalTerrain<Method<const signed char&, const signed char&>>(
		    "??4THeightFieldElement@Toshi@@QAEABCABC@Z");
		GamePrecisionScope precision;

		InputGenerator random;
		std::vector<std::pair<float, float>> inputs = {
		    {0.0f, 15.875f},
		    {0.0f, 15.9f},
		    {0.0f, -16.0f},
		    {0.0f, -16.01f},
		    {1.0f, 1.0f},
		    {5.0f, -1e30f},
		    {5.0f, 1e30f},
		    {0.0f, std::numeric_limits<float>::quiet_NaN()},
		    {0.0f, -0.0f},
		    {-0.0f, 0.001f},
		    {3.0f, std::numeric_limits<float>::infinity()},
		};
		for (int i = 0; i < 20000; i++)
			inputs.emplace_back(random.NextFloat(-50.0f, 50.0f), random.NextFloat(-70.0f, 70.0f));
		for (const auto& [base, height] : inputs)
		{
			int8_t original = 0;
			THeightFieldElement ours;
			const bool originalResult = setHeight(&original, base, height);
			CHECK(ours.SetHeight(base, height) == originalResult);
			REQUIRE(ours.GetRawOffset() == original);
			CHECK(getRaw(&original) == ours.GetRawOffset());
			CHECK(Same(getHeight(&original, base), ours.GetHeight(base)));
		}

		int8_t original = 0;
		const signed char value = -77;
		CHECK(&assign(&original, value) == reinterpret_cast<const signed char*>(&original));
		CHECK(original == -77);
	}

	TEST_CASE("field queries match the original")
	{
		const std::vector<uint8_t> stream = RandomField(3, 2, 0x5EED);
		OriginalField original;
		THeightField ours;
		{
			BufferFile a(stream), b(stream);
			REQUIRE(Fn().deserialise(original.Self(), &a));
			REQUIRE(ours.Deserialise(&b));
		}
		CHECK(Fn().sectionsX(original.Self()) == ours.GetFieldSectionsX());
		CHECK(Fn().sectionsZ(original.Self()) == ours.GetFieldSectionsZ());
		CHECK(Fn().sizeX(original.Self()) == ours.GetFieldSizeX());
		CHECK(Fn().sizeZ(original.Self()) == ours.GetFieldSizeZ());
		CHECK(SerialiseOriginal(original) == SerialiseOurs(ours));

		GamePrecisionScope precision;
		const unsigned int sizeX = ours.GetFieldSizeX(), sizeZ = ours.GetFieldSizeZ();

		// Every element, and past the edges (clamped).
		for (unsigned int z = 0; z < sizeZ + 3; z++)
		{
			for (unsigned int x = 0; x < sizeX + 3; x++)
			{
				REQUIRE(Same(Fn().heightAt(original.Self(), x, z), ours.GetHeight(x, z)));
				REQUIRE(Fn().rawAt(original.Self(), x, z) == ours.GetRawOffset(x, z));
				const auto* originalSection = static_cast<const uint8_t*>(Fn().section(original.Self(), x, z));
				const auto* ourSection = reinterpret_cast<const uint8_t*>(ours.GetSection(x, z));
				if (originalSection == nullptr || ourSection == nullptr)
					CHECK(originalSection == ourSection);
				else
					CHECK(originalSection - original.Sections() ==
					      ourSection - reinterpret_cast<const uint8_t*>(ours.GetSection(0, 0)));
			}
		}

		// Points between elements: random, on the cell diagonals, on the edges and slightly outside.
		InputGenerator random(99);
		std::vector<std::pair<float, float>> points;
		for (int i = 0; i < 50000; i++)
			points.emplace_back(random.NextFloat(-1.5f, sizeX + 1.5f), random.NextFloat(-1.5f, sizeZ + 1.5f));
		for (int i = 0; i < 5000; i++)
		{
			const float cellX = static_cast<float>(random.NextInt(0, static_cast<int>(sizeX) - 2));
			const float cellZ = static_cast<float>(random.NextInt(0, static_cast<int>(sizeZ) - 2));
			const float t = random.NextFloat(0.0f, 1.0f);
			points.emplace_back(cellX + t, cellZ + t);        // even diagonal
			points.emplace_back(cellX + t, cellZ + 1.0f - t); // odd diagonal
			points.emplace_back(cellX, cellZ + t);
		}
		for (const auto& [x, z] : points)
		{
			INFO("x = " << x << ", z = " << z);
			REQUIRE(Same(Fn().heightBetween(original.Self(), x, z), ours.GetHeight(x, z)));
			REQUIRE(Fn().rawBetween(original.Self(), x, z) == ours.GetRawOffset(x, z));
		}

		// Region copies with a gap between rows.
		std::vector<float> originalRegion(40 * 20, -1.0f), ourRegion(40 * 20, -1.0f);
		Fn().region(original.Self(), 5, 3, 35, 23, originalRegion.data(), 10);
		ours.GetRegionHeights(5, 3, 35, 23, ourRegion.data(), 10);
		for (size_t i = 0; i < ourRegion.size(); i++)
			REQUIRE(Same(originalRegion[i], ourRegion[i]));

		// Each section's raw data, including the clamped edges of the last row and column.
		for (unsigned int sz = 0; sz < ours.GetFieldSectionsZ(); sz++)
		{
			for (unsigned int sx = 0; sx < ours.GetFieldSectionsX(); sx++)
			{
				float originalBase = 0.0f, ourBase = 0.0f;
				signed char originalOffsets[17 * 17] = {}, ourOffsets[17 * 17] = {};
				Fn().sectionData(original.Self(), sx, sz, &originalBase, originalOffsets);
				ours.GetSectionDataRaw(sx, sz, ourBase, ourOffsets);
				CHECK(Same(originalBase, ourBase));
				CHECK(std::memcmp(originalOffsets, ourOffsets, sizeof(ourOffsets)) == 0);
			}
		}

		for (const auto& [x, z] : {std::pair{0, 0}, std::pair{17, 3}, std::pair{47, 31}})
		{
			const auto* originalElements = static_cast<const uint8_t*>(Fn().elements(original.Self(), x, z));
			const auto* ourElements = reinterpret_cast<const uint8_t*>(ours.GetHeightElems(x, z));
			CHECK(originalElements - original.Elements() ==
			      ourElements - reinterpret_cast<const uint8_t*>(ours.GetHeightElems(0, 0)));
		}
	}

	TEST_CASE("heights at places that are no numbers or far away match the original")
	{
		const std::vector<uint8_t> stream = RandomField(3, 2, 77);
		OriginalField original;
		THeightField ours;
		BufferFile a(stream), b(stream);
		REQUIRE(Fn().deserialise(original.Self(), &a));
		REQUIRE(ours.Deserialise(&b));
		const float inf = std::numeric_limits<float>::infinity();
		const float places[] = {5.25f, -7.5f, 3e9f,   -3e9f, 1e10f, 1e18f,
		                        1e19f, 1e20f, -1e20f, inf,   -inf,  std::nanf("")};
		GamePrecisionScope precision;
		for (const float x : places)
		{
			for (const float z : places)
			{
				INFO(x, ", ", z);
				CHECK(Same(Fn().heightBetween(original.Self(), x, z), ours.GetHeight(x, z)));
				CHECK(Fn().rawBetween(original.Self(), x, z) == ours.GetRawOffset(x, z));
			}
		}
	}

	TEST_CASE("locking and editing sections matches the original")
	{
		const std::vector<uint8_t> stream = RandomField(3, 3, 0xF1E1D);
		OriginalField original;
		THeightField ours;
		{
			BufferFile a(stream), b(stream);
			REQUIRE(Fn().deserialise(original.Self(), &a));
			REQUIRE(ours.Deserialise(&b));
		}

		GamePrecisionScope precision;
		InputGenerator random(3);
		void* previousOriginal = nullptr;
		THeightFieldBuffer* previousOurs = nullptr;
		for (int round = 0; round < 12; round++)
		{
			const unsigned int sx = static_cast<unsigned int>(random.NextInt(0, 2));
			const unsigned int sz = static_cast<unsigned int>(random.NextInt(0, 2));
			auto* originalBuffer = static_cast<uint8_t*>(Fn().lock(original.Self(), sx, sz));
			THeightFieldBuffer* ourBuffer = ours.LockBuffer(sx, sz);
			REQUIRE(originalBuffer != nullptr);
			REQUIRE(ourBuffer != nullptr);
			// The free list hands back the buffer unlocked last, in both.
			CHECK((originalBuffer == previousOriginal) == (ourBuffer == previousOurs));

			float* originalHeights = reinterpret_cast<float*>(originalBuffer + 0x14);
			CHECK(*reinterpret_cast<unsigned int*>(originalBuffer + 0x0c) == ourBuffer->m_uiSectionX);
			CHECK(*reinterpret_cast<unsigned int*>(originalBuffer + 0x10) == ourBuffer->m_uiSectionZ);
			for (unsigned int i = 0; i < 256; i++)
			{
				REQUIRE(Same(originalHeights[i], ourBuffer->m_afHeights[i]));
				// Edits: small ones, and now and then far out of the section's range.
				const float delta =
				    random.NextInt(0, 9) == 0 ? random.NextFloat(-60.0f, 60.0f) : random.NextFloat(-2.0f, 2.0f);
				originalHeights[i] += delta;
				ourBuffer->m_afHeights[i] += delta;
			}
			Fn().unlock(original.Self(), originalBuffer);
			ours.UnlockBuffer(ourBuffer);
			previousOriginal = originalBuffer;
			previousOurs = ourBuffer;
			REQUIRE(SerialiseOriginal(original) == SerialiseOurs(ours));
		}

		// Heights whose mean no integer can hold.
		const float inf = std::numeric_limits<float>::infinity();
		for (const float value : {1e9f, 3e9f, -3e9f, 1e20f, -1e20f, 1e38f, inf, -inf, std::nanf("")})
		{
			INFO(value);
			auto* originalBuffer = static_cast<uint8_t*>(Fn().lock(original.Self(), 1, 1));
			THeightFieldBuffer* ourBuffer = ours.LockBuffer(1, 1);
			reinterpret_cast<float*>(originalBuffer + 0x14)[7] = value;
			ourBuffer->m_afHeights[7] = value;
			Fn().unlock(original.Self(), originalBuffer);
			ours.UnlockBuffer(ourBuffer);
			CHECK(SerialiseOriginal(original) == SerialiseOurs(ours));
		}

		// Locked buffers left behind are freed by the destructors.
		CHECK(Fn().lock(original.Self(), 0, 0) != nullptr);
		CHECK(Fn().lock(original.Self(), 1, 1) != nullptr);
		CHECK(ours.LockBuffer(0, 0) != nullptr);
		CHECK(ours.LockBuffer(1, 1) != nullptr);
	}
}

#endif // JPOG_HAS_ORIGINAL_MODULES
