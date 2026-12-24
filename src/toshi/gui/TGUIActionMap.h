#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TMap.h"

namespace Toshi
{

// What the buttons of the input devices do in the GUI (TGuiInterface.dll).
class TGUIActionMap : public TObject
{
public:
	TGUIActionMap();
	TGUIActionMap(const TGUIActionMap&) = delete;
	~TGUIActionMap() override;
	TGUIActionMap& operator=(const TGUIActionMap&) = delete;

	TClass& GetClass() const override;

	void Create(); // gets the labels from the locale
	// Adds to the actions of the button or axis. An action is a single bit.
	void AddActionMapping(int doodad, unsigned int actions);
	// The bits of all its actions, or 0.
	unsigned int TranslateDoodadToAction(int doodad);
	TLString GetActionLabel(unsigned int action);

	TGUI_DATA static TClass m_sClass;

private:
	static constexpr int MAX_ACTIONS = 32;

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TMap<int, unsigned int, TComparator<int>> m_oActions = TMap<int, unsigned int, TComparator<int>>(10);
	TLString m_aLabels[MAX_ACTIONS];
};

JPOG_ASSERT_SIZE(TGUIActionMap, 0x94);

} // namespace Toshi
