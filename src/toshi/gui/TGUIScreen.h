#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TEvent.h"

// The GUI's root widget (TGuiInterface.dll). Declaration only; nothing may derive from it.
namespace Toshi
{

class TGUIAudioContext;
class TGUIInputContext;

// The GUI's own allocator, for everything a TGUIInterface owns.
void* TSTDCALL TGUINew(unsigned int size);

class TGUIMemory
{
public:
	// While set, TGUINew allocates from a pile that is never freed (for the definition files).
	TIMPORT_DATA static bool ms_bAllocUsePile;
};

// Thrown before and after a screen is painted.
class TGUIScreenPaintEvent
{
public:
	enum PHASE : int
	{
		PHASE_BEGIN = 0,
		PHASE_END = 1
	};

	PHASE m_ePhase; // our names
};

// Thrown when the focus moves.
class TGUIFocusChangeEvent
{
public:
	TGUIWidget* m_pFrom; // our names
	TGUIWidget* m_pTo;
};

class TGUIScreen : public TGUIWidget
{
public:
	TClass& GetClass() const override;
	TGUIScreen* Clone() const override;
	void Layout(short width, short height) override;

	TGUIScreen(); // allocate with TGUINew: the interface deletes its screens

	void SetDisplayContext(TGUIDisplayContext* context);
	void SetAudioContext(TGUIAudioContext* context);
	void SetInputContext(TGUIInputContext* context);
	TEmitter<TGUIScreen, TGUIFocusChangeEvent>* GetFocusChangeEmitter();
	TEmitter<TGUIScreen, TGUIScreenPaintEvent>* GetPaintEmitter();
	// Whether painting stopped halfway and goes on in the second scene.
	bool IsPaintContinued();
	void InvalidateWidgetUnderPointer();
	void ReleaseFocus(TGUIWidget* widget);
	bool IsPointerVisible() const;
	// The game writes the flag directly.
	void SetPointerVisible(bool visible) { m_bPointerVisible = visible; }

private:
	unsigned char m_aUnknown8C[0xA4];
	bool m_bPointerVisible;
	unsigned char m_aUnknown131[0x13];
};

JPOG_ASSERT_SIZE(TGUIScreen, 0x144);

} // namespace Toshi
