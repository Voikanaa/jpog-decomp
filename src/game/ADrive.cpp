#include "game/ADrive.h"

#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/ADriveGroups.h"
#include "game/ASaveData.h"
#include "game/AUnitFood.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <cstdarg>

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(ADrive, TObject)
JPOG_DEFINE_ABSTRACT_CLASS(ADriveGroup, TObject)
JPOG_DEFINE_ABSTRACT_CLASS(ADriveSystem, TObject)
JPOG_DEFINE_CLASS(ADriveManager, TObject)

// The original leaves the type, N and A to the derived classes.
ADrive::ADrive() : m_oValue{0, 0.0f}, m_fLastValue(0.0f), m_uiType(0), m_fN(0.0f), m_fA(0.0f)
{
}

ADrive::~ADrive() = default;

bool ADrive::Create(unsigned int index, const AActiveUnit& unit)
{
	m_oValue.m_uiType = index;
	Update(unit);
	return true;
}

void ADrive::Update(const AActiveUnit& unit)
{
	const float need = Need(unit);
	const float value = (m_fA + 1.0f - m_fN) * Avail(unit) + m_fN;
	m_oValue.m_fValue = need * (value > 1.0f ? 1.0f : value);
}

bool ADrive::Serialise(ASaveData& data)
{
	data.PutValue("Type", m_uiType);
	data.PutValue("ValueIDX", m_oValue.m_uiType);
	data.PutValue("ValueVal", m_oValue.m_fValue);
	data.PutValue("Prev", m_fLastValue);
	return true;
}

bool ADrive::Deserialise(ASaveData& data)
{
	data.GetValue("Type", m_uiType);
	data.GetValue("ValueIDX", m_oValue.m_uiType);
	data.GetValue("ValueVal", m_oValue.m_fValue);
	data.GetValue("Prev", m_fLastValue);
	return true;
}

unsigned int ADrive::GetDriveType()
{
	return m_uiType;
}

unsigned int ADrive::GetDriveTypeA()
{
	return m_uiType;
}

ADriveValue ADrive::GetDriveValue()
{
	return m_oValue;
}

float ADrive::GetLastDriveValue()
{
	return m_fLastValue;
}

void ADrive::SetLastDriveValue(float value)
{
	m_fLastValue = value;
}

float ADrive::GetN()
{
	return m_fN;
}

float ADrive::GetA()
{
	return m_fA;
}

ADriveGroup::ADriveGroup() : m_iNumDrives(0), m_ppDrives(nullptr)
{
}

ADriveGroup::~ADriveGroup()
{
	for (int i = 0; i < m_iNumDrives; ++i)
		delete m_ppDrives[i];
	delete[] m_ppDrives;
}

void ADriveGroup::UpdateDrives(const AActiveUnit& unit)
{
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Update(unit);
}

bool ADriveGroup::Serialise(ASaveData& data)
{
	data.StartSubSection("DriveGroup");
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Serialise(data);
	data.EndSubSection("DriveGroup");
	return true;
}

bool ADriveGroup::Deserialise(ASaveData& data)
{
	data.StartSubSection("DriveGroup");
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Deserialise(data);
	data.EndSubSection("DriveGroup");
	return true;
}

ADriveValue ADriveGroup::Result()
{
	const ADriveValue best = CalcDriveGroup();
	return {m_ppDrives[best.m_uiType]->GetDriveType(), best.m_fValue};
}

ADriveValue ADriveGroup::Hysteresis(ADrive& drive, float low, float high)
{
	ADriveValue value = drive.GetDriveValue();
	if (value.m_fValue >= low && value.m_fValue <= high)
		value.m_fValue = drive.GetLastDriveValue();
	else
		drive.SetLastDriveValue(value.m_fValue);
	return value;
}

void ADriveGroup::InitHysteresis(ADrive& drive, float low, float high)
{
	float value = drive.GetDriveValue().m_fValue;
	if (value >= low && value <= high)
		value = high - value > value - low ? low : high;
	drive.SetLastDriveValue(value);
}

ADriveValue ADriveGroup::Clamp(const ADriveValue& value, float highest)
{
	return {value.m_uiType, value.m_fValue > highest ? highest : value.m_fValue};
}

ADriveValue ADriveGroup::Threshold(const ADriveValue& value, float lowest)
{
	return {value.m_uiType, value.m_fValue > lowest ? value.m_fValue : 0.0f};
}

ADriveValue ADriveGroup::Max(unsigned int count, ...)
{
	std::va_list values;
	va_start(values, count);
	ADriveValue best = va_arg(values, ADriveValue);
	for (unsigned int i = 1; i < count; ++i)
	{
		const ADriveValue value = va_arg(values, ADriveValue);
		if (value.m_fValue > best.m_fValue)
			best = value;
	}
	va_end(values);
	return best;
}

ADriveSystem::ADriveSystem() : m_iNumGroups(0), m_ppGroups(nullptr)
{
}

ADriveSystem::~ADriveSystem()
{
	for (int i = 0; i < m_iNumGroups; ++i)
		delete m_ppGroups[i];
	delete[] m_ppGroups;
}

void ADriveSystem::UpdateDrives(const AActiveUnit& unit)
{
	for (int i = 0; i < m_iNumGroups; ++i)
		m_ppGroups[i]->UpdateDrives(unit);
}

bool ADriveSystem::Serialise(ASaveData& data)
{
	data.StartSubSection("DriveSystem");
	for (int i = 0; i < m_iNumGroups; ++i)
		m_ppGroups[i]->Serialise(data);
	data.EndSubSection("DriveSystem");
	return true;
}

bool ADriveSystem::Deserialise(ASaveData& data)
{
	data.StartSubSection("DriveSystem");
	for (int i = 0; i < m_iNumGroups; ++i)
		m_ppGroups[i]->Deserialise(data);
	data.EndSubSection("DriveSystem");
	return true;
}

unsigned char ADriveSystem::CalcPrimaryDrive()
{
	for (int i = 0; i < m_iNumGroups; ++i)
	{
		const ADriveValue result = m_ppGroups[i]->Result();
		if (Subsume(result.m_fValue))
			return static_cast<unsigned char>(result.m_uiType);
	}
	return 1;
}

bool ADriveSystem::Subsume(float value)
{
	return value > 0.0f;
}

// The random time spreads the units' updates.
ADriveManager::ADriveManager() : m_ucPrimaryDrive(0), m_pSystem(nullptr), m_fTime(jpog::GetGameRandom().GetFloat())
{
}

ADriveManager::~ADriveManager()
{
	delete m_pSystem;
}

bool ADriveManager::Create(const AActiveUnit& unit)
{
	if (unit.IsDinosaur() || unit.IsA(AUnitFood::m_sClass))
		m_pSystem = new ADinosaurDriveSystem();
	else if (unit.IsHuman())
		m_pSystem = new AHumanDriveSystem();
	if (m_pSystem == nullptr)
		return false;
	m_pSystem->Create(unit);
	return true;
}

bool ADriveManager::Serialise(ASaveData& data)
{
	data.StartSubSection("DriveManager");
	// Communicating, directives and commands don't continue in a loaded game.
	if (m_ucPrimaryDrive == 14 || m_ucPrimaryDrive == 18 || m_ucPrimaryDrive == 19)
		m_ucPrimaryDrive = 1;
	data.PutValue("Drive", m_ucPrimaryDrive);
	data.PutValue("UpdateInterval", m_fTime);
	if (m_pSystem != nullptr) // not checked in the original
		m_pSystem->Serialise(data);
	data.EndSubSection("DriveManager");
	return true;
}

bool ADriveManager::Deserialise(ASaveData& data)
{
	data.StartSubSection("DriveManager");
	data.GetValue("Drive", m_ucPrimaryDrive);
	data.GetValue("UpdateInterval", m_fTime);
	if (m_pSystem != nullptr) // not checked in the original
		m_pSystem->Deserialise(data);
	data.EndSubSection("DriveManager");
	return true;
}

void ADriveManager::CalcPrimaryDrive(const AActiveUnit& unit, float time)
{
	if (m_pSystem == nullptr)
		return;
	m_fTime += time;
	AAnimatableObject* object = unit.GetAnimatableObject();
	if (m_fTime > (object != nullptr && object->IsRender() ? 1.0f : 3.0f))
	{
		UpdateDrives(unit);
		m_ucPrimaryDrive = m_pSystem->CalcPrimaryDrive();
		m_fTime = 0.0f;
	}
}

void ADriveManager::UpdateDrives(const AActiveUnit& unit)
{
	if (m_pSystem != nullptr)
		m_pSystem->UpdateDrives(unit);
}

void ADriveManager::ForceRefresh()
{
	m_fTime = 3.0f;
}

unsigned char ADriveManager::GetPrimaryDrive() const
{
	return m_ucPrimaryDrive;
}

void ADriveManager::SetPrimaryDrive(unsigned char drive)
{
	m_ucPrimaryDrive = drive;
}
