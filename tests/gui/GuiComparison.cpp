// Loads the game's GUI files, then shows, lays out, paints and controls every dialog and logs what happens.
// GuiComparison.cmake runs it with the original TGuiInterface.dll and with ours: both logs must be the same.
//
//   gui_comparison <game folder> <name of the log file in the current folder>

#include "gui/GuiStandIns.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIMemory.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <windows.h>
#undef GetCurrentTime
#undef PlaySound

#include <algorithm>
#include <cstdio>
#include <float.h>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

class Device : public TInputDevice
{
public:
	bool Acquire() override { return true; }
	bool Unacquire() override { return true; }
	void Release() override {}
	void Update(float) override {}
	int ProcessEvents(InputEmitter&, float) override { return 0; }
	int GetButtonCount() override { return 0; }
	int GetAxisCount() override { return 0; }
	bool GetDoodadProperties(int, DoodadProperties&) const override { return false; }
	bool StartRepeat(int doodad, float delay, float interval) override
	{
		Log("repeat %x %a %a\n", doodad, delay, interval);
		return true;
	}
	bool IsDown(int) const override { return false; }
	int GetAxisInt(int, int) const override { return 0; }
	float GetAxisFloat(int, int) const override { return 0.0f; }
};

using Widgets = std::vector<TGUIWidget*>;

bool TSTDCALL AddWidget(TGUIWidget* widget, void* widgets)
{
	static_cast<Widgets*>(widgets)->push_back(widget);
	return true;
}

Widgets GetTree(TGUIWidget& root)
{
	Widgets widgets;
	root.RecurseTree(AddWidget, nullptr, nullptr, &widgets);
	return widgets;
}

const char* GetName(const TGUIWidget& widget)
{
	return widget.GetName().GetCString().GetString(0);
}

void LogWidget(const char* what, const TGUIWidget* widget)
{
	if (widget == nullptr)
		Log("%s: none\n", what);
	else
		Log("%s: %s '%s'\n", what, widget->GetClass().GetName(), GetName(*widget));
}

void LogTree(const char* what, TGUIWidget& root)
{
	Log("== %s\n", what);
	for (TGUIWidget* widget : GetTree(root))
	{
		const TGUIStyle* style = widget->GetStyle();
		Log("%s '%s' %d %d %d %d enabled %d visible %d focus %d %d children %d style '%s'\n",
		    widget->GetClass().GetName(), GetName(*widget), widget->GetXPos(), widget->GetYPos(), widget->GetWidth(),
		    widget->GetHeight(), widget->IsEnabled(), widget->IsVisible(), widget->AcceptsFocus(), widget->CanFocus(),
		    widget->GetChildCount(), style != nullptr ? style->GetName().GetCString().GetString(0) : "");
	}
}

void LogProperty(const TGUIPropertySpec* property, const TClass* owner)
{
	const TClass* type = property->GetType();
	const TClass* source = property->GetSourceClass();
	Log("  %s type %s from %s\n", property->GetName().GetCString().GetString(0),
	    type != nullptr ? type->GetName() : "none", source != nullptr ? source->GetName() : "none");
	// The original leaves it out when it copies the properties of the parent class.
	if (source == owner)
		Log("   hint %d\n", property->GetSortHint());
	for (int i = 0; i < property->GetEnumCount(); ++i)
		Log("   %s\n", property->GetEnumName(i).GetCString().GetString(0));
}

// The classes of widgets and layout managers with their properties, states and parts.
void LogClasses()
{
	const TNodeList<TGUIWidgetInfo>& widgets = TGUIInterface::GetWidgetClassList();
	for (TGUIWidgetInfo* info = widgets.Begin(); info != widgets.End(); info = info->Next())
	{
		Log("widget class %s '%s' concrete %d actions %x\n", info->GetWidgetName().GetCString().GetString(0),
		    info->GetWidgetLabel().GetCString().GetString(0), info->IsConcrete(), info->GetInputActions());
		for (int i = 0; i < info->GetComponentCount(); ++i)
			Log(" part %s\n", info->GetComponentName(i).GetCString().GetString(0));
		for (int i = 0; i < info->GetStateVarCount(); ++i)
			Log(" state %s %x\n", info->GetStateVarInfo(i)->m_oName.GetCString().GetString(0),
			    info->GetStateVarInfo(i)->m_uiMask);
	}
	const TNodeList<TGUILayoutInfo>& layouts = TGUIInterface::GetLayoutClassList();
	for (TGUILayoutInfo* info = layouts.Begin(); info != layouts.End(); info = info->Next())
	{
		Log("layout class %s '%s'\n", info->GetLayoutName().GetCString().GetString(0),
		    info->GetLayoutLabel().GetCString().GetString(0));
		const TClass* type = TClass::Find(info->GetLayoutName().GetCString().GetString(0), nullptr);
		for (int i = 0; i < info->GetPropertyCount(); ++i)
			LogProperty(info->GetPropertyInfo(i), type);
	}
}

class Comparison
{
public:
	Comparison(TGUIScreen& screen, DisplayContext& context)
	    : m_oScreen(screen), m_oContext(context), m_pMenuClass(TClass::Find("PGUIMenuDialog", &TObject::m_sClass))
	{
	}

	void Run(TGUIWidget& original)
	{
		LogTree("dialog", original);
		LogProperties(original);
		TGUIWidget* dialog = original.Clone();
		LogTree("clone", *dialog);
		m_oScreen.AddWidget(dialog, false);
		dialog->Pack();
		LogTree("packed", *dialog);
		SetSize(*dialog, 601, 377);
		LogTree("laid out", *dialog);

		m_oScreen.ChangeWidgetFocus(dialog, false);
		LogWidget("focus", m_oScreen.GetFocusedWidget());
		MoveFocus();
		MovePointer();
		dialog->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
		Paint(0.3f);
		// Menus need the game's menu tree for buttons.
		const Widgets widgets = GetTree(*dialog);
		bool hasMenu = false;
		for (const TGUIWidget* widget : widgets)
			hasMenu = hasMenu || widget->IsA(*m_pMenuClass);
		if (!hasMenu)
			PressButtons();
		MoveAxes();

		dialog->SetState(STATE_ENABLED, 0u);
		Paint(7.7f);
		dialog->SetState(STATE_ENABLED, STATE_ENABLED);
		SetStates(widgets, 7, 5);
		LogWidget("focus", m_oScreen.GetFocusedWidget());
		Paint(8.9f);
		SetStates(widgets, 11, 21);
		SetSize(*dialog, 500, 310);
		Paint(11.0f);
		LogTree("at the end", *dialog);
		m_oScreen.RemoveWidget(dialog);
		LogWidget("focus", m_oScreen.GetFocusedWidget());
		delete dialog;
	}

private:
	static constexpr unsigned int STATE_ENABLED = 1;
	static constexpr unsigned int ALL_STATES = 0x1F;

	static void SetSize(TGUIWidget& dialog, short width, short height)
	{
		dialog.SetSize(width, height);
		dialog.Layout(width, height);
	}

	static void SetStates(const Widgets& widgets, unsigned int factor, unsigned int offset)
	{
		unsigned int state = offset;
		for (TGUIWidget* widget : widgets)
		{
			widget->SetState(ALL_STATES, state & ALL_STATES);
			state += factor;
		}
	}

	// Of each class of widgets once.
	void LogProperties(TGUIWidget& root)
	{
		for (TGUIWidget* widget : GetTree(root))
		{
			const TClass* type = &widget->GetClass();
			if (std::find(m_aLoggedClasses.begin(), m_aLoggedClasses.end(), type) != m_aLoggedClasses.end())
				continue;
			m_aLoggedClasses.push_back(type);
			Log("properties of %s\n", type->GetName());
			for (int i = 0; i < widget->TGUIDeserialisable::GetPropertyCount(); ++i)
				LogProperty(widget->TGUIDeserialisable::GetPropertyInfo(i), type);
		}
	}

	void MoveFocus()
	{
		for (int i = 0; i < 12; ++i)
		{
			const bool moved = m_oScreen.MoveFocus(static_cast<TGUIWidget::NeighbourDirection>(i * 7 % 6));
			LogWidget(moved ? "moved" : "not moved", m_oScreen.GetFocusedWidget());
		}
	}

	void MovePointer()
	{
		for (int i = 0; i < 20; ++i)
		{
			m_oScreen.SetPointerPosition(i * 137 % 640, i * 91 % 480);
			m_oScreen.InvalidateWidgetUnderPointer();
			LogWidget("under the pointer", m_oScreen.GetWidgetUnderPointer());
		}
	}

	void Paint(float time)
	{
		m_oContext.SetCurrentTime(time);
		Log("painted at %a\n", time);
		m_oScreen.RestartPaint();
		for (int i = 0; i < 100 && m_oScreen.IsPaintContinued(); ++i)
			m_oScreen.ContinuePaint();
	}

	void PressButtons()
	{
		constexpr int DOODADS[] = {0x20072, 0x20075, 0x20077, 0x20074, 0x2003D, 0x20077, 0x20020,
		                           0x20075, 0x20012, 0x30001, 0x10011, 0x1000B, 0x2001E};
		int step = 0;
		for (const int doodad : DOODADS)
		{
			for (const auto type : {TInputInterface::EVENT_BUTTON_DOWN, TInputInterface::EVENT_BUTTON_REPEAT,
			                        TInputInterface::EVENT_BUTTON_UP})
			{
				TInputInterface::InputEvent event(&m_oDevice, doodad, type);
				Log("button %x %d: %d\n", doodad, static_cast<int>(type), m_oScreen.NotifyInputEvent(&event));
				LogWidget("focus", m_oScreen.GetFocusedWidget());
				if (++step % 7 == 0)
					Paint(0.37f * static_cast<float>(step));
			}
		}
	}

	void MoveAxes()
	{
		constexpr int MOUSE = 0x3000B;
		constexpr int STICK = 0x10010;
		const auto notify = [this](TInputInterface::InputEvent event)
		{
			const bool used = m_oScreen.NotifyInputEvent(&event);
			Log("axis: %d, pointer %d %d\n", used, m_oScreen.GetPointerPositionX(), m_oScreen.GetPointerPositionY());
		};
		for (int i = 0; i < 10; ++i)
		{
			notify({&m_oDevice, MOUSE, TInputInterface::EVENT_AXIS_RELATIVE, i * 31 % 40 - 17, i * 17 % 30 - 9});
			notify({&m_oDevice, MOUSE, TInputInterface::EVENT_AXIS_ABSOLUTE, i * 131 % 640, i * 77 % 480});
			notify({&m_oDevice, STICK, TInputInterface::EVENT_AXIS_ABSOLUTE, 0.3f * static_cast<float>(i), 0.5f});
		}
	}

	TGUIScreen& m_oScreen;
	DisplayContext& m_oContext;
	const TClass* m_pMenuClass;
	std::vector<const TClass*> m_aLoggedClasses;
	Device m_oDevice;
};

const char* g_sLogName = nullptr;

void SaveLog()
{
	FILE* file = nullptr;
	if (fopen_s(&file, g_sLogName, "wb") != 0)
		return;
	std::fwrite(g_oGuiLog.data(), 1, g_oGuiLog.size(), file);
	std::fclose(file);
}

// Without a report to Windows, which would keep the program open.
long __stdcall OnCrash(_EXCEPTION_POINTERS* info)
{
	Log("crash at %p\n", info->ExceptionRecord->ExceptionAddress);
	SaveLog();
	TerminateProcess(GetCurrentProcess(), 3);
	return EXCEPTION_EXECUTE_HANDLER;
}

} // namespace

int main(int argc, char** argv)
{
	if (argc != 3)
		return 1;
	SetUnhandledExceptionFilter(OnCrash);
	// The precision the game calculates with.
	unsigned int control = 0;
	_controlfp_s(&control, _PC_24, _MCW_PC);

	char folder[MAX_PATH] = {};
	GetCurrentDirectoryA(MAX_PATH, folder);
	const std::string logName = std::string(folder) + "/" + argv[2];
	g_sLogName = logName.c_str();
	// Before the game folder is the current one, whose DLLs come before those in PATH. The kernel then uses this one.
	const HMODULE widgets = LoadLibraryA("PGUICore.dll");
	SetCurrentDirectoryA(argv[1]);
	TKernelInterface kernel(argc, argv, false);
	if (kernel.LoadInterface(TCString("PGUICore")) == nullptr) // the game's widgets
		return 2;
	TSystem::GetLocale()->LoadInfo(TCString("Data/GUI/Locales/Locales.txt"));
	TSystem::GetLocale()->ChangeLocale("English");

	const_cast<TClass&>(TGUIInterface::m_sClass).InitialiseStatic();
	auto* gui = static_cast<TGUIInterface*>(TGUIInterface::m_sClass.CreateObject());
	TextureFactory textures;
	FontFactory fonts;
	SoundFactory sounds;
	AudioContext audio;
	DisplayContext context;
	gui->SetKernelInterface(&kernel);
	gui->SetTextureFactory(&textures);
	gui->SetFontFactory(&fonts);
	gui->SetSoundFactory(&sounds);
	gui->Create();
	auto* screen = new TGUIScreen();
	screen->SetSize(640, 480);
	screen->SetDisplayContext(&context);
	screen->SetAudioContext(&audio);
	screen->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	gui->AddScreenInstance(screen);

	Log("main.gui: %d\n", gui->LoadDefinitionFile(TCString("data/gui/main.gui")));
	Log("japanese.gui: %d\n", gui->LoadDefinitionFile(TCString("data/gui/japanese.gui")));
	// "abs:" is for absolute paths; others are in the game folder, which must stay as it is.
	const std::string saved = "abs:" + logName + ".gui";
	Log("saved: %d\n", gui->SaveDefinitionFile(TCString(saved.c_str())));

	// The original's crashes when it is full.
	TGUIMemory::ms_bAllocUsePile = false;
	LogClasses();
	Comparison comparison(*screen, context);
	int count = 0;
	for (TGUIInterface::TopLevelInfo* info = gui->GetTopLevelInstanceList().Begin();
	     info != gui->GetTopLevelInstanceList().End(); info = info->Next(), ++count)
		comparison.Run(*info->m_pWidget);
	Log("%d dialogs\n", count);
	SaveLog();
	char guiName[MAX_PATH] = {};
	char widgetsName[MAX_PATH] = {};
	GetModuleFileNameA(GetModuleHandleA("TGuiInterface.dll"), guiName, MAX_PATH);
	GetModuleFileNameA(widgets, widgetsName, MAX_PATH);
	std::printf("%d dialogs with %s and %s\n", count, guiName, widgetsName);
	std::fflush(stdout);
	// The game doesn't delete its GUI either.
	TerminateProcess(GetCurrentProcess(), count > 0 ? 0 : 4);
	return 0;
}
