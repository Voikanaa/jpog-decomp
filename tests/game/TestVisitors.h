#pragma once

// A visitor, a building and an entrance for the tests of the park.

#include "game/ACommonBuildingComponent.h"
#include "game/AParkEntranceComponent.h"
#include "game/AStationarySteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitProxy.h"
#include "game/AVisitorAllTypes.h"
#include "game/AVisitorInterface.h"
#include "game/SpeciesPark.h"
#include "toshi/kernel/math/TMath.h"

#include <doctest/doctest.h>
#include <string>
#include <utility>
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
	static AVisitorAllTypes* SetTypes(AVisitorAllTypes* types) { return std::exchange(sm_poAllTypes, types); }

	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}
	bool IsUnitDead() const override { return m_bIsDead; }
	bool HasBeenRescued() override { return m_bIsRescued; }

	bool m_bIsDead = false;
	bool m_bIsRescued = false;

protected:
	Toshi::TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }
};

// At the origin, with money and all functions of the visitors.
class Guest : public TestVisitor
{
public:
	Guest()
	{
		SwitchToSteering(new AStationarySteer());
		REQUIRE(m_pSteer->Create(Toshi::TVector3(0.0f, 0.0f, 0.0f), *this, 0));
		m_afDrives[DRIVE_SATISFACTION] = 0.5f;
		m_afDrives[DRIVE_SECURITY] = 0.5f;
		m_uiCash = 1000;
	}
	~Guest() override
	{
		delete m_pSteer;
		m_pSteer = nullptr;
	}

	bool IsUnitDead() const override { return AVisitorInterface::IsUnitDead(); }
	const ASteerTraits* GetUnitSteerTraits() override { return &m_oSteerTraits; }

	using AVisitorInterface::IncreaseWanderRandomCount;
	using AVisitorInterface::m_afDrives;
	using AVisitorInterface::m_iState;
	using AVisitorInterface::m_uiCash;
	using AVisitorInterface::m_uiEntryFee;
	using AVisitorInterface::m_uiIgnoreDinoTime;

private:
	ASteerTraits m_oSteerTraits;
};

// The types of visitors, with a file: 0 has no special interest, 1 comes to see violent dinosaurs.
struct VisitorTypes
{
	explicit VisitorTypes(const jpog::test::TemporaryFolder& folder)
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
		oldTypes = TestVisitor::SetTypes(&types);
	}
	~VisitorTypes() { TestVisitor::SetTypes(oldTypes); }

	AVisitorAllTypes types;
	AVisitorAllTypes* oldTypes; // from InitialiseStatic
};

struct VisitorPark : jpog::test::SpeciesPark, VisitorTypes
{
	VisitorPark() : VisitorTypes(folder) {}
};

// Has to outlive the unit in it.
struct TestBuildingMap
{
	AUIDMap m_oMap;
};

// `health` is from 0 to 1. The type is any that has no buildings yet.
class TestBuilding : private TestBuildingMap, public AUnitBuilding
{
public:
	TestBuilding(AUnitFactoryUnitType* type, int population, int capacity, float health)
	{
		m_uiFlags |= FLAG_BUILDING;
		m_oMap.Store(*this, m_pProxy);
		SetTypeInfo(type);
		auto* component = new Component;
		component->m_iPopulation = population;
		component->m_iCapacity = capacity;
		component->Initialise(*this, type->GetProperties());
		component->SetHealth(Toshi::TMath::RoundToInt(static_cast<float>(component->GetMaxHealth()) * health));
		AddComponent(*component);
	}
	~TestBuilding() override
	{
		DeleteComponents();
		delete m_pSteer;
		m_pSteer = nullptr;
	}
	void PlaceAt(const Toshi::TVector3& position)
	{
		SwitchToSteering(new AStationarySteer());
		REQUIRE(m_pSteer->Create(position, *this, 0));
	}
	const ASteerTraits* GetUnitSteerTraits() override { return &m_oSteerTraits; }

	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}

private:
	class Component : public ACommonBuildingComponent
	{
	public:
		int GetPopulation() const override { return m_iPopulation; }
		int GetCapacity() const override { return m_iCapacity; }

		int m_iPopulation = 0;
		int m_iCapacity = 0;
	};

	ASteerTraits m_oSteerTraits;
};

// Counts what it is asked to do.
class TestEntrance : public AParkEntranceComponent
{
public:
	void UpdateParkState(AParkManager::ParkState state) override { m_iParkState = state; }

	int m_iNumArrivals = 0;
	int m_iNumDepartures = 0;
	int m_iParkState = -1;

protected:
	void StartArrival() override { ++m_iNumArrivals; }
	void StartDeparture() override { ++m_iNumDepartures; }
};
