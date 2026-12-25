#include "game/AGUISystem.h"
#include "game/AHelpMessageHudElement.h"
#include "game/APopupHudElement.h"
#include "game/GuiSystem.h"
#include "toshi/gui/TGUITextureSection.h"

#include <doctest/doctest.h>
#include <vector>

using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using jpog::test::Name;
using Toshi::TClass;
using Toshi::TGUIRectangle;
using Toshi::TGUIWidget;

namespace
{

// A part of the HUD that is only a rectangle.
class BoxElement : public AHudElement
{
public:
	int GetWidth() const override { return m_oPlace.iWidth; }
	int GetHeight() const override { return m_oPlace.iHeight; }
	void GetPosition(int& x, int& y) const override
	{
		x = m_oPlace.iX;
		y = m_oPlace.iY;
	}
	void GetBBox(TGUIRectangle& rectangle) const override { rectangle = m_oPlace; }
	void SetPosition(int x, int y) override
	{
		m_oPlace.iX = x;
		m_oPlace.iY = y;
	}
	void SetSize(int width, int height) override
	{
		m_oPlace.iWidth = width;
		m_oPlace.iHeight = height;
	}
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override { m_uiComponents = components; }

	void SetPlace(int x, int y, int width, int height)
	{
		SetPosition(x, y);
		SetSize(width, height);
	}
	void CheckPlace(int x, int y, int width, int height) const
	{
		CHECK(m_oPlace.iX == x);
		CHECK(m_oPlace.iY == y);
		CHECK(m_oPlace.iWidth == width);
		CHECK(m_oPlace.iHeight == height);
	}

	unsigned int m_uiComponents = ~0u;
	std::vector<bool> m_aShown;
	int m_iUpdates = 0;
	int m_iAestheticUpdates = 0;

protected:
	void Imp_Update(float) override { ++m_iUpdates; }
	void Imp_UpdateAesthetics(float) override { ++m_iAestheticUpdates; }
	void OnChangeVisibility(bool isShown) override { m_aShown.push_back(isShown); }
	void EnableInput(bool) override {}

private:
	TGUIRectangle m_oPlace;
};

TGUIRectangle Rectangle(int x, int y, int width, int height)
{
	TGUIRectangle rectangle;
	rectangle.iX = x;
	rectangle.iY = y;
	rectangle.iWidth = width;
	rectangle.iHeight = height;
	return rectangle;
}

int s_iDialogs = 0; // that exist

class CountedDialog : public AGameDialog
{
public:
	CountedDialog(const char* name, AGUISystem::DialogLocation location)
	    : AGameDialog(name, location, AGUIGameHUD::HUD_NONE)
	{
		++s_iDialogs;
	}
	~CountedDialog() override { --s_iDialogs; }

	TClass& GetClass() const override { return m_sClass; }
	static TClass m_sClass;

	bool OnUpdate(float deltaTime) override
	{
		m_aUpdates.push_back(deltaTime);
		return AGameDialog::OnUpdate(deltaTime);
	}

	std::vector<float> m_aUpdates;

private:
	static Toshi::TObject* TSTDCALL CreateObject() { return new CountedDialog("First", AGUISystem::DIALOG_CENTER); }
};
TClass CountedDialog::m_sClass("CountedDialog", &AGameDialog::m_sClass, CreateObject, nullptr, nullptr, nullptr,
                               0x10000);

void CheckPlace(TGUIWidget& widget, int x, int y, int width, int height)
{
	CHECK(widget.GetXPos() == x);
	CHECK(widget.GetYPos() == y);
	CHECK(widget.GetWidth() == width);
	CHECK(widget.GetHeight() == height);
}

} // namespace

TEST_SUITE("AGUISystem")
{
	TEST_CASE("sets up the menus and the dialogs of the HUD")
	{
		GuiSystem fixture;
		AGUISystem& system = fixture.GetSystem();
		CHECK(AGUISystem::GetGUISystem() == &system);
		for (const auto menu : {AGUISystem::MENU_START, AGUISystem::MENU_PARK_MANAGER})
		{
			REQUIRE(system.GetMenu(menu) != nullptr);
			CHECK(system.FindMenu(menu) == system.GetMenu(menu));
		}
		CHECK(system.GetMenu(AGUISystem::MENU_START)->GetCommand() == Name("Start"));
		CHECK(system.GetMenu(AGUISystem::MENU_START)->GetStyle() != system.GetListMenuStyle());
		CHECK(system.GetDiscMenuStyle() != system.GetDiscMenuStyleNoIcon());

		TGUIWidget* back = system.GetHUDDialog(AGUISystem::HUD_BACK);
		REQUIRE(back != nullptr);
		CHECK(back->GetXPos() == 12);
		CHECK(back->GetYPos() == 480 - back->GetHeight() - 12);
		CHECK_FALSE(GuiSystem::IsVisible(*back));
		CHECK(system.GetMenu()->GetScreenMarginBottom() == 480 - back->GetYPos() + 8);
		CHECK(system.GetHUDDialog(AGUISystem::HUD_ERROR_MESSAGE) != nullptr);
		CHECK(system.GetHUDDialog(AGUIGameHUD::HUD_PARK) == nullptr);
	}

	TEST_CASE("prefers the dialogs for Windows")
	{
		GuiSystem fixture;
		CHECK(fixture.GetSystem().GetSkuDialog("Plain")->GetName() == Name("Plain"));
		CHECK(fixture.GetSystem().GetSkuDialog("Skinned")->GetName() == Name("Skinned_WIN"));
		CHECK(fixture.GetSystem().GetSkuDialog("Nothing") == nullptr);
	}

	TEST_CASE("places parts of the HUD")
	{
		GuiSystem fixture;
		AGUISystem& system = fixture.GetSystem();
		BoxElement box;
		// The gap counts once before the element and twice after it.
		box.SetPlace(1, 2, 30, 40);
		system.PositionHudElement(&box, AGUISystem::BETWEEN_HORIZONTALLY, 5, Rectangle(10, 0, 20, 9),
		                          Rectangle(100, 0, 20, 9));
		box.CheckPlace(35, 2, 60, 40);
		box.SetPlace(1, 2, 30, 40);
		system.PositionHudElement(&box, AGUISystem::BETWEEN_VERTICALLY, 5, Rectangle(0, 10, 9, 20),
		                          Rectangle(0, 100, 9, 20));
		box.CheckPlace(1, 35, 30, 60);

		const TGUIRectangle other = Rectangle(100, 200, 50, 60);
		const auto place = [&](auto position)
		{
			box.SetPlace(1, 2, 30, 40);
			system.PositionHudElement(&box, position, 5, other);
		};
		place(AGUISystem::RELATIVE_LEFT);
		box.CheckPlace(65, 2, 30, 40);
		place(AGUISystem::RELATIVE_RIGHT);
		box.CheckPlace(155, 2, 30, 40);
		place(AGUISystem::RELATIVE_ABOVE);
		box.CheckPlace(1, 155, 30, 40);
		place(AGUISystem::RELATIVE_BELOW);
		box.CheckPlace(1, 265, 30, 40);

		system.PositionHudElement(&box, AGUISystem::ABSOLUTE_TOP_LEFT);
		box.CheckPlace(0, 0, 30, 40);
		system.PositionHudElement(&box, AGUISystem::ABSOLUTE_TOP_RIGHT);
		box.CheckPlace(610, 0, 30, 40);
		system.PositionHudElement(&box, AGUISystem::ABSOLUTE_BOTTOM_LEFT);
		box.CheckPlace(0, 440, 30, 40);
		system.PositionHudElement(&box, AGUISystem::ABSOLUTE_BOTTOM_RIGHT);
		box.CheckPlace(610, 440, 30, 40);
	}

	TEST_CASE("an element is shown while it is visible and enabled")
	{
		BoxElement box;
		box.Update(0.1f);
		CHECK(box.m_iUpdates == 1);
		CHECK(box.m_iAestheticUpdates == 0);
		box.SetVisible(true);
		box.SetVisible(true);
		box.SetEnabled(false);
		box.SetVisible(false);
		box.SetEnabled(true);
		CHECK(box.m_aShown == std::vector<bool>{true, false});
		box.SetVisible(true);
		box.Update(0.1f);
		CHECK(box.m_iAestheticUpdates == 1);
	}

	TEST_CASE("shows the parts that the state has")
	{
		GuiSystem fixture;
		AGUISystem& system = fixture.GetSystem();
		auto* box = new BoxElement();
		fixture.m_pState->GetHUDState().SetHUD(static_cast<AGUIGameHUD::HUDComponents>(0x82));
		system.AddHudElement(box);
		CHECK(box->m_uiComponents == 0x82);
		CHECK(system.FindHudElement(&AHudElement::m_sClass) == box);
		CHECK(system.FindHudElement(&AHelpMessageHudElement::m_sClass) == nullptr);
		TGUIWidget& error = *system.GetHUDDialog(AGUISystem::HUD_ERROR_MESSAGE);
		CHECK_FALSE(GuiSystem::IsVisible(error));
		system.UpdateHUDComponents();
		CHECK(GuiSystem::IsVisible(error));

		// Without the HUD there are none, once the fade is over.
		CHECK(system.IsHUDVisible());
		system.SetHUDVisible(false);
		CHECK_FALSE(system.IsHUDVisible());
		CHECK(box->m_uiComponents == 0x82);
		const int movies = g_oStates.movieRenders;
		// The fade begins and ends with the same picture, so there is nothing to see of it.
		const std::string picture = fixture.m_oGui.Paint(0.0f);
		CHECK(picture.find(" modulate ffffffff\n") != std::string::npos);
		CHECK(picture.find(" end of modulate\n") != std::string::npos);
		CHECK(g_oStates.movieRenders == movies + 1);
		CHECK(box->m_uiComponents == 0);
		CHECK_FALSE(GuiSystem::IsVisible(error));
		CHECK(fixture.m_oGui.Paint(0.0f).find("modulate") == std::string::npos);

		system.SetHUDVisible(true);
		CHECK(system.IsHUDVisible());
		CHECK(box->m_uiComponents == 0x82);
		CHECK(fixture.m_oGui.Paint(0.0f).find(" modulate 00ffffff\n") != std::string::npos);
		CHECK(system.IsHUDVisible());
		system.RemoveHudElement(box);
		CHECK(system.FindHudElement(&AHudElement::m_sClass) == nullptr);
		delete box;
	}

	TEST_CASE("hints and messages")
	{
		GuiSystem fixture;
		AGUISystem& system = fixture.GetSystem();
		auto* help = new AHelpMessageHudElement();
		help->Init();
		AGUIGameHUD& hud = fixture.m_pState->GetHUDState();
		hud.SetHUD(static_cast<AGUIGameHUD::HUDComponents>(2));
		system.AddHudElement(help);
		TGUIWidget& message = *help->GetWidget()->FindNamedChild("Message");
		CHECK_FALSE(help->IsShown());
		CHECK(help->GetWidth() == 640 - 8);

		hud.SetHintMessage(GuiSystem::Text("Build"), 0.0f);
		system.UpdateHintMessage();
		CHECK(help->IsShown());
		CHECK(GuiSystem::GetText(message) == "Build");
		CHECK(help->GetWidget()->GetYPos() == 480 - help->GetHeight() - 12);

		system.LockHintMessage(GuiSystem::Text("Wait"));
		system.UpdateHintMessage();
		CHECK(GuiSystem::GetText(message) == "Wait");
		system.UnlockHintMessage();
		CHECK_FALSE(help->IsShown());
		system.LockHintMessage();
		CHECK(GuiSystem::GetText(message) == "Build");
		system.UnlockHintMessage();

		TGUIWidget& status = fixture.m_pAccess->GetStatusDialog();
		CHECK_FALSE(GuiSystem::IsVisible(status));
		hud.SetStatusMessage(GuiSystem::Text("Loading"));
		system.UpdateHintMessage();
		CHECK(GuiSystem::IsVisible(status));
		CHECK(GuiSystem::GetText(*status.FindNamedChild("Message")) == "Loading");
		CHECK(status.GetXPos() == (640 - status.GetWidth()) / 2);
		hud.SetStatusMessage(Toshi::TLString());
		system.UpdateHintMessage();
		CHECK_FALSE(GuiSystem::IsVisible(status));

		system.SetFeatureNAMessage(Toshi::TWString("Safari"));
		CHECK(GuiSystem::GetText(*system.GetHUDDialog(AGUISystem::HUD_ERROR_MESSAGE)->FindNamedChild("Message")) ==
		      "This Feature Is Not Available [Safari]");
	}

	TEST_CASE("a pop-up goes after its time")
	{
		class Popup : public APopupHudElement
		{
		public:
			Popup() : APopupHudElement("DefaultPopupHUD", static_cast<ASound::SFXID>(7)) {}
			void Trigger() override { OnTrigger(1.0f); }
			using APopupHudElement::OnTrigger;
			using APopupHudElement::SetDefaultPopupFace;
		};
		GuiSystem fixture;
		auto* popup = new Popup();
		CHECK(popup->Init());
		fixture.m_pState->GetHUDState().SetHUD(static_cast<AGUIGameHUD::HUDComponents>(1));
		fixture.GetSystem().AddHudElement(popup);
		CHECK(popup->GetWidget()->GetXPos() == 640 - popup->GetWidth());
		CHECK(popup->GetWidget()->GetYPos() == 40);
		CHECK_FALSE(popup->IsShown());

		popup->Trigger();
		CHECK(popup->IsShown());
		CHECK(GuiSystem::IsVisible(*popup->GetWidget()));
		popup->Update(0.75f);
		CHECK(popup->IsShown());
		popup->Update(0.25f);
		CHECK_FALSE(popup->IsShown());
		CHECK_FALSE(GuiSystem::IsVisible(*popup->GetWidget()));

		popup->OnTrigger(10.0f);
		popup->ForceStopTrigger();
		CHECK_FALSE(popup->IsShown());
		popup->SetDefaultPopupFace(Name("Face"));
		CHECK(popup->GetWidget()->FindNamedChild("PopupFace")->GetParameter(0).GetTObject() ==
		      fixture.m_oGui.m_pInterface->FindTextureSection(Name("Face")));
	}

	TEST_CASE("only the last dialog is visible, unless that is a pop-up")
	{
		GuiSystem fixture;
		AGUISystem& system = fixture.GetSystem();
		CountedDialog first("First", AGUISystem::DIALOG_LARGE);
		CountedDialog second("Second", AGUISystem::DIALOG_RIGHT);
		CountedDialog popup("Third", AGUISystem::DIALOG_POPUP);
		for (CountedDialog* dialog : {&first, &second, &popup})
		{
			REQUIRE(dialog->Create());
			CHECK(system.ActivateDialog(dialog, dialog->GetLocation()));
			CHECK(system.ActivateDialog(dialog, dialog->GetLocation())); // it is there already
		}
		CHECK(fixture.m_pAccess->CountDialogs() == 3);
		CHECK_FALSE(GuiSystem::IsVisible(*first.GetGUIDialog()));
		CHECK(GuiSystem::IsVisible(*second.GetGUIDialog()));
		CHECK(GuiSystem::IsVisible(*popup.GetGUIDialog()));
		CheckPlace(*first.GetGUIDialog(), 48, 36, 544, 408);
		CheckPlace(*second.GetGUIDialog(), 368, 92, 272, 295);

		CHECK(system.DeactivateDialog(&second));
		CHECK(GuiSystem::IsVisible(*popup.GetGUIDialog()));
		CHECK(system.DeactivateDialog(&popup));
		CHECK(GuiSystem::IsVisible(*first.GetGUIDialog()));
		CHECK(system.DeactivateDialog(&first));
		CHECK(system.DeactivateDialog(&first));
		CHECK(first.GetGUIDialog()->GetParentWidget() == nullptr);

		system.ActivateDialog(&first, AGUISystem::DIALOG_CENTER);
		CheckPlace(*first.GetGUIDialog(), 48, 92, 544, 295);
		system.DeactivateDialog(&first);
		system.ActivateDialog(&first, AGUISystem::DIALOG_SCREEN);
		CheckPlace(*first.GetGUIDialog(), 0, 0, 640, 480);
		system.DeactivateDialog(&first);
	}

	TEST_CASE("updates dialogs five times a second")
	{
		GuiSystem fixture;
		AGUISystem& system = fixture.GetSystem();
		CountedDialog dialog("First", AGUISystem::DIALOG_CENTER);
		REQUIRE(dialog.Create());
		system.ActivateDialog(&dialog, AGUISystem::DIALOG_CENTER);
		system.OnUpdate(1.0f); // the time left is from before
		dialog.m_aUpdates.clear();
		system.OnUpdate(0.15f);
		system.OnUpdate(0.0f);
		CHECK(dialog.m_aUpdates.empty());
		system.OnUpdate(0.125f);
		CHECK(dialog.m_aUpdates == std::vector<float>{0.125f});
		system.DeactivateDialog(&dialog);
	}

	TEST_CASE("keeps dialogs")
	{
		GuiSystem fixture;
		AGUISystem& system = fixture.GetSystem();
		const int before = s_iDialogs;
		AGameDialog* dialog = system.GetCachedGameDialog(&CountedDialog::m_sClass);
		REQUIRE(dialog != nullptr);
		CHECK(dialog->GetGUIDialog() != nullptr);
		CHECK(system.GetCachedGameDialog(&CountedDialog::m_sClass) == dialog);
		CHECK(s_iDialogs == before + 1);
		system.FlushDialogCaches();
		CHECK(s_iDialogs == before);
	}

	TEST_CASE("features enable the items of the menus")
	{
		GuiSystem fixture;
		AGUISystem& system = fixture.GetSystem();
		AGUIMenuItem* fence = system.GetMenu()->FindItemByCommand(Name("Fence"), true);
		REQUIRE(fence != nullptr);
		system.OnActivate();
		AFeatureInfo& features = jpog::GetFeatureInfo();
		features.SetFeatureAllowed(Name("Fence"), false);
		CHECK((fence->GetState() & TGUIWidget::STATE_ENABLED) == 0);
		features.SetFeatureAvailable(Name("Fence"), false);
		features.SetFeatureAllowed(Name("Fence"), true);
		CHECK((fence->GetState() & TGUIWidget::STATE_ENABLED) == 0);
		features.SetFeatureAvailable(Name("Fence"), true);
		CHECK((fence->GetState() & TGUIWidget::STATE_ENABLED) != 0);
		features.SetFeatureAllowed(Name("Nothing"), false);
		features.ClearAll();
	}
}
