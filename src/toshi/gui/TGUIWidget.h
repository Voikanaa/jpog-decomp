#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TObject.h"

class PProperties;

// GUI widgets (TGuiInterface.dll). Declarations only; the virtual order matches the original
// vtables (symbols/vtables.csv). The overrides of TGUIWindow and the widgets based on it are not
// declared, so for now nothing of ours may derive from those.
namespace Toshi
{

class TGUIDisplayContext;
class TGUIInterface;
class TGUIScreen;
class TPCString;
template <class T> class TArray;
template <class T, class C> class TSortedArray;

class TGUIPropertySpec
{
public:
	struct Comparator;
};

class TGUIWidget : public TObject
{
public:
	// Bits for SetState.
	static constexpr unsigned int STATE_ENABLED = 1; // our names
	static constexpr unsigned int STATE_VISIBLE = 4;

	TClass& GetClass() const override;
	virtual bool Deserialise(const PProperties* properties);
	virtual bool Serialise(PProperties* properties);
	virtual int GetPropertyCount() const;
	virtual const TGUIPropertySpec* FindPropertyInfo(const TPCString& name) const;
	virtual const TGUIPropertySpec* GetPropertyInfo(int index) const;
	virtual bool ValidatePropertyInfo(const TGUIPropertySpec* spec) const;
	virtual void SetInterface(TGUIInterface* interface_);
	virtual TGUIInterface* GetInterface() const;

protected:
	virtual const TArray<TGUIPropertySpec*>* GetPropertyInfoSet() const;
	virtual const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* GetPropertyInfoOrderedSet() const;

public:
	virtual TGUIWidget* Clone() const = 0;
	virtual bool ManagesChildren() const;
	virtual bool AllowsChildren() const;
	virtual bool AcceptsFocus() const;
	virtual TGUIWidget* AllowsFocus(TGUIWidget* widget);
	virtual void NotifyDescendantAddition(TGUIWidget* widget);
	virtual void NotifyDescendantRemoval(TGUIWidget* widget);
	virtual void NotifyDescendantRemoved(TGUIWidget* widget, TGUIWidget* parent);
	virtual void NotifyFocusLost(TGUIWidget* from, TGUIWidget* to);
	virtual void NotifyFocusGained(TGUIWidget* from, TGUIWidget* to);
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
	void AddWidget(TGUIWidget* child, bool focus);
	void RemoveWidget(TGUIWidget* child);
	TGUIWidget* FindNamedChild(const char* name) const;
	TGUIScreen* GetScreen();
	int GetWidth() const;
	int GetHeight() const;
	void SetSize(int width, int height);
	void SetPosition(int x, int y);
	void SetState(unsigned int bits, unsigned int mask);
	void RequestFocus();

private:
	unsigned char m_aUnknown4[0x88];
};

JPOG_ASSERT_SIZE(TGUIWidget, 0x8C);

// A widget that keeps track of the focus among its descendants.
class TGUIWindow : public TGUIWidget
{
public:
	TClass& GetClass() const override;
	virtual TGUIWidget* GetAutoFocus();

private:
	unsigned char m_aUnknown8C[0x18];
};

JPOG_ASSERT_SIZE(TGUIWindow, 0xA4);

} // namespace Toshi
