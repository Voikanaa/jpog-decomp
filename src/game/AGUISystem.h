#pragma once

#include "common/abi.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AGUITextureFactory;
class PGUITRDisplayContext;
class PGUITRFontFactory;
class PGUITRTextureFactory;

namespace Toshi
{
class TGUIAudioContext;
class TResource;
class TShader;
} // namespace Toshi

// The game's GUI task (SimJP.exe), under Update3: owns the GUI interface and what it draws with.
//
// So far the interface, the texture and font factories, the sprite shader and the display and
// audio contexts. Not yet (issue #53): the screen and its scenes, input, sounds, `main.gui`, the
// menus, the dialogs and the HUD. The layout is not the original's.
class AGUISystem : public Toshi::TTask
{
public:
	AGUISystem();
	~AGUISystem() override;

	Toshi::TClass& GetClass() const override;
	static AGUISystem* TSTDCALL GetGUISystem();

	Toshi::TManagedPtr<Toshi::TGUIInterface> GetGUIInterface() const;
	PGUITRDisplayContext* GetDisplayContext() const;
	PGUITRTextureFactory* GetTextureFactory() const;
	PGUITRFontFactory* GetFontFactory() const;

	// Does nothing: the original formats the message but never prints it (the interface prints its own).
	static bool TSTDCALL OnErrorEvent(AGUISystem* system, Toshi::TGUIInterface* interface_,
	                                  Toshi::TGUIInterface::RuntimeError* error);

	static Toshi::TClass m_sClass;

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static constexpr int MONTH_COUNT = 12;

	Toshi::TManagedPtr<Toshi::TGUIInterface> m_pInterface; // original +0x24
	Toshi::TLString m_aMonthNames[MONTH_COUNT];            // original +0x74
	PGUITRDisplayContext* m_pDisplayContext = nullptr;     // original +0xA4, owns the factories
	AGUITextureFactory* m_pTextureFactory = nullptr;       // original +0xA8
	PGUITRFontFactory* m_pFontFactory = nullptr;           // original +0xAC
	Toshi::TGUIAudioContext* m_pAudioContext = nullptr;    // original +0xB0
	Toshi::TListener<AGUISystem, Toshi::TGUIInterface, Toshi::TGUIInterface::RuntimeError> m_oErrorListener; // +0xEC
	Toshi::TResource* m_pRootResource = nullptr; // original +0x140
	Toshi::TShader* m_pSpriteShader = nullptr;   // original +0x144
};
