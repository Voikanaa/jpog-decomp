#include "game/APPMHandler.h"

#include "toshi/kernel/file/TFile.h"

#include <cstdlib>
#include <cstring>

using Toshi::TFile;

namespace
{

constexpr unsigned int OPEN_READ = 1; // of TFile

} // namespace

bool APPMHandler::Load(const char* fileName)
{
	*this = APPMHandler();
	TFile* file = TFile::Create(fileName, OPEN_READ);
	if (file == nullptr)
		return false;
	std::vector<char> data(static_cast<std::size_t>(file->GetSize()) + 1); // ends with a zero
	const int size = file->Read(data.data(), static_cast<int>(data.size()) - 1);
	TFile::Destroy(file);
	if (size < 4 || data[0] != 'P' || (data[1] != '6' && data[1] != '7'))
		return false;

	const char* text = data.data() + 3;
	const auto skipPast = [&text](char character)
	{
		if (text != nullptr)
			text = std::strchr(text, character);
		if (text != nullptr)
			++text;
	};
	if (*text == '#')
		skipPast('\n');
	const int width = text == nullptr ? 0 : std::atoi(text);
	skipPast(' ');
	const int height = text == nullptr ? 0 : std::atoi(text);
	skipPast('\n');
	skipPast('\n'); // the highest value
	const bool hasAlpha = data[1] == '7';
	const std::size_t channels = hasAlpha ? 4 : 3;
	// The original doesn't check the size.
	if (text == nullptr || width <= 0 || height <= 0)
		return false;
	const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
	if (static_cast<std::size_t>(data.data() + size - text) < count * channels)
		return false;

	m_uiWidth = static_cast<unsigned int>(width);
	m_uiHeight = static_cast<unsigned int>(height);
	m_bHasAlpha = hasAlpha;
	m_aPixels.assign(count * 4, 0xFF);
	for (std::size_t i = 0; i < count; ++i)
		std::memcpy(&m_aPixels[i * 4], text + i * channels, channels);
	return true;
}

const unsigned char* APPMHandler::GetPixel(int x, int y) const
{
	static constexpr unsigned char BLACK[4] = {}; // the original needs the picture
	if (m_aPixels.empty())
		return BLACK;
	const unsigned int column = static_cast<unsigned int>(x) % m_uiWidth;
	const unsigned int row = static_cast<unsigned int>(y) % m_uiHeight;
	return &m_aPixels[(static_cast<std::size_t>(row) * m_uiWidth + column) * 4];
}
