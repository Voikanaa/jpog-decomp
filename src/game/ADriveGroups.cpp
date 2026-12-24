#include "game/ADriveGroups.h"

#include "game/ADriveTypes.h"
#include "game/ASaveData.h"
#include "toshi/render/DefineClass.h"

#include <cstddef>

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ABiologicalDriveGroup, ADriveGroup)
JPOG_DEFINE_CLASS(ACommandDriveGroup, ADriveGroup)
JPOG_DEFINE_CLASS(ADirectiveDriveGroup, ADriveGroup)
JPOG_DEFINE_CLASS(AHumanBioDriveGroup, ADriveGroup)
JPOG_DEFINE_CLASS(AHumanPsychDriveGroup, ADriveGroup)
JPOG_DEFINE_CLASS_WITH_VERSION(APsychologicalDriveGroup, ADriveGroup, 0x20000)
JPOG_DEFINE_CLASS(ASelfPreservationDriveGroup, ADriveGroup)
JPOG_DEFINE_CLASS(ADinosaurDriveSystem, ADriveSystem)
JPOG_DEFINE_CLASS(AHumanDriveSystem, ADriveSystem)

const int AHumanDriveSystem::scm_iNumGroups = 4;

namespace
{

template <class T, std::size_t Count> T** CopyToHeap(T* const (&objects)[Count], int& count)
{
	T** copy = new T*[Count];
	for (std::size_t i = 0; i < Count; ++i)
		copy[i] = objects[i];
	count = static_cast<int>(Count);
	return copy;
}

} // namespace

ABiologicalDriveGroup::ABiologicalDriveGroup() = default;
ABiologicalDriveGroup::~ABiologicalDriveGroup() = default;

bool ABiologicalDriveGroup::Create(const AActiveUnit& unit)
{
	ADrive* const drives[] = {new ATerritoryDrive(), new AFlockDrive(),  new ASleepDrive(),
	                          new ASickDrive(),      new AHungerDrive(), new AThirstDrive(),
	                          new ADefecateDrive(),  new AStressDrive(), new ALureDrive()};
	m_ppDrives = CopyToHeap(drives, m_iNumDrives);
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Create(static_cast<unsigned int>(i), unit);
	InitHysteresis(*m_ppDrives[2], 0.1f, 1.01f);
	InitHysteresis(*m_ppDrives[6], 0.05f, 0.9f);
	InitHysteresis(*m_ppDrives[3], 0.1f, 0.8f);
	InitHysteresis(*m_ppDrives[4], 0.25f, 0.75f);
	InitHysteresis(*m_ppDrives[5], 0.17f, 0.8f);
	return true;
}

ADriveValue ABiologicalDriveGroup::CalcDriveGroup()
{
	const ADriveValue stress = Threshold(m_ppDrives[7]->GetDriveValue(), 0.95f);
	const ADriveValue flock = m_ppDrives[1]->GetDriveValue();
	const ADriveValue lure = m_ppDrives[8]->GetDriveValue();
	const ADriveValue territory = m_ppDrives[0]->GetDriveValue();
	const ADriveValue urgent = Threshold(Max(4, stress, flock, lure, territory), 0.15f);
	if (urgent.m_fValue > 0.0f)
		return urgent;

	const ADriveValue sleep = Hysteresis(*m_ppDrives[2], 0.1f, 1.01f);
	const ADriveValue defecate = Threshold(Hysteresis(*m_ppDrives[6], 0.05f, 0.9f), 0.8f);
	const ADriveValue sick = Hysteresis(*m_ppDrives[3], 0.1f, 0.8f);
	const ADriveValue thirst = Threshold(Hysteresis(*m_ppDrives[5], 0.17f, 0.8f), 0.35f);
	const ADriveValue hunger = Threshold(Hysteresis(*m_ppDrives[4], 0.25f, 0.75f), 0.35f);
	return Threshold(Max(5, sleep, defecate, sick, thirst, hunger), 0.15f);
}

ACommandDriveGroup::ACommandDriveGroup() = default;
ACommandDriveGroup::~ACommandDriveGroup() = default;

bool ACommandDriveGroup::Create(const AActiveUnit& unit)
{
	ADrive* const drives[] = {new ACommandDrive()};
	m_ppDrives = CopyToHeap(drives, m_iNumDrives);
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Create(static_cast<unsigned int>(i), unit);
	return true;
}

ADriveValue ACommandDriveGroup::CalcDriveGroup()
{
	return m_ppDrives[0]->GetDriveValue();
}

ADirectiveDriveGroup::ADirectiveDriveGroup() = default;
ADirectiveDriveGroup::~ADirectiveDriveGroup() = default;

bool ADirectiveDriveGroup::Create(const AActiveUnit& unit)
{
	ADrive* const drives[] = {new ADirectiveDrive()};
	m_ppDrives = CopyToHeap(drives, m_iNumDrives);
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Create(static_cast<unsigned int>(i), unit);
	return true;
}

ADriveValue ADirectiveDriveGroup::CalcDriveGroup()
{
	return m_ppDrives[0]->GetDriveValue();
}

AHumanBioDriveGroup::AHumanBioDriveGroup() = default;
AHumanBioDriveGroup::~AHumanBioDriveGroup() = default;

bool AHumanBioDriveGroup::Create(const AActiveUnit& unit)
{
	ADrive* const drives[] = {new AExhaustionDrive(), new AHungerDrive(), new AThirstDrive(), new ADefecateDrive(),
	                          new ALeaveParkDrive()};
	m_ppDrives = CopyToHeap(drives, m_iNumDrives);
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Create(static_cast<unsigned int>(i), unit);
	return true;
}

ADriveValue AHumanBioDriveGroup::CalcDriveGroup()
{
	const ADriveValue exhaustion = Hysteresis(*m_ppDrives[0], 0.3f, 1.0f);
	const ADriveValue hunger = Hysteresis(*m_ppDrives[1], 0.3f, 0.6f);
	const ADriveValue thirst = Hysteresis(*m_ppDrives[2], 0.3f, 0.7f);
	const ADriveValue defecate = Hysteresis(*m_ppDrives[3], 0.4f, 0.6f);
	const ADriveValue leavePark = m_ppDrives[4]->GetDriveValue();
	return Threshold(Max(5, exhaustion, hunger, thirst, defecate, leavePark), 0.2f);
}

AHumanPsychDriveGroup::AHumanPsychDriveGroup() = default;
AHumanPsychDriveGroup::~AHumanPsychDriveGroup() = default;

bool AHumanPsychDriveGroup::Create(const AActiveUnit& unit)
{
	ADrive* const drives[] = {new AExhaustionDrive(), new AHungerDrive(), new AThirstDrive()};
	m_ppDrives = CopyToHeap(drives, m_iNumDrives);
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Create(static_cast<unsigned int>(i), unit);
	return true;
}

ADriveValue AHumanPsychDriveGroup::CalcDriveGroup()
{
	const ADriveValue exhaustion = Hysteresis(*m_ppDrives[0], 0.3f, 1.0f);
	const ADriveValue hunger = Hysteresis(*m_ppDrives[1], 0.3f, 0.6f);
	const ADriveValue thirst = Hysteresis(*m_ppDrives[2], 0.3f, 0.7f);
	return Threshold(Max(3, exhaustion, hunger, thirst), 0.2f);
}

APsychologicalDriveGroup::APsychologicalDriveGroup() = default;
APsychologicalDriveGroup::~APsychologicalDriveGroup() = default;

bool APsychologicalDriveGroup::Create(const AActiveUnit& unit)
{
	ADrive* const drives[] = {new APlayDrive(), new ADefTerritoryDrive()};
	m_ppDrives = CopyToHeap(drives, m_iNumDrives);
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Create(static_cast<unsigned int>(i), unit);
	return true;
}

bool APsychologicalDriveGroup::Deserialise(ASaveData& data)
{
	if (data.GetClassVersionMajor(m_sClass) >= 2)
		return ADriveGroup::Deserialise(data);
	// Older saves have two more drives.
	data.StartSubSection("DriveGroup");
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Deserialise(data);
	ACommunicateDrive().Deserialise(data);
	AMateDrive().Deserialise(data);
	data.EndSubSection("DriveGroup");
	return true;
}

ADriveValue APsychologicalDriveGroup::CalcDriveGroup()
{
	return Max(2, m_ppDrives[0]->GetDriveValue(), m_ppDrives[1]->GetDriveValue());
}

ASelfPreservationDriveGroup::ASelfPreservationDriveGroup() = default;
ASelfPreservationDriveGroup::~ASelfPreservationDriveGroup() = default;

bool ASelfPreservationDriveGroup::Create(const AActiveUnit& unit)
{
	ADrive* const drives[] = {new ADeadDrive(),   new ASedateDrive(), new AExhaustionDrive(), new AFleeDrive(),
	                          new ADefendDrive(), new AHurtDrive(),   new AMusterDrive()};
	m_ppDrives = CopyToHeap(drives, m_iNumDrives);
	for (int i = 0; i < m_iNumDrives; ++i)
		m_ppDrives[i]->Create(static_cast<unsigned int>(i), unit);
	InitHysteresis(*m_ppDrives[2], 0.3f, 0.98f);
	return true;
}

ADriveValue ASelfPreservationDriveGroup::CalcDriveGroup()
{
	const ADriveValue dead = m_ppDrives[0]->GetDriveValue();
	const ADriveValue sedate = m_ppDrives[1]->GetDriveValue();
	const ADriveValue muster = m_ppDrives[6]->GetDriveValue();
	const ADriveValue flee = m_ppDrives[3]->GetDriveValue();
	const ADriveValue defend = m_ppDrives[4]->GetDriveValue();
	const ADriveValue exhaustion = Threshold(Hysteresis(*m_ppDrives[2], 0.3f, 0.98f), 0.98f);
	const ADriveValue hurt = m_ppDrives[5]->GetDriveValue();
	const ADriveValue best = Max(7, dead, sedate, muster, flee, defend, exhaustion, hurt);
	return Threshold(best, 0.5f * m_ppDrives[best.m_uiType]->GetA());
}

ADinosaurDriveSystem::ADinosaurDriveSystem() = default;
ADinosaurDriveSystem::~ADinosaurDriveSystem() = default;

bool ADinosaurDriveSystem::Create(const AActiveUnit& unit)
{
	ADriveGroup* const groups[] = {new ACommandDriveGroup(), new ASelfPreservationDriveGroup(),
	                               new ADirectiveDriveGroup(), new ABiologicalDriveGroup(),
	                               new APsychologicalDriveGroup()};
	m_ppGroups = CopyToHeap(groups, m_iNumGroups);
	for (int i = 0; i < m_iNumGroups; ++i)
		m_ppGroups[i]->Create(unit);
	return true;
}

AHumanDriveSystem::AHumanDriveSystem() = default;
AHumanDriveSystem::~AHumanDriveSystem() = default;

bool AHumanDriveSystem::Create(const AActiveUnit& unit)
{
	ADriveGroup* const groups[] = {new ASelfPreservationDriveGroup(), new ADirectiveDriveGroup(),
	                               new AHumanBioDriveGroup(), new AHumanPsychDriveGroup()};
	m_ppGroups = CopyToHeap(groups, m_iNumGroups);
	for (int i = 0; i < m_iNumGroups; ++i)
		m_ppGroups[i]->Create(unit);
	return true;
}
