#pragma once

#include "common/layout.h"
#include "game/ADialogFieldManager.h"
#include "toshi/kernel/containers/TNodeList.h"

class AGameDialog;
class AUnit;
class PProperties;

// A widget of a dialog that shows a value of the game, and that can let the player change it (SimJP.exe). The dialogs
// get the values by name from their AAccessorCollection.
class ADialogField : public Toshi::TObject, public Toshi::TNodeList<ADialogField>::TNode
{
public:
	using ParamTransformFunction = ADialogFieldManager::ParamTransformFunction;

	ADialogField();
	explicit ADialogField(const char* name, ParamTransformFunction transform = nullptr);
	~ADialogField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// Reads the block "Field" of a `.gui` file. False if something is missing.
	virtual bool Deserialise(const char* name, const PProperties* properties);
	virtual void Connect(AGameDialog* dialog); // finds the widget
	virtual void Update(AUnit* unit);
	// Shows a value, after the transformation.
	void Update(const PPropertyValue& value, bool canDecrease, bool canIncrease);

	AGameDialog* GetDialog() const;
	Toshi::TPCString GetGUIName() const; // of the widget
	Toshi::TPCString GetVarName() const; // of the value

protected:
	virtual void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) = 0;

	// The value's name is that of the widget, without "#" and what follows: several widgets can show the same value.
	void SetName(const char* name);

	Toshi::TPCString m_sGUIName;
	Toshi::TPCString m_sVarName;
	ParamTransformFunction m_pTransform; // or null
	AGameDialog* m_pDialog;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(ADialogField, 0x20);
