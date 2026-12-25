#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/ACameraMove.h"
#include "game/ADebugCamera.h"
#include "game/ALocator.h"
#include "game/ANamedAnimation.h"
#include "game/AScriptMoveManager.h"
#include "game/AnimationFixture.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/TestGameKernel.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <algorithm>
#include <cmath>
#include <doctest/doctest.h>
#include <memory>
#include <vector>

using doctest::Approx;
using Toshi::TMath;
using Toshi::TQuaternion;
using Toshi::TVector3;
using namespace ACameraMove;

namespace
{

Camera MakeCamera(float x, float angle = 0.0f, float fieldOfView = 1.0f)
{
	Camera camera;
	camera.SetPosition(TVector3(x, 0.0f, 0.0f));
	camera.SetFacing(TQuaternion(0.0f, std::sin(angle / 2.0f), 0.0f, std::cos(angle / 2.0f)));
	camera.SetFieldOfView(fieldOfView);
	return camera;
}

// From x = `start` to `end` in `length` seconds.
DirectTransition* MakeMove(float start, float end, float length)
{
	return new DirectTransition(MakeCamera(start), MakeCamera(end), length);
}

float GetX(Transition& transition, float time)
{
	Camera camera;
	transition.GetFrameData(time, camera);
	return camera.GetPosition().x;
}

float GetStartX(Transition& transition)
{
	Camera camera;
	transition.GetStartFrame(camera);
	return camera.GetPosition().x;
}

float GetEndX(Transition& transition)
{
	Camera camera;
	transition.GetEndFrame(camera);
	return camera.GetPosition().x;
}

float GetAngle(const Camera& camera)
{
	TVector3 direction;
	camera.GetFacing(direction);
	return std::atan2(direction.x, direction.z);
}

// The largest difference; q and -q are the same orientation, but not here.
float GetDifference(const TQuaternion& a, const TQuaternion& b)
{
	return std::max(std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)),
	                std::max(std::abs(a.z - b.z), std::abs(a.w - b.w)));
}

bool TSTDCALL MoveOn(int* count, DynamicCameraTransition* transition, DynamicCameraUpdateEvent*)
{
	transition->GetCamera().SetPosition(TVector3(static_cast<float>(++*count), 0.0f, 0.0f));
	return true;
}

} // namespace

TEST_SUITE("ACameraMove")
{
	TEST_CASE("Camera")
	{
		CHECK(Camera().GetFieldOfView() == Approx(TMath::PI / 4.0f));
		ADebugCamera view;
		Camera camera(view);
		CHECK(camera.GetPosition().y == Approx(-32.0f));
		TVector3 direction;
		camera.GetFacing(direction);
		CHECK(direction.y == Approx(0.5f));

		camera.Interpolate(MakeCamera(1.0f, 0.0f, 1.0f), MakeCamera(5.0f, 1.0f, 2.0f), 0.25f);
		CHECK(camera.GetPosition().x == 2.0f);
		CHECK(GetAngle(camera) == Approx(0.25f));
		CHECK(camera.GetFieldOfView() == 1.25f);

		camera.SetFacing(TVector3(1.0f, 0.0f, 0.0f));
		CHECK(GetAngle(camera) == Approx(TMath::PI / 2.0f));
		Toshi::TMatrix44 transform = Toshi::TMatrix44::IDENTITY;
		transform.SetTranslate(TVector3(7.0f, 8.0f, 9.0f));
		camera.SetFrom(transform);
		CHECK(camera.GetPosition().z == 9.0f);
		CHECK(GetAngle(camera) == 0.0f);
		CHECK(camera.GetFieldOfView() == 1.25f);
	}

	TEST_CASE("DirectTransition, ReferenceTransition and TimeScaleTransition")
	{
		DirectTransition direct(MakeCamera(0.0f), MakeCamera(10.0f), 2.0f);
		CHECK(direct.GetLength() == 2.0f);
		CHECK(GetX(direct, 0.5f) == 2.5f);
		CHECK(GetX(direct, 3.0f) == 10.0f);
		CHECK(GetX(direct, -1.0f) == -5.0f); // not limited here
		ReferenceTransition reference(&direct);
		CHECK(reference.GetLength() == 2.0f);
		CHECK(GetX(reference, 1.0f) == 5.0f);
		CHECK(GetStartX(reference) == 0.0f);
		CHECK(GetEndX(reference) == 10.0f);
		direct.SetTime(0.0f);
		CHECK(GetX(reference, 0.0f) == 10.0f);

		TimeScaleTransition slower(MakeMove(0.0f, 10.0f, 2.0f), 4.0f);
		CHECK(slower.GetLength() == 8.0f);
		CHECK(GetX(slower, 2.0f) == 2.5f);
		slower.Set(MakeMove(0.0f, 20.0f, 2.0f), 0.0f);
		CHECK(slower.GetLength() == 0.0f);
		CHECK(GetX(slower, 0.0f) == 20.0f);
	}

	TEST_CASE("ReverseTransition")
	{
		ReverseTransition reverse(MakeMove(0.0f, 10.0f, 2.0f));
		CHECK(reverse.GetLength() == 2.0f);
		CHECK(GetX(reverse, 0.0f) == 10.0f);
		CHECK(GetX(reverse, 1.5f) == 2.5f);
		CHECK(GetStartX(reverse) == 0.0f); // swapped, as in the original
		CHECK(GetEndX(reverse) == 10.0f);
	}

	TEST_CASE("SequenceTransition")
	{
		SequenceTransition sequence;
		CHECK(sequence.GetLength() == 0.0f);
		CHECK(GetX(sequence, 1.0f) == 0.0f); // nothing changes
		for (int i = 0; i < 12; ++i)
			sequence.Add(MakeMove(100.0f * static_cast<float>(i), 100.0f * static_cast<float>(i) + 10.0f, 1.0f));
		CHECK(sequence.GetNumTransitions() == 12);
		CHECK(sequence.GetLength() == 12.0f);
		CHECK(GetX(sequence, 0.5f) == 5.0f);
		CHECK(GetX(sequence, 3.0f) == 300.0f);
		CHECK(GetX(sequence, 99.0f) == 1110.0f);
		CHECK(GetEndX(*sequence[2]) == 210.0f);
	}

	TEST_CASE("BlendTransition and BlendOutTransition")
	{
		BlendTransition blend(MakeMove(0.0f, 10.0f, 10.0f), MakeMove(100.0f, 110.0f, 10.0f), 4.0f, 2.0f);
		CHECK(blend.GetLength() == 14.0f);
		CHECK(GetX(blend, 3.0f) == 3.0f);
		CHECK(GetX(blend, 5.0f) == 53.0f); // halfway between 5 and 101
		CHECK(GetX(blend, 6.0f) == 102.0f);
		blend.Set(MakeMove(0.0f, 10.0f, 10.0f), MakeMove(100.0f, 110.0f, 1.0f), 4.0f, 2.0f);
		CHECK(blend.GetLength() == 6.0f); // not shorter than the blend

		BlendOutTransition out(MakeMove(0.0f, 10.0f, 10.0f), MakeMove(100.0f, 110.0f, 10.0f), 2.0f);
		CHECK(out.GetLength() == 18.0f);
		CHECK(GetX(out, 8.0f) == 8.0f);
		CHECK(GetX(out, 9.0f) == 55.0f); // halfway between 9 and 101
		BlendOutTransition shortOut(MakeMove(0.0f, 10.0f, 1.0f), MakeMove(100.0f, 110.0f, 10.0f), 2.0f);
		CHECK(shortOut.GetLength() == 10.0f);
	}

	TEST_CASE("BlendInOutTransition")
	{
		BlendInOutTransition blend(MakeMove(0.0f, 10.0f, 10.0f), MakeMove(100.0f, 110.0f, 10.0f),
		                           MakeMove(200.0f, 210.0f, 10.0f), 2.0f);
		CHECK(blend.GetLength() == 26.0f); // 10 + 10 - 2 * 2 + 10
		CHECK(GetX(blend, 7.0f) == 7.0f);
		CHECK(GetX(blend, 9.0f) == 55.0f); // 9 and 101
		CHECK(GetX(blend, 12.0f) == 104.0f);
		CHECK(GetX(blend, 17.0f) == 155.0f); // 109 and 201
		CHECK(GetX(blend, 20.0f) == 204.0f);
		// The second one starts to go when the first has gone.
		BlendInOutTransition shorter(MakeMove(0.0f, 10.0f, 1.0f), MakeMove(100.0f, 110.0f, 1.0f),
		                             MakeMove(200.0f, 210.0f, 1.0f), 2.0f);
		CHECK(shorter.GetLength() == 4.0f);
		CHECK(GetX(shorter, 0.0f) == 0.0f);
		CHECK(GetX(shorter, 2.0f) == 110.0f);
		CHECK(GetX(shorter, 4.0f) == 210.0f);
	}

	TEST_CASE("StaticCameraTransition and DynamicCameraTransition")
	{
		StaticCameraTransition still;
		still.GetCamera() = MakeCamera(3.0f);
		CHECK(still.GetLength() == 0.0f);
		CHECK(GetX(still, 5.0f) == 3.0f);
		CHECK(GetEndX(still) == 3.0f);

		DynamicCameraTransition dynamic;
		int count = 0;
		Toshi::TListener<int, DynamicCameraTransition, DynamicCameraUpdateEvent> listener;
		listener.Connect(&dynamic.m_oUpdateEmitter, &count, MoveOn, 0);
		CHECK(GetX(dynamic, 5.0f) == 1.0f);
		CHECK(GetStartX(dynamic) == 2.0f);
		CHECK(GetEndX(dynamic) == 3.0f);
		listener.Disconnect();
	}

	TEST_CASE("HermiteTransition: a smooth way")
	{
		HermiteTransition way;
		CHECK(way.GetLength() == 0.0f);
		way.AddKey(MakeCamera(10.0f, 0.5f), 1.0f);
		way.AddKey(MakeCamera(20.0f, 1.0f), 2.0f);
		way.AddKey(MakeCamera(30.0f, 1.5f), 3.0f);
		way.AddKeyToFront(MakeCamera(0.0f, 0.0f), 1.0f);
		way.ClearKeys();
		way.AddKey(MakeCamera(10.0f, 0.5f), 0.0f);
		way.AddKey(MakeCamera(20.0f, 1.0f), 1.0f);
		way.AddKey(MakeCamera(30.0f, 1.5f), 2.0f);
		way.AddKeyToFront(MakeCamera(0.0f, 0.0f), 1.0f);
		CHECK(way.GetLength() == 3.0f);
		CHECK(way.GetFirstKey()->m_fTime == 0.0f);
		CHECK(way.GetLastKey()->m_fTime == 3.0f);
		CHECK(GetX(way, 0.0f) == 0.0f);
		CHECK(way.GetFirstKey()->m_oTangent.x == 5.0f); // half of the way to the next one
		CHECK(way.GetFirstKey()->Next()->m_oTangent.x == 10.0f);
		// 10 * (3 / 4 - 2 / 8) + 5 / 8 - 10 / 8
		CHECK(GetX(way, 0.5f) == 4.375f);
		CHECK(GetX(way, 1.0f) == 10.0f);
		CHECK(GetX(way, 1.5f) == 15.0f);
		CHECK(GetX(way, 9.0f) == 30.0f);
		// The orientation turns evenly around one axis.
		Camera camera;
		way.GetFrameData(2.0f, camera);
		CHECK(GetAngle(camera) == Approx(1.0f));
		way.GetFrameData(1.5f, camera);
		CHECK(GetAngle(camera) == Approx(0.75f));
	}

	TEST_CASE("HermiteTransition: the shorter way round")
	{
		HermiteTransition way;
		way.AddKey(MakeCamera(0.0f, 0.0f), 0.0f);
		way.AddKey(MakeCamera(0.0f, 2.0f * TMath::PI - 1.0f), 1.0f);
		Camera camera;
		way.GetFrameData(0.5f, camera);
		CHECK(GetAngle(camera) == Approx(-0.5f));
		CHECK(way.GetLastKey()->m_oOrientation.w > 0.0f);

		HermiteTransition single;
		single.AddKey(MakeCamera(4.0f, 0.5f), 2.0f);
		CHECK(GetX(single, 0.0f) == 4.0f);
	}

	TEST_CASE("AttachmentTransition: moves with a model")
	{
		const jpog::test::AnimationFixture fixture("jpog_camera_attachment");
		const std::unique_ptr<AAnimatableObject> object(
		    AAnimatableObject::LoadAnimatableObject("dino", AFadeDist::TYPE_COUNT, false));
		REQUIRE(object->GetObjectType() != nullptr);
		object->SetTranslateDirect(TVector3(10.0f, 20.0f, 30.0f));
		ALocator locator;
		locator.SetLocator(object->GetModelInstance(), 0);

		AttachmentTransition none(object.get(), ANamedAnimation("sleep_lp"), &locator);
		CHECK(none.GetLength() == 0.0f);
		CHECK(GetX(none, 0.0f) == 0.0f);

		AttachmentTransition attached(object.get(), ANamedAnimation("walk_lp"), &locator);
		CHECK(attached.GetLength() == 2.0f);
		Toshi::TMatrix44 bone = Toshi::TMatrix44::IDENTITY;
		object->GetModelInstance()
		    ->GetSequence()
		    ->GetModelInstance()
		    ->GetSkeletonInstance()
		    ->GetSkeleton()
		    ->GetBoneTransform(0, 1, 1.0f, bone);
		bone.RotateY(TMath::HALF_PI);
		Toshi::TMatrix44 transform;
		object->GetModelInstance()->GetSequence()->GetTransformObject()->GetLocalMatrix(transform);
		transform.Multiply(bone);
		Camera expected;
		expected.SetFrom(transform);
		Camera camera;
		attached.GetFrameData(1.0f, camera);
		CHECK(camera.GetPosition() == expected.GetPosition());
		TQuaternion orientation;
		camera.GetFacing(orientation);
		TQuaternion expectedOrientation;
		expected.GetFacing(expectedOrientation);
		CHECK(orientation == expectedOrientation);
	}

	TEST_CASE("AScriptMoveManager: saved with all kinds of moves")
	{
		const TestGameKernel kernel;
		AScriptMoveManager manager;
		auto* way = new HermiteTransition();
		way->AddKey(MakeCamera(0.0f, 0.0f), 0.0f);
		way->AddKey(MakeCamera(1.0f, 0.5f), 1.0f);
		manager.AddTransition(way);
		manager.AddTransition(
		    new BlendTransition(MakeMove(1.0f, 2.0f, 1.0f), new StaticCameraTransition(), 1.0f, 2.0f));
		manager.AddTransition(new BlendOutTransition(MakeMove(1.0f, 2.0f, 1.0f), MakeMove(1.0f, 2.0f, 1.0f), 0.5f));
		manager.AddTransition(nullptr);
		auto* sequence = new SequenceTransition();
		sequence->Add(new ReverseTransition(MakeMove(5.0f, 6.0f, 3.0f)));
		sequence->Add(new TimeScaleTransition(new DynamicCameraTransition(), 2.0f));
		manager.AddTransition(sequence);
		AScriptMoveManager other;
		other.AddTransition(new StaticCameraTransition()); // which goes away
		jpog::test::CheckSaved(manager, other);
		REQUIRE(other.GetNumTransitions() == 5);
		CHECK(other.GetTransition(3) == nullptr);
		CHECK(GetX(*other.GetTransition(4), 1.0f) == Approx(5.6666667f));

		// As in the original, this one doesn't get its length back.
		AScriptMoveManager third;
		third.AddTransition(new BlendInOutTransition(MakeMove(0.0f, 1.0f, 3.0f), MakeMove(0.0f, 1.0f, 3.0f),
		                                             MakeMove(0.0f, 1.0f, 3.0f), 1.0f));
		CHECK(third.GetTransition(0)->GetLength() == 7.0f);
		const jpog::test::TemporaryFolder folder("jpog_camera_moves");
		jpog::test::SaveText(folder, [&](ASaveData& data) { third.Serialise(data); });
		jpog::test::LoadText(folder, [&](ASaveData& data) { other.Deserialise(data); });
		REQUIRE(other.GetNumTransitions() == 1);
		CHECK(other.GetTransition(0)->GetLength() == 9.0f);
	}

	TEST_CASE("the original's saves")
	{
		const TestGameKernel kernel;
		std::unique_ptr<AScriptMoveManager> manager;
		int comparedKeys = 0;
		int comparedPoints = 0;
		const auto load = [&](ASaveData& data)
		{
			manager = std::make_unique<AScriptMoveManager>();
			manager->Deserialise(data);
			// Older versions of the game calculated the inner points in another way.
			const bool hasInnerPoints = data.GetClassVersionMinor(HermiteTransition::m_sClass) >= 2;
			// What the original calculated from the places.
			for (int i = 0; i < manager->GetNumTransitions(); ++i)
			{
				auto* way = static_cast<HermiteTransition*>(manager->GetTransition(i));
				REQUIRE(&way->GetClass() == &HermiteTransition::m_sClass);
				HermiteTransition ours;
				std::vector<const HermiteKey*> keys;
				for (HermiteKey* key = way->GetFirstKey();; key = key->Next())
				{
					Camera camera;
					camera.SetPosition(key->m_oPosition);
					camera.SetFacing(key->m_oOrientation);
					ours.AddKey(camera, key->m_fTime);
					keys.push_back(key);
					if (key == way->GetLastKey())
						break;
				}
				Camera camera;
				ours.GetFrameData(0.0f, camera);
				const HermiteKey* key = ours.GetFirstKey();
				for (const HermiteKey* original : keys)
				{
					TVector3 difference = key->m_oTangent;
					difference.Subtract(original->m_oTangent);
					CHECK(difference.Magnitude() < 0.002f);
					// Those that weren't calculated yet are uninitialised in the original.
					const TQuaternion& point = original->m_oInnerQuadPoint;
					const float length =
					    std::sqrt(point.x * point.x + point.y * point.y + point.z * point.z + point.w * point.w);
					if (hasInnerPoints && std::abs(length - 1.0f) < 0.0001f && ++comparedPoints != 0)
						CHECK(GetDifference(key->m_oInnerQuadPoint, original->m_oInnerQuadPoint) < 0.0001f);
					key = key->Next();
					++comparedKeys;
				}
			}
		};
		const int count = jpog::test::CheckOriginalSaves("AScriptMoveManager", load,
		                                                 [&](ASaveData& data) { manager->Serialise(data); });
		if (std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands"))
		{
			CHECK(count > 0);
			CHECK(comparedKeys == 124);
			CHECK(comparedPoints == 7);
		}
	}
}
