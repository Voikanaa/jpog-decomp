#pragma once

// The islands and parks that come with the game (Data/Missions/Islands), without their text saves (OriginalSaves.h).
// s00 has the heights, s01 what stands on each cell and s02 the fences.

#include "game/TestTerrain.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

namespace jpog::test
{

inline const std::filesystem::path ORIGINAL_ISLANDS =
    std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands";

inline std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// With what stands on the cells for which `isKept(content)` is true.
template <class Predicate> std::unique_ptr<TestTerrain> LoadIsland(std::filesystem::path save, const Predicate& isKept)
{
	auto island = std::make_unique<TestTerrain>(ReadFile(save.replace_extension(".s00")));
	const std::vector<std::uint8_t> cells = ReadFile(save.replace_extension(".s01"));
	ASimJPTerrain& terrain = island->Get();
	const unsigned int numSections = terrain.GetSizeX() / 16;
	for (unsigned int cellZ = 0; cellZ < numSections * 2; ++cellZ)
		for (unsigned int cellX = 0; cellX < numSections * 2; ++cellX)
		{
			// Two bytes for each section of 2x2 cells, that with the larger z first; the rows are filled up to 64
			// sections.
			const unsigned int byte = cells[cellZ / 2 * 128 + cellX / 2 * 2 + 1 - cellZ % 2];
			const unsigned int content = byte >> cellX % 2 * 4 & 0xF;
			terrain.SetUIFlags(cellX * 8 + 4, cellZ * 8 + 4, isKept(content) ? content : 0);
		}
	return island;
}

} // namespace jpog::test
