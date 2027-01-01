#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

#include <cstdint>

namespace Toshi
{

class TFile;
class THeightFieldBuffer;

// One height sample of the field (TTerrainInterface.dll): a signed offset from its section's
// base height, in steps of THeightField::s_fSectionHRangeOn128 (1/8 world unit).
class THeightFieldElement
{
public:
	THeightFieldElement& operator=(const THeightFieldElement& other);
	const signed char& operator=(const signed char& offset);

	float GetHeight(float sectionBase);
	signed char GetRawOffset() const;
	// Stores the height as an offset from the section's base. Out of range offsets are clamped to
	// -128..127 and return false.
	bool SetHeight(float sectionBase, float height);

private:
	signed char m_iOffset;
};

JPOG_ASSERT_SIZE(THeightFieldElement, 1);

// The base height of one 16x16 section of the field.
class THeightFieldSection
{
public:
	float m_fBaseHeight;
};

JPOG_ASSERT_SIZE(THeightFieldSection, 4);

// Not exported: a locked 16x16 section copied out as absolute heights (THeightField::LockBuffer).
// The game edits the heights and hands the buffer back to UnlockBuffer, which writes them in.
class THeightFieldBuffer : public TNodeList<THeightFieldBuffer>::TNode
{
public:
	static constexpr unsigned int SIZE = 16;

	unsigned int m_uiSectionX;
	unsigned int m_uiSectionZ;
	float m_afHeights[SIZE * SIZE]; // row by row, x fastest
};

JPOG_ASSERT_SIZE(THeightFieldBuffer, 0x414);

// The terrain's height field (TTerrainInterface.dll): a grid of sections of 16x16 elements. Each
// section stores a float base height and each element a signed byte offset from it, so heights
// are base + offset / 8. Sizes in the getters are in sections (FieldSections) or in elements
// (FieldSize); element coordinates beyond the field are clamped to its last row or column.
class THeightField : public TObject
{
public:
	THeightField();
	~THeightField() override;

	TClass& GetClass() const override;

	// Allocates the field for the given number of sections (the previous contents are freed).
	bool Create(unsigned int sectionsX, unsigned int sectionsZ);
	void Destroy();

	bool Serialise(TFile* file) const;
	bool Deserialise(TFile* file);

	unsigned int GetFieldSectionsX() const;
	unsigned int GetFieldSectionsZ() const;
	unsigned int GetFieldSizeX() const;
	unsigned int GetFieldSizeZ() const;

	// The height of an element, and the height at a point between elements: each grid cell is two
	// triangles, split along the diagonal that alternates with the cell's parity.
	float GetHeight(unsigned int x, unsigned int z) const;
	float GetHeight(float x, float z) const;
	// The same for the raw offsets, without the section's base height.
	signed char GetRawOffset(unsigned int x, unsigned int z) const;
	signed char GetRawOffset(float x, float z) const;

	// Heights of the elements [x0, x1) x [z0, z1), row by row; `skip` floats are left between rows.
	void GetRegionHeights(unsigned int x0, unsigned int z0, unsigned int x1, unsigned int z1, float* heights,
	                      unsigned int skip) const;
	// The section's base height and its 17x17 offsets: the section's own 16x16 plus the first row
	// and column of its neighbours, re-expressed against this section's base.
	void GetSectionDataRaw(unsigned int sectionX, unsigned int sectionZ, float& baseHeight, signed char* offsets) const;
	// The section that holds an element, or null outside the field.
	THeightFieldSection* GetSection(unsigned int x, unsigned int z) const;
	const THeightFieldElement* GetHeightElems(int x, int z) const;

	// Copies a section out as absolute heights; UnlockBuffer stores it back with a new base height
	// (the mean of its heights, rounded down to a multiple of 1/8).
	THeightFieldBuffer* LockBuffer(unsigned int sectionX, unsigned int sectionZ);
	void UnlockBuffer(THeightFieldBuffer* buffer);

	TTERRAIN_DATA static TClass m_sClass;
	TTERRAIN_DATA static const float s_fSectionHRangeOn128;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	THeightFieldElement* m_pElements;
	THeightFieldSection* m_pSections;
	TNodeList<THeightFieldBuffer> m_oFreeBuffers; // unlocked, kept for reuse
	TNodeList<THeightFieldBuffer> m_oLockedBuffers;
	unsigned int m_uiSectionsX;
	unsigned int m_uiSectionsZ;
	unsigned int m_uiUnknown34; // quirk `height-file-undefined`: only in files
	unsigned int m_uiSizeX;     // in elements: 16 per section
	unsigned int m_uiSizeZ;
};

JPOG_ASSERT_SIZE(THeightField, 0x40);

} // namespace Toshi
