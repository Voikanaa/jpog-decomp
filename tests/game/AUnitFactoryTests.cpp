// The types of units, with made up files and with all of the game's.

#include "game/AGeomResults.h"
#include "game/AGeomTemplate.h"
#include "game/AGeomTemplateInstance.h"
#include "game/APrimShapes.h"
#include "game/ASteerTraits.h"
#include "game/AUnitFactory.h"
#include "game/AUnitStaticData.h"
#include "game/TestGameKernel.h"
#include "game/TestUnit.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyName.h"
#include "ppropertyparser/PPropertyValue.h"
#include "render/GameFiles.h"
#include "simjpterrain/ATerrainFootprintObstructionData.h"
#include "support/OriginalModule.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using Toshi::TPCString;
using Toshi::TVector3;

namespace
{

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

void SetGameFolder(const std::filesystem::path& folder)
{
	Toshi::TFileManager::GetFileManager()->FindFileSystem("local")->SetPrefix(folder.string().c_str());
}

void WriteUnit(const jpog::test::TemporaryFolder& folder, const char* name, const std::string& text)
{
	std::filesystem::create_directories(folder.Get() / "Data/Units");
	folder.Write((std::string("Data/Units/") + name).c_str(), jpog::test::Bytes(text.begin(), text.end()));
}

struct ShapeList : AGeom::ConstVisitor
{
	void Visit(const AGeom* geom, const ATransform& transform) override
	{
		if (geom->GetPrim() == nullptr)
			return; // the instance itself
		names.push_back(geom->GetName().GetCString().GetString(0));
		prims.push_back(geom->GetPrim());
		transforms.push_back(transform);
	}
	std::vector<std::string> names;
	std::vector<const APrim*> prims;
	std::vector<ATransform> transforms;
};

ShapeList GetShapes(const AUnitFactoryUnitType& type)
{
	const std::unique_ptr<AGeomTemplateInstance> instance(type.GetCollisionTemplate().CreateInstance(nullptr));
	ATransform identity;
	identity.Identity();
	ShapeList shapes;
	instance->Traverse(shapes, identity);
	return shapes;
}

constexpr char RAPTOR[] = R"(Unit {
	Name = Raptor;
	TClass = AUnitStaticData; // any class that exists
	ScreenName = "The Raptor";
	UseINX = 1;
}
Traits {
	Radius = 3.0;
	Speed = 9.5;
	GoalTolerance = 5.0;
	Mass = 0;
	Acc = 0.75;
}
UnitSpecific {
	UnitsAllowed = 7;
	Size = { 2.0, 3.0, 4.0 };
}
Part[0] { Weight = 1; }
Part[1] { Weight = 2; }
)";

constexpr char RAPTOR_INX[] = R"(BoundingGeometry {
	Body {
		PrimType = "ePrimBox";
		Position = { 1.0, 2.0, 3.0 };
		Rotation = { 0.0, 0.0, 0.0, 1.0 };
		Sides = { 6.0, -8.0, 4.0 };
	}
	Tail {
		PrimType = "ePrimCapsule";
		BoneName = "Scene Root";
		Position = { 0.0, 0.0, 5.0 };
		Rotation = { 0.0, 0.0, 0.0, 1.0 };
		Radius = 0.5;
		Length = 2.5;
	}
	Head {
		PrimType = "ePrimSphere";
		BoneName = "Bone Head";
		Position = { 0.0, 0.0, 0.0 };
		Rotation = { 0.0, 0.0, 0.0, 1.0 };
		Radius = 0.5;
	}
	Unknown { PrimType = "ePrimCone"; }
}
)";

} // namespace

TEST_CASE("AUnitFactory: reads a type of units")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_unit_types");
	SetGameFolder(folder.Get());
	WriteUnit(folder, "raptor.ini", RAPTOR);
	WriteUnit(folder, "raptor.inx", RAPTOR_INX);
	WriteUnit(folder, "stone.ini", "Unit { UseINX = 0; }\n");
	WriteUnit(folder, "stone.inx", RAPTOR_INX);

	AUnitFactory factory;
	CHECK(factory.Create(""));
	CHECK(factory.GetUnitType(Name("missing")) == nullptr);
	CHECK(factory.GetUnitList().Count() == 0);
	AUnitFactoryUnitType* type = factory.GetUnitType(Name("Raptor"));
	REQUIRE(type != nullptr);
	CHECK(factory.GetUnitType(Name("raptor")) == type);
	CHECK(factory.GetUnitList().Count() == 1);
	CHECK(std::string(type->GetName()) == "raptor");
	CHECK(type->GetTypeName() == Name("raptor"));
	CHECK(type->GetTClass() == &AUnitStaticData::m_sClass);
	CHECK(type->GetNumUnitsAllowed() == 7);

	const ASteerTraits& traits = *type->GetSteerTraits();
	CHECK(traits.m_fRadius == 3.0f);
	CHECK(traits.m_fHalfRadius == 1.5f);
	CHECK(traits.m_fMaxSpeed == 9.5f);
	CHECK(traits.m_fGoalToleranceSquared == 25.0f);
	CHECK(traits.m_fMass == 100000.0f); // too small
	CHECK(traits.m_fAcceleration == 0.75f);
	CHECK(traits.m_fMaxForce == 500.0f); // these aren't in the file
	CHECK(traits.m_fArrival == 10.0f);
	CHECK(traits.m_fMaxTurnRate == 1.0f);

	const ShapeList shapes = GetShapes(*type); // "Head" follows a bone, and there is no model
	REQUIRE(shapes.names == std::vector<std::string>{"Body", "Tail"});
	REQUIRE(shapes.prims[0]->IsA(APrimBox::m_sClass));
	const TVector3& side = static_cast<const APrimBox*>(shapes.prims[0])->GetSide();
	CHECK(side.x == 8.0f);
	CHECK(side.y == 4.0f);
	CHECK(side.z == 6.0f);
	CHECK(shapes.transforms[0](3, 0) == -1.0f);
	CHECK(shapes.transforms[0](3, 1) == -4.0f); // half its height further
	CHECK(shapes.transforms[0](3, 2) == -3.0f);
	REQUIRE(shapes.prims[1]->IsA(APrimCapsule::m_sClass));
	CHECK(static_cast<const APrimCapsule*>(shapes.prims[1])->GetLength() == 2.5f);
	CHECK(static_cast<const APrimCapsule*>(shapes.prims[1])->GetRadius() == 0.5f);
	CHECK(shapes.transforms[1](3, 2) == -5.0f);

	AUnitFactoryUnitType* stone = factory.GetUnitType(Name("stone"));
	REQUIRE(stone != nullptr);
	CHECK(stone->GetTClass() == nullptr);
	CHECK(GetShapes(*stone).names.empty()); // UseINX is 0
	CHECK(factory.CreateUnit(*stone) == nullptr);
	CHECK(factory.GetUnitList().Count() == 2);

	WriteUnit(folder, "raptor.ini", "Traits { Speed = 4.0; }\n");
	std::filesystem::remove(folder.Get() / "Data/Units/stone.ini");
	factory.ReloadIniFiles();
	CHECK(type->GetSteerTraits()->m_fMaxSpeed == 4.0f);
	CHECK(type->GetSubSection("BoundingGeometry") != nullptr);
	CHECK(stone->GetProperties() != nullptr);
}

TEST_CASE("AUnitFactoryUnitType: attributes")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_unit_attributes");
	SetGameFolder(folder.Get());
	WriteUnit(folder, "raptor.ini", RAPTOR);
	AUnitFactory factory;
	AUnitFactoryUnitType* type = factory.GetUnitType(Name("raptor"));
	REQUIRE(type != nullptr);

	float number = 1.0f;
	CHECK(type->GetUnitAttribute(number, "Speed", "Traits"));
	CHECK(number == 9.5f);
	CHECK_FALSE(type->GetUnitAttribute(number, "Speed", "Nothing"));
	CHECK_FALSE(type->GetUnitAttribute(number, "Name", "Unit"));
	CHECK(number == 9.5f);
	int integer = 0;
	CHECK(type->GetUnitAttribute(integer, Name("UnitsAllowed"), Name("UnitSpecific")));
	CHECK(integer == 7);
	unsigned int natural = 0;
	CHECK(type->GetUnitAttribute(natural, "UnitsAllowed", "UnitSpecific"));
	CHECK(natural == 7);
	TPCString text;
	CHECK(type->GetUnitAttribute(text, "Name", "Unit"));
	CHECK(text == Name("Raptor"));
	TVector3 vector(0.0f, 0.0f, 0.0f);
	CHECK(type->GetUnitAttribute(vector, "Size", "UnitSpecific"));
	CHECK(vector.z == 4.0f);
	CHECK(type->GetUnitAttribute("Size", "UnitSpecific")->IsType(PPropertyValue::TYPE_ARRAY));

	const PProperties* traits = type->GetSubSection("Traits");
	REQUIRE(traits != nullptr);
	number = 0.0f;
	CHECK(AUnitFactoryUnitType::GetUnitAttribute(number, "Radius", traits));
	CHECK(number == 3.0f);
	CHECK_FALSE(AUnitFactoryUnitType::GetUnitAttribute(vector, "Radius", traits));
	CHECK(type->GetSubSection("Nothing") == nullptr);
	const PProperties* part = type->GetSubSection("Part", 1);
	REQUIRE(part != nullptr);
	CHECK(AUnitFactoryUnitType::GetUnitAttribute(integer, "Weight", part));
	CHECK(integer == 2);
	CHECK(AUnitFactoryUnitType::GetSubSection("Part", 0, type->GetProperties()) != part);
	CHECK(type->GetSubSection("Part", 2) == nullptr);
}

TEST_CASE("AUnitFactoryUnitType: static data, selection and buildings")
{
	class OtherData : public AUnitStaticData
	{
	};
	const TestGameKernel kernel;
	AUnitFactoryUnitType type;
	CHECK(type.FindUnitStaticDataIndex(&AUnitStaticData::m_sClass) == -1);
	auto* data = new AUnitStaticData();
	CHECK(type.AddUnitStaticData(data) == 0);
	CHECK(type.AddUnitStaticData(new OtherData()) == 1);
	CHECK(type.GetNumUnitStaticData() == 2);
	CHECK(type.GetUnitStaticData(0) == data);
	CHECK(type.FindUnitStaticDataIndex(&AUnitStaticData::m_sClass) == 0);
	CHECK(type.FindUnitStaticDataIndex(&AUnitFactory::m_sClass) == -1);

	CHECK_FALSE(type.BeenSelected());
	type.SetSelectedFlag();
	CHECK(type.BeenSelected());
	type.ClearSelectedFlag();
	CHECK_FALSE(type.BeenSelected());

	CHECK_FALSE(type.HaveCalcTerrainFootprintObstructionData(2));
	auto* obstruction = new ATerrainFootprintObstructionData();
	type.SetTerrainFootprintObstructionData(2, obstruction);
	type.SetTerrainFootprintObstructionData(3, nullptr); // known to have none
	CHECK(type.GetTerrainFootprintObstructionData(2) == obstruction);
	CHECK(type.HaveCalcTerrainFootprintObstructionData(2));
	CHECK(type.HaveCalcTerrainFootprintObstructionData(3));
	CHECK_FALSE(type.HaveCalcTerrainFootprintObstructionData(1));
}

TEST_CASE("AUnitFactory: numbers the units of a type")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_unit_numbers");
	SetGameFolder(folder.Get());
	WriteUnit(folder, "raptor.ini", RAPTOR);
	WriteUnit(folder, "tree.ini", "Unit { TClass = AUnitStaticData; }\n");
	AUnitFactory factory;
	CHECK(factory.CreateUnit(Name("missing")) == nullptr);
	const std::unique_ptr<AUnit> first(factory.CreateUnit(Name("raptor")));
	const std::unique_ptr<AUnit> tree(factory.CreateUnit(Name("tree")));
	const std::unique_ptr<AUnit> second(factory.CreateUnit(Name("raptor")));
	const std::unique_ptr<AUnit> third(factory.CreateUnit(Name("raptor")));
	REQUIRE(third != nullptr);
	CHECK(third->m_pType->GetNumUnits() == 3);
	CHECK(third->m_uiIdentifier == 3);
	CHECK(tree->m_uiIdentifier == 1);

	// The game marks the unit first, so the others close up.
	factory.DestroyUnit(nullptr);
	first->m_bHasIdentifier = false;
	factory.DestroyUnit(first.get());
	CHECK(third->m_pType->GetNumUnits() == 2);
	CHECK(third->m_uiIdentifier == 3);
	first->m_bIsDying = true;
	second->m_pType->ReassignUnitCountIdentifiers();
	CHECK(second->m_uiIdentifier == 1);
	CHECK(third->m_uiIdentifier == 2);
	CHECK(tree->m_uiIdentifier == 1);
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_CASE("AUnitFactory: the game's units")
{
	const std::filesystem::path units = jpog::test::OriginalModuleDirectory() / "Data/Units";
	if (!std::filesystem::exists(units))
	{
		MESSAGE("skipped: no original game");
		return;
	}
	const TestGameKernel kernel;
	SetGameFolder(jpog::test::OriginalModuleDirectory());
	AUnitFactory factory;
	int files = 0, withShapes = 0, shapeCount = 0;
	for (const auto& entry : std::filesystem::directory_iterator(units))
	{
		if (entry.path().extension() != ".ini")
			continue;
		++files;
		const std::string name = entry.path().stem().string();
		INFO(name);
		AUnitFactoryUnitType* type = factory.GetUnitType(Name(name.c_str()));
		REQUIRE(type != nullptr);
		CHECK(type->GetSteerTraits()->m_fMass > 0.0f);
		const PProperties* shapes = type->GetSubSection("BoundingGeometry");
		if (shapes == nullptr)
			continue;
		++withShapes;
		shapeCount += shapes->GetPropertyCount();
		// The rest follow bones.
		int fixed = 0;
		for (auto it = shapes->Begin(); it != shapes->End(); ++it)
		{
			TPCString bone;
			if (!AUnitFactoryUnitType::GetUnitAttribute(bone, "BoneName", it->GetValue()->GetProperties()) ||
			    bone == Name("Scene Root"))
				++fixed;
		}
		CHECK(static_cast<int>(GetShapes(*type).names.size()) == fixed);
	}
	CHECK(files == factory.GetUnitList().Count());
	MESSAGE(files << " types, " << withShapes << " with " << shapeCount << " shapes");

	const AUnitFactoryUnitType* acro = factory.GetUnitType(Name("Acro"));
	const ASteerTraits& traits = *acro->GetSteerTraits();
	CHECK(traits.m_fMass == 6500.0f);
	CHECK(traits.m_fRadius == 2.0f);
	CHECK(traits.m_fMaxSpeed == 9.0f);
	CHECK(traits.m_fMaxForce == 15000.0f);
	CHECK(traits.m_fMaxTurnRate == 2.0f);
	CHECK(traits.m_fGoalToleranceSquared == 16.0f);
	CHECK(traits.m_fArrival == 7.0f);
	CHECK(traits.m_fAcceleration == 0.8f);
	CHECK(traits.m_fDeceleration == 3.2f);
}

#endif
