#include "toshi/application/TApplication.h"

#include "platform/System.h"
#include "toshi/kernel/time/THPTimer.h"

namespace Toshi
{

TApplication::TApplication()
    : m_uiFlags(0), m_bVerbose(true), m_bShowConsole(true), m_pConsoleWindow(jpog::platform::ConsoleWindow())
{
	ShowConsole(false);
}

TApplication::TApplication(const TApplication& other) = default;

TApplication::~TApplication() = default;

TApplication& TApplication::operator=(TApplication& other)
{
	m_pKernel = other.m_pKernel;
	m_oName = other.m_oName;
	m_uiFlags = other.m_uiFlags;
	m_bVerbose = other.m_bVerbose;
	m_bShowConsole = other.m_bShowConsole;
	m_pConsoleWindow = other.m_pConsoleWindow;
	return *this;
}

bool TApplication::Create(const char* name, int argc, char** const argv)
{
	m_oName = name;
	m_pKernel = new TKernelInterface(argc, argv, m_bVerbose);
	return OnCreate(argc, argv);
}

bool TApplication::Execute()
{
	while (m_pKernel->Update())
	{
		if (!OnUpdate(m_pKernel->GetSystemTimer()->GetDelta()) || (m_uiFlags & FLAG_DESTROYED) != 0)
			break;
	}
	return OnDestroy();
}

bool TApplication::OnCreate(int, char** const)
{
	m_uiFlags |= FLAG_CREATED;
	return true;
}

bool TApplication::OnUpdate(float)
{
	return (m_uiFlags & FLAG_DESTROYED) == 0;
}

bool TApplication::OnDestroy()
{
	return true;
}

void TApplication::Destroy()
{
	m_uiFlags |= FLAG_DESTROYED;
}

bool TApplication::IsCreated()
{
	return (m_uiFlags & FLAG_CREATED) != 0;
}

TKernelInterface* TApplication::GetKernel()
{
	return m_pKernel.Get();
}

void TApplication::SetVerbose(bool verbose)
{
	m_bVerbose = verbose;
}

bool TApplication::ShowConsole(bool show)
{
	const bool wasShown = m_bShowConsole;
	jpog::platform::ConsoleWindowShow(m_pConsoleWindow, show);
	m_bShowConsole = show;
	return wasShown;
}

bool TApplication::ToggleConsole()
{
	ShowConsole(!m_bShowConsole);
	return m_bShowConsole;
}

void TApplication::DisplayErrorMessageBox(TCString message)
{
	jpog::platform::ShowErrorMessage(m_pConsoleWindow, message);
}

} // namespace Toshi
