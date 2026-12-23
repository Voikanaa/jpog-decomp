#pragma once

#include "common/abi.h"
#include "toshi/kernel/TObject.h"

// A button of the `.gui` files (PGUICore.dll). Only its class, to recognise one.
class PGUIPushButton
{
public:
	TIMPORT_DATA static Toshi::TClass m_sClass;
};
