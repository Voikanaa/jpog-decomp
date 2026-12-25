#pragma once

#include "common/abi.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AUnit;
class AUnitProxy;

namespace Toshi
{
class TGUIScreen;
class TGUIScreenPaintEvent;
class TVector3;
} // namespace Toshi

// The unit that the player has selected, and the one that the mouse points at (SimJP.exe).
class AUnitSelection : public Toshi::TTask
{
public:
	enum UnitSelectionType : int; // the marks around the unit; 0 without
	enum UnitSelectionColour      // our names
	{
		COLOUR_WHITE,
		COLOUR_BLUE,
		COLOUR_YELLOW,
		COLOUR_RED,
		COLOUR_RED_TOO // the same
	};

	class UnitSelectionEvent
	{
	public:
		UnitSelectionEvent(Toshi::TManagedPtr<AUnitProxy> unit, UnitSelectionType type,
		                   const Toshi::TGUIColour& colour);
		UnitSelectionEvent(const UnitSelectionEvent& other);
		UnitSelectionEvent& operator=(const UnitSelectionEvent& other);
		~UnitSelectionEvent();

		Toshi::TManagedPtr<AUnitProxy> GetUnit(); // null if there is none any more
		UnitSelectionType GetType();
		Toshi::TGUIColour GetColour();

	private:
		Toshi::TManagedPtr<AUnitProxy> m_pUnit;
		UnitSelectionType m_eType;
		Toshi::TGUIColour m_oColour;
	};

	AUnitSelection();
	AUnitSelection(const AUnitSelection&) = delete;
	AUnitSelection& operator=(const AUnitSelection&) = delete;
	~AUnitSelection() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;

	AUnit* GetSelectedUnit(); // or null
	void GetSelectedUnit(Toshi::TManagedPtr<AUnitProxy>& unit);
	void SetSelectedUnit(const AUnit* unit);
	void SetSelection(const AUnit* unit, UnitSelectionType type);
	void SetSelectionType(UnitSelectionType type);
	void SetSelectionColour(UnitSelectionColour colour);
	void SetSelectionColour(float red, float green, float blue, float alpha);
	static Toshi::TGUIColour TSTDCALL GetSelectionColour(UnitSelectionColour colour);

	void SetTargetedUnit(const AUnit* unit);
	void SetTarget(const AUnit* unit, UnitSelectionType type);
	void SetTargetColour(UnitSelectionColour colour);
	void SetTargetColour(float red, float green, float blue, float alpha);

	// Of each change.
	Toshi::TEmitter<AUnitSelection, UnitSelectionEvent>& GetUnitSelectionEmitter();
	Toshi::TEmitter<AUnitSelection, UnitSelectionEvent>& GetUnitTargetEmitter();

	// Selects another unit, if there is one.
	void SelectNextUnit();
	void SelectPrevUnit();
	void SelectNextUnitSameType();
	void SelectPrevUnitSameType();
	void SelectNextUnitNearest();
	void SelectPrevUnitNearest();
	static AUnit* TSTDCALL GetNextUnit(AUnit* unit);
	static AUnit* TSTDCALL GetPrevUnit(AUnit* unit);
	static AUnit* TSTDCALL GetNextUnitSameType(AUnit* unit);
	static AUnit* TSTDCALL GetPrevUnitSameType(AUnit* unit);
	static AUnit* TSTDCALL GetNextNearestUnit(AUnit* unit);
	static AUnit* TSTDCALL GetPrevNearestUnit(AUnit* unit);

	// Where to look at: a part of its body or, for buildings, above the ground.
	static void TSTDCALL GetExactUnitPosition(AUnit* unit, Toshi::TVector3& position);
	void SetStateUpdatedNeeded(); // of the skeleton, before the next GetExactUnitPosition

	// The names of all units, over them.
	void EnableCallouts(bool isEnabled);
	bool IsCalloutEnabled() const;
	void GenerateCallouts(); // for one frame
	static bool TSTDCALL RenderCallouts(AUnitSelection* selection, Toshi::TGUIScreen* screen,
	                                    Toshi::TGUIScreenPaintEvent* event);

protected:
	// `direction` is 1 for the next one and -1 for the previous.
	void SelectUnit(AUnit*(TSTDCALL* getUnit)(AUnit* unit, int direction), int direction);
	static AUnit* TSTDCALL GetUnitGlobal(AUnit* unit, int direction);
	static AUnit* TSTDCALL GetUnitSameType(AUnit* unit, int direction);
	static AUnit* TSTDCALL GetUnitNearest(AUnit* unit, int direction);

	void UpdateSelectionListeners();
	void UpdateTargetListeners();

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static float m_afSelectionColour[][4];
	static bool m_bStateUpdateNeeded;

	Toshi::TManagedPtr<AUnitProxy> m_pSelected;
	UnitSelectionType m_eSelectionType;
	Toshi::TGUIColour m_oSelectionColour;
	Toshi::TManagedPtr<AUnitProxy> m_pTarget;
	UnitSelectionType m_eTargetType;
	Toshi::TGUIColour m_oTargetColour;
	float m_fTime; // not used
	bool m_bCalloutsEnabled;
	Toshi::TEmitter<AUnitSelection, UnitSelectionEvent> m_oSelectionEmitter;
	Toshi::TEmitter<AUnitSelection, UnitSelectionEvent> m_oTargetEmitter;
};
