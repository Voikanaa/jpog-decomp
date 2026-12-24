#pragma once

#include "common/abi.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCStringPool.h"

// How dinosaurs, fossils and DNA are classified, and the names of the classes (SimJP.exe).
class ADinoConstants
{
public:
	// Our names for the values, after the names in the game's data and texts.
	enum Rarity : int
	{
		RARITY_COMMON,
		RARITY_UNCOMMON,
		RARITY_RARE,
		RARITY_COUNT
	};
	enum Period : int
	{
		PERIOD_CRETACEOUS,
		PERIOD_JURASSIC,
		PERIOD_COUNT
	};
	enum Location : int
	{
		LOCATION_NORTH_AMERICA,
		LOCATION_AFRICA,
		LOCATION_ASIA,
		LOCATION_EUROPE,
		LOCATION_COUNT
	};
	enum DinoWorth : int // stars, from 0 to 5
	{
		DINO_WORTH_MAX = 5
	};
	enum ItemScore : int
	{
		ITEM_SCORE_COUNT = 6
	};
	enum ItemType : int
	{
		ITEM_TYPE_FOSSIL,
		ITEM_TYPE_AMBER,
		ITEM_TYPE_GOLD,
		ITEM_TYPE_OPALS,
		ITEM_TYPE_SILVER,
		ITEM_TYPE_COUNT
	};
	enum DinoClass : int
	{
		DINO_CLASS_COUNT = 4
	};
	enum DinoClassEatGroup : int
	{
		DINO_CLASS_EAT_GROUP_COUNT = 2
	};
	enum DinoClassSizeGroup : int
	{
		DINO_CLASS_SIZE_GROUP_COUNT = 2
	};

	ADinoConstants() = default;
	ADinoConstants(const ADinoConstants& other) = default;
	ADinoConstants& operator=(const ADinoConstants& other);

	// The names in the game's data; -1 for unknown ones.
	static Rarity TSTDCALL TranslateRarityName(const Toshi::TPCString& name);
	static Period TSTDCALL TranslatePeriodName(const Toshi::TPCString& name);
	static Location TSTDCALL TranslateLocationName(const Toshi::TPCString& name);

	// The names the player sees.
	static Toshi::TLString TSTDCALL GetRarityName(Rarity rarity);
	static Toshi::TLString TSTDCALL GetPeriodName(Period period);
	static Toshi::TLString TSTDCALL GetLocationName(Location location);
	static Toshi::TLString TSTDCALL GetItemScoreName(ItemScore score);
	static Toshi::TLString TSTDCALL GetItemTypeName(ItemType type);
	static Toshi::TLString TSTDCALL GetItemTypeNameLong(ItemType type);
	static Toshi::TLString TSTDCALL GetDinoClassName(DinoClass dinoClass);
	static Toshi::TLString TSTDCALL GetDinoClassEatGroupName(DinoClassEatGroup group);
	static Toshi::TLString TSTDCALL GetDinoClassSizeGroupName(DinoClassSizeGroup group);

	// Numbers of texts.
	static const int RarityNames[RARITY_COUNT];
	static const int PeriodNames[PERIOD_COUNT];
	static const int LocationNames[LOCATION_COUNT];
	static const int ItemScoreNames[ITEM_SCORE_COUNT];
	static const int ItemTypeNames[ITEM_TYPE_COUNT];
	static const int ItemTypeNamesLong[ITEM_TYPE_COUNT];
	static const int DinoClassNames[DINO_CLASS_COUNT];
	static const int DinoClassEatGroupNames[DINO_CLASS_EAT_GROUP_COUNT];
	static const int DinoClassSizeGroupNames[DINO_CLASS_SIZE_GROUP_COUNT];

	static const int QuantityScoreRanges[ITEM_SCORE_COUNT];
	static const int QualityScoreRanges[ITEM_SCORE_COUNT];
};
