#include "game/AConstants.h"
#include "game/ADinoRampageHudElement.h"
#include "game/AFatalityHudElement.h"
#include "game/AFenceBreakHudElement.h"
#include "game/AJeepsLeftHUDElement.h"
#include "game/ALocale.h"
#include "game/AMiniGameMouseHudElement.h"
#include "game/AMiniGameMsgHudElement.h"
#include "game/AParkStatusHudElement.h"
#include "game/APriceTagHudElement.h"
#include "game/ATornadoHudElement.h"
#include "game/AUnitProxy.h"
#include "game/AWeatherHudElement.h"
#include "game/GuiSystem.h"
#include "toshi/gui/TGUITextureSection.h"

#include <doctest/doctest.h>
#include <string>

using jpog::test::GuiSystem;
using jpog::test::Name;
using Toshi::TGUIWidget;

namespace
{

// The GUI system with one more dialog, whose parts have the style "Label" and are visible.
class HudDialogs : public GuiSystem
{
public:
	HudDialogs(const char* dialog, std::initializer_list<const char*> parts, const std::string& more = "")
	{
		std::string text = more + Dialog(dialog);
		for (const char* part : parts)
			text += Widget("PGUIDialog", part, "Label");
		REQUIRE(m_oGui.Load(text));
		REQUIRE(m_oGui.m_oLastError == "");
	}

	// Shows the element, with the parts of the HUD that the state has.
	template <class Element> Element& Add(unsigned int components)
	{
		m_pState->GetHUDState().SetHUD(static_cast<AGUIGameHUD::HUDComponents>(components));
		auto* element = new Element();
		CHECK(element->Init());
		GetSystem().AddHudElement(element);
		return *element;
	}

	void SetAppearTimes()
	{
		std::filesystem::create_directories(m_oFolder.Get() / "Data");
		std::ofstream(m_oFolder.Get() / "Data/Constant.ini")
		    << "FloatConstants {\n  FatalityHudElementAppearTime = 1;\n  FenceBreakHudElementAppearTime = 2;\n"
		       "  DinoRampageHudElementAppearTime = 3;\n  TornadoHudElementAppearTime = 4;\n}\n";
		AConstants::Initialise();
	}
};

std::string Money(int amount)
{
	return Toshi::TCString(ALocale::FormatMoney(amount).GetLocalisedString()).GetString(0);
}

TGUIWidget& Child(const AWidgetHudElement& element, const char* name)
{
	TGUIWidget* child = element.GetWidget()->FindNamedChild(Name(name));
	REQUIRE(child != nullptr);
	return *child;
}

std::string TextOf(const AWidgetHudElement& element, const char* name)
{
	return GuiSystem::GetText(Child(element, name));
}

bool IsVisible(const AWidgetHudElement& element, const char* name)
{
	return GuiSystem::IsVisible(Child(element, name));
}

template <class Element> void CheckWarning(HudDialogs& fixture, const char* face, float seconds)
{
	auto& element = fixture.Add<Element>(1);
	CHECK_FALSE(element.IsShown());
	CHECK(Child(element, "PopupFace").GetParameter(0).GetTObject() ==
	      fixture.m_oGui.m_pInterface->FindTextureSection(Name(face)));
	element.Trigger();
	CHECK(element.IsShown());
	element.Update(seconds - 0.5f);
	CHECK(element.IsShown());
	element.Update(0.5f);
	CHECK_FALSE(element.IsShown());
}

} // namespace

TEST_SUITE("HUD elements")
{
	TEST_CASE("the price of what the player is about to buy")
	{
		HudDialogs fixture("PriceTagHUD", {"PriceTagLabel", "PriceTagDescription"});
		auto& element = fixture.Add<APriceTagHudElement>(1);
		CHECK_FALSE(element.IsShown());
		CHECK(element.GetWidget()->GetXPos() == AGUISystem::SCREEN_MARGIN_LEFT + 40);
		CHECK(element.GetWidget()->GetYPos() == AGUISystem::SCREEN_MARGIN_TOP);

		APlayerInfo::MoneyPreviewEvent event(true, 12500, true, GuiSystem::Text("Fence"));
		CHECK(APriceTagHudElement::OnMoneyPreview(&element, nullptr, &event));
		CHECK(element.IsShown());
		CHECK(TextOf(element, "PriceTagLabel") == Money(12500));
		CHECK(TextOf(element, "PriceTagDescription") == "Fence");

		event = APlayerInfo::MoneyPreviewEvent(false, 7, true, GuiSystem::Text("Gate"));
		CHECK(APriceTagHudElement::OnMoneyPreview(&element, nullptr, &event));
		CHECK_FALSE(element.IsShown());
		CHECK(TextOf(element, "PriceTagLabel") == Money(12500));
	}

	TEST_CASE("a picture in an emergency")
	{
		HudDialogs fixture(
		    "ParkStatusHUD", {"StatusIcon"},
		    "[texturesections]\nParkStatus_Emergency\tPictures\t0\t0\t20\t20\t0\tfalse\tfalse\tfalse;\n");
		auto& element = fixture.Add<AParkStatusHudElement>(0x10000);
		const TGUIWidget& icon = Child(element, "StatusIcon");
		CHECK(element.IsShown());
		CHECK(icon.GetParameter(0).GetTObject() == nullptr);

		AParkManager::ParkStateEvent event{AParkManager::PARK_OPEN, AParkManager::PARK_EMERGENCY};
		CHECK(AParkStatusHudElement::OnStateChange(&element, nullptr, &event));
		const Toshi::TObject* picture = icon.GetParameter(0).GetTObject();
		CHECK(picture != nullptr);
		CHECK(picture == fixture.m_oGui.m_pInterface->FindTextureSection(Name("ParkStatus_Emergency")));
		event = {AParkManager::PARK_EMERGENCY, AParkManager::PARK_OPEN};
		AParkStatusHudElement::OnStateChange(&element, nullptr, &event);
		CHECK(icon.GetParameter(0).GetTObject() == nullptr);

		element.SetHudVisibility(static_cast<AGUIGameHUD::HUDComponents>(0xFFFF));
		CHECK_FALSE(element.IsShown());
	}

	TEST_CASE("the forecast stays hidden")
	{
		HudDialogs fixture("WeatherHUD", {"Forecast"});
		auto& element = fixture.Add<AWeatherHudElement>(0x200);
		CHECK(GuiSystem::IsVisible(*element.GetWidget()));
		CHECK_FALSE(element.IsShown());
		CHECK_FALSE(IsVisible(element, "Forecast"));
		element.SetHudVisibility(static_cast<AGUIGameHUD::HUDComponents>(0x100));
		CHECK_FALSE(GuiSystem::IsVisible(*element.GetWidget()));
	}

	TEST_CASE("the jeeps that are left")
	{
		HudDialogs fixture("JeepsHUD", {"Empty1", "Empty2", "Empty3", "Empty4", "Empty5", "Full1", "Full2", "Full3",
		                                "Full4", "Full5"});
		auto& element = fixture.Add<AJeepsLeftHUDElement>(0x20000);
		const auto getPictures = [&element]
		{
			std::string pictures;
			for (const char* name : {"Full1", "Full2", "Full3", "Full4", "Full5"})
				pictures += IsVisible(element, name) ? 'x' : '-';
			return pictures;
		};
		element.SetVisible(true);
		CHECK(getPictures() == "-----");
		element.Update(0.1f);
		CHECK(getPictures() == "xxx--");
		element.SetJeepsRemaining(5);
		CHECK(getPictures() == "xxx--");
		element.Update(0.1f);
		CHECK(getPictures() == "xxxxx");
		element.SetJeepsRemaining(0);
		element.SetMaxJeeps(4);
		element.Update(0.1f);
		CHECK(getPictures() == "-----");
		CHECK_FALSE(IsVisible(element, "Empty1"));
		CHECK(element.GetWidget()->GetXPos() == 640 - AGUISystem::SCREEN_MARGIN_RIGHT - element.GetWidth());
	}

	TEST_CASE("warnings show a face for some seconds")
	{
		const std::string faces =
		    "[texturesections]\nfacebuttonMuldoon\tPictures\t0\t0\t20\t20\t0\tfalse\tfalse\tfalse;\n"
		    "facebuttonArnold\tPictures\t20\t0\t20\t20\t0\tfalse\tfalse\tfalse;\n";
		HudDialogs fixture("Unused", {}, faces);
		fixture.SetAppearTimes();
		CheckWarning<AFenceBreakHudElement>(fixture, "facebuttonMuldoon", 2.0f);
		CheckWarning<ADinoRampageHudElement>(fixture, "facebuttonMuldoon", 3.0f);
		CheckWarning<ATornadoHudElement>(fixture, "facebuttonArnold", 4.0f);
	}

	TEST_CASE("fatalities add up while they are shown")
	{
		HudDialogs fixture("FatalityHUD", {"Money", "Count"});
		fixture.SetAppearTimes();
		auto& element = fixture.Add<AFatalityHudElement>(1);
		CHECK(TextOf(element, "Money") == "");
		element.Trigger();
		CHECK_FALSE(element.IsShown());

		AParkInfo::HumanFatalityEvent event(nullptr, 1500, AParkInfo::HumanFatalityEvent::HUMAN_VISITOR);
		CHECK(AFatalityHudElement::OnHumanFatality(&element, nullptr, &event));
		CHECK(element.IsShown());
		CHECK(TextOf(element, "Money") == Money(1500));
		CHECK(TextOf(element, "Count") == "1");
		element.Update(0.75f);
		AFatalityHudElement::OnHumanFatality(&element, nullptr, &event);
		CHECK(TextOf(element, "Money") == Money(3000));
		CHECK(TextOf(element, "Count") == "2");
		element.Update(0.75f);
		CHECK(element.IsShown());

		jpog::test::g_aShown.clear();
		element.Update(0.25f);
		CHECK_FALSE(element.IsShown());
		CHECK(jpog::test::g_aShown == std::vector<std::string>{"event 0"});
		AFatalityHudElement::OnHumanFatality(&element, nullptr, &event);
		CHECK(TextOf(element, "Count") == "1");
	}

	TEST_CASE("the lines of a mini game")
	{
		HudDialogs fixture("MiniGameMsgHUD", {"MessageLine1", "MessageLine2", "MessageLine3", "MessageLine4"});
		auto& element = fixture.Add<AMiniGameMsgHudElement>(0x20000);
		element.SetVisible(true);
		CHECK_FALSE(IsVisible(element, "MessageLine1"));
		element.SetLocalisedMessage(GuiSystem::Text("Ready"), 0);
		element.SetLocalisedMessage(GuiSystem::Text("Go"), 3);
		CHECK(TextOf(element, "MessageLine1") == "Ready");
		CHECK(TextOf(element, "MessageLine4") == "Go");
		CHECK(IsVisible(element, "MessageLine1"));
		CHECK_FALSE(IsVisible(element, "MessageLine2"));
		CHECK(IsVisible(element, "MessageLine4"));
		element.Update(100.0f);
		CHECK(IsVisible(element, "MessageLine4"));

		element.SetHideDelay(1.0f);
		element.Update(1.0f); // only below 0
		CHECK(IsVisible(element, "MessageLine4"));
		element.SetHideDelay(1.0f);
		element.Update(1.25f);
		CHECK_FALSE(IsVisible(element, "MessageLine1"));
		CHECK_FALSE(IsVisible(element, "MessageLine4"));

		element.SetLocalisedMessage(GuiSystem::Text("Again"), 1);
		element.ClearMessage();
		CHECK_FALSE(IsVisible(element, "MessageLine2"));
	}

	TEST_CASE("what the mouse buttons do in a mini game")
	{
		HudDialogs fixture("MiniGameMouseContextHUD", {"LeftButtonContext", "RightButtonContext"});
		auto& element = fixture.Add<AMiniGameMouseHudElement>(0x20000);
		CHECK(element.GetWidget()->GetXPos() == AGUISystem::SCREEN_MARGIN_LEFT);
		CHECK(element.GetWidget()->GetYPos() == 480 - AGUISystem::SCREEN_MARGIN_BOTTOM - element.GetHeight());
		CHECK(TextOf(element, "LeftButtonContext") == "");
		element.SetContextCommand(AMiniGameMouseHudElement::BUTTON_RIGHT, AGUICommands::COMMAND_BACK);
		const Toshi::TLString back = AGUICommands::GetCommandString(AGUICommands::COMMAND_BACK);
		CHECK(TextOf(element, "RightButtonContext") == Toshi::TCString(back.GetLocalisedString()).GetString(0));
		CHECK(TextOf(element, "LeftButtonContext") == "");
	}
}
