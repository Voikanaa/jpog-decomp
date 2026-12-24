#include "game/ATreeDistribution.h"

#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

#include <cstring>
#include <utility>

using jpog::TreeSquare;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ATreeDistribution, TObject)

namespace
{

constexpr unsigned int READ = 1;
constexpr int SQUARE_SIZE = 8;
constexpr int REGION_SIZE = 128;

unsigned short GetShift(int value)
{
	unsigned short shift = 0;
	while ((value >> (shift + 1)) != 0)
		++shift;
	return shift;
}

// Behind the next `character`, or at the end.
char* SkipPast(char* text, char character)
{
	while (*text != '\0' && *text != character)
		++text;
	return *text == '\0' ? text : text + 1;
}

// Puts the points of each square next to each other.
template <class Tree, class Swap>
TreeSquare* SortBySquare(const Tree* trees, int treeCount, int squareSize, int columns, int rows, const Swap& swap)
{
	auto* squares = new TreeSquare[static_cast<std::size_t>(columns * rows)];
	int sorted = 0;
	for (int row = 0; row < rows; ++row)
	{
		const auto z1 = static_cast<float>(row * squareSize);
		const auto z2 = static_cast<float>((row + 1) * squareSize);
		for (int column = 0; column < columns; ++column)
		{
			const auto x1 = static_cast<float>(column * squareSize);
			const auto x2 = static_cast<float>((column + 1) * squareSize);
			const int first = sorted;
			for (int i = sorted; i < treeCount; ++i)
			{
				if (trees[i].m_fX >= x1 && trees[i].m_fX < x2 && trees[i].m_fZ >= z1 && trees[i].m_fZ < z2)
					swap(i, sorted++);
			}
			squares[row * columns + column] = {static_cast<unsigned short>(first),
			                                   static_cast<unsigned short>(sorted - first)};
		}
	}
	return squares;
}

} // namespace

struct jpog::TreeDistributionHelpers
{
	static void SetSquare(ATreeDistribution& trees, const TreeSquare* squares)
	{
		const int mask = trees.m_usWidthMask;
		const TreeSquare& square = squares[(trees.m_ucZ & mask) * trees.m_usWidth + (trees.m_ucX & mask)];
		trees.m_usNext = square.first;
		trees.m_usEnd = static_cast<unsigned short>(square.first + square.count);
	}

	static void StartRegion(ATreeDistribution& trees, unsigned int x1, unsigned int z1, unsigned int x2,
	                        unsigned int z2, const TreeSquare* squares)
	{
		trees.m_ucX = trees.m_ucFirstX = static_cast<unsigned char>(x1 >> trees.m_usSquareShift);
		trees.m_ucZ = trees.m_ucFirstZ = static_cast<unsigned char>(z1 >> trees.m_usSquareShift);
		trees.m_ucLastX = static_cast<unsigned char>(x2 >> trees.m_usSquareShift);
		trees.m_ucLastZ = static_cast<unsigned char>(z2 >> trees.m_usSquareShift);
		SetSquare(trees, squares);
	}

	static void StartSquare(ATreeDistribution& trees, unsigned int x, unsigned int z, const TreeSquare* squares)
	{
		trees.m_ucX = static_cast<unsigned char>(x);
		trees.m_ucZ = static_cast<unsigned char>(z);
		SetSquare(trees, squares);
	}

	// Null after the last square.
	template <class Tree> static Tree* GetNext(ATreeDistribution& trees, const TreeSquare* squares, Tree* points)
	{
		if (trees.m_usNext >= trees.m_usEnd)
		{
			++trees.m_ucX;
			if (trees.m_ucX > trees.m_ucLastX)
			{
				trees.m_ucX = trees.m_ucFirstX;
				++trees.m_ucZ;
			}
			if (trees.m_ucZ > trees.m_ucLastZ)
				return nullptr;
			SetSquare(trees, squares);
		}
		return &points[trees.m_usNext++];
	}

	template <class Tree> static Tree* GetNextInSquare(ATreeDistribution& trees, Tree* points)
	{
		return trees.m_usNext < trees.m_usEnd ? &points[trees.m_usNext++] : nullptr;
	}

	template <class Tree>
	static void GetPosition(const ATreeDistribution& trees, const Tree* points, TVector3& position)
	{
		const Tree& point = points[trees.m_usNext - 1];
		position.x = point.m_fX;
		position.z = point.m_fZ;
		// Squares beyond the first region repeat it.
		const int regionSize = trees.m_usWidth << trees.m_usSquareShift;
		if (trees.m_ucX >= trees.m_usWidth)
			position.x += static_cast<float>(regionSize * (trees.m_ucX >> (trees.m_usSquareShift + 1)));
		if (trees.m_ucZ >= trees.m_usWidth)
			position.z += static_cast<float>(regionSize * (trees.m_ucZ >> (trees.m_usSquareShift + 1)));
	}
};

using Helpers = jpog::TreeDistributionHelpers;

ATreeDistribution::ATreeDistribution()
    : m_pType1Trees(nullptr), m_pType2Trees(nullptr), m_usType1Count(0), m_usType2Count(0), m_pfRadii(nullptr),
      m_pType1Squares(nullptr), m_pType2Squares(nullptr), m_bUnknown1C(false), m_iUnknown20(-1), m_iUnknown24(0),
      m_iUnknown28(0), m_iUnknown2C(0), m_fUnknown30(1.0f), m_fUnknown34(1.0f), m_usWidth(0), m_ucFirstX(0),
      m_ucFirstZ(0), m_ucLastX(0), m_ucLastZ(0), m_ucX(0), m_ucZ(0), m_usNext(0), m_usEnd(0), m_usSquareShift(0),
      m_usWidthShift(0), m_usWidthMask(0), m_pText(nullptr)
{
}

ATreeDistribution::ATreeDistribution(const ATreeDistribution& other) = default;

ATreeDistribution::~ATreeDistribution()
{
	Destroy();
}

bool ATreeDistribution::Create(TCString fileName)
{
	Toshi::TFile* file = Toshi::TFile::Create(fileName, READ);
	if (file == nullptr)
	{
		fileName.Print();
		return false;
	}
	Destroy(); // not in the original
	const int size = file->GetSize();
	auto* text = new char[static_cast<std::size_t>(size) + 1];
	text[file->Read(text, size)] = '\0';
	file->Destroy();
	m_pText = text;

	IniFileVariable variable;
	const auto readInteger = [this, &variable]
	{
		GetVariable(variable);
		return variable.m_sInteger;
	};
	SkipLine();
	m_usType1Count = static_cast<unsigned short>(readInteger());
	m_usType2Count = static_cast<unsigned short>(readInteger());
	const auto radiusCount = static_cast<unsigned short>(readInteger());
	m_pfRadii = new float[radiusCount]();
	// With one more, for a last square without points.
	m_pType1Trees = new AType1Trees[m_usType1Count + 1u]();
	m_pType2Trees = new AType2Trees[m_usType2Count + 1u]();

	int radius = 0;
	for (int i = 0; i < m_usType1Count; ++i)
	{
		AType1Trees& tree = m_pType1Trees[i];
		SkipLine();
		SkipLine();
		SkipLine();
		GetVariable(variable);
		tree.m_fX = variable.m_fX;
		tree.m_fZ = variable.m_fZ;
		tree.m_usDensityCount = static_cast<unsigned short>(readInteger());
		tree.m_psDensities = new short[tree.m_usDensityCount];
		for (int j = 0; j < tree.m_usDensityCount; ++j)
			tree.m_psDensities[j] = readInteger();
		tree.m_pfRadii = &m_pfRadii[radius];
		for (int j = 0; j < tree.m_usDensityCount; ++j)
		{
			GetVariable(variable);
			if (radius < radiusCount) // not checked in the original
				m_pfRadii[radius++] = variable.m_fFloat;
		}
	}
	for (int i = 0; i < m_usType2Count; ++i)
	{
		AType2Trees& tree = m_pType2Trees[i];
		GetVariable(variable);
		tree.m_fRadius = variable.m_fFloat;
		SkipLine();
		SkipLine();
		tree.m_usIndex = static_cast<unsigned short>(m_usType1Count + i);
		GetVariable(variable);
		tree.m_fX = variable.m_fX;
		tree.m_fZ = variable.m_fZ;
		SkipLine();
	}
	delete[] text;
	m_pText = nullptr;
	SectionSortBothTypes(SQUARE_SIZE, REGION_SIZE, REGION_SIZE);
	return true;
}

void ATreeDistribution::Destroy()
{
	if (m_pType1Trees != nullptr)
	{
		for (int i = 0; i < m_usType1Count; ++i)
			delete[] m_pType1Trees[i].m_psDensities;
	}
	delete[] m_pType1Trees;
	delete[] m_pType2Trees;
	delete[] m_pfRadii;
	delete[] m_pType1Squares;
	delete[] m_pType2Squares;
	m_pType1Trees = nullptr;
	m_pType2Trees = nullptr;
	m_pfRadii = nullptr;
	m_pType1Squares = nullptr;
	m_pType2Squares = nullptr;
}

unsigned short ATreeDistribution::GetNumberOfType1Points()
{
	return m_usType1Count;
}

unsigned short ATreeDistribution::GetNumberOfType2Points()
{
	return m_usType2Count;
}

ATreeDistribution::AType1Trees* ATreeDistribution::GetType1PointInRegion(unsigned int x1, unsigned int z1,
                                                                         unsigned int x2, unsigned int z2)
{
	Helpers::StartRegion(*this, x1, z1, x2, z2, m_pType1Squares);
	return GetNextType1PointInRegion();
}

ATreeDistribution::AType1Trees* ATreeDistribution::GetNextType1PointInRegion()
{
	return Helpers::GetNext(*this, m_pType1Squares, m_pType1Trees);
}

ATreeDistribution::AType1Trees* ATreeDistribution::GetType1PointFromUISquare(unsigned int x, unsigned int z)
{
	Helpers::StartSquare(*this, x, z, m_pType1Squares);
	return GetNextType1PointFromUISquare();
}

ATreeDistribution::AType1Trees* ATreeDistribution::GetNextType1PointFromUISquare()
{
	return Helpers::GetNextInSquare(*this, m_pType1Trees);
}

void ATreeDistribution::GetCurType1Pos(TVector3& position)
{
	Helpers::GetPosition(*this, m_pType1Trees, position);
}

void ATreeDistribution::SwapType1Tree(int a, int b)
{
	std::swap(m_pType1Trees[a], m_pType1Trees[b]);
}

ATreeDistribution::AType2Trees* ATreeDistribution::GetType2PointInRegion(unsigned int x1, unsigned int z1,
                                                                         unsigned int x2, unsigned int z2)
{
	Helpers::StartRegion(*this, x1, z1, x2, z2, m_pType2Squares);
	return GetNextType2PointInRegion();
}

ATreeDistribution::AType2Trees* ATreeDistribution::GetNextType2PointInRegion()
{
	return Helpers::GetNext(*this, m_pType2Squares, m_pType2Trees);
}

ATreeDistribution::AType2Trees* ATreeDistribution::GetType2PointFromUISquare(unsigned int x, unsigned int z)
{
	Helpers::StartSquare(*this, x, z, m_pType2Squares);
	return GetNextType2PointFromUISquare();
}

ATreeDistribution::AType2Trees* ATreeDistribution::GetNextType2PointFromUISquare()
{
	return Helpers::GetNextInSquare(*this, m_pType2Trees);
}

void ATreeDistribution::GetCurType2Pos(TVector3& position)
{
	Helpers::GetPosition(*this, m_pType2Trees, position);
}

void ATreeDistribution::SwapType2Tree(int a, int b)
{
	std::swap(m_pType2Trees[a], m_pType2Trees[b]);
}

void ATreeDistribution::SectionSortBothTypes(int squareSize, int width, int height)
{
	const int columns = width / squareSize;
	const int rows = height / squareSize;
	m_usWidth = static_cast<unsigned short>(columns);
	m_usSquareShift = GetShift(squareSize);
	m_usWidthShift = GetShift(columns);
	m_usWidthMask = static_cast<unsigned short>((1 << m_usWidthShift) - 1);
	m_pType1Squares = SortBySquare(m_pType1Trees, m_usType1Count, squareSize, columns, rows,
	                               [this](int a, int b) { SwapType1Tree(a, b); });
	m_pType2Squares = SortBySquare(m_pType2Trees, m_usType2Count, squareSize, columns, rows,
	                               [this](int a, int b) { SwapType2Tree(a, b); });
}

void ATreeDistribution::GetVariable(IniFileVariable& variable)
{
	char value[33] = {};
	m_pText = SkipPast(m_pText, '=');
	for (int i = 0; i < 32 && *m_pText != '\0' && *m_pText != '\n'; ++i)
		value[i] = *m_pText++;
	if (*m_pText != '\0') // not checked in the original
		++m_pText;

	const char* dot = std::strchr(static_cast<const char*>(value), '.');
	if (dot == nullptr)
	{
		variable.m_eType = IniFileVariable::TYPE_INTEGER;
		variable.m_sInteger = ToInt(value);
	}
	else if (dot == std::strrchr(static_cast<const char*>(value), '.'))
	{
		variable.m_eType = IniFileVariable::TYPE_FLOAT;
		variable.m_fFloat = ToFloat(value);
	}
	else
	{
		variable.m_eType = IniFileVariable::TYPE_POSITION;
		variable.m_fX = ToFloat(value);
		variable.m_fZ = ToFloat(SkipPast(value, ' '));
	}
}

void ATreeDistribution::SkipLine()
{
	m_pText = SkipPast(m_pText, '\n');
	while (*m_pText == ' ' || *m_pText == '\t' || *m_pText == '\r')
		++m_pText;
}

// Only digits; the first character isn't checked.
short ATreeDistribution::ToInt(char* text)
{
	int value = *text - '0';
	for (++text; *text >= '0' && *text <= '9'; ++text)
		value = value * 10 + (*text - '0');
	return static_cast<short>(value);
}

// Only digits with a point. Its rounding differs from strtof's, and decides where trees are.
float ATreeDistribution::ToFloat(char* text)
{
	float value = 0.0f;
	for (; *text != '\0' && *text != '.'; ++text)
		value = value * 10.0f + static_cast<float>(*text - '0');
	if (*text == '.')
		++text;
	float scale = 1.0f;
	for (; *text >= '0' && *text <= '9'; ++text)
	{
		scale = scale == 1.0f ? 0.1f : scale * 0.1f;
		value += static_cast<float>(*text - '0') * scale;
	}
	return value;
}

void ATreeDistribution::SkipRead(char*& text)
{
	while (*text != '\0' && *text != '\n' && *text != ' ')
		++text;
	if (*text != '\0') // not checked in the original
		++text;
}
