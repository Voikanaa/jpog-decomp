#include "game/ACreditsState.h"
#include "game/AFrontEndOptionsState.h"
#include "game/AInputMap.h"
#include "game/AMessagePopupState.h"
#include "game/AMusicManager.h"
#include "game/AOptionLogic.h"
#include "game/AWindowsControlsOptionsDialog.h"
#include "game/AWindowsOptionsDialog.h"
#include "game/AWindowsScreenResDialog.h"
#include "game/AWindowsSoundOptionsDialog.h"
#include "game/AWindowsVideoOptionsDialog.h"
#include "game/OptionsDialogs.h"
#include "game/SwitchShaders.h"
#include "game/TestFmod.h"
#include "pguicore/PGUIRowData.h"
#include "render/FakeAdapter.h"

using jpog::test::g_oStates;
using Toshi::TInputInterface;
using Commands = AGUICommands;

namespace
{

constexpr const char* OPTIONS = "AWindowsOptionsDialog";
constexpr const char* SOUND = "AWindowsSoundOptionsDialog";
constexpr const char* VIDEO = "AWindowsVideoOptionsDialog";
constexpr const char* SIZE = "AWindowsScreenResDialog";
constexpr const char* CONTROLS = "AWindowsControlsOptionsDialog";

PGUIItemData* First(PGUIListBox& list)
{
	return list.GetItemData()->Begin();
}

PGUIItemData* Last(PGUIListBox& list)
{
	return list.GetItemData()->Last();
}

struct OptionsFixture : jpog::test::OptionsGui
{
	void Open(const Toshi::TClass& dialog) { m_pState->TransferControl(new AFrontEndOptionsState(&dialog)); }
	// The message that the change needs a restart.
	void CloseMessage()
	{
		REQUIRE(GetState().IsA(AMessagePopupState::m_sClass));
		GetState().RemoveSelf();
	}
	AInputMap& GetMap() const { return m_pStates->m_oKeys.m_oMap; }
	int GetKey(const char* name) const { return GetMap().FindDoodad(jpog::test::Pooled(name)); }
	AOptions& GetOptions() const { return m_pStates->m_oKeys.m_oOptions; }

	AMusicManager music;
};

struct VideoFixture
{
	VideoFixture()
	{
		jpog::test::UseSwitchShaders();
		REQUIRE(renderer.CreateSystemResources());
	}

	jpog::test::FakeRenderer renderer;
	OptionsFixture gui;
};

} // namespace

TEST_SUITE("options dialogs")
{
	TEST_CASE_FIXTURE(OptionsFixture, "the buttons open the other dialogs")
	{
		Open(AWindowsOptionsDialog::m_sClass);
		ARootState* options = &GetState();
		CHECK(IsVisible(*GetSystem().GetSkuDialog(OPTIONS)));
		CHECK(std::string(jpog::HudView{options->GetHUDState()}.GetBackgroundMatLib().GetString(0)) ==
		      "Data/Matlibs/bkg_option.tml");
		Press(OPTIONS, "Sound");
		CHECK(GetState().IsA(AFrontEndOptionsState::m_sClass));
		CHECK(IsVisible(*GetSystem().GetSkuDialog(SOUND)));
		GetState().RemoveSelf();
		CHECK(&GetState() == options);
		Press(OPTIONS, "Controls");
		CHECK(IsVisible(*GetSystem().GetSkuDialog(CONTROLS)));
		GetState().RemoveSelf();
		Press(OPTIONS, "Credits");
		CHECK(GetState().IsA(ACreditsState::m_sClass));
		GetState().RemoveSelf();
		g_oStates.isMovieVisible = false;
		options->RemoveSelf();
		CHECK(g_oStates.isMovieVisible);

		// In a park there is no picture.
		m_pState->TransferControl(new AModalDialogState(&AWindowsOptionsDialog::m_sClass));
		Press(OPTIONS, "Sound");
		CHECK_FALSE(GetState().IsA(AFrontEndOptionsState::m_sClass));
		CHECK(IsVisible(*GetSystem().GetSkuDialog(SOUND)));
	}

	TEST_CASE_FIXTURE(OptionsFixture, "volumes")
	{
		ASoundManager::SetSFXVolume(0.25f);
		music.SetMasterVolume(0.5f);
		Open(AWindowsSoundOptionsDialog::m_sClass);
		CHECK(Find<PGUISliderBar>(SOUND, "MusicVolume").GetCurrentValue() == 0.5f);
		CHECK(Find<PGUISliderBar>(SOUND, "SFXVolume").GetCurrentValue() == 0.25f);
		Move(SOUND, "MusicVolume", 0.75f);
		CHECK(music.GetMasterVolume() == 0.75f);
		float volume = 0.0f;
		GetOptions().GetOption("MusicVolume", volume);
		CHECK(volume == 0.75f);
		Move(SOUND, "SFXVolume", 1.0f);
		CHECK(ASoundManager::GetSFXVolume() == 1.0f);
		GetOptions().GetOption("SFXVolume", volume);
		CHECK(volume == 1.0f);
		Move(SOUND, "AmbientVolume", 0.125f);
		CHECK(ASoundManager::GetAmbientVolume() == 0.125f);
		CHECK(jpog::test::g_aChannels.empty());
		Move(SOUND, "VoiceVolume", 0.625f);
		CHECK(ASoundManager::GetVoiceVolume() == 0.625f);
		REQUIRE(jpog::test::g_aChannels.size() == 1);
		CHECK(jpog::test::g_aChannels.begin()->second.sound == 0x1E4);

		Find<PGUIButton>(SOUND, "AmbientVolumeLabel").RequestFocus();
		CHECK(Find<PGUISliderBar>(SOUND, "AmbientVolume").IsState(Toshi::TGUIWidget::STATE_FOCUSED));
		CHECK(jpog::test::g_aChannels.empty());
		ASoundManager::SetAmbientVolume(1.0f);
		ASoundManager::SetVoiceVolume(0.5f);
	}

	TEST_CASE_FIXTURE(OptionsFixture, "a change of the sound card's use needs a restart")
	{
		Open(AWindowsSoundOptionsDialog::m_sClass);
		auto& list = Find<PGUIListBox>(SOUND, "HardwareList");
		PGUIItemData* hardware = list.GetSelectedItem();
		PGUIItemData* software = Last(list);
		REQUIRE(hardware != software);
		CHECK(GetState().IsA(AFrontEndOptionsState::m_sClass));
		list.SelectItem(software);
		CHECK_FALSE(ASoundManager::IsHardwareMode());
		CloseMessage();
	}

	TEST_CASE_FIXTURE(VideoFixture, "the picture's quality")
	{
		AOptionLogic options;
		options.SetOption(AOptionLogic::OPTION_EFFECTS, AOptionLogic::LMH_MEDIUM);
		options.SetOption(AOptionLogic::OPTION_DRAWDISTANCE, AOptionLogic::LMH_HIGH);
		gui.Open(AWindowsVideoOptionsDialog::m_sClass);
		CHECK(g_oStates.graphicsOptions == "read ");
		auto& effects = gui.Find<PGUIListBox>(VIDEO, "Effects");
		auto& distance = gui.Find<PGUIListBox>(VIDEO, "DrawDistance");
		CHECK(effects.GetItemData()->Count() == 3);
		CHECK(gui.Find<PGUIListBox>(VIDEO, "Grass").GetItemData()->Count() == 2);
		CHECK(distance.GetSelectedItem() == Last(distance));
		CHECK(effects.GetSelectedItem() != First(effects));

		AOptionLogic::LMH quality = AOptionLogic::LMH_HIGH;
		effects.SelectItem(First(effects));
		options.GetOption(AOptionLogic::OPTION_EFFECTS, quality);
		CHECK(quality == AOptionLogic::LMH_LOW);
		CHECK(g_oStates.graphicsOptions == "read ");
		distance.SelectItem(First(distance));
		CHECK(g_oStates.graphicsOptions == "read written reset ");
		gui.Move(VIDEO, "Gamma", 0.25f);
		float gamma = 0.0f;
		options.GetOption(AOptionLogic::OPTION_GAMMA, gamma);
		CHECK(gamma == 0.25f);

		gui.Press(VIDEO, "Cancel");
		CHECK(&gui.GetState() == gui.m_pState);
		options.GetOption(AOptionLogic::OPTION_EFFECTS, quality);
		CHECK(quality == AOptionLogic::LMH_MEDIUM);
		options.GetOption(AOptionLogic::OPTION_DRAWDISTANCE, quality);
		CHECK(quality == AOptionLogic::LMH_HIGH);
		CHECK(g_oStates.graphicsOptions == "read written reset written reset ");

		gui.Open(AWindowsVideoOptionsDialog::m_sClass);
		effects.SelectItem(First(effects));
		gui.Press(VIDEO, "AcceptChanges");
		CHECK(&gui.GetState() == gui.m_pState);
		options.GetOption(AOptionLogic::OPTION_EFFECTS, quality);
		CHECK(quality == AOptionLogic::LMH_LOW);
		options.SetOption(AOptionLogic::OPTION_EFFECTS, AOptionLogic::LMH_HIGH);
	}

	TEST_CASE_FIXTURE(VideoFixture, "the picture's size")
	{
		renderer.GetAdapterList()->InsertTail(new jpog::test::FakeAdapter());
		AOptionLogic options;
		options.EnumerateModes();
		gui.Open(AWindowsVideoOptionsDialog::m_sClass);
		gui.Press(VIDEO, "ScreenResolution");
		gui.CloseMessage();
		CHECK(gui.IsVisible(*gui.GetSystem().GetSkuDialog(SIZE)));
		auto& modes = gui.Find<PGUIListBox>(SIZE, "ModeList");
		REQUIRE(modes.GetItemData()->Count() == options.GetEnumeratedModeCount());
		modes.SelectItem(Last(modes));
		gui.Press(SIZE, "AcceptChanges");
		CHECK(gui.GetSystem().GetSkuDialog(SIZE)->GetParentWidget() == nullptr);
		AOptionLogic::AScreenRes size = {};
		options.GetOption(AOptionLogic::OPTION_SCREENRES, size);
		CHECK(size.uiWidth == 1024);
		CHECK(size.uiHeight == 768);
		CHECK(size.uiColourDepth == 32);

		gui.Press(VIDEO, "ScreenResolution"); // the message comes only once
		CHECK(gui.IsVisible(*gui.GetSystem().GetSkuDialog(SIZE)));
		CHECK(modes.GetSelectedItem() == Last(modes));
		modes.SelectItem(First(modes));
		gui.Press(SIZE, "Cancel");
		options.GetOption(AOptionLogic::OPTION_SCREENRES, size);
		CHECK(size.uiWidth == 1024);
	}

	TEST_CASE_FIXTURE(OptionsFixture, "keys")
	{
		AInputMap& map = GetMap();
		const auto add = [&](Commands::eSimJPCommandEnum command, const char* key)
		{ map.AddInputMapping(command, GetKey(key), TInputInterface::EVENT_BUTTON_DOWN); };
		add(Commands::COMMAND_UP, "KEY_W");
		add(Commands::COMMAND_UP, "KEY_UP");
		add(Commands::COMMAND_DOWN, "KEY_S");
		add(Commands::COMMAND_BACK, "KEY_ESCAPE");
		Open(AWindowsControlsOptionsDialog::m_sClass);
		auto& table = Find<PGUITableBox>(CONTROLS, "BindingTable");
		CHECK(table.GetItemData()->Count() == 35);
		CHECK(table.IsState(PGUITableBox::STATE_SCROLLABLE_FORWARD)); // it has placed the rows
		PGUIRowData* up = table.GetItemData()->Begin()->Next()->Next();
		PGUIRowData* down = up->Next();

		const auto choose = [&](PGUIRowData* selected, int column, int action)
		{
			table.SelectItem(selected);
			Toshi::PGUIRowSelectEvent event = {selected, column, action};
			table.GetRowSelectEmitter()->Throw(&event);
		};
		const auto press = [&](const char* key, TInputInterface::EventType type)
		{
			const TInputInterface::InputEvent event(nullptr, GetKey(key), type);
			return GetState().ProcessInput(&event, &map);
		};
		constexpr unsigned int WAITING = 0x40;
		choose(down, 0, 0); // the name
		CHECK((down->GetState(1) & WAITING) == 0);
		choose(down, -1, 2); // the free one
		CHECK((down->GetState(2) & WAITING) != 0);
		CHECK(press("KEY_W", TInputInterface::EVENT_BUTTON_DOWN)); // from "Up"
		CHECK((down->GetState(2) & WAITING) == 0);
		choose(up, 1, 0);
		CHECK((up->GetState(1) & WAITING) != 0);
		CHECK(press("KEY_ESCAPE", TInputInterface::EVENT_BUTTON_DOWN)); // changes nothing
		CHECK((up->GetState(1) & WAITING) == 0);

		Find<PGUIToggleButton>(CONTROLS, "InvertMouse").SetToggled(true);
		Find<PGUIToggleButton>(CONTROLS, "EdgeScroll").SetToggled(false);
		Find<PGUISliderBar>(CONTROLS, "MouseSensitivity").SetCurrentValue(9.0f);
		Press(CONTROLS, "AcceptChanges");
		CHECK(&GetState() == m_pState);
		CHECK(table.GetItemData()->Count() == 0);
		CHECK(map.IsInput(GetKey("KEY_W"), Commands::COMMAND_DOWN));
		CHECK(map.IsInput(GetKey("KEY_S"), Commands::COMMAND_DOWN));
		CHECK_FALSE(map.IsInput(GetKey("KEY_W"), Commands::COMMAND_UP));
		CHECK(map.IsInput(GetKey("KEY_UP"), Commands::COMMAND_UP));
		CHECK(map.IsFlagSet(AInputMap::FLAG_INVERT_MOUSE_FP));
		CHECK_FALSE(map.IsFlagSet(AInputMap::FLAG_EDGE_SCROLL));
		CHECK(map.GetProperty(AInputMap::PROPERTY_MOUSE_SENSITIVITY_FP).GetFloat() == 4.0f);
	}
}
