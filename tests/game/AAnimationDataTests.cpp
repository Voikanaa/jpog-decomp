// What animated objects are described with.

#include "game/AActionPoint.h"
#include "game/AAnimatableObjectCreateData.h"
#include "game/AAnimationRepos.h"
#include "game/AModel.h"
#include "game/AMoveAnimationSet.h"
#include "game/AVersion.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/TSceneObject.h"

#include <doctest/doctest.h>

using Toshi::TMatrix44;
using Toshi::TTransformObject;
using Toshi::TVector3;

namespace
{

class TestAnimationRepos : public AAnimationRepos
{
public:
	// Nothing in the game does this.
	void Add(const char* name)
	{
		AAnimation* animation = new AAnimation;
		animation->m_uiID = m_uiNextID++;
		animation->m_sName = name;
		m_oAnimations.InsertTail(animation);
	}
	int Count() const { return m_oAnimations.Count(); }
};

} // namespace

TEST_CASE("AMoveAnimationSet: default names")
{
	AMoveAnimationSet names(true);
	CHECK(names.m_aTurn[1] == "lt");
	CHECK(names.m_aRun[1] == "bck_lp");
	CHECK(names.m_sStationaryInjured == "inj_lp");
	AMoveAnimationSet none;
	CHECK(none.m_aTurn[1].IsEmpty());
	none = names;
	CHECK(AMoveAnimationSet(none).m_sStationary == "brth_lp");
}

TEST_CASE("AAnimatableObjectCreateData: values")
{
	AAnimatableObjectCreateData data;
	CHECK(data.m_fModelSize == 1.0f);
	CHECK(data.m_uiFlags == AAnimatableObjectCreateData::FLAG_CACHED);
	CHECK(data.m_eFadeType == AFadeDist::TYPE_BUILDING);
	data.SetUnitName("Raptor");
	data.SetModelName("raptor.tmd");
	data.SetCached(false);
	data.SetFadeType(AFadeDist::TYPE_DINO);
	data.SetWalkAnimSpeed(2.0f);
	data.SetRunAnimSpeed(3.0f);
	data.AddAnimName("walk");
	data.AddAnimName("run");
	CHECK(data.m_sUnitName == "Raptor");
	CHECK(data.m_sModelName == "raptor.tmd");
	CHECK(data.m_uiFlags == 0);
	CHECK(data.m_eFadeType == AFadeDist::TYPE_DINO);
	CHECK(data.m_fRunAnimSpeed == 3.0f);
	CHECK(data.m_oAnimNames.Begin()->m_sName == "walk");
	CHECK(data.m_oAnimNames.Last()->m_sName == "run");
}

TEST_CASE("AAnimationRepos: animations and sets")
{
	TestAnimationRepos repos;
	CHECK(repos.Create(AAnimationReposInitData()));
	CHECK(repos.LoadAnimation("walk", 1) == 0);
	repos.Add("walk");
	repos.Add("run");
	repos.Add("eat");
	CHECK(repos.LoadAnimation("WALK", 1) == 1);
	CHECK(repos.LoadAnimation("walk", 1) == 1);
	CHECK(repos.LoadAnimation("walk", 2) == 1);
	CHECK(repos.LoadAnimation("run", 1) == 2);
	CHECK(repos.LoadAnimation("eat", 2) == 3);
	CHECK(repos.GetAnimation("Walk")->m_oSets.Count() == 2);
	CHECK(repos.GetAnimation("run", 2) == nullptr);
	CHECK(repos.GetAnimation("run", 1) == repos.GetAnimation(2));

	CHECK(!repos.UnloadAnimationSet(1));
	CHECK(repos.Count() == 2);
	CHECK(repos.GetAnimation(2) == nullptr);
	CHECK(repos.GetAnimation("walk", 1) == nullptr);
	CHECK(repos.UnloadAnimation(1));
	CHECK(!repos.UnloadAnimation(1));
	CHECK(repos.UnloadAllAnimations());
	CHECK(repos.Count() == 0);
}

TEST_CASE("AActionPoint: actions and approach")
{
	const auto eat = static_cast<OBJECT_ANIM_STATES>(3);
	const auto drink = static_cast<OBJECT_ANIM_STATES>(4);
	AActionPoint point;
	CHECK(point.GetMaxApproachAngle() == Toshi::TMath::PI);
	CHECK(point.GetRelativePos().x == 0.0f);
	point.SetAction(eat, true);
	point.SetAction(drink, false);
	CHECK(point.IsActionValid(eat));
	CHECK(!point.IsActionValid(drink));
	point.SetAction(eat, false); // changes nothing
	CHECK(point.IsActionValid(eat));

	TVector3 direction(0.0f, 0.0f, 0.0f);
	point.GetApproachDirection(direction);
	CHECK(direction.x == Toshi::TQuaternion::VEC3_ZERO_ROTATION.x);
	CHECK(direction.z == Toshi::TQuaternion::VEC3_ZERO_ROTATION.z);
	// Half a turn around the vertical axis.
	const AActionPoint behind(1.0f, TVector3(1.0f, 2.0f, 3.0f), Toshi::TQuaternion(0.0f, 1.0f, 0.0f, 0.0f));
	behind.GetApproachDirection(direction);
	CHECK(direction.z == -Toshi::TQuaternion::VEC3_ZERO_ROTATION.z);

	Toshi::TNodeList<AActionPoint> points;
	auto* listed = new AActionPoint(behind);
	points.InsertTail(listed);
	*listed = point;
	CHECK(listed->IsActionValid(eat));
	CHECK(listed->List() == &points);
	CHECK(AActionPoint(*listed).List() == nullptr);
}

TEST_CASE("AAttachedTransform: makes its transform when needed")
{
	AAttachedTransform attached;
	CHECK(!attached.TransformExists());
	attached.Transform().SetTranslate(TVector3(1.0f, 2.0f, 3.0f));
	CHECK(attached.TransformExists());
	AAttachedTransform copy(attached);
	CHECK(&copy.Transform() != &attached.Transform());
	CHECK(static_cast<TTransformObject&>(copy).GetTranslate().y == 2.0f);
	attached.RemoveTransform();
	CHECK(!attached.TransformExists());
	attached.SetTransformObject(copy.Transform());
	CHECK(attached.Transform().GetTranslate().z == 3.0f);
	attached.Assign(&attached.Transform());
	CHECK(attached.TransformExists());
	copy = AAttachedTransform();
	CHECK(!copy.TransformExists());
}

TEST_CASE("AModel: instances and their data")
{
	AModel model;
	auto* instance = new AInstanceObj;
	model.m_oVisibleInstances.InsertTail(instance);
	AInstanceNode node{};
	node.m_pInstanceObj = instance;
	node.m_pModel = &model;
	CHECK(!node.IsVisible());
	instance->m_pInstanceList = &model.m_oVisibleInstances;
	CHECK(AInstanceNode(node).IsVisible());
	CHECK(node.GetInstance() == nullptr);

	AModelInstanceData data;
	data.m_pInstanceNode = &node;
	CHECK(data.GetSequence() == nullptr);
	data.m_oPosition = TVector3(1.0f, 2.0f, 3.0f);
	data.m_oDirection = TVector3(0.0f, 0.0f, 1.0f);
	data.m_fModelSize = 2.0f;
	TMatrix44 matrix;
	AModelInstanceData(data).GetAsMatrix(matrix);
	CHECK(matrix(0, 0) == -2.0f);
	CHECK(matrix(1, 2) == -2.0f);
	CHECK(matrix(2, 1) == -2.0f);
	CHECK(matrix(3, 1) == 2.0f);
	CHECK(matrix(3, 3) == 1.0f);
	CHECK(matrix(0, 2) == 0.0f);
}

TEST_CASE("AVersion: the released version")
{
	CHECK(AVersion::GetVersionNumber() == 0x140003);
	CHECK(Toshi::TCString("v 24") == AVersion::GetVersionString());
}
