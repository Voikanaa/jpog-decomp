#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIComponent.h"
#include "toshi/gui/TGUIDeserialisable.h"
#include "toshi/gui/TGUILayoutManager.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/gui/TGUIWidgetInfo.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <cstddef>
#include <memory>

class PProperties;

namespace Toshi
{

class TGUIDisplayContext;
class TGUIInterface;
class TGUIScreen;
class TGUIStyle;
class TGUIStyleParameterInfo;
class TGUITextureSection;
class TGUIWindow;
class TLString;
class TWString;

// Thrown when a widget gets input. A listener can say that it took care of it.
class TGUIWidgetInputEvent // our name
{
public:
	TInputInterface::InputEvent* m_pInput;
	bool m_bHandled = false;
};

// Thrown when a widget is painted.
class TGUIWidgetPaintEvent // our name
{
public:
	TGUIDisplayContext* m_pContext;
};

// Anything on the screen, with a style that says how it looks and any number of children (TGuiInterface.dll). The
// virtual order matches the original vtables (symbols/vtables.csv).
class TGUIWidget : public TGUIDeserialisable, public TNodeList<TGUIWidget>::TNode
{
public:
	// The bits of the state every widget has; our names.
	static constexpr unsigned int STATE_ENABLED = 1;
	static constexpr unsigned int STATE_FOCUSED = 2;
	static constexpr unsigned int STATE_VISIBLE = 4;
	static constexpr unsigned int STATE_ROLLOVER = 8;
	static constexpr unsigned int STATE_SELECTED = 0x10;

	// The values' names below are ours, except those that files use.
	enum NeighbourDirection : int
	{
		NEIGHBOUR_UP,
		NEIGHBOUR_RIGHT,
		NEIGHBOUR_DOWN,
		NEIGHBOUR_LEFT,
		NEIGHBOUR_PREVIOUS,
		NEIGHBOUR_NEXT,
		NEIGHBOUR_COUNT,
	};
	enum SizeMode : int
	{
		SIZE_FIXED,
		SIZE_PREFERRED, // by the content
		SIZE_FREE,      // by the layout
	};
	enum Orientation : int // for the widgets that have one
	{
		ORIENTATION_HORIZONTAL,
		ORIENTATION_VERTICAL,
	};
	enum Placement : int // likewise
	{
		PLACEMENT_BEFORE,
		PLACEMENT_AFTER,
	};
	enum PlaceMode : int
	{
		PLACE_FIXED,
		PLACE_MANAGED, // by the parent's layout manager, if it has one
	};

	// A widget that takes over some bits of another's state.
	class StateSlaveInfo : public TDList<StateSlaveInfo>::Node
	{
	public:
		StateSlaveInfo(TGUIWidget* widget, unsigned int mask) : m_pWidget(widget), m_uiMask(mask) {}

		TGUIWidget* m_pWidget;
		unsigned int m_uiMask;
	};

	using TreeCallback = bool(TSTDCALL*)(TGUIWidget* widget, void* data);
	using WalkCallback = void(TSTDCALL*)(TGUIWidget* widget);

	TGUIWidget();
	~TGUIWidget() override;

	static void* TSTDCALL operator new(std::size_t size);
	static void* TSTDCALL operator new(std::size_t size, void* place);
	static void* TSTDCALL operator new[](std::size_t size);
	static void TSTDCALL operator delete(void* memory);
	static void TSTDCALL operator delete[](void* memory);

	TClass& GetClass() const override;
	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	int GetPropertyCount() const override; // with the style's parameters
	const TGUIPropertySpec* FindPropertyInfo(const TPCString& name) const override;
	const TGUIPropertySpec* GetPropertyInfo(int index) const override;
	bool ValidatePropertyInfo(const TGUIPropertySpec* spec) const override;
	void SetInterface(TGUIInterface* interface_) override; // of the children too
	TGUIInterface* GetInterface() const override;

protected:
	const TArray<TGUIPropertySpec*>* GetPropertyInfoSet() const override;
	const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* GetPropertyInfoOrderedSet() const override;

public:
	virtual TGUIWidget* Clone() const = 0;
	virtual bool ManagesChildren() const;
	virtual bool AllowsChildren() const;
	virtual bool AcceptsFocus() const;
	virtual TGUIWidget* AllowsFocus(TGUIWidget* widget);
	virtual void NotifyDescendantAddition(TGUIWidget* widget);
	virtual void NotifyDescendantRemoval(TGUIWidget* widget);
	virtual void NotifyDescendantRemoved(TGUIWidget* widget, TGUIWidget* parent);
	virtual void NotifyFocusLost(TGUIWidget* to, TGUIWidget* from);
	virtual void NotifyFocusGained(TGUIWidget* to, TGUIWidget* from);
	virtual void NotifySlaveStateChanged(TGUIWidget* widget, unsigned int state);
	virtual bool OnButtonPress(TInputInterface::InputEvent* event, int action);
	virtual bool OnButtonRepeat(TInputInterface::InputEvent* event, int action);
	virtual bool OnButtonRelease(TInputInterface::InputEvent* event, int action);
	virtual bool OnButtonHit(TInputInterface::InputEvent* event, int action);
	virtual bool OnAxisMove(TInputInterface::InputEvent* event, int action);
	virtual bool OnPointerMove(int x, int y);
	virtual bool OnPointerEnter();
	virtual bool OnPointerExit();
	virtual bool OnPaint(TGUIDisplayContext* context);
	// Works out the sizes, children first.
	virtual void Pack();
	// Places the children in the given size; -1 means the widget's own.
	virtual void Layout(short width, short height) = 0;

protected:
	virtual bool DeserialiseState(const PProperties* properties);
	virtual bool DeserialiseParameters(const PProperties* properties);
	virtual bool DeserialiseChildren(const PProperties* properties);
	virtual bool SerialiseState(PProperties* properties);
	virtual bool SerialiseParameters(PProperties* properties);
	virtual bool SerialiseChildren(PProperties* properties);
	virtual void NotifyParentChange(TGUIWidget* parent);

public:
	void Create(TGUIInterface* interface_, TGUIStyle* style, const TPCString& name);
	static const TGUIWidgetInfo* TSTDCALL GetStaticWidgetInfo();
	const TGUIWidgetInfo* GetWidgetInfo() const;
	const TPCString& GetName() const;
	void SetName(const TPCString& name);

	// The tree. A widget owns its children; those at the tail are in front.
	void AddWidget(TGUIWidget* child, bool atHead);
	void AddWidgetBefore(TGUIWidget* child, TGUIWidget* next);
	void RemoveWidget(TGUIWidget* child); // without deleting it
	void RemoveAllWidgets();
	void DeleteAllWidgets();
	const TNodeList<TGUIWidget>& GetChildren() const;
	int GetChildCount() const;
	TGUIWidget* GetParentWidget() const;
	TGUIWindow* GetWindow(); // the closest one the widget is in, or itself
	TGUIScreen* GetScreen();
	TGUIWidget* FindIndexedChild(int index) const;
	TGUIWidget* FindNamedChild(const TPCString& name) const; // or a child of a child
	TGUIWidget* FindNamedChild(const char* name) const;
	TGUIWidget* FindChildManager(); // the closest one that manages its children, or itself if there is none
	bool IsDescendantOf(const TGUIWidget* widget) const;
	bool IsAncestorOf(const TGUIWidget* widget) const;
	// Calls `before` before a widget's children and `after` after them. The children are left out if `filter` returns
	// false. Each can be null, and what the others return doesn't matter.
	void RecurseTree(TreeCallback before, TreeCallback after, TreeCallback filter, void* data);
	static TGUIWidget* TSTDCALL FindCommonAncestor(TGUIWidget* a, TGUIWidget* b);
	// Calls `up` for the widgets from `from` up to the common ancestor, and `down` for those from there to `to`.
	static void TSTDCALL WalkUpDownTree(TGUIWidget* from, TGUIWidget* to, WalkCallback up, WalkCallback down);

	void OrderChildMovePosition(TGUIWidget* child, int offset);
	void OrderChildSetPosition(TGUIWidget* child, int position); // from the end if negative
	void OrderPosition(int position);
	void OrderBackward();
	void OrderForward();
	void OrderToBack();
	void OrderToFront();

	// Place and size, in the parent.
	int GetWidth() const;
	int GetHeight() const;
	int GetXPos() const;
	int GetYPos() const;
	void GetSize(int& width, int& height) const;
	void GetPosition(int& x, int& y) const;
	void GetBBox(TGUIRectangle& box) const;
	void SetXPos(int x);
	void SetYPos(int y);
	void SetPosition(int x, int y);
	void SetPositionCenter();
	void SetSize(int width, int height); // not if one of the sizes is fixed
	void SetWidth(int width);
	void SetHeight(int height);
	void SetFixedSize(int width, int height);
	void SetFixedWidth(int width);
	void SetFixedHeight(int height);
	SizeMode GetSizeModeHoriz() const;
	SizeMode GetSizeModeVert() const;
	void SetSizeMode(SizeMode horizontal, SizeMode vertical);
	void SetSizeModeHoriz(SizeMode mode);
	void SetSizeModeVert(SizeMode mode);
	PlaceMode GetPlaceMode() const;
	void SetPlaceMode(PlaceMode mode);
	// Whether the user can do it in an editor.
	bool CanResizeHoriz() const;
	bool CanResizeVert() const;
	bool CanMove() const;
	// Without the style's margins.
	int GetInteriorWidth() const;
	int GetInteriorHeight() const;
	void GetInteriorSize(int& width, int& height) const;
	void GetMargins(int& left, int& right, int& top, int& bottom);
	TGUILayoutManager* GetLayoutManager() const;
	void SetLayoutManager(TGUILayoutManager* manager); // owns it
	bool IsLayoutValid() const;
	bool IsValidated() const;
	void SetValidated(bool validated);
	void TransformDeviceToWidget(int x, int y, int& widgetX, int& widgetY) const;
	void TransformWidgetToDevice(int x, int y, int& deviceX, int& deviceY) const;

	// Widgets at a point. Those whose state has the bits of `mask` as in `value` count. `childX` and `childY` are the
	// point in the widget found.
	TGUIWidget* GetChildAtPoint(int x, int y, unsigned int mask, unsigned int value);
	TGUIWidget* GetChildAtPoint(int x, int y, int& childX, int& childY, unsigned int mask, unsigned int value);
	TGUIWidget* GetDeepestChildAtPoint(int x, int y, int& childX, int& childY, unsigned int mask, unsigned int value);
	bool HitTest(int x, int y, int& widgetX, int& widgetY); // the point is in the parent
	// Leaves out where the style draws nothing.
	TGUIWidget* HitTestDeepest(int x, int y, int& childX, int& childY, unsigned int mask, unsigned int value);

	// The state.
	void SetState(unsigned int mask, unsigned int value);
	void SetState(unsigned int mask, bool on);
	bool IsState(unsigned int mask) const; // any of the bits
	bool IsState(unsigned int mask, unsigned int value) const;
	void SetEnabled(bool enabled);
	void SetFocused(bool focused);
	void SetVisible(bool visible);
	void SetRollover(bool rollover);
	void SetSelected(bool selected);
	bool IsEnabled() const;
	bool IsFocused() const;
	bool IsVisible() const;
	TEmitter<TGUIWidget, TGUIWidgetInputEvent>* GetInputEmitter() { return &m_oInputEmitter; }
	TEmitter<TGUIWidget, TGUIWidgetPaintEvent>* GetPaintEmitter() { return &m_oPaintEmitter; }
	bool IsRollover() const;
	bool IsSelected() const;
	void AddStateSlave(TGUIWidget* slave, unsigned int mask);
	void RemoveStateSlave(TGUIWidget* slave, unsigned int mask);
	unsigned int GetStateSlaveMask(TGUIWidget* slave);
	TDList<StateSlaveInfo>& GetStateSlaveList();
	bool CanFocus(); // whether it and all around it are visible and enabled
	void RequestFocus();

	// What buttons do, with a label for the player.
	TGUIWidgetAction* AddAction(int doodad, const TLString& label, int command);
	TDList<TGUIWidgetAction>& GetActionList();

	// The looks.
	TGUIStyle* GetStyle() const;
	void SetStyle(TGUIStyle* style);
	void NotifyStyleChanged();
	// The style's parameters, such as a label's text (parameter 0).
	PPropertyValue GetParameter(int index) const;
	void SetParameter(int index, const PPropertyValue& value);
	void SetParameter(int index, const TLString& text);
	void SetParameter(int index, const TWString& text);
	void SetParameter(int index, TGUITextureSection* section);
	bool IsReferencingTextureSection(const TGUITextureSection* section) const;
	// Drops what the components have worked out; they do it again next time.
	void InvalidateComponentCache(bool recurse);
	// Paints the children. Stops after a widget whose OnPaint returns true, and returns where to go on (`start`), or
	// null when all are painted.
	TGUIWidget* Paint(TGUIDisplayContext* context, TGUIWidget* start);
	bool DoesPaintChildrenFirst() const;
	void SetPaintChildrenFirst(bool first);
	float GetAnimSync() const; // seconds the widget's animations are ahead
	void SetAnimSync(float seconds);

	static const TPCString& TSTDCALL GetDirectionName(NeighbourDirection direction);
	static NeighbourDirection TSTDCALL GetDirectionEnum(const TPCString& name); // NEIGHBOUR_COUNT if there is none

	// The properties.
	PPropertyValue Get_name_property() const;
	void Set_name_property(const PPropertyValue& value);
	bool Val_name_property(const PPropertyValue& value);
	PPropertyValue Get_sizemode_horiz_property() const;
	void Set_sizemode_horiz_property(const PPropertyValue& value);
	bool Val_sizemode_horiz_property(const PPropertyValue& value);
	PPropertyValue Get_sizemode_vert_property() const;
	void Set_sizemode_vert_property(const PPropertyValue& value);
	bool Val_sizemode_vert_property(const PPropertyValue& value);
	PPropertyValue Get_placemode_property() const;
	void Set_placemode_property(const PPropertyValue& value);
	bool Val_placemode_property(const PPropertyValue& value);
	PPropertyValue Get_xpos_property() const;
	void Set_xpos_property(const PPropertyValue& value);
	bool Val_xpos_property(const PPropertyValue& value);
	PPropertyValue Get_ypos_property() const;
	void Set_ypos_property(const PPropertyValue& value);
	bool Val_ypos_property(const PPropertyValue& value);
	PPropertyValue Get_width_property() const;
	void Set_width_property(const PPropertyValue& value);
	bool Val_width_property(const PPropertyValue& value);
	PPropertyValue Get_height_property() const;
	void Set_height_property(const PPropertyValue& value);
	bool Val_height_property(const PPropertyValue& value);
	PPropertyValue Get_animsync_property() const;
	void Set_animsync_property(const PPropertyValue& value);
	bool Val_animsync_property(const PPropertyValue& value);
	bool Get_state_property(const TPCString& name);
	bool Get_state_property(int index);
	void Set_state_property(const TPCString& name, bool on);
	void Set_state_property(int index, bool on);
	PPropertyValue Get_style_parameter(TGUIStyleParameterInfo* parameter) const;
	void Set_style_parameter(const PPropertyValue& value, TGUIStyleParameterInfo* parameter);
	bool Val_style_parameter(const PPropertyValue& value, TGUIStyleParameterInfo* parameter);

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIWidget(const TGUIWidget& other); // with copies of the children

	void RecurseTree2(TreeCallback before, TreeCallback after, TreeCallback filter, void* data);
	void RemoveFocus(); // the children's too
	void GetComponentBBox(int component, int& x, int& y, int& width, int& height);
	void GetComponentInteriorBBox(int component, int& x, int& y, int& width, int& height); // without margins
	void SetComponentBBox(int component, int x, int y, int width, int height);
	void PackChildren();
	void LayoutChildren(short width, short height);

	TGUI_DATA static const char* const ms_paSizeModeNames[];
	TGUI_DATA static const char* const ms_paPlaceModeNames[];
	TGUI_DATA static const char* const ms_paOrientationNames[]; // for the widgets that have one
	TGUI_DATA static const char* const ms_paPlacementNames[];   // likewise
	TGUI_DATA static TPCString* ms_paDirectionName;             // TGUIWindow sets them
	TGUI_DATA static TGUIWidgetInfo* ms_widget_info;
	TGUI_DATA static TArray<TGUIPropertySpec*>* ms_oPropertySet;
	TGUI_DATA static TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* ms_oPropertySetOrdered;

private:
	void AddWidgetPrivate(TGUIWidget* child);
	void InitParameters(int from, int to);

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

protected:
	TEmitter<TGUIWidget, TGUIWidgetInputEvent> m_oInputEmitter;
	TEmitter<TGUIWidget, TGUIWidgetPaintEvent> m_oPaintEmitter;
	TGUIInterface* m_pInterface = nullptr;
	TGUIStyle* m_pStyle = nullptr;
	unsigned char m_uiParameterCount = 0;
	std::unique_ptr<PPropertyValue[]> m_aParameters;
	const TGUIWidgetInfo* m_pWidgetInfo = nullptr; // subclasses set it
	std::unique_ptr<TGUIComponentCache[]> m_aComponentCaches;
	std::unique_ptr<TGUILayoutManager> m_pLayoutManager;
	TGUIWidget* m_pParent = nullptr;
	TNodeList<TGUIWidget> m_oChildren;
	TDList<StateSlaveInfo> m_oStateSlaves;
	TDList<TGUIWidgetAction> m_oActions;
	TPCString m_oName;
	short m_iX = 0;
	short m_iY = 0;
	short m_iWidth = 0;
	short m_iHeight = 0;
	SizeMode m_eSizeModeHoriz = SIZE_FREE;
	SizeMode m_eSizeModeVert = SIZE_FREE;
	PlaceMode m_ePlaceMode = PLACE_MANAGED;
	float m_fAnimSync = 0.0f;
	bool m_bValidated = false;
	bool m_bPaintChildrenFirst = false; // the original leaves it undefined
	bool m_bLayoutValid = false;
	unsigned int m_uiState = STATE_ENABLED | STATE_VISIBLE;
};

JPOG_ASSERT_SIZE(TGUIWidget, 0x8C);

} // namespace Toshi
