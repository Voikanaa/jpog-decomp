#include "toshi/terrain/THeightField.h"

#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/terrain/Truncation.h"

#include <cstdint>
#include <initializer_list>

namespace Toshi
{

namespace
{

constexpr unsigned int kSectionSize = THeightFieldBuffer::SIZE;
constexpr float kOffsetsPerUnit = 8.0f; // 1 / s_fSectionHRangeOn128

// A point's cell: the original truncates the coordinate into 64 bits (fistp with the rounding
// mode set to chop) and keeps the low 32, so negative coordinates wrap to large cells.
unsigned int CellOf(float coordinate)
{
	return jpog::TruncateLow32(coordinate);
}

// The coordinate's position inside its cell. The original converts the cell back exactly (fild)
// unless its top bit is set, when it adds 2^32 at the game's float precision; the subtraction is
// then rounded once to float.
float FractionIn(float coordinate, unsigned int cell)
{
	const double whole =
	    static_cast<int32_t>(cell) >= 0 ? static_cast<double>(cell) : static_cast<double>(static_cast<float>(cell));
	return static_cast<float>(static_cast<double>(coordinate) - whole);
}

} // namespace

TClass THeightField::m_sClass("THeightField", &TObject::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                              DeinitialiseStatic, 0x10000);

const float THeightField::s_fSectionHRangeOn128 = 0.125f;

// ---- THeightFieldElement --------------------------------------------------------------------

THeightFieldElement& THeightFieldElement::operator=(const THeightFieldElement& other)
{
	m_iOffset = other.m_iOffset;
	return *this;
}

const signed char& THeightFieldElement::operator=(const signed char& offset)
{
	m_iOffset = offset;
	return m_iOffset;
}

float THeightFieldElement::GetHeight(float sectionBase)
{
	return static_cast<float>(m_iOffset) * THeightField::s_fSectionHRangeOn128 + sectionBase;
}

signed char THeightFieldElement::GetRawOffset() const
{
	return m_iOffset;
}

bool THeightFieldElement::SetHeight(float sectionBase, float height)
{
	const float offset = (height - sectionBase) * kOffsetsPerUnit;
	if (offset > 127.0f)
	{
		m_iOffset = 127;
		return false;
	}
	if (!(offset >= -128.0f)) // NaN lands here too, as in the original's x87 compare
	{
		m_iOffset = -128;
		return false;
	}
	m_iOffset = static_cast<signed char>(TMath::FloorToInt(offset));
	return true;
}

// ---- THeightField ---------------------------------------------------------------------------

THeightField::THeightField()
    : m_pElements(nullptr), m_pSections(nullptr), m_uiSectionsX(0), m_uiSectionsZ(0), m_uiUnknown34(0), m_uiSizeX(0),
      m_uiSizeZ(0)
{
}

THeightField::~THeightField()
{
	Destroy();
	// Locked buffers that were never unlocked first, then the free ones.
	for (TNodeList<THeightFieldBuffer>* list : {&m_oLockedBuffers, &m_oFreeBuffers})
	{
		while (!list->IsEmpty())
		{
			THeightFieldBuffer* buffer = list->Begin();
			list->Remove(buffer);
			tfree(buffer);
		}
	}
}

TClass& THeightField::GetClass() const
{
	return m_sClass;
}

bool THeightField::Create(unsigned int sectionsX, unsigned int sectionsZ)
{
	Destroy();
	m_uiSectionsX = sectionsX;
	m_uiSectionsZ = sectionsZ;
	m_uiSizeX = sectionsX * kSectionSize;
	m_uiSizeZ = sectionsZ * kSectionSize;
	m_pElements = static_cast<THeightFieldElement*>(tmalloc(static_cast<int>(m_uiSizeZ * m_uiSizeX), nullptr, -1));
	m_pSections = static_cast<THeightFieldSection*>(
	    tmalloc(static_cast<int>(m_uiSectionsX * sizeof(THeightFieldSection) * m_uiSectionsZ), nullptr, -1));
	if (m_pElements != nullptr && m_pSections != nullptr)
		return true;
	Destroy();
	return false;
}

void THeightField::Destroy()
{
	tfree(m_pElements);
	tfree(m_pSections);
	m_pElements = nullptr;
	m_pSections = nullptr;
	m_uiSizeZ = 0;
	m_uiSizeX = 0;
}

// The stream: the section counts and an unused word (u32 each), the section base heights
// (f32, row by row) and the element offsets (s8, row by row), all little-endian as on x86.
// Quirk `height-file-undefined`: nothing in the original sets the unused word, so its files have what was in
// memory there. Ours is 0, or what the loaded file had.
bool THeightField::Serialise(TFile* file) const
{
	const uint32_t header[3] = {m_uiSectionsX, m_uiSectionsZ, m_uiUnknown34};
	file->Write(header, sizeof(header));
	file->Write(m_pSections, static_cast<int>(m_uiSectionsX * sizeof(THeightFieldSection) * m_uiSectionsZ));
	file->Write(m_pElements, static_cast<int>(m_uiSizeX * m_uiSizeZ));
	return true;
}

bool THeightField::Deserialise(TFile* file)
{
	if (file == nullptr)
		return false;
	uint32_t header[3] = {};
	file->Read(header, sizeof(header));
	m_uiSectionsX = header[0];
	m_uiSectionsZ = header[1];
	m_uiUnknown34 = header[2];
	if (!Create(header[0], header[1]))
		return false;
	file->Read(m_pSections, static_cast<int>(m_uiSectionsX * sizeof(THeightFieldSection) * m_uiSectionsZ));
	file->Read(m_pElements, static_cast<int>(m_uiSizeX * m_uiSizeZ));
	return true;
}

unsigned int THeightField::GetFieldSectionsX() const
{
	return m_uiSectionsX;
}

unsigned int THeightField::GetFieldSectionsZ() const
{
	return m_uiSectionsZ;
}

unsigned int THeightField::GetFieldSizeX() const
{
	return m_uiSizeX;
}

unsigned int THeightField::GetFieldSizeZ() const
{
	return m_uiSizeZ;
}

float THeightField::GetHeight(unsigned int x, unsigned int z) const
{
	if (x >= m_uiSizeX)
		x = m_uiSizeX - 1;
	if (z >= m_uiSizeZ)
		z = m_uiSizeZ - 1;
	return m_pElements[z * m_uiSizeX + x].GetHeight(GetSection(x, z)->m_fBaseHeight);
}

float THeightField::GetHeight(float x, float z) const
{
	const unsigned int cellX = CellOf(x);
	const unsigned int cellZ = CellOf(z);
	const float fx = FractionIn(x, cellX);
	const float fz = FractionIn(z, cellZ);

	if (((cellX ^ cellZ) & 1) == 0)
	{
		// Split along the diagonal from (x, z) to (x + 1, z + 1).
		const float a = GetHeight(cellX, cellZ);
		const float b = GetHeight(cellX + 1, cellZ + 1);
		if (fx > fz)
		{
			const float c = GetHeight(cellX + 1, cellZ);
			return a - (fx * (a - c) + fz * (c - b));
		}
		const float c = GetHeight(cellX, cellZ + 1);
		return a - (fx * (c - b) + fz * (a - c));
	}

	// Split along the other diagonal, from (x + 1, z) to (x, z + 1).
	const float a = GetHeight(cellX + 1, cellZ);
	const float b = GetHeight(cellX, cellZ + 1);
	const float gx = 1.0f - fx;
	if (gx > fz)
	{
		const float c = GetHeight(cellX, cellZ);
		return a - (fz * (c - b) + -gx * (c - a));
	}
	const float c = GetHeight(cellX + 1, cellZ + 1);
	return a - (-gx * (b - c) + fz * (a - c));
}

signed char THeightField::GetRawOffset(unsigned int x, unsigned int z) const
{
	if (x >= m_uiSizeX)
		x = m_uiSizeX - 1;
	if (z >= m_uiSizeZ)
		z = m_uiSizeZ - 1;
	return m_pElements[z * m_uiSizeX + x].GetRawOffset();
}

// GetHeight(float, float) on the raw offsets: the differences are taken in integers, and the
// result is rounded to the nearest offset (fistp in the default rounding mode).
signed char THeightField::GetRawOffset(float x, float z) const
{
	const unsigned int cellX = CellOf(x);
	const unsigned int cellZ = CellOf(z);
	const float fx = FractionIn(x, cellX);
	const float fz = FractionIn(z, cellZ);
	float offset;

	if (((cellX ^ cellZ) & 1) == 0)
	{
		const int a = GetRawOffset(cellX, cellZ);
		const int b = GetRawOffset(cellX + 1, cellZ + 1);
		if (fx > fz)
		{
			const int c = GetRawOffset(cellX + 1, cellZ);
			offset = static_cast<float>(a) - (static_cast<float>(a - c) * fx + static_cast<float>(c - b) * fz);
		}
		else
		{
			const int c = GetRawOffset(cellX, cellZ + 1);
			offset = static_cast<float>(a) - (static_cast<float>(c - b) * fx + static_cast<float>(a - c) * fz);
		}
	}
	else
	{
		const int a = GetRawOffset(cellX + 1, cellZ);
		const int b = GetRawOffset(cellX, cellZ + 1);
		const float gx = 1.0f - fx;
		if (gx > fz)
		{
			const int c = GetRawOffset(cellX, cellZ);
			offset = static_cast<float>(a) - (static_cast<float>(c - b) * fz + static_cast<float>(c - a) * -gx);
		}
		else
		{
			const int c = GetRawOffset(cellX + 1, cellZ + 1);
			offset = static_cast<float>(a) - (static_cast<float>(a - c) * fz + static_cast<float>(b - c) * -gx);
		}
	}
	return static_cast<signed char>(TMath::RoundToInt(offset));
}

void THeightField::GetRegionHeights(unsigned int x0, unsigned int z0, unsigned int x1, unsigned int z1, float* heights,
                                    unsigned int skip) const
{
	for (unsigned int z = z0; z < z1; z++)
	{
		for (unsigned int x = x0; x < x1; x++)
			*heights++ = GetHeight(x, z);
		heights += skip;
	}
}

void THeightField::GetSectionDataRaw(unsigned int sectionX, unsigned int sectionZ, float& baseHeight,
                                     signed char* offsets) const
{
	baseHeight = m_pSections[sectionX + sectionZ * m_uiSectionsX].m_fBaseHeight;
	const THeightFieldElement* row = m_pElements + (m_uiSizeX * sectionZ + sectionX) * kSectionSize;
	for (unsigned int z = 0; z <= kSectionSize; z++)
	{
		for (unsigned int x = 0; x <= kSectionSize; x++)
		{
			if (z < kSectionSize && x < kSectionSize)
			{
				*offsets++ = row[x].GetRawOffset();
				continue;
			}
			// The neighbours' edge, re-expressed against this section's base (clamped).
			THeightFieldElement edge;
			edge.SetHeight(baseHeight, GetHeight(sectionX * kSectionSize + x, sectionZ * kSectionSize + z));
			*offsets++ = edge.GetRawOffset();
		}
		row += m_uiSizeX;
	}
}

THeightFieldSection* THeightField::GetSection(unsigned int x, unsigned int z) const
{
	if (x < m_uiSizeX && z < m_uiSizeZ)
		return &m_pSections[(x / kSectionSize) + (z / kSectionSize) * m_uiSectionsX];
	return nullptr;
}

const THeightFieldElement* THeightField::GetHeightElems(int x, int z) const
{
	return m_pElements + x + static_cast<int>(m_uiSizeX) * z;
}

THeightFieldBuffer* THeightField::LockBuffer(unsigned int sectionX, unsigned int sectionZ)
{
	THeightFieldBuffer* buffer;
	if (!m_oFreeBuffers.IsEmpty())
	{
		buffer = m_oFreeBuffers.Begin();
		m_oFreeBuffers.Remove(buffer);
	}
	else
	{
		// Raw memory, as in the original (no constructor): InsertTail below sets every link.
		buffer = static_cast<THeightFieldBuffer*>(tmalloc(sizeof(THeightFieldBuffer), nullptr, -1));
		if (buffer == nullptr)
			return nullptr;
	}

	const float base = m_pSections[sectionX + sectionZ * m_uiSectionsX].m_fBaseHeight;
	THeightFieldElement* row = m_pElements + (m_uiSizeX * sectionZ + sectionX) * kSectionSize;
	buffer->m_uiSectionX = sectionX;
	buffer->m_uiSectionZ = sectionZ;
	for (unsigned int z = 0; z < kSectionSize; z++, row += m_uiSizeX)
	{
		for (unsigned int x = 0; x < kSectionSize; x++)
			buffer->m_afHeights[z * kSectionSize + x] = row[x].GetHeight(base);
	}
	m_oLockedBuffers.InsertTail(buffer);
	return buffer;
}

void THeightField::UnlockBuffer(THeightFieldBuffer* buffer)
{
	buffer->List()->Remove(buffer);

	// The new base: the mean height, truncated to a whole number of offsets.
	float sum = 0.0f;
	for (const float height : buffer->m_afHeights)
		sum += height;
	const float mean = sum * (1.0f / (kSectionSize * kSectionSize)) * kOffsetsPerUnit;
	THeightFieldSection& section = m_pSections[buffer->m_uiSectionX + buffer->m_uiSectionZ * m_uiSectionsX];
	section.m_fBaseHeight = static_cast<float>(jpog::TruncateThroughDouble(mean)) * s_fSectionHRangeOn128;

	THeightFieldElement* row = m_pElements + (buffer->m_uiSectionX + buffer->m_uiSectionZ * m_uiSizeX) * kSectionSize;
	for (unsigned int z = 0; z < kSectionSize; z++, row += m_uiSizeX)
	{
		for (unsigned int x = 0; x < kSectionSize; x++)
			row[x].SetHeight(section.m_fBaseHeight, buffer->m_afHeights[z * kSectionSize + x]);
	}
	m_oFreeBuffers.InsertHead(buffer);
}

TObject* TSTDCALL THeightField::CreateObject()
{
	return nullptr; // not creatable by class name in the original either
}

TObject* TSTDCALL THeightField::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TSTDCALL THeightField::InitialiseStatic()
{
}

void TSTDCALL THeightField::DeinitialiseStatic()
{
}

} // namespace Toshi
