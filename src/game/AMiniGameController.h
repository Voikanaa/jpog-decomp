#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AMiniGameState.h"
#include "game/AParam.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"

class ASaveData;
class AUnit;

// The settings of a mini game (SimJP.exe): calls of AMiniGameState::SetMiniGameParam. The first argument of each is
// the name of the setting.
class MiniGameParamListNode : public Toshi::TObject, public Toshi::TNodeList<MiniGameParamListNode>::TNode
{
public:
	MiniGameParamListNode() = default;
	// Not in a list, unlike in the original.
	MiniGameParamListNode(const MiniGameParamListNode& other);
	MiniGameParamListNode& operator=(const MiniGameParamListNode&) = delete;
	~MiniGameParamListNode() override;

	Toshi::TClass& GetClass() const override;
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

	int m_iId = -1;
	Toshi::TArray<AParams> m_oArguments{10, 0};
	Toshi::TArray<AParams> m_oVariables{10, 0}; // of the mission, when the setting was made
	int m_iCount = 0;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(MiniGameParamListNode, 0x38);

// Starts the mini games of the park with their settings, which the missions make (SimJP.exe).
class AMiniGameController : public Toshi::TObject
{
public:
	enum EnumeratedMiniGameType : int // our names
	{
		MINI_GAME_RANGER_ATTACK,
		MINI_GAME_SAFARI,
		MINI_GAME_BALLOON
	};

	class MiniGameControllerEvent
	{
	public:
		enum Type : int // our names
		{
			MINI_GAME_CREATED
		};

		Type m_eType;
		AMiniGameState* m_pState;
	};

	AMiniGameController();
	AMiniGameController(const AMiniGameController&) = delete;
	AMiniGameController& operator=(const AMiniGameController&) = delete;
	~AMiniGameController() override;

	Toshi::TClass& GetClass() const override;
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	Toshi::TEmitter<AMiniGameController, MiniGameControllerEvent>& GetEventEmitter() { return m_oEmitter; }
	void SetDefaultParamList(const int& id) { m_iDefaultList = id; }
	// A state for the game with the settings of a list; -1 for the default ones. The caller owns it.
	AMiniGameState* CreateMiniGame(AUnit* unit, EnumeratedMiniGameType type, const int& list, const bool& fadeIn);
	void AddList(const int& id);
	void RemoveList(const int& id);
	// These add the list if there is none. SetParam replaces the settings of the same name.
	void AddParam(const int& list, const AParams& arguments, const AParams& variables);
	void SetParam(const int& list, const AParams& arguments, const AParams& variables);
	void ClearAllParams();

	static void TSTDCALL ToggleCheatVehicleShootMode();

	static Toshi::TClass m_sClass;

private:
	static constexpr unsigned char CHEAT_VEHICLE_SHOOT = 1; // our name

	static bool TSTDCALL OnMiniGameEvent(AMiniGameController* controller, AMiniGameState* state,
	                                     AMiniGameState::MiniGameEvent* event);
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	MiniGameParamListNode* FindNodeByID(const int& id);
	MiniGameParamListNode& GetList(const int& id); // our name; adds it if there is none

	static unsigned char m_uiCheats;

	Toshi::TNodeList<MiniGameParamListNode> m_oLists;
	int m_iDefaultList = -1;
	Toshi::TListener<AMiniGameController, AMiniGameState, AMiniGameState::MiniGameEvent> m_oMiniGameListener;
	Toshi::TEmitter<AMiniGameController, MiniGameControllerEvent> m_oEmitter{this};
};

JPOG_ASSERT_SIZE(AMiniGameController, 0x38);
