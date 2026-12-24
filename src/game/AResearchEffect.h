#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

class AAwardItem;
class AAwardManager;
class AResearchItem;
class AResearchManager;
class AUnit;
class AUnitFactoryUnitType;
class PPropertyValue;

// What finished research changes (SimJP.exe). The Create functions read an effect from the game's data; null if it
// isn't valid.
class AResearchEffect : public Toshi::TObject, public Toshi::TNodeList<AResearchEffect>::TNode
{
public:
	AResearchEffect();
	~AResearchEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// The player gets a message if it is new.
	virtual void OnAvailable(AResearchItem* item, bool isNew) = 0;
	virtual void OnReceive(AResearchItem* item, bool isNew) = 0;
	virtual void OnRetract(AResearchItem* item, bool isNew) = 0;
	virtual void OnApplyToUnit(AResearchItem* item, AUnit* unit);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AResearchEffect, 0x10);

// Lets the player use a feature with the name of the item (SimJP.exe).
class AResearchFeatureEffect : public AResearchEffect
{
public:
	AResearchFeatureEffect();
	~AResearchFeatureEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void OnAvailable(AResearchItem* item, bool isNew) override;
	void OnReceive(AResearchItem* item, bool isNew) override;
	void OnRetract(AResearchItem* item, bool isNew) override;
	static AResearchEffect* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                        AResearchManager* manager);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AResearchFeatureEffect, 0x10);

// Lets the player build something (SimJP.exe).
class AResearchBuildUnitEffect : public AResearchEffect
{
public:
	AResearchBuildUnitEffect();
	~AResearchBuildUnitEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void OnAvailable(AResearchItem* item, bool isNew) override;
	void OnReceive(AResearchItem* item, bool isNew) override;
	void OnRetract(AResearchItem* item, bool isNew) override;
	static AResearchEffect* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                        AResearchManager* manager);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AUnitFactoryUnitType* m_pUnitType;
};

JPOG_ASSERT_SIZE(AResearchBuildUnitEffect, 0x14);

// Improves all units of a type (SimJP.exe).
class AResearchUpgradeUnitEffect : public AResearchEffect
{
public:
	AResearchUpgradeUnitEffect();
	~AResearchUpgradeUnitEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void OnAvailable(AResearchItem* item, bool isNew) override;
	void OnReceive(AResearchItem* item, bool isNew) override;
	void OnRetract(AResearchItem* item, bool isNew) override;
	void OnApplyToUnit(AResearchItem* item, AUnit* unit) override;

	AUnitFactoryUnitType* GetUnitType() const;
	Toshi::TPCString GetAccessorName() const; // what is set in the units
	Toshi::TGUITextureSection* GetIcon() const;
	static AResearchEffect* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                        AResearchManager* manager);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SendUnitMessages(AResearchItem* item, bool isSet);

	AUnitFactoryUnitType* m_pUnitType;
	Toshi::TPCString m_sAccessorName;
	Toshi::TGUITextureSection* m_pIcon;
	bool m_bSendMail;
};

JPOG_ASSERT_SIZE(AResearchUpgradeUnitEffect, 0x20);

// Makes a vaccine (SimJP.exe).
class AResearchVaccineFoundEffect : public AResearchEffect
{
public:
	AResearchVaccineFoundEffect(unsigned int disease);
	~AResearchVaccineFoundEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void OnAvailable(AResearchItem* item, bool isNew) override;
	void OnReceive(AResearchItem* item, bool isNew) override;
	void OnRetract(AResearchItem* item, bool isNew) override;
	static AResearchEffect* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                        AResearchManager* manager);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned int m_uiDisease;
};

JPOG_ASSERT_SIZE(AResearchVaccineFoundEffect, 0x14);

// Does nothing (SimJP.exe).
class AResearchSerumFoundEffect : public AResearchEffect
{
public:
	AResearchSerumFoundEffect(unsigned int serum);
	~AResearchSerumFoundEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void OnAvailable(AResearchItem* item, bool isNew) override;
	void OnReceive(AResearchItem* item, bool isNew) override;
	void OnRetract(AResearchItem* item, bool isNew) override;
	static AResearchEffect* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                        AResearchManager* manager);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned int m_uiSerum;
};

JPOG_ASSERT_SIZE(AResearchSerumFoundEffect, 0x14);

// What an award changes (SimJP.exe).
class AAwardEffect : public Toshi::TObject, public Toshi::TNodeList<AAwardEffect>::TNode
{
public:
	AAwardEffect();
	~AAwardEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void OnReceive(AAwardItem* item) = 0;
	virtual void OnRetract(AAwardItem* item) = 0;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AAwardEffect, 0x10);

// A trophy with an icon; nothing shows it (SimJP.exe).
class AAwardTrophyEffect : public AAwardEffect
{
public:
	AAwardTrophyEffect();
	~AAwardTrophyEffect() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void OnReceive(AAwardItem* item) override;
	void OnRetract(AAwardItem* item) override;
	static AAwardEffect* TSTDCALL Create(const PPropertyValue* value, AAwardItem* item, AAwardManager* manager);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TGUITextureSection* m_pIcon;
};

JPOG_ASSERT_SIZE(AAwardTrophyEffect, 0x14);
