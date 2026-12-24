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
class TGUITextureSection;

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

// Thrown when the pointer moves to another widget.
class TGUIRolloverEvent
{
public:
	TGUIWidget* m_pFrom; // our names
	TGUIWidget* m_pTo;
};

// Takes the input for a screen: the screen itself, or a pop-up menu while one is open.
class TGUIInputManager
{
public:
	virtual bool DoButtonPress(TInputInterface::InputEvent* event, int action) = 0;
	virtual bool DoButtonRepeat(TInputInterface::InputEvent* event, int action) = 0;
	virtual bool DoButtonRelease(TInputInterface::InputEvent* event, int action) = 0;
	virtual bool DoAxisMove(TInputInterface::InputEvent* event, int action) = 0;
	virtual bool DoPointerMove(TInputInterface::InputEvent* event, int action) = 0;
	virtual void DoRolloverUpdate() = 0;

private:
	void* m_apUnknown4[3];
};

class TGUIScreen : public TGUIWidget, public TGUIInputManager
{
public:
	TClass& GetClass() const override;
	TGUIScreen* Clone() const override;
	void Layout(short width, short height) override;
	bool DoButtonPress(TInputInterface::InputEvent* event, int action) override;
	bool DoButtonRepeat(TInputInterface::InputEvent* event, int action) override;
	bool DoButtonRelease(TInputInterface::InputEvent* event, int action) override;
	bool DoAxisMove(TInputInterface::InputEvent* event, int action) override;
	bool DoPointerMove(TInputInterface::InputEvent* event, int action) override;
	void DoRolloverUpdate() override;

	TGUIScreen(); // allocate with TGUINew: the interface deletes its screens

	TGUIDisplayContext* GetDisplayContext() const;
	void SetDisplayContext(TGUIDisplayContext* context);
	void SetAudioContext(TGUIAudioContext* context);
	void SetInputContext(TGUIInputContext* context);
	TEmitter<TGUIScreen, TGUIFocusChangeEvent>* GetFocusChangeEmitter();
	TEmitter<TGUIScreen, TGUIRolloverEvent>* GetRolloverEmitter();
	TEmitter<TGUIScreen, TGUIScreenPaintEvent>* GetPaintEmitter();
	// Whether painting stopped halfway and goes on in the second scene.
	bool IsPaintContinued();
	void RestartPaint();  // from the first widget
	void ContinuePaint(); // from where it stopped, if it did
	void InvalidateWidgetUnderPointer();
	// The one that takes the input now.
	TGUIInputManager* GetInputManager();
	bool NotifyInputEvent(TInputInterface::InputEvent* event);
	void ReleaseFocus(TGUIWidget* widget);
	bool IsPointerVisible() const;
	// The hot spot is the point of the picture that points.
	void SetPointerImage(TGUITextureSection* image, int hotSpotX, int hotSpotY);
	// The game writes the flag directly.
	void SetPointerVisible(bool visible) { m_bPointerVisible = visible; }

private:
	unsigned char m_aUnknown9C[0x94];
	bool m_bPointerVisible;
	unsigned char m_aUnknown131[0x13];
};

JPOG_ASSERT_SIZE(TGUIScreen, 0x144);

} // namespace Toshi
