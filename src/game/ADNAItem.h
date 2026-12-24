#pragma once

#include "common/layout.h"
#include "game/ADinoConstants.h"
#include "toshi/kernel/containers/TNodeList.h"

#include <cstddef>

namespace Toshi
{
class TFreeList;
class TGUITextureSection;
} // namespace Toshi

class ADinoList;
class ASaveData;

// A fossil, a piece of amber or something else to sell that the diggers found (SimJP.exe).
class ADNAItem : public Toshi::TNodeList<ADNAItem>::TNode
{
public:
	ADNAItem();
	ADNAItem(ADinoConstants::ItemType type, int dino, int crp, int location);
	ADNAItem(const ADNAItem&) = delete;
	virtual ~ADNAItem();
	ADNAItem& operator=(const ADNAItem& other); // neither the flags nor the icon

	static void* TSTDCALL operator new(std::size_t size);
	static void* TSTDCALL operator new(std::size_t size, char* file, int line);
	static void* TSTDCALL operator new(std::size_t size, void* place);
	static void TSTDCALL operator delete(void* memory);
	static Toshi::TFreeList& TSTDCALL GetFreeList();

	void Create(const ADinoList& dinos); // a random fossil or piece of amber

	int GetUID() const;
	ADinoConstants::ItemType GetType() const;
	bool IsFossilOrAmber() const;
	int GetDinoIndex() const; // in the ADinoList
	int GetCRP() const;       // how much DNA, in base pairs
	Toshi::TLString GetLocationName() const;
	ADinoConstants::ItemScore GetQuality() const;
	int GetSellValue() const;
	int GetBuyValue() const;
	float GetExpiryTime() const; // in seconds of park time
	Toshi::TGUITextureSection* GetIcon() const;
	unsigned int GetFlags() const;
	bool IsAutoSequence() const;
	void SetAutoSequence(bool isAutomatic);

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

protected:
	void CalculateMoneyValue();

private:
	static int ms_iNextUID;
	static Toshi::TFreeList ms_oFreelist;

	int m_iUID;
	ADinoConstants::ItemType m_eType;
	int m_iDino;
	int m_iCRP;
	ADinoConstants::Location m_eLocation;
	float m_fExpiryTime;
	int m_iMoneyValue;
	unsigned int m_uiFlags;
	Toshi::TGUITextureSection* m_pIcon;
};

JPOG_ASSERT_SIZE(ADNAItem, 0x34);
