#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{
class TCString;
class TVector3;
} // namespace Toshi

namespace jpog
{
struct TreeDistributionHelpers;
struct TreeSquare
{
	unsigned short first; // point
	unsigned short count;
};
} // namespace jpog

// Where trees grow: a square of 128 metres full of points (Data/TreeDist.ini), which repeats itself (SimJP.exe). Points
// of type 1 also tell how many trees there are around them. Squares of 8 metres make finding them fast.
class ATreeDistribution : public Toshi::TObject
{
public:
	class AType1Trees
	{
	public:
		float m_fX;
		float m_fZ;
		unsigned short m_usDensityCount;
		float* m_pfRadii; // one for each density
		short* m_psDensities;
	};
	class AType2Trees
	{
	public:
		float m_fX;
		float m_fZ;
		float m_fRadius;
		unsigned short m_usIndex; // in the file
	};
	// A value in the file.
	class IniFileVariable
	{
	public:
		enum TYPE : int // our names
		{
			TYPE_INTEGER,
			TYPE_FLOAT,
			TYPE_POSITION
		};
		TYPE m_eType;
		union
		{
			short m_sInteger;
			float m_fFloat;
		};
		float m_fX;
		float m_fZ;
	};

	ATreeDistribution();
	ATreeDistribution(const ATreeDistribution& other); // both share the points; unused
	ATreeDistribution& operator=(const ATreeDistribution&) = delete;
	~ATreeDistribution() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Create(Toshi::TCString fileName);
	void Destroy();

	unsigned short GetNumberOfType1Points();
	unsigned short GetNumberOfType2Points();

	// All points of the squares between two corners in metres, one after another; null after the last. A square without
	// points still gives one, which belongs to the next (as in the original).
	AType1Trees* GetType1PointInRegion(unsigned int x1, unsigned int z1, unsigned int x2, unsigned int z2);
	AType1Trees* GetNextType1PointInRegion();
	AType2Trees* GetType2PointInRegion(unsigned int x1, unsigned int z1, unsigned int x2, unsigned int z2);
	AType2Trees* GetNextType2PointInRegion();
	// The points of a single square.
	AType1Trees* GetType1PointFromUISquare(unsigned int x, unsigned int z);
	AType1Trees* GetNextType1PointFromUISquare();
	AType2Trees* GetType2PointFromUISquare(unsigned int x, unsigned int z);
	AType2Trees* GetNextType2PointFromUISquare();
	// Where the last point is in the world; y stays.
	void GetCurType1Pos(Toshi::TVector3& position);
	void GetCurType2Pos(Toshi::TVector3& position);

	// Reading the file.
	void GetVariable(IniFileVariable& variable); // after the next "="
	void SkipLine();
	short ToInt(char* text);
	float ToFloat(char* text);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SkipRead(char*& text); // unused
	void SwapType1Tree(int a, int b);
	void SwapType2Tree(int a, int b);
	// Sorts the points by their squares.
	void SectionSortBothTypes(int squareSize, int width, int height);

	friend struct jpog::TreeDistributionHelpers;

	AType1Trees* m_pType1Trees;
	AType2Trees* m_pType2Trees;
	unsigned short m_usType1Count;
	unsigned short m_usType2Count;
	float* m_pfRadii; // of all points
	jpog::TreeSquare* m_pType1Squares;
	jpog::TreeSquare* m_pType2Squares;
	bool m_bUnknown1C;
	int m_iUnknown20;
	int m_iUnknown24;
	int m_iUnknown28;
	int m_iUnknown2C;
	float m_fUnknown30;
	float m_fUnknown34;
	unsigned short m_usWidth; // in squares
	unsigned char m_ucFirstX;
	unsigned char m_ucFirstZ;
	unsigned char m_ucLastX;
	unsigned char m_ucLastZ;
	unsigned char m_ucX;
	unsigned char m_ucZ;
	unsigned short m_usNext; // point
	unsigned short m_usEnd;
	unsigned short m_usSquareShift;
	unsigned short m_usWidthShift;
	unsigned short m_usWidthMask;
	char* m_pText;
};

JPOG_ASSERT_SIZE(ATreeDistribution, 0x50);
