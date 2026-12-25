#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TGenericDList.h"

#include <cstddef>

namespace Toshi
{

class TFreeList;
class TGUIWidget;

// What a button does while a widget has the focus, with a label for the player (TGuiInterface.dll). Throws the widget
// when that happens.
class TGUIWidgetAction : public TDList<TGUIWidgetAction>::Node
{
public:
	// The original throws a pointer to the widget.
	struct Event // our name
	{
		TGUIWidget* m_pWidget;
	};

	TGUIWidgetAction(int doodad, const TLString& label, int command, bool enabled);
	TGUIWidgetAction(const TGUIWidgetAction& other);
	~TGUIWidgetAction();
	TGUIWidgetAction& operator=(const TGUIWidgetAction& other);

	static void* TSTDCALL operator new(std::size_t size);
	static void* TSTDCALL operator new(std::size_t size, char* file, int line);
	static void* TSTDCALL operator new(std::size_t size, void* place);
	static void TSTDCALL operator delete(void* memory);
	static TFreeList& TSTDCALL GetFreeList();

	int GetDoodadID() const;
	int GetCommandID() const;
	TLString GetLabel() const;
	void SetLabel(const TLString& label);
	bool IsEnabled() const;
	void SetEnabled(bool enabled);
	void Throw(TGUIWidget* widget);
	// Throws when the player uses the action. The original has it inline only.
	TEmitter<TGUIWidgetAction, Event>* GetEmitter() { return &m_oEmitter; }

private:
	TGUI_DATA static TFreeList ms_oFreelist;

	TEmitter<TGUIWidgetAction, Event> m_oEmitter;
	int m_iDoodad;
	TLString m_oLabel;
	int m_iCommand;
	bool m_bEnabled;
};

JPOG_ASSERT_SIZE(TGUIWidgetAction, 0x24);

} // namespace Toshi
