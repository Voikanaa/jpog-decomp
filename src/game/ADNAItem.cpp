#include "game/ADNAItem.h"

#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ASaveData.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/memory/TFreeList.h"

using Toshi::TFreeList;
using Toshi::TLString;

namespace
{

constexpr unsigned int FLAG_AUTO_SEQUENCE = 1;

char g_szFreeListName[] = "ADNAItem";

} // namespace

int ADNAItem::ms_iNextUID = 0;
TFreeList ADNAItem::ms_oFreelist(sizeof(ADNAItem), 0, 16, g_szFreeListName);

ADNAItem::ADNAItem()
    : m_iUID(ms_iNextUID++), m_eType(ADinoConstants::ITEM_TYPE_FOSSIL), m_iDino(0), m_iCRP(0),
      m_eLocation(ADinoConstants::LOCATION_NORTH_AMERICA), m_fExpiryTime(0.0f), m_iMoneyValue(0), m_uiFlags(0),
      m_pIcon(nullptr)
{
}

ADNAItem::ADNAItem(ADinoConstants::ItemType type, int dino, int crp, int location)
    : m_eType(type), m_iDino(dino), m_iCRP(crp), m_eLocation(static_cast<ADinoConstants::Location>(location)),
      m_fExpiryTime(0.0f), m_iMoneyValue(0), m_uiFlags(0)
{
	CalculateMoneyValue();
	m_pIcon = AParkManager::GetDNAManager()->GetItemIcon(this);
	m_iUID = ms_iNextUID++;
}

ADNAItem::~ADNAItem() = default;

ADNAItem& ADNAItem::operator=(const ADNAItem& other)
{
	m_eType = other.m_eType;
	m_iDino = other.m_iDino;
	m_iCRP = other.m_iCRP;
	m_eLocation = other.m_eLocation;
	m_fExpiryTime = other.m_fExpiryTime;
	m_iMoneyValue = other.m_iMoneyValue;
	return *this;
}

void* ADNAItem::operator new(std::size_t size)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* ADNAItem::operator new(std::size_t size, char*, int)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* ADNAItem::operator new(std::size_t, void* place)
{
	return place;
}

void ADNAItem::operator delete(void* memory)
{
	ms_oFreelist.Delete(memory);
}

TFreeList& ADNAItem::GetFreeList()
{
	return ms_oFreelist;
}

void ADNAItem::Create(const ADinoList& dinos)
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	const bool isAmber = random.GetFloat() <= AConstants::GetFloatConstant(AConstantTypes::FossilItemAmberChance);
	m_eType = isAmber ? ADinoConstants::ITEM_TYPE_AMBER : ADinoConstants::ITEM_TYPE_FOSSIL;
	const int minCRP = AConstants::GetIntConstant(isAmber ? AConstantTypes::FossilHuntMinAmberCRP
	                                                      : AConstantTypes::FossilHuntMinFossilCRP);
	const int maxCRP = AConstants::GetIntConstant(isAmber ? AConstantTypes::FossilHuntMaxAmberCRP
	                                                      : AConstantTypes::FossilHuntMaxFossilCRP);
	m_iDino = dinos.GetDinoTypeForAcquisition(m_eType);
	m_eLocation = dinos.GetDinoInfo(m_iDino)->GetRandAcqLocation();
	m_iCRP = random.GetInt(minCRP, maxCRP + 1);
	m_fExpiryTime = AParkManager::GetParkTime()->GetTotalParkTime() + 10.0f;
	CalculateMoneyValue();
	m_pIcon = AParkManager::GetDNAManager()->GetItemIcon(this);
}

int ADNAItem::GetUID() const
{
	return m_iUID;
}

ADinoConstants::ItemType ADNAItem::GetType() const
{
	return m_eType;
}

bool ADNAItem::IsFossilOrAmber() const
{
	return m_eType == ADinoConstants::ITEM_TYPE_AMBER || m_eType == ADinoConstants::ITEM_TYPE_FOSSIL;
}

int ADNAItem::GetDinoIndex() const
{
	return m_iDino;
}

int ADNAItem::GetCRP() const
{
	return m_iCRP;
}

TLString ADNAItem::GetLocationName() const
{
	return ADinoConstants::GetLocationName(m_eLocation);
}

ADinoConstants::ItemScore ADNAItem::GetQuality() const
{
	int quality = 0;
	if (m_eType == ADinoConstants::ITEM_TYPE_FOSSIL)
	{
		quality = 2;
		if (m_iCRP == AConstants::GetIntConstant(AConstantTypes::FossilHuntMinFossilCRP))
			quality = 1;
		else if (m_iCRP == AConstants::GetIntConstant(AConstantTypes::FossilHuntMaxFossilCRP))
			quality = 3;
	}
	else if (m_eType == ADinoConstants::ITEM_TYPE_AMBER)
	{
		const int minCRP = AConstants::GetIntConstant(AConstantTypes::FossilHuntMinAmberCRP);
		const int maxCRP = AConstants::GetIntConstant(AConstantTypes::FossilHuntMaxAmberCRP);
		const float share = static_cast<float>(m_iCRP - minCRP) / static_cast<float>(maxCRP - minCRP);
		quality = static_cast<int>(share * 4.0f + 1.0f);
	}
	return static_cast<ADinoConstants::ItemScore>(quality);
}

int ADNAItem::GetSellValue() const
{
	return m_iMoneyValue;
}

int ADNAItem::GetBuyValue() const
{
	return static_cast<int>(static_cast<float>(m_iMoneyValue) *
	                        AConstants::GetFloatConstant(AConstantTypes::DNAItemPurchasePremium));
}

float ADNAItem::GetExpiryTime() const
{
	return m_fExpiryTime;
}

Toshi::TGUITextureSection* ADNAItem::GetIcon() const
{
	return m_pIcon;
}

unsigned int ADNAItem::GetFlags() const
{
	return m_uiFlags;
}

bool ADNAItem::IsAutoSequence() const
{
	return (m_uiFlags & FLAG_AUTO_SEQUENCE) != 0;
}

void ADNAItem::SetAutoSequence(bool isAutomatic)
{
	m_uiFlags = (m_uiFlags & ~FLAG_AUTO_SEQUENCE) | (isAutomatic ? FLAG_AUTO_SEQUENCE : 0);
}

void ADNAItem::CalculateMoneyValue()
{
	int base = 0;
	int perCRP = 0;
	switch (m_eType)
	{
	case ADinoConstants::ITEM_TYPE_FOSSIL:
		base = AConstants::GetIntConstant(AConstantTypes::DNAItemFossilBaseValue);
		perCRP = AConstants::GetIntConstant(AConstantTypes::DNAItemFossilCRPValue) +
		         AParkManager::GetDNAManager()->GetDinoList()->GetDinoInfo(m_iDino)->GetWorth() *
		             AConstants::GetIntConstant(AConstantTypes::DNAItemDinoRatingValue);
		break;
	case ADinoConstants::ITEM_TYPE_AMBER:
		base = AConstants::GetIntConstant(AConstantTypes::DNAItemAmberBaseValue);
		perCRP = AConstants::GetIntConstant(AConstantTypes::DNAItemAmberCRPValue);
		break;
	case ADinoConstants::ITEM_TYPE_GOLD:
		base = AConstants::GetIntConstant(AConstantTypes::DNAItemGoldBaseValue);
		perCRP = AConstants::GetIntConstant(AConstantTypes::DNAItemGoldCRPValue);
		break;
	case ADinoConstants::ITEM_TYPE_OPALS:
		base = AConstants::GetIntConstant(AConstantTypes::DNAItemOpalsBaseValue);
		perCRP = AConstants::GetIntConstant(AConstantTypes::DNAItemOpalsCRPValue);
		break;
	case ADinoConstants::ITEM_TYPE_SILVER:
		base = AConstants::GetIntConstant(AConstantTypes::DNAItemSilverBaseValue);
		perCRP = AConstants::GetIntConstant(AConstantTypes::DNAItemSilverCRPValue);
		break;
	default:
		break;
	}
	m_iMoneyValue = base + perCRP * m_iCRP;
}

bool ADNAItem::Serialise(ASaveData& data)
{
	data.PutValue("ItemType", static_cast<int>(m_eType));
	data.PutValue("DinoType", m_iDino);
	data.PutValue("CRP", m_iCRP);
	data.PutValue("Location", static_cast<int>(m_eLocation));
	data.PutValue("ExpiryTime", m_fExpiryTime);
	data.PutValue("MoneyValue", m_iMoneyValue);
	data.PutValue("Flags", m_uiFlags);
	return true;
}

bool ADNAItem::Deserialise(ASaveData& data)
{
	int type = 0;
	data.GetValue("ItemType", type);
	m_eType = static_cast<ADinoConstants::ItemType>(type);
	data.GetValue("DinoType", m_iDino);
	data.GetValue("CRP", m_iCRP);
	int location = 0;
	data.GetValue("Location", location);
	m_eLocation = static_cast<ADinoConstants::Location>(location);
	data.GetValue("ExpiryTime", m_fExpiryTime);
	data.GetValue("MoneyValue", m_iMoneyValue);
	data.GetValue("Flags", m_uiFlags);
	m_pIcon = AParkManager::GetDNAManager()->GetItemIcon(this);
	return true;
}
