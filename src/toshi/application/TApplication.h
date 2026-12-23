#pragma once

#include "common/layout.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/strings/TCString.h"

namespace Toshi
{

// Application base class (TApplication.dll): Create() builds the kernel and calls OnCreate,
// Execute() runs the main loop (kernel update, then OnUpdate with the frame delta) until
// OnUpdate returns false or Destroy() is called, then calls OnDestroy.
class TApplication
{
public:
	// Hides the console window the program runs in, if it has one.
	TApplication();
	TApplication(const TApplication& other);
	virtual ~TApplication();
	TApplication& operator=(TApplication& other);

	virtual bool OnCreate(int argc, char** const argv);
	virtual bool OnUpdate(float deltaTime);
	virtual bool OnDestroy();

	bool Create(const char* name, int argc, char** const argv);
	bool Execute();
	// Ends the main loop after this frame.
	void Destroy();
	bool IsCreated();
	TKernelInterface* GetKernel();
	// Whether the kernel queries the system's details when Create() makes it.
	void SetVerbose(bool verbose);

	// Returns whether the console was shown before.
	bool ShowConsole(bool show);
	// Returns whether the console is shown now.
	bool ToggleConsole();
	void DisplayErrorMessageBox(TCString message);

private:
	enum : unsigned int
	{
		FLAG_CREATED = 1,
		FLAG_DESTROYED = 2,
	};

	TManagedPtr<TKernelInterface> m_pKernel;
	TCString m_oName;
	unsigned int m_uiFlags;
	bool m_bVerbose;
	bool m_bShowConsole;
	void* m_pConsoleWindow; // the original keeps a pointer to the handle
};

JPOG_ASSERT_SIZE(TApplication, 0x1C);

} // namespace Toshi
