#pragma once

#include "common/abi.h"
#include "toshi/kernel/TObject.h"

// What every class of the game with a TClass declares; toshi/render/DefineClass.h defines it. What follows is private.
#define JPOG_DECLARE_GAME_CLASS() \
public: \
	Toshi::TClass& GetClass() const override; \
	static Toshi::TClass m_sClass; \
\
private: \
	static Toshi::TObject* TSTDCALL CreateObject(); \
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory); \
	static void TSTDCALL InitialiseStatic(); \
	static void TSTDCALL DeinitialiseStatic();
