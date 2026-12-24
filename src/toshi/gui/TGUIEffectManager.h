#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{

// Empty in the original too (TGuiInterface.dll).
class TGUIEffectManager : public TObject
{
public:
	TGUIEffectManager();
	~TGUIEffectManager() override;

	TClass& GetClass() const override;

	TGUI_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TGUIEffectManager, 4);

} // namespace Toshi
