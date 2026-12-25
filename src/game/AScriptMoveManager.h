#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/ACameraMove.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"

class ASaveData;

// The camera moves of a mission (SimJP.exe), which its scripts start by their number. Owns them.
class AScriptMoveManager : public Toshi::TObject
{
public:
	AScriptMoveManager();
	AScriptMoveManager(const AScriptMoveManager&) = delete;
	AScriptMoveManager& operator=(const AScriptMoveManager&) = delete;
	~AScriptMoveManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void AddTransition(ACameraMove::Transition* transition);
	void ClearTransitions();
	ACameraMove::Transition* GetTransition(const int& index);
	int GetNumTransitions() const;

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TArray<ACameraMove::Transition*> m_oTransitions;
};

JPOG_ASSERT_SIZE(AScriptMoveManager, 0x14);
