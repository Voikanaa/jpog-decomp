#include "toshi/render/ShaderAssembler.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cstddef>
#include <locale>
#include <optional>
#include <sstream>
#include <string>

namespace jpog
{

namespace
{

constexpr std::uint32_t VERTEX_SHADER = 0xFFFE0000;
constexpr std::uint32_t PIXEL_SHADER = 0xFFFF0000;
constexpr std::uint32_t END = 0x0000FFFF;
constexpr std::uint32_t CO_ISSUE = 0x40000000; // runs together with the instruction before it
constexpr std::uint32_t PARAMETER = 0x80000000;
constexpr std::uint32_t RELATIVE = 0x2000; // plus the address register
constexpr std::uint32_t DEFINE = 81;

struct Instruction
{
	std::string_view name;
	std::uint32_t uiCode;
	std::size_t uiNumOperands;
};

constexpr Instruction INSTRUCTIONS[] = {
    {"nop", 0, 0},         {"mov", 1, 2},          {"add", 2, 3},         {"sub", 3, 3},         {"mad", 4, 4},
    {"mul", 5, 3},         {"rcp", 6, 2},          {"rsq", 7, 2},         {"dp3", 8, 3},         {"dp4", 9, 3},
    {"min", 10, 3},        {"max", 11, 3},         {"slt", 12, 3},        {"sge", 13, 3},        {"exp", 14, 2},
    {"log", 15, 2},        {"lit", 16, 2},         {"dst", 17, 3},        {"lrp", 18, 4},        {"frc", 19, 2},
    {"m4x4", 20, 3},       {"m4x3", 21, 3},        {"m3x4", 22, 3},       {"m3x3", 23, 3},       {"m3x2", 24, 3},
    {"texcoord", 64, 1},   {"texkill", 65, 1},     {"tex", 66, 1},        {"texbem", 67, 2},     {"texbeml", 68, 2},
    {"texreg2ar", 69, 2},  {"texreg2gb", 70, 2},   {"texm3x2pad", 71, 2}, {"texm3x2tex", 72, 2}, {"texm3x3pad", 73, 2},
    {"texm3x3tex", 74, 2}, {"texm3x3spec", 76, 3}, {"expp", 78, 2},       {"logp", 79, 2},       {"cnd", 80, 4},
    {"def", DEFINE, 5},    {"cmp", 88, 4},         {"bem", 89, 3},
};

struct RegisterKind
{
	std::string_view name;
	std::uint32_t uiType;
};

// Longer names first, where one starts with another.
constexpr RegisterKind NUMBERED_REGISTERS[] = {
    {"oD", 5}, {"oT", 6}, {"r", 0}, {"v", 1}, {"c", 2}, {"a", 3}, {"t", 3},
};
constexpr std::string_view OUTPUT_REGISTERS[] = {"oPos", "oFog", "oPts"}; // type 4

std::string_view Trim(std::string_view text)
{
	const std::size_t first = text.find_first_not_of(" \t\r");
	return first == std::string_view::npos ? std::string_view()
	                                       : text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

bool RemovePrefix(std::string_view& text, std::string_view prefix)
{
	if (!text.starts_with(prefix))
		return false;
	text = Trim(text.substr(prefix.size()));
	return true;
}

bool RemoveSuffix(std::string_view& text, std::string_view suffix)
{
	if (!text.ends_with(suffix))
		return false;
	text = Trim(text.substr(0, text.size() - suffix.size()));
	return true;
}

bool RemoveNumber(std::string_view& text, std::uint32_t& number)
{
	const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
	if (error != std::errc())
		return false;
	text.remove_prefix(static_cast<std::size_t>(end - text.data()));
	return true;
}

// "c5", or "c[a0.x + 5]"; leaves what follows it in `text`.
std::optional<std::uint32_t> ReadRegister(std::string_view& text)
{
	const auto token = [](std::uint32_t type, std::uint32_t number) { return PARAMETER | type << 28 | number; };
	for (std::uint32_t i = 0; i < std::size(OUTPUT_REGISTERS); ++i)
	{
		if (RemovePrefix(text, OUTPUT_REGISTERS[i]))
			return token(4, i);
	}
	if (RemovePrefix(text, "c[a0.x"))
	{
		std::uint32_t number = 0;
		if (RemovePrefix(text, "+") && !RemoveNumber(text, number))
			return std::nullopt;
		text = Trim(text);
		return RemovePrefix(text, "]") ? std::optional(token(2, number) | RELATIVE) : std::nullopt;
	}
	for (const RegisterKind& kind : NUMBERED_REGISTERS)
	{
		std::uint32_t number;
		if (RemovePrefix(text, kind.name))
			return RemoveNumber(text, number) ? std::optional(token(kind.uiType, number)) : std::nullopt;
	}
	return std::nullopt;
}

std::optional<std::uint32_t> ComponentIndex(char component)
{
	const std::size_t index = std::string_view("xyzwrgba").find(component);
	return index == std::string_view::npos ? std::nullopt : std::optional(static_cast<std::uint32_t>(index % 4));
}

// A register with the components to write, like "r0.xy".
std::optional<std::uint32_t> ReadDestination(std::string_view text)
{
	const std::optional<std::uint32_t> token = ReadRegister(text);
	if (!token)
		return std::nullopt;
	std::uint32_t mask = 0;
	if (RemovePrefix(text, "."))
	{
		for (const char component : text)
		{
			const std::optional<std::uint32_t> index = ComponentIndex(component);
			if (!index)
				return std::nullopt;
			mask |= 1u << *index;
		}
	}
	else if (text.empty())
		mask = 0xF;
	return mask == 0 ? std::nullopt : std::optional(*token | mask << 16);
}

// A register with what to do with its value first, like "-r0.xxyz", "1-t0" or "t0_bx2".
std::optional<std::uint32_t> ReadSource(std::string_view text)
{
	const bool complement = text.starts_with("1") && RemovePrefix(text, "1") && RemovePrefix(text, "-");
	std::uint32_t modifier = complement ? 6 : 0;
	if (!complement && RemovePrefix(text, "-"))
		modifier = 1;
	if (RemoveSuffix(text, "_bias"))
		modifier += 2;
	else if (RemoveSuffix(text, "_bx2"))
		modifier += 4;
	const std::optional<std::uint32_t> token = ReadRegister(text);
	if (!token || modifier > 6)
		return std::nullopt;
	std::uint32_t swizzle = 0xE4; // xyzw
	if (RemovePrefix(text, "."))
	{
		if (text.empty() || text.size() > 4)
			return std::nullopt;
		swizzle = 0;
		for (std::size_t i = 0; i < 4; ++i)
		{
			// The last one counts for the rest.
			const std::optional<std::uint32_t> index = ComponentIndex(text[std::min(i, text.size() - 1)]);
			if (!index)
				return std::nullopt;
			swizzle |= *index << (2 * i);
		}
	}
	else if (!text.empty())
		return std::nullopt;
	return *token | swizzle << 16 | modifier << 24;
}

std::optional<std::uint32_t> ReadVersion(std::string_view line)
{
	const bool vertex = RemovePrefix(line, "vs.1.");
	std::uint32_t minor;
	if ((!vertex && !RemovePrefix(line, "ps.1.")) || !RemoveNumber(line, minor) || !line.empty() || minor > 4)
		return std::nullopt;
	return (vertex ? VERTEX_SHADER : PIXEL_SHADER) | 0x100 | minor;
}

// Appends the tokens of an instruction.
bool ReadInstruction(std::string_view line, std::vector<std::uint32_t>& tokens)
{
	const bool coIssue = RemovePrefix(line, "+");
	const std::size_t nameLength = std::min(line.find_first_of(" \t"), line.size());
	std::string_view name = line.substr(0, nameLength);
	line = Trim(line.substr(nameLength));

	// What to do with the result.
	std::uint32_t modifiers = RemoveSuffix(name, "_sat") ? 1u << 20 : 0;
	if (RemoveSuffix(name, "_x2"))
		modifiers |= 1u << 24;
	else if (RemoveSuffix(name, "_x4"))
		modifiers |= 2u << 24;
	else if (RemoveSuffix(name, "_d2"))
		modifiers |= 15u << 24;

	const auto* instruction = std::ranges::find(INSTRUCTIONS, name, &Instruction::name);
	if (instruction == std::end(INSTRUCTIONS))
		return false;
	tokens.push_back(instruction->uiCode | (coIssue ? CO_ISSUE : 0));
	for (std::size_t i = 0; i < instruction->uiNumOperands; ++i)
	{
		const std::size_t end = std::min(line.find(','), line.size());
		const std::string_view operand = Trim(line.substr(0, end));
		const bool last = i + 1 == instruction->uiNumOperands;
		if (last != (end == line.size()))
			return false; // too many or too few
		line = last ? std::string_view() : line.substr(end + 1);

		std::optional<std::uint32_t> token;
		if (i == 0)
		{
			token = ReadDestination(operand);
			if (token)
				*token |= modifiers;
		}
		else if (instruction->uiCode == DEFINE)
		{
			// Apple's std::from_chars has no floats.
			std::istringstream stream{std::string(operand)};
			stream.imbue(std::locale::classic());
			float number;
			if (stream >> number && stream.eof())
				token = std::bit_cast<std::uint32_t>(number);
		}
		else
			token = ReadSource(operand);
		if (!token)
			return false;
		tokens.push_back(*token);
	}
	return line.empty();
}

} // namespace

std::vector<std::uint32_t> AssembleShader(std::string_view source)
{
	std::vector<std::uint32_t> tokens;
	while (!source.empty())
	{
		const std::size_t end = std::min(source.find('\n'), source.size());
		std::string_view line = source.substr(0, end);
		source.remove_prefix(std::min(end + 1, source.size()));
		line = line.substr(0, line.find(';'));
		line = Trim(line.substr(0, line.find("//")));
		if (line.empty())
			continue;
		if (tokens.empty())
		{
			const std::optional<std::uint32_t> version = ReadVersion(line);
			if (!version)
				return {};
			tokens.push_back(*version);
		}
		else if (!ReadInstruction(line, tokens))
			return {};
	}
	if (!tokens.empty())
		tokens.push_back(END);
	return tokens;
}

} // namespace jpog
