// Loading and saving the heights of ASimJPHeightFieldGeneration.
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "simjpterrain/HeightGrid.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <vector>

using namespace Toshi;
using namespace jpog::simjpterrain;

namespace
{

constexpr unsigned int READ = 1;
constexpr unsigned int WRITE = 8;

struct Color
{
	unsigned char red;
	unsigned char green;
	unsigned char blue;
};

struct HeightColor
{
	float maxHeight;
	Color color;
};

constexpr HeightColor SHALLOW_WATER = {0.0f, {0x93, 0xb9, 0xff}};
constexpr HeightColor LAND_COLORS[] = {
    {1.0f, {0xdf, 0xda, 0xb3}}, {2.5f, {0x68, 0xd2, 0x44}},  {4.5f, {0x04, 0xa2, 0x1c}},
    {7.5f, {0x02, 0x62, 0x11}}, {13.0f, {0x89, 0xaa, 0x17}}, {20.0f, {0xac, 0xb4, 0xa7}},
};
constexpr Color DEEP_WATER = {0x00, 0x1a, 0x80};
constexpr Color SNOW = {0xec, 0xed, 0xeb};

Color GetMapColor(float height)
{
	if (height < -2.0f)
		return DEEP_WATER;
	if (height <= SHALLOW_WATER.maxHeight)
		return SHALLOW_WATER.color;
	for (const HeightColor& entry : LAND_COLORS)
	{
		if (height <= entry.maxHeight)
			return entry.color;
	}
	return SNOW;
}

unsigned char GetGray(float height)
{
	return static_cast<unsigned char>(Truncate(height * 255.0f));
}

// `getColor(x, y)` for every pixel. The original's buffer has room for 1365 pixels per row.
template <class GetColor> void SavePicture(const TCString& path, int width, int height, const GetColor& getColor)
{
	TFile* file = TFile::Create(path, WRITE);
	if (file == nullptr)
		return;
	TCString header;
	header.Format("P%d\n%d %d\n255\n", 6, width, height);
	file->Write(header.GetString(0), header.Length());
	std::vector<Color> row(static_cast<std::size_t>(width));
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
			row[static_cast<std::size_t>(x)] = getColor(x, y);
		file->Write(row.data(), static_cast<int>(row.size() * sizeof(Color)));
	}
	const char end = '\n';
	file->Write(&end, 1);
	TFile::Destroy(file);
}

// All bytes of the file and a 0; empty if it can't be read.
std::vector<char> LoadFile(const TCString& path)
{
	std::vector<char> data;
	TFile* file = TFile::Create(path, READ);
	if (file == nullptr)
		return data;
	const int size = file->GetSize();
	if (size > 0)
	{
		data.resize(static_cast<std::size_t>(size) + 1);
		const int read = file->Read(data.data(), size);
		data.resize(read > 0 ? static_cast<std::size_t>(read) + 1 : 0);
		if (!data.empty())
			data.back() = '\0';
	}
	TFile::Destroy(file);
	return data;
}

// After the next `character`, or null.
const char* SkipPast(const char* text, char character)
{
	while (*text != '\0' && *text != character)
		++text;
	return *text == '\0' ? nullptr : text + 1;
}

} // namespace

void ASimJPHeightFieldGeneration::SaveAsPPM(const TCString& path, bool normalize, bool colors)
{
	std::unique_ptr<ASimJPHeightFieldGeneration> field(Copy());
	if (normalize && !colors)
		field->Normalize();
	SavePicture(path, m_sWidth, m_sHeight,
	            [&](int x, int y)
	            {
		            const float height = field->GetData(x, y);
		            if (colors)
			            return GetMapColor(height);
		            const unsigned char gray = GetGray(height);
		            return Color{gray, gray, gray};
	            });
}

void ASimJPHeightFieldGeneration::SaveAsErrorPPM(const TCString& path, unsigned int sectionX, unsigned int sectionY,
                                                 unsigned int cellX, unsigned int cellY, bool normalize)
{
	std::unique_ptr<ASimJPHeightFieldGeneration> field(Copy());
	if (normalize)
		field->Normalize();
	SavePicture(path, m_sWidth, m_sHeight,
	            [&](int column, int row)
	            {
		            const auto x = static_cast<unsigned int>(column);
		            const auto y = static_cast<unsigned int>(row);
		            const unsigned char gray = GetGray(field->GetData(column, row));
		            if (x / 16 != sectionX || y / 16 != sectionY)
			            return Color{gray, gray, gray};
		            if (x % 16 == cellX && y % 16 == cellY)
			            return Color{0xff, 0xff, 0xff};
		            // Red. Quirk `island-picture-red`: the original takes the gray for a signed number here.
		            const auto dark =
		                static_cast<unsigned char>(Truncate(static_cast<float>(static_cast<signed char>(gray)) * 0.2f));
		            return Color{gray, dark, dark};
	            });
}

// The original expects a picture of the right size and a complete file, and loses the last height
// of a P7 picture.
bool ASimJPHeightFieldGeneration::LoadPPM(const TCString& path, bool resize)
{
	const std::vector<char> data = LoadFile(path);
	if (data.size() < 4 || data[0] != 'P' || (data[1] != '6' && data[1] != '7'))
		return false;
	const char* text = data.data() + 3;
	if (*text == '#')
		text = SkipPast(text, '\n');
	const char* heightText = text != nullptr ? SkipPast(text, ' ') : nullptr;
	const char* maxValue = heightText != nullptr ? SkipPast(heightText, '\n') : nullptr;
	const char* pixels = maxValue != nullptr ? SkipPast(maxValue, '\n') : nullptr;
	if (pixels == nullptr)
		return false;
	const int width = std::atoi(text);
	const int height = std::atoi(heightText);
	const std::size_t pixelSize = data[1] == '6' ? 3 : 4;
	const auto available = static_cast<std::size_t>(data.data() + data.size() - 1 - pixels);
	if (width <= 0 || width > INT16_MAX || height <= 0 || height > INT16_MAX ||
	    available / pixelSize / static_cast<std::size_t>(width) < static_cast<std::size_t>(height))
		return false;

	if (resize && (width != m_sWidth || height != m_sHeight))
	{
		// The original frees as many rows as the new size has, and keeps the scratch pad with its old size.
		DeleteGrid(m_ppfHeights, m_sWidth);
		DeleteGrid(m_ppfScratch, m_sWidth);
		m_ppfScratch = nullptr;
		m_ppfHeights = CreateGrid(width, height);
		m_sWidth = static_cast<short>(width);
		m_sHeight = static_cast<short>(height);
		m_iHeights = width * height;
	}
	ForEachCell(std::min<int>(width, m_sWidth), std::min<int>(height, m_sHeight),
	            [&](int x, int y)
	            {
		            const std::size_t pixel =
		                static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
		            const auto value = static_cast<unsigned char>(pixels[pixel * pixelSize]);
		            m_ppfHeights[x][y] = static_cast<float>(value) * (1.0f / 255.0f);
	            });
	return true;
}

// Row by row, floats with the highest byte first.
void ASimJPHeightFieldGeneration::SaveAsFullQuality(const TCString& path)
{
	TFile* file = TFile::Create(path, WRITE);
	if (file == nullptr)
		return;
	std::vector<unsigned char> row;
	for (int y = 0; y < m_sHeight; ++y)
	{
		row.clear();
		for (int x = 0; x < m_sWidth; ++x)
		{
			const auto bits = std::bit_cast<std::uint32_t>(m_ppfHeights[x][y]);
			for (int shift = 24; shift >= 0; shift -= 8)
				row.push_back(static_cast<unsigned char>(bits >> shift));
		}
		file->Write(row.data(), static_cast<int>(row.size()));
	}
	TFile::Destroy(file);
}

bool ASimJPHeightFieldGeneration::LoadFullQuality(const TCString& path)
{
	const std::vector<char> data = LoadFile(path);
	const std::size_t size = static_cast<std::size_t>(m_sWidth) * static_cast<std::size_t>(m_sHeight) * sizeof(float);
	// The original reads on after the end of a file that is too short.
	if (data.empty() || data.size() - 1 < size)
		return false;
	const char* next = data.data();
	for (int y = 0; y < m_sHeight; ++y)
	{
		for (int x = 0; x < m_sWidth; ++x)
		{
			std::uint32_t bits = 0;
			for (int i = 0; i < 4; ++i)
				bits = bits << 8 | static_cast<unsigned char>(*next++);
			m_ppfHeights[x][y] = std::bit_cast<float>(bits);
		}
	}
	return true;
}
