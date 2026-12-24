// Features, directives, the values of dialogs and small base classes.

#include "game/AAnimationSystem.h"
#include "game/ABehavoirSimLOD.h"
#include "game/ADialogFieldManager.h"
#include "game/ADirectivesList.h"
#include "game/AFeatureInfo.h"
#include "game/APathfindingNetwork.h"
#include "game/APhotoAnalyserComponent.h"
#include "game/AResearchEffect.h"
#include "game/ATargetController.h"
#include "game/AUnitStaticData.h"
#include "game/TestGameKernel.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector2.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using Toshi::TPCString;

namespace
{

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

struct Listener
{
	static bool TSTDCALL OnChange(Listener* self, AFeatureInfo*, AFeatureInfo::FeatureChangeEvent* event)
	{
		self->events.push_back(event->m_sName.GetCString().GetString(0) + std::to_string(event->m_uiFlags));
		return true;
	}

	std::vector<std::string> events;
};

float Transform(ADialogFieldManager::ParamTransformFunction function, const PPropertyValue& from)
{
	PPropertyValue to;
	function(from, to);
	return to.GetFloat();
}

} // namespace

TEST_CASE("AFeatureInfo: allowed and available features")
{
	const TestGameKernel kernel;
	AFeatureInfo features;
	Listener listener;
	Toshi::TListener<Listener, AFeatureInfo, AFeatureInfo::FeatureChangeEvent> connection;
	connection.Connect(&features.GetChangeEmitter(), &listener, Listener::OnChange, 0);
	const TPCString gate = Name("Gate");
	const TPCString tower = Name("Tower");
	CHECK(features.IsFeatureAllowed(gate));
	CHECK(features.IsFeatureAvailable(gate));

	features.SetFeatureAllowed(gate, false);
	CHECK_FALSE(features.IsFeatureAllowed(gate));
	CHECK_FALSE(features.IsFeatureAvailable(gate));
	features.SetFeatureAvailable(gate, false);
	features.SetFeatureAllowed(gate, true);
	CHECK(features.IsFeatureAllowed(gate));
	CHECK_FALSE(features.IsFeatureAvailable(gate));
	features.SetFeatureAvailable(tower, false);
	features.SetFeatureAllowed(Name("Fence"), true);
	features.SetFeatureAvailable(gate, true);
	CHECK(features.IsFeatureAvailable(gate));
	CHECK_FALSE(features.IsFeatureAvailable(tower));
	CHECK(listener.events == std::vector<std::string>{"Gate1", "Gate3", "Gate2", "Tower2", "Fence0", "Gate0"});

	listener.events.clear();
	features.ClearAll();
	CHECK(features.IsFeatureAvailable(tower));
	CHECK(listener.events == std::vector<std::string>{"Gate0", "Tower0"});
}

TEST_CASE("ADirectivesList: numbers come first, copies last")
{
	const TestGameKernel kernel;
	ADirectivesList list;
	CHECK(list.IsEmpty());
	CHECK(list.GetDirective() == nullptr);
	CHECK_FALSE(list.DeleteDirective());
	CHECK(list.NewDirective(3u));
	CHECK(list.NewDirective(4u));
	ADirectiveNode node;
	node.m_uiType = 5;
	CHECK(list.NewDirective(node));
	for (const unsigned int type : {4u, 3u, 5u})
	{
		REQUIRE(list.GetDirective() != nullptr);
		CHECK(list.GetDirective()->m_uiType == type);
		CHECK(list.DeleteDirective());
	}
	CHECK(list.IsEmpty());
	CHECK(list.NewDirective(6u)); // with a node that was used before
	CHECK(list.GetDirective()->m_uiType == 6);
}

TEST_CASE("ADialogFieldManager: how values are shown")
{
	const TestGameKernel kernel;
	ADialogFieldManager manager;
	const auto scale = manager.FindParamTransformFunction(Name("TranslateScale100"));
	CHECK(scale == ADialogFieldManager::TranslateScale100);
	CHECK(manager.FindParamTransformFunction(Name("TranslateDurationDescription")) ==
	      ADialogFieldManager::TranslateDurationDescription);
	CHECK(manager.FindParamTransformFunction(Name("TranslateFrequencyDescription")) ==
	      ADialogFieldManager::TranslateFrequencyDescription);
	CHECK(manager.FindParamTransformFunction(Name("Negate")) == nullptr);
	manager.AddParamTransformFunction(Name("Negate"), ADialogFieldManager::TranslateNegate);
	manager.AddParamTransformFunction(Name("Negate"), ADialogFieldManager::TranslateFloatToInt);
	const auto negate = manager.FindParamTransformFunction(Name("Negate"));
	CHECK(negate == ADialogFieldManager::TranslateNegate);

	CHECK(Transform(scale, PPropertyValue(0.25f)) == 25.0f);
	CHECK(Transform(negate, PPropertyValue(0.25f)) == -0.25f);
	PPropertyValue value;
	negate(PPropertyValue(3), value);
	CHECK(value == -3);
	negate(PPropertyValue(Name("text")), value);
	CHECK(value == "text");
	ADialogFieldManager::TranslateFloatToInt(PPropertyValue(-2.75f), value);
	CHECK(value == -2);
}

TEST_CASE("Small base classes of the game")
{
	const TestGameKernel kernel;
	Toshi::TObject* behaviour = ABehavoirSimLOD::m_sClass.CreateObject();
	REQUIRE(behaviour != nullptr);
	delete static_cast<ABehavoirSimLOD*>(behaviour);
	for (const Toshi::TClass* type :
	     {&AUnitStaticData::m_sClass, &APathfindingNetwork::m_sClass, &AResearchEffect::m_sClass,
	      &AAwardEffect::m_sClass, &ATargetController::m_sClass, &AAnimationSystem::m_sClass})
		CHECK(type->CreateObject() == nullptr);
	CHECK(ATargetController::m_sClass.IsA(Toshi::TTask::m_sClass));
}

TEST_CASE("APhotoAnalyserComponent: what is in the photo")
{
	class TestComponent : public APhotoAnalyserComponent
	{
	public:
		using APhotoAnalyserComponent::APhotoAnalyserComponent;
		using APhotoAnalyserComponent::IsLocationInView;
	};
	const TestGameKernel kernel;
	TestComponent component(50.0f, nullptr);
	CHECK(component.GetScoreMultiplier() == 200.0f);
	const Toshi::TVector2 position(1.0f, 1.0f);
	const Toshi::TVector2 direction(1.0f, 0.0f);
	const float fieldOfView = 1.0f; // half a radian to both sides
	CHECK(component.IsLocationInView(Toshi::TVector2(11.0f, 6.0f), position, direction, fieldOfView));
	CHECK(component.IsLocationInView(Toshi::TVector2(11.0f, -4.0f), position, direction, fieldOfView));
	CHECK_FALSE(component.IsLocationInView(Toshi::TVector2(11.0f, 7.0f), position, direction, fieldOfView));
	CHECK_FALSE(component.IsLocationInView(Toshi::TVector2(-9.0f, 1.0f), position, direction, fieldOfView));
	CHECK(component.DetermineScore(position, direction, fieldOfView) == 0.0f);
}
