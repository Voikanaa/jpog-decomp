#pragma once

#include "gui/GuiStandIns.h"
#include "render/GameFiles.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIWindow.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"

#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>

namespace jpog::test
{

inline Toshi::TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

// The interface with a screen; GUI files come from a text.
class TestGui
{
public:
	explicit TestGui(const TemporaryFolder& folder) : m_oFolder(folder)
	{
		if (!Toshi::TFileManager::GetFileManager()) // a TestGameKernel has one
			m_oFiles.emplace(folder.Get());
		g_oGuiLog.clear();
		Toshi::TGUIInterface::m_sClass.InitialiseStatic();
		m_pInterface = static_cast<Toshi::TGUIInterface*>(Toshi::TGUIInterface::m_sClass.CreateObject());
		m_pInterface->SetTextureFactory(&m_oTextures);
		m_pInterface->SetFontFactory(&m_oFonts);
		m_pInterface->SetSoundFactory(&m_oSounds);
		m_oErrors.Connect(m_pInterface->GetErrorEmitter(), this, OnError, 0);
		m_pInterface->Create();
		m_pScreen = new Toshi::TGUIScreen();
		m_pScreen->SetSize(640, 480);
		m_pScreen->SetDisplayContext(&m_oDisplay);
		m_pScreen->SetAudioContext(&m_oAudio);
		m_pScreen->SetInputContext(&m_oInput);
		m_pScreen->SetState(Toshi::TGUIWidget::STATE_VISIBLE, true);
		m_pInterface->AddScreenInstance(m_pScreen);
	}
	~TestGui()
	{
		m_oErrors.Disconnect();
		m_pShown = nullptr; // the screen only lets go of its widgets
		delete m_pInterface;
	}

	bool Load(const std::string& text)
	{
		std::ofstream(m_oFolder.Get() / "test.gui", std::ios::binary) << text;
		return m_pInterface->LoadDefinitionFile(Toshi::TCString("local:test.gui"));
	}
	std::string Save()
	{
		if (!m_pInterface->SaveDefinitionFile(Toshi::TCString("local:saved.gui")))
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
	Toshi::TGUIWindow* GetDialog() const
	{
		return static_cast<Toshi::TGUIWindow*>(m_pInterface->FindTopLevelInstance(Name("Dialog"), 0));
	}
	// A copy of the dialog, on the screen.
	Toshi::TGUIWidget* Show()
	{
		m_pShown.reset(GetDialog()->Clone());
		m_pScreen->AddWidget(m_pShown.get(), false);
		m_pShown->Layout(static_cast<short>(m_pShown->GetWidth()), static_cast<short>(m_pShown->GetHeight()));
		m_pShown->Pack();
		return m_pShown.get();
	}

	const TemporaryFolder& m_oFolder;
	std::optional<LocalFiles> m_oFiles;
	TextureFactory m_oTextures;
	FontFactory m_oFonts;
	SoundFactory m_oSounds;
	AudioContext m_oAudio;
	InputContext m_oInput;
	DisplayContext m_oDisplay;
	Toshi::TGUIInterface* m_pInterface;
	Toshi::TGUIScreen* m_pScreen; // the interface owns it
	int m_iErrors = 0;
	std::string m_oLastError;

private:
	static bool TSTDCALL OnError(TestGui* self, Toshi::TGUIInterface*, Toshi::TGUIInterface::RuntimeError* error)
	{
		++self->m_iErrors;
		self->m_oLastError = Toshi::TCString(error->m_oMessage).GetString(0);
		return true;
	}

	Toshi::TListener<TestGui, Toshi::TGUIInterface, Toshi::TGUIInterface::RuntimeError> m_oErrors;
	std::unique_ptr<Toshi::TGUIWidget> m_pShown;
};

} // namespace jpog::test
