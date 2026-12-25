#pragma once

#include "common/abi.h"
#include "toshi/gui/TGUIPropertySpec.h"
#include "toshi/gui/TGUIWidgetInfo.h"
#include "toshi/kernel/TObject.h"

// What the game's own widget classes repeat in their declarations. PGUI_DEFINE_CLASS (PGUIClassDefinition.h) defines
// it, besides InitialiseStatic.
#define JPOG_DECLARE_GAME_WIDGET() \
public: \
	Toshi::TClass& GetClass() const override; \
	static Toshi::TClass m_sClass; \
	static const Toshi::TGUIWidgetInfo* TSTDCALL GetStaticWidgetInfo(); \
\
protected: \
	const Toshi::TArray<Toshi::TGUIPropertySpec*>* GetPropertyInfoSet() const override; \
	const Toshi::TSortedArray<Toshi::TGUIPropertySpec*, Toshi::TGUIPropertySpec::Comparator>* \
	GetPropertyInfoOrderedSet() const override; \
	static Toshi::TArray<Toshi::TGUIPropertySpec*>* ms_oPropertySet; \
	static Toshi::TSortedArray<Toshi::TGUIPropertySpec*, Toshi::TGUIPropertySpec::Comparator>* ms_oPropertySetOrdered; \
	static Toshi::TGUIWidgetInfo* ms_widget_info; \
\
private: \
	static Toshi::TObject* TSTDCALL CreateObject(); \
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory); \
	static void TSTDCALL InitialiseStatic(); \
	static void TSTDCALL DeinitialiseStatic();
