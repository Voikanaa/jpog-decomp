#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"

class ASaveData;

namespace Toshi
{
class TVector3;
} // namespace Toshi

// The player's money and what visitors pay to enter the park (SimJP.exe).
class APlayerInfo : public Toshi::TObject
{
public:
	enum MoneyType : int // our names
	{
		MONEY_PARK_GATE = 1,
		MONEY_VISITORS,
		MONEY_FOSSILS_SOLD,
		MONEY_UPKEEP = 5, // paid even if there isn't enough money
		MONEY_DINOSAURS,  // and fossils
		MONEY_RESEARCH,
		MONEY_BUILDING,
		MONEY_FATALITIES, // paid even if there isn't enough money
		MONEY_TYPE_COUNT
	};

	struct MoneyChangeEvent
	{
		MoneyChangeEvent(int money, int change, bool isEnabled);
		MoneyChangeEvent& operator=(const MoneyChangeEvent& other);

		// Our names.
		int m_iMoney;
		int m_iChange;
		bool m_bIsEnabled; // see SetMoneySystemEnabled
	};

	// What something would cost that the player is about to build.
	class MoneyPreviewEvent
	{
	public:
		MoneyPreviewEvent(bool isActive, int value, bool canAfford, const Toshi::TLString& description);
		MoneyPreviewEvent(const MoneyPreviewEvent& other);
		~MoneyPreviewEvent();
		MoneyPreviewEvent& operator=(const MoneyPreviewEvent& other);

		bool IsActive();
		int GetPreviewValue();
		bool CanAfford();
		Toshi::TLString GetDescription();

	private:
		bool m_bIsActive;
		int m_iPreviewValue;
		bool m_bCanAfford;
		Toshi::TLString m_sDescription;
	};

	APlayerInfo();
	~APlayerInfo() override;

	Toshi::TClass& GetClass() const override;

	void Create();
	void Update(float deltaTime);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	unsigned int GetEntryFee() const;
	unsigned int GetMaxEntryFee() const;
	void SetEntryFee(unsigned int fee);
	void ModifyEntryFee(int change);

	int GetPlayerMoney() const;
	void SetInitialMoney();
	void SetInitialMoney(int money);
	void SetMoneySystemEnabled(bool isEnabled); // while it isn't, nothing is paid or earned

	bool CanCost(int amount, MoneyType type);
	bool HaveCost(int amount, MoneyType type); // pays it; false if there is not enough. Less than 0 is a refund
	void EarnProfit(int amount, MoneyType type);
	void CheatGiveMoney(int amount);
	void CheatHalveMoney();

	static bool TSTDCALL IsMoneyTypeExpense(MoneyType type);
	static bool TSTDCALL IsMoneyTypeIncome(MoneyType type);

	bool SetMoneyPreview(int amount, MoneyType type, const Toshi::TLString& description); // gives CanCost
	void ClearMoneyPreview();
	// Shows an amount that rises from a place in the park. Several in the same frame can be put above each other.
	void AddMoneyChange(const Toshi::TVector3& position, int amount, bool isStacked);

	Toshi::TEmitter<APlayerInfo, MoneyChangeEvent>& GetMoneyChangeEmitter();
	Toshi::TEmitter<APlayerInfo, MoneyPreviewEvent>& GetMoneyPreviewEmitter();

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned int m_uiEntryFee;
	int m_iPlayerMoney;
	signed char m_iLeftOverTaxCents;
	bool m_bIsMoneySystemEnabled;
	int m_iNumStackedChanges; // in this frame
	Toshi::TEmitter<APlayerInfo, MoneyChangeEvent> m_oMoneyChangeEmitter;
	Toshi::TEmitter<APlayerInfo, MoneyPreviewEvent> m_oMoneyPreviewEmitter;
};

JPOG_ASSERT_SIZE(APlayerInfo, 0x2C);
