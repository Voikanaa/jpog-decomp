#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

// Helpers for the heights of ASimJPHeightFieldGeneration.
namespace jpog::simjpterrain
{

// What ASimJPHeightFieldGeneration's scratch pad has along rivers.
inline constexpr float RIVER_MARK = 0.65432f;

// [width][height], all zero (the original leaves the values undefined).
inline float** CreateGrid(int width, int height)
{
	auto** grid = new float*[static_cast<std::size_t>(std::max(width, 0))];
	for (int x = 0; x < width; ++x)
		grid[x] = new float[static_cast<std::size_t>(std::max(height, 0))]();
	return grid;
}

inline void DeleteGrid(float** grid, int width)
{
	if (grid == nullptr)
		return;
	for (int x = 0; x < width; ++x)
		delete[] grid[x];
	delete[] grid;
}

// Calls `action(x, y)` for all heights, column by column.
template <class Action> void ForEachCell(int width, int height, const Action& action)
{
	for (int x = 0; x < width; ++x)
	{
		for (int y = 0; y < height; ++y)
			action(x, y);
	}
}

// Changes all heights to `change(height)`.
template <class Change> void ChangeAll(float** grid, int width, int height, const Change& change)
{
	ForEachCell(width, height, [&](int x, int y) { grid[x][y] = change(grid[x][y]); });
}

// The values are floats, so one is always the exact result of the other calculation: 0/0 gives the
// fallback instead of undefined behaviour.
inline int Truncate(float value)
{
	constexpr float LIMIT = 2147483648.0f;
	return value > -LIMIT && value < LIMIT ? static_cast<int>(value) : 0;
}

// The end of a range of columns or rows. As in the original, a range that goes on after the field
// leaves out the last one.
inline int LimitEnd(int end, int size)
{
	return end > size ? size - 1 : end;
}

} // namespace jpog::simjpterrain
