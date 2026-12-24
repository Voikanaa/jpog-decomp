#pragma once

#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

class PPropertyValue;

// Tells the player what happens in the park (SimJP.exe). Not written yet: only what finished code uses.
class AParkEventSystem
{
public:
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit);
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit, const PPropertyValue& value);
	void AddLocationEvent(int event, const Toshi::TVector3& position, const PPropertyValue& value,
	                      const PPropertyValue& value2);
};
