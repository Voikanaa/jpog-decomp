#include "game/ANeuralNet.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitNNPerception.h"
#include "game/TestGameKernel.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

using namespace jpog::test;

namespace
{

constexpr const char* s_aInputs[] = {"Organic", "Repellent", "Meat",     "Carnivore", "Herbivore",
                                     "Aquatic", "Plant",     "MaxSpeed", "Size",      "Offensive"};

std::string Inputs(int carnivore, int herbivore, int size)
{
	std::string text = "PerceptionInputs { ";
	for (int i = 0; i < 10; ++i)
	{
		const int tenths = i == 3 ? carnivore : i == 4 ? herbivore : i == 8 ? size : 0;
		text += std::string("PInput_") + s_aInputs[i] + " = " + std::to_string(tenths / 10) + "." +
		        std::to_string(tenths % 10) + "; ";
	}
	return text + "}\n";
}

// Sees large carnivores as a threat, medium herbivores as food and nothing in the rest.
std::string Outputs()
{
	std::string text = "PerceptionOutputs { ";
	for (const char* kind : {"Large_Carnivore", "Medium_Carnivore", "Small_Carnivore", "Large_Herbivore",
	                         "Medium_Herbivore", "Small_Herbivore", "Human", "Plant", "Vehicle", "Repellent_Object"})
	{
		for (const char* output : {"Food", "Drink", "Social", "Threat", "Competitor"})
		{
			const std::string name = std::string(kind) + "_" + output;
			const bool isSeen = name == "Large_Carnivore_Threat" || name == "Medium_Herbivore_Food";
			text += "POutput_" + name + (isSeen ? " = 0.9; " : " = 0.0; ");
		}
	}
	return text + "}\n";
}

class SeeingUnit : public TestUnit
{
public:
	AUnitNNPerception* GetNNPerception() const override { return m_pPerception.get(); }

	std::unique_ptr<AUnitNNPerception> m_pPerception = std::make_unique<AUnitNNPerception>();
};

struct Fixture
{
	Fixture() : folder("jpog_unit_perception")
	{
		SetGameFolder(folder.Get());
		UnitManagerAccess::CreateManagers(manager);
		const std::string unit = "Unit { TClass = TestUnit; }\n";
		WriteUnit(folder, "raptor.ini", unit + Inputs(8, 0, 5) + Outputs());
		WriteUnit(folder, "trex.ini", unit + Inputs(9, 0, 9));
		WriteUnit(folder, "gali.ini", unit + Inputs(0, 9, 5));
		WriteUnit(folder, "rock.ini", unit + Inputs(0, 0, 0));
		WriteUnit(folder, "visitor.ini", unit);
	}

	void Create(SeeingUnit& unit, const char* type)
	{
		unit.SetTypeInfo(manager.GetUnitType(type));
		CHECK(unit.m_pPerception->Create(type, false));
	}

	TestGameKernel kernel;
	TemporaryFolder folder;
	AUnitManager manager;
};

} // namespace

TEST_CASE("AUnitNNManager: reads the units' files")
{
	Fixture test;
	AUnitNNManager& manager = *test.manager.GetNNetManager();
	CHECK(manager.GetUnitNNNode("raptor") == nullptr);
	AUnitNNManager::AUnitNNNode* raptor = manager.CreateUnitNNNode("raptor", false, false);
	CHECK(manager.GetUnitNNNode("raptor") == raptor);
	REQUIRE(raptor->m_pfInputs);
	CHECK(raptor->m_pfInputs[3] == 0.8f);
	CHECK(raptor->m_pfInputs[8] == 0.5f);
	CHECK_FALSE(raptor->m_bAreInputsZero);
	REQUIRE(raptor->m_pOutputs);
	CHECK(raptor->m_pOutputs[0].m_afValues[NNPERCEPTION_THREAT] == 0.9f);
	CHECK(raptor->m_pOutputs[4].m_afValues[NNPERCEPTION_FOOD] == 0.9f);
	CHECK(raptor->m_pOutputs[4].m_afValues[NNPERCEPTION_THREAT] == 0.0f);
	CHECK(raptor->m_pNet == nullptr);
	CHECK(manager.CreateUnitNNNode("raptor", true, false) == raptor);
	CHECK(raptor->m_pNet != nullptr);

	const AUnitNNManager::AUnitNNNode* trex = manager.CreateUnitNNNode("trex", true, false);
	CHECK(trex->m_pfInputs != nullptr);
	CHECK(trex->m_pOutputs == nullptr);
	CHECK(trex->m_pNet == nullptr);
	CHECK(manager.CreateUnitNNNode("rock", true, false)->m_bAreInputsZero);
	const AUnitNNManager::AUnitNNNode* visitor = manager.CreateUnitNNNode("visitor", true, false);
	CHECK(visitor->m_bAreInputsZero);
	CHECK(visitor->m_pfInputs == nullptr);
}

TEST_CASE("AUnitNNPerception: learns what to see in the kinds of units")
{
	Fixture test;
	SeeingUnit raptor, trex, gali, rock;
	test.Create(raptor, "raptor");
	test.Create(trex, "trex");
	test.Create(gali, "gali");
	test.Create(rock, "rock");
	AUnitNNPerception& perception = *raptor.m_pPerception;
	CHECK_FALSE(perception.Save());
	CHECK(rock.m_pPerception->AreInputsZero());
	CHECK(perception.GetInputs()[3] == 0.8f);

	for (int i = 0; i < 20000; ++i)
	{
		perception.Learn(trex);
		perception.Learn(gali);
	}
	CHECK(perception.GetOutputType(trex, NNPERCEPTION_FOOD, 1.0f) == NNPERCEPTION_THREAT);
	CHECK(perception.GetOutputType(gali, NNPERCEPTION_FOOD, 1.0f) == NNPERCEPTION_FOOD);
	CHECK(perception.GetOutputType(gali, NNPERCEPTION_FOOD, 0.0f) != NNPERCEPTION_FOOD);
	CHECK(perception.GetOutputType(gali, NNPERCEPTION_FOOD, 1.0f) == NNPERCEPTION_FOOD);
	CHECK(perception.GetOutputType(rock, NNPERCEPTION_FOOD, 1.0f) == NNPERCEPTION_NONE);
	CHECK(trex.m_pPerception->GetOutputType(raptor, NNPERCEPTION_FOOD, 1.0f) == NNPERCEPTION_NONE); // without a net

	// The net knows ten types at a time.
	AUnitNNManager::AUnitNNNode* node = test.manager.GetNNetManager()->GetUnitNNNode("raptor");
	CHECK(node->m_oPerceived.Count() == 3);
	CHECK(node->m_oPerceived.Begin()->type == rock.GetTypeInfo());
	for (int i = 0; i < 12; ++i)
	{
		SeeingUnit other;
		const std::string type = "other" + std::to_string(i);
		WriteUnit(test.folder, (type + ".ini").c_str(), "Unit { TClass = TestUnit; }\n" + Inputs(0, 9, 5));
		test.Create(other, type.c_str());
		CHECK(perception.GetOutputType(other, NNPERCEPTION_DRINK, 1.0f) == NNPERCEPTION_FOOD);
	}
	CHECK(node->m_oPerceived.Count() == 10);
	CHECK(perception.GetOutputType(trex, NNPERCEPTION_DRINK, 1.0f) == NNPERCEPTION_THREAT);
}
