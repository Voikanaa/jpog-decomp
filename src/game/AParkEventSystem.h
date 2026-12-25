#pragma once

#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"

namespace Toshi
{
class TVector3;
} // namespace Toshi

class PPropertyValue;

class AParkEventInfo
{
public:
	int m_iNumValues; // in its text; our name, original +0x24
};

// Tells the player what happens in the park (SimJP.exe). Not written yet: only what finished code uses.
class AParkEventSystem
{
public:
	static AParkEventSystem* TSTDCALL GetParkEventSystem();
	// The number of the event is that of its description in the game's data.
	void AddEvent(int event, bool, unsigned int, float);
	void AddEvent(int event, const PPropertyValue& value, bool, unsigned int, float);
	void AddEvent(int event, const PPropertyValue& value, const PPropertyValue& value2, bool, unsigned int, float);
	void AddEvent(int event, const PPropertyValue& value, const PPropertyValue& value2, const PPropertyValue& value3,
	              bool, unsigned int, float);
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit);
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit, const PPropertyValue& value);
	void AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy> unit, const PPropertyValue& value,
	                  const PPropertyValue& value2);
	AParkEventInfo* GetParkEventInfo(int event);
	bool IsFolderSetEmpty() const; // no messages
	void AddLocationEvent(int event, const Toshi::TVector3& position);
	void AddLocationEvent(int event, const Toshi::TVector3& position, const PPropertyValue& value);
	void AddLocationEvent(int event, const Toshi::TVector3& position, const PPropertyValue& value,
	                      const PPropertyValue& value2);
};
