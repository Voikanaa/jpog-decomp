#include "toshi/input/TInputInterface.h"

#include "toshi/input/TInputDevice.h"

namespace Toshi
{

TClass TInputInterface::m_sClass("TInputInterface", &TObject::m_sClass, CreateObject, CreateObjectInPlace,
                                 InitialiseStatic, DeinitialiseStatic, 0x10000);

TInputInterface::TInputInterface() : m_bExclusiveMode(false), m_oInputEmitter(this), m_oDeviceChangeEmitter(this)
{
}

TInputInterface::~TInputInterface() = default;

TClass& TInputInterface::GetClass() const
{
	return m_sClass;
}

bool TInputInterface::Initialise()
{
	return true;
}

bool TInputInterface::Deinitialise()
{
	for (TInputDevice* device = m_oDevices.Begin(); device != m_oDevices.End(); device = device->Next())
	{
		device->Unacquire();
		device->Release();
	}
	return true;
}

bool TInputInterface::AcquireAll()
{
	bool all = true;
	for (TInputDevice* device = m_oDevices.Begin(); device != m_oDevices.End(); device = device->Next())
		all &= device->Acquire();
	return all;
}

bool TInputInterface::UnacquireAll()
{
	bool all = true;
	for (TInputDevice* device = m_oDevices.Begin(); device != m_oDevices.End(); device = device->Next())
		all &= device->Unacquire();
	return all;
}

bool TInputInterface::FlushAll()
{
	bool all = true;
	for (TInputDevice* device = m_oDevices.Begin(); device != m_oDevices.End(); device = device->Next())
		all &= device->Flush();
	return all;
}

void TInputInterface::SetExclusiveMode(bool exclusive)
{
	m_bExclusiveMode = exclusive;
}

bool TInputInterface::GetExclusiveMode() const
{
	return m_bExclusiveMode;
}

int TInputInterface::ProcessEvents(float deltaTime)
{
	for (TInputDevice* device = m_oDevices.Begin(); device != m_oDevices.End(); device = device->Next())
	{
		if (device->IsAcquired())
			device->Update(deltaTime);
	}
	int count = 0;
	for (TInputDevice* device = m_oDevices.Begin(); device != m_oDevices.End(); device = device->Next())
	{
		if (device->IsAcquired())
			count += device->ProcessEvents(m_oInputEmitter, deltaTime);
	}
	return count;
}

void TInputInterface::StopAllRepeats()
{
	for (TInputDevice* device = m_oDevices.Begin(); device != m_oDevices.End(); device = device->Next())
		device->StopAllRepeats();
}

void TInputInterface::AddDevice(TInputDevice* device)
{
	if (device == nullptr)
		return;
	m_oDevices.InsertTail(device);
	device->SetInputInterface(this);
}

void TInputInterface::RemoveDevice(TInputDevice* device)
{
	if (device == nullptr)
		return;
	m_oDevices.Remove(device);
	device->SetInputInterface(nullptr);
}

// The class is abstract.
TObject* TSTDCALL TInputInterface::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL TInputInterface::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TSTDCALL TInputInterface::InitialiseStatic()
{
}

void TSTDCALL TInputInterface::DeinitialiseStatic()
{
}

// ---------------------------------------------------------------------------------------------
// InputEvent
// ---------------------------------------------------------------------------------------------

TInputInterface::InputEvent::InputEvent(TInputDevice* source, int doodad, EventType type)
    : m_iDoodad(doodad), m_eType(type), m_bMagnitudeFloat(false), m_iAxisCount(0), m_pSource(source), m_aiMagnitude{}
{
}

TInputInterface::InputEvent::InputEvent(TInputDevice* source, int doodad, EventType type, int magnitude)
    : m_iDoodad(doodad), m_eType(type), m_bMagnitudeFloat(false), m_iAxisCount(1), m_pSource(source),
      m_aiMagnitude{magnitude}
{
}

TInputInterface::InputEvent::InputEvent(TInputDevice* source, int doodad, EventType type, int x, int y)
    : m_iDoodad(doodad), m_eType(type), m_bMagnitudeFloat(false), m_iAxisCount(2), m_pSource(source),
      m_aiMagnitude{x, y}
{
}

TInputInterface::InputEvent::InputEvent(TInputDevice* source, int doodad, EventType type, float magnitude)
    : m_iDoodad(doodad), m_eType(type), m_bMagnitudeFloat(true), m_iAxisCount(1), m_pSource(source),
      m_afMagnitude{magnitude}
{
}

TInputInterface::InputEvent::InputEvent(TInputDevice* source, int doodad, EventType type, float x, float y)
    : m_iDoodad(doodad), m_eType(type), m_bMagnitudeFloat(true), m_iAxisCount(2), m_pSource(source), m_afMagnitude{x, y}
{
}

TInputInterface::InputEvent& TInputInterface::InputEvent::operator=(const InputEvent& other) = default;

int TInputInterface::InputEvent::GetDoodad() const
{
	return m_iDoodad;
}

TInputInterface::EventType TInputInterface::InputEvent::GetEventType() const
{
	return m_eType;
}

TInputDevice* TInputInterface::InputEvent::GetSource() const
{
	return m_pSource;
}

signed char TInputInterface::InputEvent::GetAxisCount() const
{
	return m_iAxisCount;
}

bool TInputInterface::InputEvent::IsMagnitudeFloat() const
{
	return m_bMagnitudeFloat;
}

bool TInputInterface::InputEvent::IsMagnitudeInt() const
{
	return !m_bMagnitudeFloat;
}

int TInputInterface::InputEvent::GetMagnitudeInt(int axis) const
{
	if (!m_bMagnitudeFloat)
		return m_aiMagnitude[axis];
	if (m_afMagnitude[axis] < -0.5f)
		return -1;
	return m_afMagnitude[axis] > 0.5f ? 1 : 0;
}

float TInputInterface::InputEvent::GetMagnitudeFloat(int axis) const
{
	return m_bMagnitudeFloat ? m_afMagnitude[axis] : static_cast<float>(m_aiMagnitude[axis]);
}

} // namespace Toshi
