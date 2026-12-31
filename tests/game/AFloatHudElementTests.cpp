// Texts that float over the park. Expected values are worked out by hand.

#include "game/ACamera.h"
#include "game/AFloatHudElement.h"
#include "game/CameraFixture.h"
#include "game/FrameTime.h"
#include "game/ParkGui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <doctest/doctest.h>
#include <string>

using jpog::test::GuiSystem;
using Toshi::TGUIColour;
using Toshi::TVector3;

namespace
{

constexpr float FAR_CLIP = 100.0f; // of the tests' camera
constexpr auto FLOATS = static_cast<AGUIGameHUD::HUDComponents>(0x40000);

struct Fixture : jpog::test::ParkGui<jpog::test::CameraManagerFixture>
{
	Fixture()
	    : ParkGui("[font]\ntype = TGUIFont;\nname = Jungle14;\nheight = 12;\nspacing = 1;\n\n", {}, "jpog_float_hud")
	{
		SetTime(0.0f);
	}

	static void SetTime(float time) { jpog::test::SetFrameTime(GetScheduler(), time); }
	// In front of the camera.
	TVector3 At(float distance) const
	{
		const ACamera& camera = *cameras->GetActiveCamera();
		TVector3 facing;
		camera.GetFacing(facing);
		return camera.GetPosition() + facing * distance;
	}
	void Add(const char* text, float distance) { element.AddFloat(GuiSystem::Text(text), TGUIColour(), At(distance)); }
	// The letters that are drawn, in order.
	std::string Paint()
	{
		log = m_oGui.Paint(0.0f);
		std::string letters;
		for (size_t line = log.find(" label"); line != std::string::npos; line = log.find(" label", line + 1))
		{
			const size_t end = log.find('\n', line);
			const size_t start = log.rfind(' ', end) + 1;
			letters += static_cast<char>(std::stoi(log.substr(start, end - start), nullptr, 16));
		}
		return letters;
	}
	static std::string Describe(const TVector3& position, int alpha)
	{
		char text[100];
		std::snprintf(text, sizeof text, "Jungle14 %02xffffff %d %d", alpha,
		              static_cast<int>(std::lrint(position.x * 10.0f)),
		              static_cast<int>(std::lrint(position.y * 10.0f)));
		return text;
	}

	AFloatHudElement element;
	std::string log;
};

} // namespace

TEST_SUITE("AFloatHudElement")
{
	TEST_CASE_FIXTURE(Fixture, "texts for one picture")
	{
		Add("a", 20.0f);
		Add("b", 50.0f);
		Add("c", 10.0f);
		Add("d", -10.0f);                                               // behind the camera
		Add("e", FAR_CLIP + 1.0f);                                      // too far away
		CHECK(Paint() == "bac");                                        // the farthest first
		CHECK(log.find(Describe(At(50.0f), 191)) != std::string::npos); // 255 * (1 - 0.5 * 0.5)
		CHECK(Paint().empty());

		// Not shown, but forgotten.
		element.SetHudVisibility(static_cast<AGUIGameHUD::HUDComponents>(0));
		Add("a", 20.0f);
		CHECK(Paint().empty());
		element.SetHudVisibility(FLOATS);
		CHECK(Paint().empty());

		AParkManager::GetParkManager()->SetTimeCritical(true);
		Add("a", 20.0f);
		CHECK(Paint().empty());
		AParkManager::GetParkManager()->SetTimeCritical(false);
		CHECK(Paint() == "a");
	}

	TEST_CASE_FIXTURE(Fixture, "the nearest ones are kept")
	{
		for (int i = 0; i < AFloatHudElement::MAX_FLOATS; ++i)
			Add("a", 10.0f + static_cast<float>(i));
		Add("b", 90.0f);
		Add("c", 5.0f);
		const std::string letters = Paint();
		CHECK(letters.size() == AFloatHudElement::MAX_FLOATS);
		CHECK(letters.back() == 'c');
		CHECK(std::count(letters.begin(), letters.end(), 'b') == 0);
	}

	TEST_CASE_FIXTURE(Fixture, "texts that rise")
	{
		const TVector3 start = At(30.0f);
		REQUIRE(element.AddTimedFloat(GuiSystem::Text("t"), TGUIColour(), start, 1.0f, -2.0f));
		Add("a", 60.0f);
		Add("b", 10.0f);
		SetTime(0.25f);
		CHECK(Paint() == "atb");
		CHECK(log.find(" " + std::to_string(std::lrint((start.y - 0.5f) * 10.0f)) + " ") != std::string::npos);
		CHECK(Paint() == "t");
		CHECK(Paint() == "t");
		CHECK(Paint().empty()); // after a second
		SetTime(0.0f);
		for (int i = 0; i < AFloatHudElement::MAX_FLOATS; ++i)
			CHECK(element.AddTimedFloat(GuiSystem::Text("t"), TGUIColour(), start, 1.0f, 0.0f));
		CHECK(!element.AddTimedFloat(GuiSystem::Text("t"), TGUIColour(), start, 1.0f, 0.0f));
		CHECK(Paint().size() == AFloatHudElement::MAX_FLOATS);
	}

	TEST_CASE_FIXTURE(Fixture, "as large as the screen")
	{
		Toshi::TGUIRectangle rectangle;
		element.SetPosition(10, 10);
		element.SetSize(10, 10);
		element.GetBBox(rectangle);
		CHECK(rectangle.iX == 0);
		CHECK(rectangle.iWidth == 640);
		CHECK(rectangle.iHeight == 480);
	}
}
