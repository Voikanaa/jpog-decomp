#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/gui/TGUIWindow.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{

class TGUIAudioContext;
class TGUIInputContext;
class TGUITextureSection;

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
};

JPOG_ASSERT_SIZE(TGUIInputManager, 0x4);

// The root of a tree of widgets: paints them and gives them the input (TGuiInterface.dll). Not read from files. The
// virtual order matches the original vtables (symbols/vtables.csv).
class TGUIScreen : public TGUIWidget, public TGUIInputManager, public TNodeList<TGUIScreen>::TNode
{
public:
	// What to do with fast moves of the mouse; our names.
	enum PointerAccel : int
	{
		POINTER_ACCEL_NONE,
		POINTER_ACCEL_DOUBLE,
		POINTER_ACCEL_QUADRUPLE,
	};

	TGUIScreen(); // allocate with TGUIWidget's operator new: the interface deletes its screens
	~TGUIScreen() override;

	TClass& GetClass() const override;
	// Neither does anything.
	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	void SetInterface(TGUIInterface* interface_) override;

protected:
	const TArray<TGUIPropertySpec*>* GetPropertyInfoSet() const override;
	const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* GetPropertyInfoOrderedSet() const override;

public:
	TGUIScreen* Clone() const override;
	TGUIWidget* AllowsFocus(TGUIWidget* widget) override;
	void NotifyDescendantAddition(TGUIWidget* widget) override;
	void NotifyDescendantRemoval(TGUIWidget* widget) override;
	void NotifyDescendantRemoved(TGUIWidget* widget, TGUIWidget* parent) override;
	bool OnButtonPress(TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRepeat(TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRelease(TInputInterface::InputEvent* event, int action) override;
	void Pack() override;
	void Layout(short width, short height) override;

	// To the widget with the focus, then to those around it until one returns true.
	bool DoButtonPress(TInputInterface::InputEvent* event, int action) override;
	bool DoButtonRepeat(TInputInterface::InputEvent* event, int action) override;
	bool DoButtonRelease(TInputInterface::InputEvent* event, int action) override;
	bool DoAxisMove(TInputInterface::InputEvent* event, int action) override;
	bool DoPointerMove(TInputInterface::InputEvent* event, int action) override;
	void DoRolloverUpdate() override;

	static const TGUIWidgetInfo* TSTDCALL GetStaticWidgetInfo();
	TGUIDisplayContext* GetDisplayContext() const;
	void SetDisplayContext(TGUIDisplayContext* context);
	TGUIAudioContext* GetAudioContext() const;
	void SetAudioContext(TGUIAudioContext* context);
	TGUIInputContext* GetInputContext() const;
	void SetInputContext(TGUIInputContext* context);
	TEmitter<TGUIScreen, TGUIFocusChangeEvent>* GetFocusChangeEmitter();
	TEmitter<TGUIScreen, TGUIRolloverEvent>* GetRolloverEmitter();
	TEmitter<TGUIScreen, TGUIScreenPaintEvent>* GetPaintEmitter();

	// Whether painting stopped halfway and goes on in the second scene.
	bool IsPaintContinued();
	void RestartPaint();  // from the first widget
	void ContinuePaint(); // from where it stopped, if it did

	// The one that takes the input now.
	TGUIInputManager* GetInputManager();
	void PushInputManager(TGUIInputManager* manager);
	void PopInputManager(TGUIInputManager* manager);
	bool NotifyInputEvent(TInputInterface::InputEvent* event);
	using TGUIWidget::NotifyFocusGained;
	using TGUIWidget::NotifyFocusLost;
	void NotifyFocusGained(); // these two do nothing
	void NotifyFocusLost();

	// The focus.
	TGUIWidget* GetFocusedWidget() const;
	TGUIWindow* GetFocusedWindow() const;
	// To the widget or, if it doesn't accept the focus, to its window. Windows can choose one of their widgets
	// instead, unless `noAutoFocus`.
	void ChangeWidgetFocus(TGUIWidget* widget, bool noAutoFocus);
	bool MoveFocus(NeighbourDirection direction);
	// Keeps the focus in the widget until it is released. The last one that grabbed it counts.
	void GrabFocus(TGUIWidget* widget);
	void ReleaseFocus(TGUIWidget* widget);
	TGUIWidget* GetFocusGrabWidget() const;            // or null
	void NotifyDescendantCanFocus(TGUIWidget* widget); // does nothing
	void NotifyDescendantCantFocus(TGUIWidget* widget);

	// The pointer.
	TGUIWidget* GetWidgetUnderPointer();
	void InvalidateWidgetUnderPointer();
	void AllowRolloverUpdate(bool allow);
	void GrabPointer(TGUIWidget* widget); // which then gets all its moves
	void ReleasePointer(TGUIWidget* widget);
	int GetPointerPositionX() const;
	int GetPointerPositionY() const;
	void GetPointerPosition(int& x, int& y) const;
	bool SetPointerPosition(int x, int y); // false if it stays where it is
	bool UpdatePointerPosition(TInputInterface::InputEvent* event, int action);
	bool RefreshPointerPosition(TGUIWidget* widget, int x, int y); // it is now at a point in the widget
	void SetPointerSpeed(float speed);
	// Quirk `pointer-threshold`: the original uses only the first threshold.
	void SetPointerAccel(int threshold, int threshold2, int accel);
	bool IsPointerVisible() const;
	void SetPointerVisible(bool visible);
	// The hot spot is the point of the picture that points.
	void SetPointerImage(TGUITextureSection* image, int hotSpotX, int hotSpotY);

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIScreen(const TGUIScreen& other);

	void Paint(TGUIWidget* start);
	void ApplyPointerAccel(int& x, int& y);

	static void TSTDCALL pointer_in_callback(TGUIWidget* widget);
	static void TSTDCALL pointer_out_callback(TGUIWidget* widget);

	TGUI_DATA static TGUIWidgetInfo* ms_widget_info;
	TGUI_DATA static TArray<TGUIPropertySpec*>* ms_oPropertySet;
	TGUI_DATA static TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* ms_oPropertySetOrdered;

private:
	static constexpr int MAX_INPUT_MANAGERS = 8;

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TEmitter<TGUIScreen, TGUIFocusChangeEvent> m_oFocusChangeEmitter;
	TEmitter<TGUIScreen, TGUIRolloverEvent> m_oRolloverEmitter;
	TEmitter<TGUIScreen, TGUIScreenPaintEvent> m_oPaintEmitter;
	TGUIDisplayContext* m_pDisplayContext = nullptr;
	TGUIAudioContext* m_pAudioContext = nullptr;
	TGUIInputContext* m_pInputContext = nullptr;
	int m_iInputManager = 0;
	TGUIInputManager* m_apInputManagers[MAX_INPUT_MANAGERS] = {};
	TGUIWindow* m_pFocusedWindow = nullptr;
	TGUIWidget* m_pFocusedWidget = nullptr;
	TGUIWidget* m_pPointerGrabWidget = nullptr;
	TArray<TGUIWidget*> m_oFocusGrabWidgets = TArray<TGUIWidget*>(4, 4); // the first is null
	TGUIWidget* m_pWidgetUnderPointer = this;
	bool m_bWidgetUnderPointerValid = true;
	bool m_bRolloverUpdateAllowed = true;
	int m_iPointerX = 0;
	int m_iPointerY = 0;
	float m_fPointerSpeed = 1.0f;
	short m_iNavigateSound = -1;
	short m_iNavigateFailSound = -1; // never played
	TGUITextureSection* m_pPointerImage = nullptr;
	int m_iPointerHotSpotX = 0;
	int m_iPointerHotSpotY = 0;
	bool m_bPointerVisible = false;
	TGUIWidget* m_pPaintContinued = nullptr;
	int m_iPointerAccelThreshold = 6;
	int m_iPointerAccelThreshold2 = 10; // never used
	int m_ePointerAccel = POINTER_ACCEL_DOUBLE;
};

JPOG_ASSERT_SIZE(TGUIScreen, 0x144);

} // namespace Toshi
