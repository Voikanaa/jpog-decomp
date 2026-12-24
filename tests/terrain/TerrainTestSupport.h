#pragma once

// Shared by the terrain tests: an in-memory TFile and random serialised height fields.

#include "support/FloatCompare.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainSection.h"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include <new>
#include <vector>

namespace jpog::test
{

// A file in memory: reads from the start of `data`, writes append to it.
class BufferFile final : public Toshi::TFile
{
public:
	BufferFile() : Toshi::TFile(nullptr) {}
	explicit BufferFile(std::vector<uint8_t> bytes) : Toshi::TFile(nullptr), data(std::move(bytes)) {}
	~BufferFile() override = default;

	int Read(void* buffer, int size) override
	{
		const size_t count = std::min(static_cast<size_t>(size), data.size() - position);
		std::memcpy(buffer, data.data() + position, count);
		position += count;
		return static_cast<int>(count);
	}
	int Write(const void* buffer, int size) override
	{
		const auto* bytes = static_cast<const uint8_t*>(buffer);
		data.insert(data.end(), bytes, bytes + size);
		return size;
	}
	bool Seek(int, TSEEK) override { return false; }
	int Tell() override { return static_cast<int>(position); }
	int GetSize() override { return static_cast<int>(data.size()); }
	int GetCChar() override { return -1; }
	int GetWChar() override { return -1; }
	int PutCChar(char) override { return -1; }
	int PutWChar(unsigned short) override { return -1; }
	int VCPrintf(const char*, va_list) override { return 0; }
	int VWPrintf(const unsigned short*, va_list) override { return 0; }

	std::vector<uint8_t> data;
	size_t position = 0;
};

template <typename T> void Append(std::vector<uint8_t>& out, T value)
{
	uint8_t bytes[sizeof(T)];
	std::memcpy(bytes, &value, sizeof(T));
	out.insert(out.end(), bytes, bytes + sizeof(T));
}

// A serialised field with random base heights and offsets.
inline std::vector<uint8_t> RandomField(uint32_t sectionsX, uint32_t sectionsZ, uint32_t seed)
{
	InputGenerator random(seed);
	std::vector<uint8_t> out;
	Append<uint32_t>(out, sectionsX);
	Append<uint32_t>(out, sectionsZ);
	Append<uint32_t>(out, 0x1234u);
	for (uint32_t i = 0; i < sectionsX * sectionsZ; i++)
		Append<float>(out, random.NextFloat(-40.0f, 80.0f));
	for (uint32_t i = 0; i < sectionsX * sectionsZ * 256; i++)
		Append<int8_t>(out, static_cast<int8_t>(random.NextInt(-128, 127)));
	return out;
}

using Toshi::THeightField;
using Toshi::TTerrainInterface;
using Toshi::TTerrainSection;

inline constexpr size_t SECTION_SIZE = sizeof(TTerrainSection);
inline constexpr size_t INTERFACE_SIZE = sizeof(TTerrainInterface);

// Raw, zeroed and suitably aligned memory for objects built by either implementation.
class Memory
{
public:
	explicit Memory(size_t bytes) : m_words((bytes + 7) / 8) {}

	uint8_t* Bytes() { return reinterpret_cast<uint8_t*>(m_words.data()); }
	size_t Size() const { return m_words.size() * 8; }
	std::vector<uint8_t> Snapshot() { return std::vector<uint8_t>(Bytes(), Bytes() + Size()); }
	void Restore(const std::vector<uint8_t>& bytes) { std::memcpy(Bytes(), bytes.data(), bytes.size()); }
	template <typename T> T& As(size_t offset = 0) { return *reinterpret_cast<T*>(Bytes() + offset); }

private:
	std::vector<uint64_t> m_words;
};

#if defined(_M_IX86)
// Until TTerrainInterface can be built, the fake interface is written at the original's 32-bit
// offsets, so the tests that need one run in x86 builds only.
// A height field and a terrain interface whose height field and sections point at it, the way
// TTerrainInterface::Create sets them up. The sections are built by our constructor.
struct Terrain
{
	Terrain(unsigned int sectionsX, unsigned int sectionsZ, uint32_t seed)
	    : sections(sectionsX * sectionsZ * SECTION_SIZE), terrain(INTERFACE_SIZE)
	{
		BufferFile in(RandomField(sectionsX, sectionsZ, seed));
		REQUIRE(field.Deserialise(&in));
		terrain.As<THeightField*>(0x28) = &field;
		terrain.As<uint8_t*>(0x30) = sections.Bytes();
		for (unsigned int z = 0; z < sectionsZ; z++)
		{
			for (unsigned int x = 0; x < sectionsX; x++)
			{
				TTerrainSection* section = new (Section(z * sectionsX + x)) TTerrainSection;
				section->SetPos(x, z);
				section->ComputeBounds(&Interface());
			}
		}
	}

	TTerrainSection* Section(unsigned int index)
	{
		return reinterpret_cast<TTerrainSection*>(sections.Bytes() + index * SECTION_SIZE);
	}
	TTerrainInterface& Interface() { return terrain.As<TTerrainInterface>(); }
	unsigned int Count() const { return field.GetFieldSectionsX() * field.GetFieldSectionsZ(); }

	THeightField field;
	Memory sections;
	Memory terrain;
};

#endif

} // namespace jpog::test
