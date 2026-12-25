#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TMap.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{

class TGUIScreen;
class TGUIWidget;
class TGUIWidgetAction;
class TLString;

// What the buttons of the input devices do in a screen, and which of them the player is told about (TGuiInterface.dll).
// The virtual order matches the original vtables (symbols/vtables.csv).
class TGUIInputContext : public TObject
{
public:
	// A button whose use the player can see.
	struct ContextCommandInfo : public TNodeList<ContextCommandInfo>::TNode
	{
		explicit ContextCommandInfo(int doodad) : m_iDoodad(doodad) {}
		virtual ~ContextCommandInfo() = default;

		int m_iDoodad;
	};
	// An action by the button that causes it.
	using InputMapping = TMap_TPair<int, int, TComparator<int>>;

	TGUIInputContext();
	~TGUIInputContext() override;

	TClass& GetClass() const override;
	// Tells the player what the buttons do for the widget with the focus.
	virtual void UpdateStatusDisplay();
	virtual void FireWidgetAction(TGUIWidget* widget, TGUIWidgetAction* action);

protected:
	virtual void SetContextCommand(ContextCommandInfo& info, int command, const TLString& label) = 0;

public:
	void SetScreen(TGUIScreen* screen);
	void AddContextCommand(int doodad);
	void RemoveContextCommand(int doodad);

	// A button can have more than one action.
	void AddInputMapping(int action, int doodad);
	bool IsInput(int doodad, int action);
	TArray<TMap_TPair<int, int, TComparator<int>>>::Iterator FindInputMapping(const TInputInterface::InputEvent* event);
	// The action at the position, which moves on, or -1 if there are no more.
	int GetNextInputMapping(const TInputInterface::InputEvent* event,
	                        TArray<TMap_TPair<int, int, TComparator<int>>>::Iterator& position);

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

protected:
	TGUIScreen* m_pScreen = nullptr;
	TNodeList<ContextCommandInfo> m_oContextCommands;

private:
	TArray<InputMapping> m_oInputMappings; // by button
};

JPOG_ASSERT_SIZE(TGUIInputContext::ContextCommandInfo, 0x14);
JPOG_ASSERT_SIZE(TGUIInputContext, 0x28);

} // namespace Toshi
