// The parts of ASimJPHeightFieldGeneration that change a whole field.
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "simjpterrain/HeightGrid.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace jpog::simjpterrain;

namespace
{

// The cells from `center - radius` to `center + radius` that exist.
struct Window
{
	Window(int center, int radius, int size)
	    : first(std::max(center - radius, 0)), end(std::min(center + radius + 1, size))
	{
	}
	int first;
	int end;
};

int MakeOdd(int size)
{
	return std::max(size | 1, 1);
}

// The last values of a sum over the last `size` rows.
class RowSums
{
public:
	explicit RowSums(int size) : m_afSums(static_cast<std::size_t>(size)) {}
	void Clear() { std::fill(m_afSums.begin(), m_afSums.end(), 0.0f); }
	void Set(int row, float sum) { m_afSums[static_cast<std::size_t>(row) % m_afSums.size()] = sum; }
	float GetTotal() const
	{
		float total = 0.0f;
		for (const float sum : m_afSums)
			total += sum;
		return total;
	}

private:
	std::vector<float> m_afSums;
};

} // namespace

ASimJPHeightFieldGeneration* ASimJPHeightFieldGeneration::Copy()
{
	auto* copy = new ASimJPHeightFieldGeneration(m_sWidth, m_sHeight);
	ForEachCell(m_sWidth, m_sHeight, [&](int x, int y) { copy->m_ppfHeights[x][y] = m_ppfHeights[x][y]; });
	return copy;
}

ASimJPHeightFieldGeneration* ASimJPHeightFieldGeneration::CopyRegion(int left, int top, int right, int bottom)
{
	left = std::max(left, 0);
	top = std::max(top, 0);
	right = std::min(right, m_sWidth - 1);
	bottom = std::min(bottom, m_sHeight - 1);
	auto* copy = new ASimJPHeightFieldGeneration(std::max(right - left + 1, 0), std::max(bottom - top + 1, 0));
	ForEachCell(copy->m_sWidth, copy->m_sHeight,
	            [&](int x, int y) { copy->m_ppfHeights[x][y] = m_ppfHeights[left + x][top + y]; });
	return copy;
}

// The last row and column stay as they are, unless the other field ends before them. The original
// mixes up the two directions in fields that aren't square, reads outside a larger field, and
// copies nothing if `onlyAboveZero`.
void ASimJPHeightFieldGeneration::Add(ASimJPHeightFieldGeneration* other, ASimJPHeightFieldGenerationPosEnum position,
                                      ASimJPHeightFieldGenerationOperEnum operation, float strength, int offsetX,
                                      int offsetY, bool onlyAboveZero)
{
	const int spaceX = m_sWidth - other->m_sWidth;
	const int spaceY = m_sHeight - other->m_sHeight;
	int left = 0;
	int top = 0;
	switch (position)
	{
	case POSITION_CENTER:
		left = m_sWidth / 2 - other->m_sWidth / 2;
		top = m_sHeight / 2 - other->m_sHeight / 2;
		break;
	case POSITION_TOP_LEFT:
		break;
	case POSITION_TOP_RIGHT:
		left = spaceX;
		break;
	case POSITION_BOTTOM_LEFT:
		top = spaceY;
		break;
	case POSITION_BOTTOM_RIGHT:
		left = spaceX;
		top = spaceY;
		break;
	case POSITION_OFFSET:
		left = offsetX;
		top = offsetY;
		break;
	}

	const int right = std::min(left + other->m_sWidth, m_sWidth - 1);
	const int bottom = std::min(top + other->m_sHeight, m_sHeight - 1);
	for (int x = std::max(left, 0); x < right; ++x)
	{
		for (int y = std::max(top, 0); y < bottom; ++y)
		{
			const float added = other->m_ppfHeights[x - left][y - top];
			float& height = m_ppfHeights[x][y];
			if (onlyAboveZero && height <= 0.0f && operation != OPERATION_BLEND)
				continue;
			switch (operation)
			{
			case OPERATION_AVERAGE:
				height = 0.5f * (added + height);
				break;
			case OPERATION_COPY:
				height = added;
				break;
			case OPERATION_BLEND:
				height = added * strength + height * (1.0f - strength);
				break;
			case OPERATION_HIGHEST:
				height = std::max(height, added);
				break;
			case OPERATION_LOWEST:
				height = std::min(height, added);
				break;
			case OPERATION_AVERAGE_IF_HIGHER:
				if (height < added)
					height = (added + height) * 0.5f;
				break;
			case OPERATION_ADD_IF_HIGHER:
				if (height < added)
					height = added * strength + height;
				break;
			case OPERATION_ADD:
				height = added * strength + height;
				break;
			case OPERATION_MULTIPLY:
				height = added * strength * height + height;
				break;
			}
		}
	}
}

void ASimJPHeightFieldGeneration::Thicken(float threshold, int radius, ASimJPHeightFieldGenerationThickenType type,
                                          int minRadius)
{
	std::vector<bool> isThick;
	isThick.reserve(static_cast<std::size_t>(m_iHeights));
	ForEachCell(m_sWidth, m_sHeight, [&](int x, int y) { isThick.push_back(m_ppfHeights[x][y] >= threshold); });

	for (int x = 0; x < m_sWidth; ++x)
	{
		for (int y = 0; y < m_sHeight; ++y)
		{
			// Quirk `island-slopes`: rows and columns are swapped here, as in the original: the slopes appear mirrored.
			if (!isThick[static_cast<std::size_t>(m_sWidth * y + x)])
				continue;
			int cellRadius = radius;
			if (type == THICKEN_MORE_IN_CENTER || type == THICKEN_MORE_AT_EDGES)
			{
				const int distance = std::abs(y - (m_sHeight >> 1)) + std::abs(x - (m_sWidth >> 1));
				cellRadius = distance * radius / ((m_sWidth + m_sHeight) >> 1);
				if (type == THICKEN_MORE_IN_CENTER)
					cellRadius = radius - cellRadius;
			}
			cellRadius = std::max(cellRadius, minRadius);
			const Window columns(x, cellRadius, m_sWidth);
			const Window rows(y, cellRadius, m_sHeight);
			const float size = static_cast<float>(cellRadius);
			for (int nearX = columns.first; nearX < columns.end; ++nearX)
			{
				for (int nearY = rows.first; nearY < rows.end; ++nearY)
				{
					const float insideX = static_cast<float>(cellRadius - std::abs(nearX - x));
					const float insideY = static_cast<float>(cellRadius - std::abs(nearY - y));
					const float height = size > 0.0f ? (insideY + insideX) / (size + size) : 0.0f;
					m_ppfHeights[nearX][nearY] = std::max(m_ppfHeights[nearX][nearY], height);
				}
			}
		}
	}
}

void ASimJPHeightFieldGeneration::HeightBasedSmooth(int size, float amount)
{
	EnableScratchPad();
	const int radius = std::min({size, m_sWidth - 1, m_sHeight - 1}) >> 1;
	ForEachCell(m_sWidth, m_sHeight,
	            [&](int x, int y)
	            {
		            float height = m_ppfHeights[x][y];
		            if (1.0f - height < amount)
			            height = 1.0f - amount;
		            const Window columns(x, radius, m_sWidth);
		            const Window rows(y, radius, m_sHeight);
		            float sum = 0.0f;
		            for (int nearX = columns.first; nearX < columns.end; ++nearX)
		            {
			            for (int nearY = rows.first; nearY < rows.end; ++nearY)
				            sum += m_ppfHeights[nearX][nearY];
		            }
		            const int count = (columns.end - columns.first) * (rows.end - rows.first);
		            const float average = sum / static_cast<float>(count);
		            m_ppfScratch[x][y] = height * height + (1.0f - height) * average;
	            });
	SwapBuffers();
}

// Smooths the outline of a rectangle. The original never ends if the rectangle goes on after the
// last row, and smooths the field's last row instead of the rectangle's.
void ASimJPHeightFieldGeneration::SquareSmooth(int left, int top, int right, int bottom, int size)
{
	const int radius = size >> 1;
	const auto smooth = [&](int x, int y, const auto& isSkipped)
	{
		if (x < 0 || x >= m_sWidth || y < 0 || y >= m_sHeight)
			return;
		const Window columns(x, radius, m_sWidth);
		const Window rows(y, radius, m_sHeight);
		float sum = 0.0f;
		float count = 0.0f;
		for (int nearX = columns.first; nearX < columns.end; ++nearX)
		{
			for (int nearY = rows.first; nearY < rows.end; ++nearY)
			{
				if (isSkipped(nearX, nearY))
					continue;
				count += 1.0f;
				sum += m_ppfHeights[nearX][nearY];
			}
		}
		m_ppfHeights[x][y] = count > 0.0f ? sum / count : sum;
	};
	for (int x = left; x <= right; ++x)
	{
		if (x == left || x == right)
		{
			for (int y = top; y < bottom; ++y)
				smooth(x, y, [&](int nearX, int nearY) { return nearY == y && nearX > left && nearX < right; });
		}
		else if (top < bottom)
		{
			const auto isInside = [&](int nearX, int nearY) { return nearX == x && nearY > top && nearY < bottom; };
			smooth(x, top, isInside);
			if (bottom - 1 > top)
				smooth(x, bottom - 1, isInside);
		}
	}
}

// The average of `size` x `size` heights around each one; as in the original, one row further down.
void ASimJPHeightFieldGeneration::Average(int size)
{
	size = MakeOdd(size);
	EnableScratchPad();
	const int radius = size >> 1;
	RowSums rowSums(size);
	for (int x = 0; x < m_sWidth; ++x)
	{
		const Window columns(x, radius, m_sWidth);
		const auto averageRow = [&](int y)
		{
			float sum = 0.0f;
			for (int nearX = columns.first; nearX < columns.end; ++nearX)
				sum += m_ppfHeights[nearX][y];
			return sum / static_cast<float>(columns.end - columns.first);
		};
		rowSums.Clear();
		int rows = 0;
		for (int y = 0; y < m_sHeight && y <= radius; ++y, ++rows)
			rowSums.Set(y, averageRow(y));
		for (int y = 0; y < m_sHeight; ++y)
		{
			const int next = y + radius + 1;
			const bool exists = next < m_sHeight;
			rowSums.Set(next, exists ? averageRow(next) : 0.0f);
			rows = std::clamp(exists ? rows + 1 : rows - 1, 1, size);
			m_ppfScratch[x][y] = rowSums.GetTotal() / static_cast<float>(rows);
		}
	}
	SwapBuffers();
}

// As Average, but faster and without the edges: they get whatever the scratch pad had.
void ASimJPHeightFieldGeneration::AverageWithoutEdgeCase(int size)
{
	size = MakeOdd(size);
	EnableScratchPad();
	const int radius = size >> 1;
	const float scale = 1.0f / static_cast<float>(size * size);
	RowSums rowSums(size);
	for (int x = radius; x < m_sWidth - radius; ++x)
	{
		const auto averageRow = [&](int y)
		{
			float sum = 0.0f;
			for (int nearX = x - radius; nearX <= x + radius; ++nearX)
				sum += m_ppfHeights[nearX][y];
			return sum * scale;
		};
		rowSums.Clear();
		for (int y = 0; y < m_sHeight && y <= radius; ++y)
			rowSums.Set(y, averageRow(y));
		for (int y = radius; y < m_sHeight - radius; ++y)
		{
			const int next = y + 1;
			rowSums.Set(next, averageRow(next));
			m_ppfScratch[x][y] = rowSums.GetTotal();
		}
	}
	SwapBuffers();
}

// Average for sizes with a fraction, which gives the outermost heights less weight.
void ASimJPHeightFieldGeneration::AverageSubPixel(float size)
{
	const float half = (size - 1.0f) * 0.5f;
	const float fraction = std::fabs(half - static_cast<float>(Truncate(half)));
	const float length = std::sqrt(fraction * fraction * 2.0f + 1.0f);
	const float innerWeight = 1.0f / length;
	const float outerWeight = fraction / length;
	int wholeSize = std::max(Truncate(size), 0);
	if ((wholeSize & 1) == 0)
		--wholeSize;
	wholeSize += 2;

	EnableScratchPad();
	const int radius = wholeSize >> 1;
	RowSums rowSums(wholeSize);
	for (int x = 0; x < m_sWidth; ++x)
	{
		const Window columns(x, radius, m_sWidth);
		const auto sumRow = [&](int y, bool isOuter)
		{
			float sum = 0.0f;
			for (int nearX = columns.first; nearX < columns.end; ++nearX)
			{
				const bool isOutermost = isOuter || nearX == x - radius || nearX == x + radius;
				sum = (isOutermost ? outerWeight : innerWeight) * m_ppfHeights[nearX][y] + sum;
			}
			return sum;
		};
		rowSums.Clear();
		int rows = 0;
		for (int y = 0; y < m_sHeight && y <= radius; ++y, ++rows)
			rowSums.Set(y, sumRow(y, y == radius) / static_cast<float>(columns.end - columns.first));
		for (int y = 0; y < m_sHeight; ++y)
		{
			// Quirk `island-smooth`: the original doesn't divide these sums by the number of columns.
			const int next = y + radius + 1;
			const bool exists = next < m_sHeight;
			rowSums.Set(next, exists ? sumRow(next, false) : 0.0f);
			rows = std::clamp(exists ? rows + 1 : rows - 1, 1, wholeSize);
			m_ppfScratch[x][y] = rowSums.GetTotal() / static_cast<float>(rows);
		}
	}
	SwapBuffers();
}

// `radiusY` -1 takes `radiusX`.
void ASimJPHeightFieldGeneration::AverageCircleRegion(int centerX, int centerY, int radiusX, int radiusY, int size)
{
	if (radiusY == -1)
		radiusY = radiusX;
	const Window columns(centerX, radiusX, m_sWidth);
	const Window rows(centerY, radiusY, m_sHeight);
	std::vector<float> smoothed;
	for (int x = columns.first; x < columns.end; ++x)
	{
		for (int y = rows.first; y < rows.end; ++y)
		{
			const float dx = static_cast<float>(centerX - x);
			const float dy = static_cast<float>(centerY - y);
			const float distance = std::sqrt(dy * dy + dx * dx);
			float height = m_ppfHeights[x][y];
			if (distance > 0.0f) // the original doesn't smooth the centre either
			{
				const float scale = 1.0f / distance;
				const float edgeX = scale * dx * static_cast<float>(radiusX);
				const float edgeY = dy * scale * static_cast<float>(radiusY);
				if (Truncate(std::sqrt(edgeY * edgeY + edgeX * edgeX)) >= Truncate(distance))
				{
					const Window nearColumns(x, size >> 1, m_sWidth);
					const Window nearRows(y, size >> 1, m_sHeight);
					float sum = 0.0f;
					for (int nearX = nearColumns.first; nearX < nearColumns.end; ++nearX)
					{
						for (int nearY = nearRows.first; nearY < nearRows.end; ++nearY)
							sum += m_ppfHeights[nearX][nearY];
					}
					const int count = (nearColumns.end - nearColumns.first) * (nearRows.end - nearRows.first);
					height = sum / static_cast<float>(count);
				}
			}
			smoothed.push_back(height);
		}
	}
	std::size_t next = 0;
	for (int x = columns.first; x < columns.end; ++x)
	{
		for (int y = rows.first; y < rows.end; ++y)
			m_ppfHeights[x][y] = smoothed[next++];
	}
}

float ASimJPHeightFieldGeneration::AveragePoint(int x, int y, int size)
{
	const Window columns(x, size >> 1, m_sWidth);
	const Window rows(y, size >> 1, m_sHeight);
	float count = 0.0f;
	float sum = 0.0f;
	for (int nearX = columns.first; nearX < columns.end; ++nearX)
	{
		for (int nearY = rows.first; nearY < rows.end; ++nearY)
		{
			count += 1.0f;
			sum += m_ppfHeights[nearX][nearY];
		}
	}
	return 1.0f / (count > 0.0f ? count : 1.0f) * sum;
}

float ASimJPHeightFieldGeneration::GetMagnitude()
{
	float highest = -9000000.0f;
	float lowest = 9000000.0f;
	ForEachCell(m_sWidth, m_sHeight,
	            [&](int x, int y)
	            {
		            highest = std::max(highest, m_ppfHeights[x][y]);
		            lowest = std::min(lowest, m_ppfHeights[x][y]);
	            });
	return highest - lowest;
}

void ASimJPHeightFieldGeneration::SetAllZero()
{
	ChangeAll(m_ppfHeights, m_sWidth, m_sHeight, [](float) { return 0.0f; });
}

// Removes a border and makes the rest lower towards it: the higher `smoothness`, the closer to it.
void ASimJPHeightFieldGeneration::SetEdgesZero(int border, int smoothness)
{
	const int right = m_sWidth - border;
	const int bottom = m_sHeight - border;
	const float halfWidth = 0.5f * static_cast<float>(right - border);
	const float halfHeight = 0.5f * static_cast<float>(bottom - border);
	ForEachCell(m_sWidth, m_sHeight,
	            [&](int x, int y)
	            {
		            if (x < border || x >= right || y < border || y >= bottom)
		            {
			            m_ppfHeights[x][y] = 0.0f;
			            return;
		            }
		            const float fromCenterX = std::fabs(halfWidth - static_cast<float>(x - border));
		            const float fromCenterY = std::fabs(halfHeight - static_cast<float>(y - border));
		            const float insideX = 1.0f - fromCenterX * (1.0f / halfWidth);
		            const float insideY = 1.0f - fromCenterY * (1.0f / halfHeight);
		            float outside = 1.0f - std::min(insideX, insideY);
		            for (int i = 1; i < smoothness; ++i)
			            outside *= outside;
		            m_ppfHeights[x][y] = (1.0f - outside) * m_ppfHeights[x][y];
	            });
}

void ASimJPHeightFieldGeneration::TranslateHeight(float offset)
{
	ChangeAll(m_ppfHeights, m_sWidth, m_sHeight, [offset](float height) { return height + offset; });
}

void ASimJPHeightFieldGeneration::Scale(float scale)
{
	ChangeAll(m_ppfHeights, m_sWidth, m_sHeight, [scale](float height) { return height * scale; });
}

void ASimJPHeightFieldGeneration::ScaleAndTranslate(float scale, float offset)
{
	ChangeAll(m_ppfHeights, m_sWidth, m_sHeight, [=](float height) { return height * scale + offset; });
}

void ASimJPHeightFieldGeneration::Normalize()
{
	float highest = -9000000.0f;
	float lowest = 9000000.0f;
	ForEachCell(m_sWidth, m_sHeight,
	            [&](int x, int y)
	            {
		            highest = std::max(highest, m_ppfHeights[x][y]);
		            lowest = std::min(lowest, m_ppfHeights[x][y]);
	            });
	const float range = highest - lowest;
	const float scale = 1.0f / (range == 0.0f ? 1.0f : range);
	ChangeAll(m_ppfHeights, m_sWidth, m_sHeight, [=](float height) { return (height - lowest) * scale; });
}

void ASimJPHeightFieldGeneration::Invert()
{
	ChangeAll(m_ppfHeights, m_sWidth, m_sHeight, [](float height) { return 1.0f - height; });
}

void ASimJPHeightFieldGeneration::ChopNegative()
{
	ChangeAll(m_ppfHeights, m_sWidth, m_sHeight, [](float height) { return height < 0.0f ? 0.0f : height; });
}

void ASimJPHeightFieldGeneration::ChopAboveOne()
{
	ChangeAll(m_ppfHeights, m_sWidth, m_sHeight, [](float height) { return height > 1.0f ? 1.0f : height; });
}

// Quirk `island-depth`: the original doesn't round either, so this changes next to nothing.
void ASimJPHeightFieldGeneration::LowerDepthResolution(int levels)
{
	const float scale = static_cast<float>(levels);
	ChangeAll(m_ppfHeights, m_sWidth, m_sHeight, [scale](float height) { return height * scale * (1.0f / scale); });
}

void ASimJPHeightFieldGeneration::EmphasizeCenter(float scale)
{
	const float radius = static_cast<float>((m_sHeight + m_sWidth) >> 1);
	ForEachCell(m_sWidth, m_sHeight,
	            [&](int x, int y)
	            {
		            const float distanceX = std::fabs(static_cast<float>((m_sWidth >> 1) - x));
		            const float distanceY = std::fabs(static_cast<float>((m_sHeight >> 1) - y));
		            const float closeness = 1.0f - (distanceY + distanceX) / radius;
		            m_ppfHeights[x][y] = closeness * m_ppfHeights[x][y] * scale;
	            });
	Normalize();
}

// The original swaps every pair of heights twice, so nothing changes (and it writes outside of
// fields that aren't square).
void ASimJPHeightFieldGeneration::FlipXY()
{
}

void ASimJPHeightFieldGeneration::SobelDualEdgeMask(float* source)
{
	constexpr int ROW = 21;
	ForEachCell(m_sWidth, m_sHeight,
	            [&](int x, int y)
	            {
		            const float* above = source + y * ROW + x + 1;
		            const float* middle = above + ROW;
		            const float* below = middle + ROW;
		            const float horizontal =
		                (above[1] - above[-1]) + (middle[1] - middle[-1]) * 2.0f - below[-1] + below[1];
		            const float vertical =
		                (-(above[-1] + above[1]) + below[-1]) + (below[0] - above[0]) * 2.0f + below[1];
		            m_ppfHeights[x][y] = std::max(std::fabs(horizontal), std::fabs(vertical));
	            });
}
