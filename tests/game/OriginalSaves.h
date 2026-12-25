#pragma once

// The text saves that come with the game (Data/Missions/Islands/*.sav), written by the original.

#include "game/SaveFixture.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <algorithm>
#include <functional>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace jpog::test
{

inline std::vector<std::string> SplitLines(const std::string& text)
{
	std::vector<std::string> lines;
	std::istringstream stream(text);
	for (std::string line; std::getline(stream, line);)
	{
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		lines.push_back(line);
	}
	return lines;
}

// What is between the braces of the first section with this name, without its indentation. With `firstLine` only a
// section that starts with that line counts.
inline std::vector<std::string> GetSection(const std::vector<std::string>& lines, const std::string& name,
                                           const std::string& firstLine = std::string())
{
	const auto isText = [](const std::string& line, const std::string& text)
	{
		const std::size_t indent = line.find_first_not_of('\t');
		return indent != std::string::npos && line.compare(indent, std::string::npos, text) == 0;
	};
	auto first = lines.begin();
	while (first != lines.end() &&
	       !(isText(*first, name + " {") &&
	         (firstLine.empty() || (first + 1 != lines.end() && isText(*(first + 1), firstLine)))))
		++first;
	std::vector<std::string> section;
	if (first == lines.end())
		return section;
	const std::size_t indent = first->find_first_not_of('\t');
	const std::string end = std::string(indent, '\t') + "}";
	for (auto line = first + 1; line != lines.end() && *line != end; ++line)
		section.push_back(line->substr(std::min(indent + 1, line->size())));
	return section;
}

// Whether the save has the same versions of the classes that are in a section as our code. Our code can read older ones
// too, but saves them differently.
inline bool HasCurrentVersions(const std::vector<std::string>& lines, const std::vector<std::string>& section,
                               const std::string& className)
{
	std::vector<std::string> classes{className};
	for (const std::string& line : section)
		if (line.size() > 2 && line.compare(line.size() - 2, 2, " {") == 0)
			classes.push_back(
			    line.substr(line.find_first_not_of('\t'), line.size() - 2 - line.find_first_not_of('\t')));
	return std::all_of(classes.begin(), classes.end(),
	                   [&lines](const std::string& name)
	                   {
		                   // Nested classes are in quotation marks.
		                   std::string typeName = name;
		                   typeName.erase(std::remove(typeName.begin(), typeName.end(), '"'), typeName.end());
		                   const Toshi::TClass* type = Toshi::TClass::Find(typeName.c_str(), &Toshi::TObject::m_sClass);
		                   return !type ||
		                          std::find(lines.begin(), lines.end(),
		                                    name + " = " + std::to_string(type->GetVersion()) + "u;") != lines.end();
	                   });
}

// Loads the first object of a class from each of the saves with `load` and expects that `save` writes the same.
// Lines that match `ignored` can differ; saves with a line that matches `outdated` are only loaded. Gives the number of
// saves that were compared; none if the game isn't there. `firstLine` is that of GetSection. Lines after that with the
// value `lastValue` belong to a derived class and are left out. `versionedClass` is the class whose version counts, if
// the section has another name.
inline int CheckOriginalSaves(const std::string& className, const std::function<void(ASaveData&)>& load,
                              const std::function<void(ASaveData&)>& save, const std::string& ignored = "$^",
                              const std::string& outdated = "$^", const std::string& firstLine = std::string(),
                              const std::string& lastValue = std::string(),
                              const std::string& versionedClass = std::string())
{
	const std::filesystem::path saves = std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands";
	if (!std::filesystem::exists(saves))
		return 0;
	int count = 0;
	const TemporaryFolder folder("jpog_original_saves");
	const std::regex ignoredLine(ignored);
	const std::regex outdatedLine(outdated);
	for (const auto& entry : std::filesystem::directory_iterator(saves))
	{
		if (entry.path().extension() != ".sav")
			continue;
		std::ifstream file(entry.path(), std::ios::binary);
		std::stringstream content;
		content << file.rdbuf();
		const std::vector<std::string> lines = SplitLines(content.str());
		std::vector<std::string> section = GetSection(lines, className, firstLine);
		if (!lastValue.empty())
			section.erase(std::find_if(section.rbegin(), section.rend(),
			                           [&](const std::string& line) { return line.rfind(lastValue + " = ", 0) == 0; })
			                  .base(),
			              section.end());
		if (section.empty())
			continue;
		// A save with only this object.
		std::string text;
		for (const std::string& line : lines)
		{
			text += line + "\r\n";
			if (line == "[Data]")
				break;
		}
		text += "ARootTask {\r\n";
		static const std::regex localised("\\$(\\w+)");
		for (const std::string& line : section)
		{
			text += "\t" + line + "\r\n";
			std::smatch match;
			if (std::regex_search(line, match, localised))
				Toshi::TSystem::GetLocale()->Insert(match[1].str().c_str(), Toshi::TPWString());
		}
		text += "}\r\n";
		folder.Write("test.sav", Bytes(text.begin(), text.end()));
		LoadText(folder, load);
		const std::vector<std::string> saved = GetSection(SplitLines(SaveText(folder, save)), "ARootTask");

		INFO(entry.path().filename().string());
		if (!HasCurrentVersions(lines, section, versionedClass.empty() ? className : versionedClass) ||
		    std::any_of(section.begin(), section.end(),
		                [&](const std::string& line) { return std::regex_search(line, outdatedLine); }))
			continue;
		++count;
		CHECK(saved.size() == section.size());
		// The original's runtime library writes exponents with three digits.
		static const std::regex longExponent("e([+-])0(\\d\\d)f");
		int differences = 0;
		for (std::size_t i = 0; i < std::min(saved.size(), section.size()) && differences < 5; ++i)
		{
			const std::string line = std::regex_replace(section[i], longExponent, "e$1$2f");
			if (saved[i] != line && !std::regex_search(line, ignoredLine))
			{
				CHECK(saved[i] == line);
				++differences;
			}
		}
	}
	return count;
}

} // namespace jpog::test
