#include "game/AAccessor.h"
#include "game/ADialogFieldManager.h"
#include "game/ADialogFields.h"
#include "game/AGameDialog.h"
#include "game/AModalDialogState.h"
#include "game/StateFixture.h"
#include "game/TestParkManagers.h"
#include "game/TestParkState.h"
#include "game/UnitFiles.h"
#include "game/UnitLink.h"
#include "gui/TestGui.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPushButton.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUIToggleButton.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <fstream>
#include <string>

using jpog::test::g_oStates;
using jpog::test::Name;
using jpog::test::TestController;
using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TInputInterface;
using Toshi::TLString;

namespace
{

constexpr int LEFT_KEY = 0x20010;
constexpr int RIGHT_KEY = 0x20011;

// What the dialogs show: a price from 0 to 3, and other values.
class Shop : public Toshi::TObject
{
public:
	Shop()
	{
		const auto add = [&](const char* name, void (Shop::*get)(PPropertyValue&),
		                     void (Shop::*set)(const PPropertyValue&), void (Shop::*modify)(const PPropertyValue&))
		{
			m_oTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), static_cast<AAccessor::SetMethod>(set),
			                     static_cast<AAccessor::CanModifyMethod>(&Shop::CanModify),
			                     static_cast<AAccessor::SetMethod>(modify));
		};
		add("Price", &Shop::GetPrice, nullptr, &Shop::ModifyPrice);
		add("Open", &Shop::GetOpen, &Shop::SetOpen, nullptr);
		add("Rate", &Shop::GetRate, &Shop::SetRate, nullptr);
		add("Title", &Shop::GetTitle, nullptr, nullptr);
		add("Sell", nullptr, nullptr, &Shop::Sell);
	}

	void GetPrice(PPropertyValue& value) { value = PPropertyValue(m_iPrice); }
	void ModifyPrice(const PPropertyValue& value) { m_iPrice += value.GetInteger(); }
	void CanModify(bool& canDecrease, bool& canIncrease)
	{
		canDecrease = m_iPrice > 0;
		canIncrease = m_iPrice < 3;
	}
	void GetOpen(PPropertyValue& value) { value.SetBoolean(m_bIsOpen); }
	void SetOpen(const PPropertyValue& value) { m_bIsOpen = value.GetBoolean(); }
	void GetRate(PPropertyValue& value) { value = PPropertyValue(m_fRate); }
	void SetRate(const PPropertyValue& value) { m_fRate = value.GetFloat(); }
	void GetTitle(PPropertyValue& value) { value = PPropertyValue(m_oTitle); }
	void Sell(const PPropertyValue&) { ++m_iSales; }

	int m_iPrice = 1;
	bool m_bIsOpen = false;
	float m_fRate = -0.5f;
	TLString m_oTitle;
	int m_iSales = 0;
	AAccessorTable m_oTable;
};

class ShopDialog : public AGameDialog
{
public:
	ShopDialog() : AGameDialog("Shop", AGUISystem::DIALOG_RIGHT, AGUIGameHUD::HUD_NONE) {}

	TClass& GetClass() const override { return m_sClass; }
	static TClass m_sClass;

	void AddField(ADialogField* field) { m_oFields.InsertTail(field); }

	using AGameDialog::DeserialiseFields;
	using AGameDialog::SetFloatField;
	using AGameDialog::SetIntField;
	using AGameDialog::SetMoneyField;
	using AGameDialog::UpdateVoiceChoice;
};
TClass ShopDialog::m_sClass("ShopDialog", &AGameDialog::m_sClass, nullptr, nullptr, nullptr, nullptr, 0x10000);

std::string Widget(const char* type, const char* name, const char* style, const std::string& content = "")
{
	return std::string("widget {\ntype = ") + type + ";\nname = \"" + name + "\";\nstyle = " + style +
	       ";\nEnabled = true;\nVisible = true;\n" + content + "}\n";
}

std::string Style(const char* name, const char* widget)
{
	return std::string("[style]\ntype = TGUIStyle;\nname = ") + name + ";\nwidget = " + widget +
	       ";\nparam = {text,other};\n\n";
}

// A park whose values are those of a shop, and the GUI.
class DialogFixture
{
public:
	DialogFixture() : m_oFolder("jpog_game_dialog"), m_oGui((jpog::test::SetGameFolder(m_oFolder.Get()), m_oFolder))
	{
		// Uses the classes that the text only names, or the linker drops them.
		for (const TClass* used : {&PGUIPushButton::m_sClass, &PGUIToggleButton::m_sClass, &PGUISliderBar::m_sClass})
			REQUIRE(TClass::Find(used->GetName(), nullptr) == used);
		REQUIRE(
		    m_oGui.Load("[texturesections]\nBox\tPictures\t0\t0\t40\t20\t0\tfalse\tfalse\tfalse;\n"
		                "facebuttonWu\tPictures\t0\t0\t40\t20\t0\tfalse\tfalse\tfalse;\n\n" +
		                Style("Label", "PGUIDialog") + Style("Button", "PGUIPushButton") +
		                Style("Toggle", "PGUIToggleButton") + Style("Slider", "PGUISliderBar") +
		                "[style]\ntype = TGUIStyle;\nname = Advisor;\nwidget = PGUIDialog;\nparam = {TOPBAR,FACE};\n\n"
		                "[dialog]\ntype = PGUIDialog;\nname = Dialog;\nstyle = Advisor;\n" +
		                Widget("PGUIDialog", "Price", "Label") + Widget("PGUIDialog", "Price#2", "Label") +
		                Widget("PGUIDialog", "Title", "Label") + Widget("PGUIDialog", "RateText", "Label") +
		                Widget("PGUIPushButton", "Sell", "Button") + Widget("PGUIToggleButton", "Open", "Toggle") +
		                Widget("PGUISliderBar", "Rate", "Slider") + Widget("PGUISliderBar", "Price#3", "Slider") +
		                Widget("PGUIPushButton", "FlipButton", "Button") +
		                Widget("PGUIDialog", "FlipPanel_1", "Label") + Widget("PGUIDialog", "FlipPanel_2", "Label")));
		REQUIRE(m_oGui.m_oLastError == "");
		m_pWindow = static_cast<PGUIDialog*>(m_oGui.GetDialog());
		m_oGui.m_pScreen->AddWidget(m_pWindow, false);
		jpog::test::g_pGuiInterface = m_oGui.m_pInterface;
		g_oStates.getDialog = [this](const char*) { return m_pWindow; };
		g_oStates.fieldManager = &m_oTransforms;
		jpog::test::g_fillParkAccessors = [this](AAccessorCollection& collection)
		{ collection.AddTable(&m_oShop.m_oTable, &m_oShop); };
		AInputMap& keys = *AInputMap::GetInputMap();
		keys.AddInputMapping(AGUICommands::COMMAND_LEFT, LEFT_KEY, TInputInterface::EVENT_BUTTON_DOWN);
		keys.AddInputMapping(AGUICommands::COMMAND_RIGHT, RIGHT_KEY, TInputInterface::EVENT_BUTTON_DOWN);
	}
	~DialogFixture()
	{
		m_oGui.m_pScreen->RemoveWidget(m_pWindow);
		jpog::test::g_fillParkAccessors = nullptr;
		jpog::test::g_pGuiInterface = nullptr;
	}

	TGUIWidget& Find(const char* name) { return *m_pWindow->FindNamedChild(name); }
	std::string GetText(const char* name)
	{
		return Toshi::TCString(Find(name).GetParameter(0).GetTLString().GetLocalisedString()).GetString(0);
	}
	void Press(const char* name)
	{
		Toshi::TGUIActionEvent event{};
		static_cast<PGUIButton&>(Find(name)).GetActionEmitter()->Throw(&event);
	}
	void Type(const char* name, int doodad)
	{
		TestController controller;
		TInputInterface::InputEvent input(&controller, doodad, TInputInterface::EVENT_BUTTON_DOWN);
		Toshi::TGUIWidgetInputEvent event{&input, false};
		Find(name).GetInputEmitter()->Throw(&event);
		m_bIsHandled = event.m_bHandled;
	}
	void ReadFields(ShopDialog& dialog, const std::string& text)
	{
		std::ofstream(m_oFolder.Get() / "fields.txt", std::ios::binary) << text;
		PProperties properties;
		PPropertyReader reader;
		REQUIRE(reader.Load(Toshi::TCString("local:fields.txt"), properties));
		CHECK(dialog.DeserialiseFields(&properties));
	}

	jpog::test::StateFixture m_oStates;
	jpog::test::TemporaryFolder m_oFolder;
	jpog::test::TestGui m_oGui;
	ADialogFieldManager m_oTransforms;
	Shop m_oShop;
	PGUIDialog* m_pWindow;
	bool m_bIsHandled = false;
};

TLString Text(const char* text)
{
	return Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(text));
}

} // namespace

TEST_SUITE("AGameDialog")
{
	TEST_CASE("fields show values")
	{
		DialogFixture fixture;
		fixture.m_oShop.m_oTitle = Text("Snacks");
		ShopDialog dialog;
		CHECK(dialog.GetGUIDialog() == fixture.m_pWindow);
		CHECK(dialog.GetLocation() == AGUISystem::DIALOG_RIGHT);
		dialog.AddField(new ADialogLabelField("Price"));
		dialog.AddField(new ADialogLabelField("Price#2", Text("%1 of 3")));
		dialog.AddField(new ADialogLabelField("Title", Text("[%s]")));
		CHECK(dialog.Create());
		CHECK(fixture.GetText("Price").empty());
		dialog.ForceUpdateFields();
		CHECK(fixture.GetText("Price") == "1");
		CHECK(fixture.GetText("Price#2") == "1 of 3");
		fixture.m_oShop.m_iPrice = 2;
		CHECK(dialog.OnUpdate(0.1f));
		CHECK(fixture.GetText("Price") == "2");
		CHECK(fixture.GetText("Price#2") == "2 of 3");

		// Without a field.
		TGUIWidget& widget = fixture.Find("RateText");
		dialog.SetIntField(&widget, -12, 0);
		CHECK(fixture.GetText("RateText") == "-12");
		dialog.SetFloatField(&widget, 1.25f, 0);
		CHECK(fixture.GetText("RateText").substr(0, 2) == "1.");
		dialog.SetMoneyField(&widget, 1500, 0);
		CHECK(fixture.GetText("RateText") == "1500"); // the signs are texts of the game, which the test has not
	}

	TEST_CASE("floating-point labels are marked if negative")
	{
		DialogFixture fixture;
		ADialogLabelField* field = new ADialogLabelField("RateText");
		ShopDialog dialog;
		dialog.AddField(field);
		dialog.Create();
		field->Update(PPropertyValue(-0.5f), false, false);
		CHECK(fixture.GetText("RateText") == "-0.500000");
		CHECK(fixture.Find("RateText").IsSelected());
		field->Update(PPropertyValue(0.5f), false, false);
		CHECK_FALSE(fixture.Find("RateText").IsSelected());
	}

	TEST_CASE("the player changes values")
	{
		DialogFixture fixture;
		Shop& shop = fixture.m_oShop;
		ShopDialog dialog;
		dialog.AddField(new ADialogCycleField("Price"));
		dialog.AddField(new ADialogCycleField("Price#3"));
		dialog.AddField(new ADialogCommandField("Sell"));
		dialog.AddField(new ADialogToggleField("Open"));
		dialog.AddField(new ADialogSliderField("Rate", -1.0f, 1.0f, 0.25f, nullptr));
		dialog.Create();
		dialog.ForceUpdateFields();

		fixture.Type("Price", RIGHT_KEY);
		CHECK(shop.m_iPrice == 2);
		CHECK(fixture.m_bIsHandled);
		CHECK(fixture.GetText("Price") == "2");
		fixture.Type("Price", LEFT_KEY);
		CHECK(shop.m_iPrice == 1);
		fixture.Type("Price", 0x20012);
		CHECK(shop.m_iPrice == 1);
		CHECK_FALSE(fixture.m_bIsHandled);

		// The slider springs back.
		auto& cycle = static_cast<PGUISliderBar&>(fixture.Find("Price#3"));
		Toshi::TGUIValueChangeEvent more(1.0f);
		cycle.GetValueEmitter()->Throw(&more);
		cycle.GetValueEmitter()->Throw(&more);
		CHECK(shop.m_iPrice == 3);
		CHECK(cycle.GetCurrentValue() == 0.0f);
		CHECK(cycle.GetMaximumValue() == 0.0f); // no further
		CHECK(cycle.GetMinimumValue() == -1.0f);
		cycle.GetValueEmitter()->Throw(&more);
		CHECK(shop.m_iPrice == 3);

		fixture.Press("Sell");
		CHECK(shop.m_iSales == 1);

		TGUIWidget& toggle = fixture.Find("Open");
		toggle.SetState(PGUIToggleButton::STATE_TOGGLED, true);
		fixture.Press("Open");
		CHECK(shop.m_bIsOpen);
		shop.m_bIsOpen = false;
		dialog.ForceUpdateFields();
		CHECK_FALSE(toggle.IsState(PGUIToggleButton::STATE_TOGGLED));

		auto& rate = static_cast<PGUISliderBar&>(fixture.Find("Rate"));
		CHECK(rate.GetMinimumValue() == -1.0f);
		CHECK(rate.GetStepValue() == 0.25f);
		CHECK(rate.GetCurrentValue() == -0.5f);
		rate.SetCurrentValue(0.75f);
		Toshi::TGUIValueChangeEvent changed(0.75f);
		rate.GetValueEmitter()->Throw(&changed);
		CHECK(shop.m_fRate == 0.75f);
	}

	TEST_CASE("a button is on while its value can become smaller")
	{
		DialogFixture fixture;
		auto* field = new ADialogCommandField("Sell");
		ShopDialog dialog;
		dialog.AddField(field);
		dialog.Create();
		fixture.m_oShop.m_iPrice = 0; // can only become larger
		field->Update(static_cast<AUnit*>(nullptr));
		CHECK_FALSE(fixture.Find("Sell").IsEnabled());
		fixture.m_oShop.m_iPrice = 3;
		field->Update(static_cast<AUnit*>(nullptr));
		CHECK(fixture.Find("Sell").IsEnabled());
	}

	TEST_CASE("fields from a file")
	{
		DialogFixture fixture;
		fixture.m_oTransforms.AddParamTransformFunction(Name("negate"), ADialogFieldManager::TranslateNegate);
		ShopDialog dialog;
		fixture.ReadFields(dialog,
		                   "Field[Price] {\ntype = ADialogLabelField;\nformat = \"<%1>\";\ntransform = negate;\n}\n"
		                   "Field[Rate] {\ntype = ADialogSliderField;\nminval = -2f;\nmaxval = 2f;\nstep = 1f;\n}\n"
		                   "Field[Title] {\ntype = ADialogPictureField;\nnumpictures = 2;\n"
		                   "picture[0] {\nname = facebuttonWu;\n}\npicture[1] {\nname = Box;\n}\n}\n");
		dialog.Create();
		dialog.ForceUpdateFields();
		CHECK(fixture.GetText("Price") == "<-1>");
		auto& rate = static_cast<PGUISliderBar&>(fixture.Find("Rate"));
		CHECK(rate.GetMinimumValue() == -2.0f);
		CHECK(rate.GetMaximumValue() == 2.0f);
		CHECK(rate.GetStepValue() == 1.0f);
	}

	TEST_CASE("pictures")
	{
		DialogFixture fixture;
		auto* field = new ADialogPictureField("Title");
		field->AddPicture("facebuttonWu");
		field->AddPicture("Box");
		ShopDialog dialog;
		dialog.AddField(field);
		dialog.Create();
		const auto getPicture = [&]() -> std::string
		{
			const auto* section =
			    static_cast<Toshi::TGUITextureSection*>(fixture.Find("Title").GetParameter(0).GetTObject());
			return section ? section->GetName().GetCString().GetString(0) : "";
		};
		field->Update(PPropertyValue(1), false, false);
		CHECK(getPicture() == "Box");
		PPropertyValue value;
		value.SetBoolean(true);
		field->Update(value, false, false);
		CHECK(getPicture() == "facebuttonWu");
		value.SetBoolean(false);
		field->Update(value, false, false);
		CHECK(getPicture().empty());
	}

	TEST_CASE("two sides")
	{
		DialogFixture fixture;
		ShopDialog dialog;
		dialog.Create();
		const TGUIWidget& front = fixture.Find("FlipPanel_1");
		const TGUIWidget& back = fixture.Find("FlipPanel_2");
		CHECK(front.IsVisible());
		CHECK_FALSE(back.IsVisible());
		fixture.Press("FlipButton");
		CHECK_FALSE(front.IsVisible());
		CHECK(back.IsVisible());
		CHECK(dialog.ProcessCommand(AGUICommands::COMMAND_NEXT_PAGE, nullptr));
		CHECK(front.IsVisible());
		CHECK_FALSE(dialog.ProcessCommand(AGUICommands::COMMAND_CLOSE, nullptr));
	}

	TEST_CASE("the advisor")
	{
		DialogFixture fixture;
		ShopDialog dialog;
		dialog.Create();
		CHECK(dialog.GetVoice() == -1);
		fixture.m_pWindow->SetParameter(1, jpog::FindTextureSection(Name("facebuttonWu")));
		dialog.UpdateVoiceChoice();
		CHECK(dialog.GetVoice() == 2);
		fixture.m_pWindow->SetParameter(1, jpog::FindTextureSection(Name("Box")));
		dialog.UpdateVoiceChoice();
		CHECK(dialog.GetVoice() == -1);
	}

	TEST_CASE("the state shows its dialog")
	{
		DialogFixture fixture;
		ShopDialog dialog;
		dialog.Create();
		g_oStates.getGameDialog = [&](const TClass* dialogClass)
		{
			CHECK(dialogClass == &ShopDialog::m_sClass);
			return &dialog;
		};
		auto* state = new AModalDialogState(&ShopDialog::m_sClass);
		fixture.m_oStates->TransferControl(state);
		CHECK(g_oStates.gameDialogs == std::vector<AGameDialog*>{&dialog});
		CHECK(state->GetHUDState().GetHUD() == AGUIGameHUD::HUD_NONE);
		CHECK(jpog::HudView{state->GetHUDState()}.GetCommand(0) == AGUICommands::COMMAND_CLOSE);
		CHECK(fixture.m_pWindow->IsFocused());
		CHECK(state->ProcessCommand(AGUICommands::COMMAND_NEXT_PAGE, nullptr)); // the dialog's
		CHECK(fixture.Find("FlipPanel_2").IsVisible());
		CHECK(AModalDialogState::m_sClass.CreateObject() == nullptr);
		state->RemoveSelf();
		CHECK(g_oStates.gameDialogs.empty());
	}
}
