#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIPropertySpec.h"
#include "toshi/kernel/TObject.h"

// What the classes of PGUICore.dll repeat in their declarations. The definitions are in PGUIClassDefinition.h.

// `Info` describes the class to the GUI interface: TGUIWidgetInfo or TGUILayoutInfo.
#define PGUI_DECLARE_CLASS(Info, info) \
public: \
	Toshi::TClass& GetClass() const override; \
	PGUICORE_DATA static Toshi::TClass m_sClass; \
\
protected: \
	const Toshi::TArray<Toshi::TGUIPropertySpec*>* GetPropertyInfoSet() const override; \
	const Toshi::TSortedArray<Toshi::TGUIPropertySpec*, Toshi::TGUIPropertySpec::Comparator>* \
	GetPropertyInfoOrderedSet() const override; \
	PGUICORE_DATA static Toshi::TArray<Toshi::TGUIPropertySpec*>* ms_oPropertySet; \
	PGUICORE_DATA static Toshi::TSortedArray<Toshi::TGUIPropertySpec*, Toshi::TGUIPropertySpec::Comparator>* \
	    ms_oPropertySetOrdered; \
	PGUICORE_DATA static Toshi::Info* info; \
\
private: \
	static Toshi::TObject* TSTDCALL CreateObject(); \
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory); \
	static void TSTDCALL InitialiseStatic(); \
	static void TSTDCALL DeinitialiseStatic();

// A property the `.gui` files can set. `Val` says whether the value is valid.
#define PGUI_DECLARE_PROPERTY(name) \
	PPropertyValue Get_##name##_property() const; \
	void Set_##name##_property(const PPropertyValue& value); \
	bool Val_##name##_property(const PPropertyValue& value);
