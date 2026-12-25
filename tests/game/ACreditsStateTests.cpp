#include "game/ACreditsState.h"
#include "game/AMusicManager.h"
#include "game/OptionsDialogs.h"
#include "game/TestFmod.h"

using jpog::test::g_oStream;
using Toshi::TGUIWidget;

namespace
{

constexpr const char* SHORT = "FrontEndCredits1";
constexpr const char* LONG = "FrontEndCredits2";

struct CreditsFixture : jpog::test::OptionsGui
{
	CreditsFixture()
	{
		std::ofstream(m_oFolder.Get() / "Data/Credits.ini")
		    << "Slide {\n Template = \"FrontEndCredits1\";\n Background = \"One.tml\";\n Person = \"Anna\";\n}\n"
		       "Slide {\n Template = \"FrontEndCredits2\";\n Background = \"Two.tml\";\n Title = $Menu_Start;\n"
		       " Person = \"Bert\";\n Person = \"Carl\";\n Title = $Menu_Fences;\n Person = \"Dora\";\n}\n";
		g_oStream = {};
		state = new ACreditsState(SHORT);
		m_pState->TransferControl(state);
	}

	TGUIWidget& Text(const char* dialog, const char* widget) const { return Find<TGUIWidget>(dialog, widget); }
	std::string GetBackground() const { return jpog::HudView{state->GetHUDState()}.GetBackgroundMatLib().GetString(0); }

	AMusicManager music;
	ACreditsState* state;
};

} // namespace

TEST_SUITE("ACreditsState")
{
	TEST_CASE_FIXTURE(CreditsFixture, "the slides follow each other")
	{
		PGUIDialog& first = *GetSystem().GetSkuDialog(SHORT);
		PGUIDialog& second = *GetSystem().GetSkuDialog(LONG);
		CHECK(IsVisible(first));
		CHECK_FALSE(IsVisible(*GetSystem().GetSkuDialog("AWindowsOptionsDialog")));
		CHECK(GetBackground() == "Data/Matlibs/bkg_JPLogo.tml");
		CHECK(first.GetXPos() == (m_oGui.m_pScreen->GetWidth() - first.GetWidth()) / 2);
		CHECK(first.GetYPos() <= m_oGui.m_pScreen->GetHeight() / 10);
		music.OnUpdate(0.0f);
		CHECK(music.GetCurrentTrack() == AMusic::MUSICID_WELCOME);

		CHECK(state->OnUpdate(1.0f));
		CHECK(GetBackground() == "One.tml");
		CHECK(IsVisible(Text(SHORT, "Person1")));
		CHECK(GetText(Text(SHORT, "Person1")) == "Anna");
		CHECK_FALSE(IsVisible(Text(SHORT, "Person2")));
		CHECK_FALSE(IsVisible(Text(SHORT, "Title1")));

		CHECK(state->OnUpdate(3.0f));
		CHECK(GetBackground() == "One.tml");
		CHECK(state->OnUpdate(1.0f));
		CHECK(GetBackground() == "Two.tml");
		CHECK(first.GetParentWidget() == nullptr);
		CHECK(IsVisible(second));
		// The second title follows an empty line, and its person stands next to it.
		CHECK(GetText(Text(LONG, "Title1")) == "Start");
		CHECK(GetText(Text(LONG, "Person1")) == "Bert");
		CHECK(GetText(Text(LONG, "Person2")) == "Carl");
		CHECK_FALSE(IsVisible(Text(LONG, "Title2")));
		CHECK(IsVisible(Text(LONG, "Title3")));
		CHECK(Text(LONG, "Title3").GetPlaceMode() == TGUIWidget::PLACE_MANAGED);
		CHECK(GetText(Text(LONG, "Title4")) == "Fences");
		CHECK_FALSE(IsVisible(Text(LONG, "Person3")));

		CHECK(state->OnUpdate(5.0f));
		CHECK(&GetState() == state);
		CHECK_FALSE(state->OnUpdate(0.5f));
		CHECK(&GetState() == m_pState);
		CHECK(second.GetParentWidget() == nullptr);
		CHECK(IsVisible(*GetSystem().GetSkuDialog("AWindowsOptionsDialog")));
		CHECK(music.GetCurrentTrack() == AMusic::MUSICID_NONE);
		CHECK(g_oStream.openStreams == 0);
	}

	TEST_CASE_FIXTURE(CreditsFixture, "without a file the credits end at once")
	{
		CHECK_FALSE(state->Load("Data/None.ini"));
		state->RemoveSelf();
		std::filesystem::remove(m_oFolder.Get() / "Data/Credits.ini");
		state = new ACreditsState(SHORT);
		m_pState->TransferControl(state);
		CHECK_FALSE(state->OnUpdate(0.0f));
		CHECK(&GetState() == m_pState);
	}
}
