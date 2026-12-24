#include "gui/GuiStandIns.h"
#include "render/GameFiles.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUIWindow.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

using namespace jpog::test;
using namespace Toshi;

namespace
{

TPCString Name(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

// The GUI's own widgets and windows can't be created: those of the game are in PGUICore.dll.
template <class Base> class TestClass : public Base
{
public:
	TestClass() { this->m_pWidgetInfo = &GetInfo(); }

	TClass& GetClass() const override { return m_sClass; }
	TGUIWidget* Clone() const override { return new TestClass(*this); }
	bool AcceptsFocus() const override { return true; }
	void Layout(short width, short height) override
	{
		if (this->GetStyle() != nullptr)
			this->SetComponentBBox(0, 0, 0, width, height);
		this->LayoutChildren(width, height);
	}

	static void Register()
	{
		TGUIWidgetInfo& info = GetInfo();
		if (info.IsConcrete())
			return;
		info.GetComponentNameSet().Push(Name("background"));
		info.SetWidgetName(Name(m_sClass.GetName()));
		info.SetWidgetLabel(Name(m_sClass.GetName()));
		info.SetProperties(Base::ms_oPropertySetOrdered);
		info.AddStateVars(Base::ms_widget_info->GetStateVarSet());
		info.SetConcrete(true);
		TGUIInterface::AddWidgetClass(info);
	}

	static TClass m_sClass;

private:
	TestClass(const TestClass& other) = default;

	static TGUIWidgetInfo& GetInfo()
	{
		static auto* s_info = new TGUIWidgetInfo(); // the list of classes needs it until the end
		return *s_info;
	}
	static TObject* TSTDCALL Create() { return new TestClass(); }
	static TObject* TSTDCALL CreateInPlace(void*) { return nullptr; } // not needed
	static void TSTDCALL DoNothing() {}
};

using TestWidget = TestClass<TGUIWidget>;
using TestWindow = TestClass<TGUIWindow>;

template <>
TClass TestWidget::m_sClass("TestWidget", &TGUIWidget::m_sClass, Create, CreateInPlace, DoNothing, DoNothing, 0x10000);
template <>
TClass TestWindow::m_sClass("TestWindow", &TGUIWindow::m_sClass, Create, CreateInPlace, DoNothing, DoNothing, 0x10000);

constexpr const char* GUI_FILE = R"([font]
type = TGUIFont;
name = Small;
height = 12;
spacing = 1;
texture["1"] = Letters;
glyph["A"] = {"A",Letters,8,9,10,11,0,0,0};

[texturesections]
Glow	Pictures	8	16	32	24	0	false	false	false;

[style]
type = TGUIStyle;
name = Glowing;
widget = TestWidget;
component[background] {
	state {
		component {
			type = TGUIIconComponent;
			element[icon] {
				colour = 0xFF804020u;
				fillx = none;
				filly = none;
				texture {
					name = Glow;
				}
			}
			function[alpha] {
				type = TGUISineFunction;
				frequency = 1f;
				phase = 0f;
				scale = 0.25f;
				offset = 0.5f;
			}
		}
	}
}

[dialog]
type = TestWindow;
placemode = managed;
sizemode_horiz = fixed;
sizemode_vert = fixed;
name = Dialog;
width = 200;
height = 100;
xpos = 10;
ypos = 20;
Visible = true;
widget {
	type = TestWidget;
	name = First;
	sizemode_horiz = fixed;
	sizemode_vert = fixed;
	width = 50;
	height = 40;
	xpos = 5;
	ypos = 6;
	style = Glowing;
	Visible = true;
}
widget {
	type = TestWidget;
	name = Second;
	sizemode_horiz = fixed;
	sizemode_vert = fixed;
	width = 60;
	height = 40;
	xpos = 70;
	ypos = 6;
	Visible = true;
}
focusmap {
	First[East] = Second;
	Second[West] = First;
}
stateslaves {
	First[Second] = {Selected};
}
default_focus = First;
)";

// The interface with a screen, and the file above loaded.
class Gui
{
public:
	explicit Gui(const TemporaryFolder& folder) : m_oFolder(folder), m_oFiles(folder.Get())
	{
		g_oGuiLog.clear();
		TGUIInterface::m_sClass.InitialiseStatic();
		TestWidget::Register();
		TestWindow::Register();
		m_pInterface = static_cast<TGUIInterface*>(TGUIInterface::m_sClass.CreateObject());
		m_pInterface->SetTextureFactory(&m_oTextures);
		m_pInterface->SetFontFactory(&m_oFonts);
		m_pInterface->SetSoundFactory(&m_oSounds);
		m_oErrors.Connect(m_pInterface->GetErrorEmitter(), this, OnError, 0);
		m_pInterface->Create();
		m_pScreen = new TGUIScreen();
		m_pScreen->SetSize(640, 480);
		m_pScreen->SetDisplayContext(&m_oDisplay);
		m_pScreen->SetAudioContext(&m_oAudio);
		m_pScreen->SetState(TGUIWidget::STATE_VISIBLE, true);
		m_pInterface->AddScreenInstance(m_pScreen);
	}
	~Gui()
	{
		m_oErrors.Disconnect();
		m_pShown = nullptr; // the screen only lets go of its widgets
		delete m_pInterface;
	}

	bool Load(const std::string& text)
	{
		std::ofstream(m_oFolder.Get() / "test.gui", std::ios::binary) << text;
		return m_pInterface->LoadDefinitionFile(TCString("local:test.gui"));
	}
	std::string Save()
	{
		if (!m_pInterface->SaveDefinitionFile(TCString("local:saved.gui")))
			return "";
		std::ifstream file(m_oFolder.Get() / "saved.gui", std::ios::binary);
		return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
	}
	// What is painted at the time.
	std::string Paint(float time)
	{
		g_oGuiLog.clear();
		m_oDisplay.SetCurrentTime(time);
		m_pScreen->RestartPaint();
		while (m_pScreen->IsPaintContinued())
			m_pScreen->ContinuePaint();
		return g_oGuiLog;
	}
	TestWindow* GetDialog() const
	{
		return static_cast<TestWindow*>(m_pInterface->FindTopLevelInstance(Name("Dialog"), 0));
	}

	// A copy of the dialog, on the screen.
	TGUIWidget* Show()
	{
		m_pShown.reset(GetDialog()->Clone());
		m_pScreen->AddWidget(m_pShown.get(), false);
		m_pShown->Layout(200, 100);
		return m_pShown.get();
	}

	const TemporaryFolder& m_oFolder;
	LocalFiles m_oFiles;
	TextureFactory m_oTextures;
	FontFactory m_oFonts;
	SoundFactory m_oSounds;
	AudioContext m_oAudio;
	DisplayContext m_oDisplay;
	TGUIInterface* m_pInterface;
	TGUIScreen* m_pScreen; // the interface owns it
	int m_iErrors = 0;
	std::string m_oLastError;

private:
	static bool TSTDCALL OnError(Gui* self, TGUIInterface*, TGUIInterface::RuntimeError* error)
	{
		++self->m_iErrors;
		self->m_oLastError = TCString(error->m_oMessage).GetString(0);
		return true;
	}

	TListener<Gui, TGUIInterface, TGUIInterface::RuntimeError> m_oErrors;
	std::unique_ptr<TGUIWidget> m_pShown;
};

} // namespace

TEST_SUITE("TGUIInterface")
{
	TEST_CASE("definition files")
	{
		const TemporaryFolder folder("jpog_gui_files");
		std::string saved;
		{
			Gui gui(folder);
			REQUIRE(gui.Load(GUI_FILE));
			CHECK(gui.m_iErrors == 0);
			CHECK(gui.m_pInterface->FindFont(Name("Small"))->GetFontHeight() == 12);
			CHECK(gui.m_pInterface->FindTextureSection(Name("Glow"))->GetWidth() == 32);
			CHECK(gui.m_pInterface->FindStyleInstance(Name("Glowing")) != nullptr);

			const TestWindow* dialog = gui.GetDialog();
			REQUIRE(dialog != nullptr);
			CHECK(dialog->GetXPos() == 10);
			CHECK(dialog->GetWidth() == 200);
			CHECK(dialog->GetChildCount() == 2);
			CHECK(dialog->GetDefaultFocus() == dialog->FindNamedChild(Name("First")));
			saved = gui.Save();
		}
		// Windows have the properties of all widgets.
		CHECK(saved.find("placemode = managed;") != std::string::npos);
		CHECK(saved.find("width = 200;") != std::string::npos);
		CHECK(saved.find("texture[\"1\"] = Letters;") != std::string::npos);
		CHECK(saved.find("First[Second] = {Selected};") != std::string::npos);
		CHECK(saved.find("First[East] = Second;") != std::string::npos);

		// A saved file gives the same again.
		Gui gui(folder);
		REQUIRE(gui.Load(saved));
		CHECK(gui.m_iErrors == 0);
		CHECK(gui.Save() == saved);
	}

	TEST_CASE("unknown names are errors")
	{
		const TemporaryFolder folder("jpog_gui_errors");
		Gui gui(folder);
		gui.Load("[dialog]\ntype = TestWindow;\nname = Dialog;\nfocusmap {\n\tNobody[East] = Dialog;\n}\n");
		CHECK(gui.m_iErrors == 1);
		CHECK(gui.m_oLastError.find("Nobody") != std::string::npos);
		CHECK(gui.GetDialog() != nullptr);
		CHECK_FALSE(gui.m_pInterface->LoadDefinitionFile(TCString("local:missing.gui")));
	}

	TEST_CASE("painting")
	{
		const TemporaryFolder folder("jpog_gui_painting");
		Gui gui(folder);
		REQUIRE(gui.Load(GUI_FILE));
		TGUIWidget* dialog = gui.Show();
		// Alphas of 0.5 and 0.75, times the colour's.
		CHECK(gui.Paint(0.0f).find(" picture Glow 7e7f3f1f ") != std::string::npos);
		CHECK(gui.Paint(0.5f).find(" picture Glow be7f3f1f ") != std::string::npos);
		dialog->SetVisible(false);
		CHECK(gui.Paint(0.0f).find("Glow") == std::string::npos);
	}

	TEST_CASE("focus and states")
	{
		const TemporaryFolder folder("jpog_gui_focus");
		Gui gui(folder);
		REQUIRE(gui.Load(GUI_FILE));
		TGUIWidget* dialog = gui.Show();
		TGUIWidget* first = dialog->FindNamedChild(Name("First"));
		TGUIWidget* second = dialog->FindNamedChild(Name("Second"));
		REQUIRE(first != nullptr);
		REQUIRE(second != nullptr);
		gui.m_pScreen->ChangeWidgetFocus(dialog, false);
		CHECK(gui.m_pScreen->GetFocusedWidget() == first);
		CHECK(gui.m_pScreen->MoveFocus(TGUIWidget::NEIGHBOUR_RIGHT));
		CHECK(gui.m_pScreen->GetFocusedWidget() == second);
		CHECK_FALSE(gui.m_pScreen->MoveFocus(TGUIWidget::NEIGHBOUR_RIGHT));
		CHECK(gui.m_pScreen->MoveFocus(TGUIWidget::NEIGHBOUR_LEFT));
		CHECK(gui.m_pScreen->GetFocusedWidget() == first);

		gui.m_pScreen->SetPointerPosition(10 + 30, 20 + 26);
		gui.m_pScreen->InvalidateWidgetUnderPointer();
		CHECK(gui.m_pScreen->GetWidgetUnderPointer() == first);
		gui.m_pScreen->SetPointerPosition(10 + 100, 20 + 26); // nothing is painted there
		gui.m_pScreen->InvalidateWidgetUnderPointer();
		CHECK(gui.m_pScreen->GetWidgetUnderPointer() != second);
	}

	TEST_CASE("state slaves")
	{
		const TemporaryFolder folder("jpog_gui_slaves");
		Gui gui(folder);
		REQUIRE(gui.Load(GUI_FILE));
		TGUIWidget* dialog = gui.GetDialog();
		dialog->FindNamedChild(Name("First"))->SetSelected(true);
		CHECK(dialog->FindNamedChild(Name("Second"))->IsSelected());

		// The original's copies have none.
		dialog->FindNamedChild(Name("First"))->SetSelected(false);
		const std::unique_ptr<TGUIWidget> copy(dialog->Clone());
		copy->FindNamedChild(Name("First"))->SetSelected(true);
		CHECK_FALSE(copy->FindNamedChild(Name("Second"))->IsSelected());
	}
}
