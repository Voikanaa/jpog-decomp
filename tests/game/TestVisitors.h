#pragma once

// A visitor, a building and an entrance for the tests of the park. The functions that aren't written yet return their
// members (see TestParkManagers.cpp).

#include "game/ACommonBuildingComponent.h"
#include "game/AParkEntranceComponent.h"
#include "game/AStationarySteer.h"
#include "game/AUnitBuilding.h"
#include "game/AVisitorAllTypes.h"
#include "game/AVisitorInterface.h"
#include "game/SpeciesPark.h"

#include <string>
#include <vector>

class TestVisitor : public AVisitorInterface
{
public:
	TestVisitor()
	{
		m_uiFlags |= FLAG_VISITOR;
		m_uiType = 1; // see VisitorPark
		SetTimeInPark(1000.0f);
	}
	TestVisitor(float dinoExperience, float satisfaction, float security, unsigned int entryFee) : TestVisitor()
	{
		m_afDrives[DRIVE_DINO_EXPERIENCE] = dinoExperience;
		m_afDrives[DRIVE_SATISFACTION] = satisfaction;
		m_afDrives[DRIVE_SECURITY] = security;
		m_uiEntryFee = entryFee;
	}
	void SetTimeInPark(float time) { m_fEntryTime = AParkManager::GetParkTime()->GetTotalParkTime() - time; }
	static void SetTypes(AVisitorAllTypes* types) { sm_poAllTypes = types; }

	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}
	bool IsUnitDead() const override { return m_bIsDead; }
	bool HasBeenRescued() override { return m_bIsRescued; }

	bool m_bIsDead = false;
	bool m_bIsRescued = false;

protected:
	Toshi::TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }
};

// With a file of types: 0 has no special interest, 1 comes to see violent dinosaurs.
struct VisitorPark : jpog::test::SpeciesPark
{
	VisitorPark()
	{
		const std::string text =
		    "VisitorNames { NumMaleFirstNames=2; NumFemaleFirstNames=1; NumLastNames=3; NumLocations=6; "
		    "BaseNumLocations=2; }\n"
		    "NeutralTypes { NumTypes=1; Type[0] { TypeName=brach; } }\n"
		    "ViolentTypes { NumTypes=1; Type[0] { TypeName=steg; IsMale=1; } }\n"
		    "NonViolentTypes { NumTypes=0; }\nEnvironmentalTypes { NumTypes=0; }\n"
		    "Attachments { NumAttachments=0; }\n";
		folder.Write("Data/VTypes.ini", jpog::test::Bytes(text.begin(), text.end()));
		types.CreateIfNeeded();
		TestVisitor::SetTypes(&types);
	}
	~VisitorPark() { TestVisitor::SetTypes(nullptr); }

	AVisitorAllTypes types;
};

class TestBuilding : public AUnitBuilding
{
public:
	TestBuilding(int population, int capacity, float health) : m_fHealth(health)
	{
		m_uiFlags |= FLAG_BUILDING;
		m_oComponent.m_iPopulation = population;
		m_oComponent.m_iCapacity = capacity;
	}

	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}
	bool IsUnitDead() const override { return m_fHealth <= 0.0f; }

	class Component : public ACommonBuildingComponent
	{
	public:
		int m_iPopulation = 0;
		int m_iCapacity = 0;
	};
	Component m_oComponent;
	float m_fHealth;
	int m_iReminders = 0;

protected:
	Toshi::TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }
};

class TestEntrance : public AParkEntranceComponent
{
public:
	bool m_bIsFree = true;
	std::vector<unsigned int> m_aArrivals;
	unsigned int m_uiEntryFee = 0;
	int m_iParkState = -1;
};
