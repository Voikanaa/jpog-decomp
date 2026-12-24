#include "game/PrivateProfile.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <string>

namespace
{

constexpr unsigned int READ = 1;

std::string s_sFileName;
std::string s_sText;

bool LoadFile(const char* fileName)
{
	if (!s_sFileName.empty() && Toshi::TCString(fileName).CompareNoCase(s_sFileName.c_str(), -1) == 0)
		return true;
	HUnloadFile();
	Toshi::TFile* file = Toshi::TFile::Create(Toshi::TCString(fileName), READ);
	if (file == nullptr)
		return false;
	s_sText.resize(static_cast<std::size_t>(file->GetSize()));
	file->Read(s_sText.data(), file->GetSize());
	file->Destroy();
	s_sFileName = fileName;
	return true;
}

int Copy(char* to, unsigned int size, const char* from, std::size_t length)
{
	if (size == 0)
		return 0;
	length = std::min<std::size_t>(length, size - 1);
	std::memcpy(to, from, length);
	to[length] = '\0';
	return static_cast<int>(length);
}

} // namespace

int TSTDCALL HGetPrivateProfileString(const char* section, const char* key, const char* defaultValue, char* value,
                                      unsigned int size, const char* fileName)
{
	Copy(value, size, defaultValue, std::strlen(defaultValue)); // the original leaves it unset without a file
	if (!LoadFile(fileName))
		return 0;
	const std::size_t none = std::string::npos;
	const std::size_t start = s_sText.find("[" + std::string(section) + "]");
	if (start == none)
		return 0;
	// Only the first place with the text of the key counts, even if it is part of another key.
	const std::size_t found = s_sText.find(key, start);
	if (found == none || found > s_sText.find('[', start + 2))
		return 0;
	const char before = s_sText[found - 1];
	const std::size_t equals = s_sText.find('=', found);
	if ((before != ' ' && before != '\n' && before != '\r') || equals == none)
		return 0;
	// The original needs "\r\n": other files, and values that are too long, made it write past the end of the buffer.
	const std::size_t end = std::min(s_sText.find_first_of("\r\n", equals), s_sText.size());
	return Copy(value, size, s_sText.data() + equals + 1, end - equals - 1);
}

void TSTDCALL HUnloadFile()
{
	s_sFileName.clear();
	s_sText.clear();
}
