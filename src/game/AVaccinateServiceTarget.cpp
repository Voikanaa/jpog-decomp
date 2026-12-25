#include "game/AVaccinateServiceTarget.h"

#include "game/ASaveData.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AVaccinateServiceTarget, AServiceTarget)

AVaccinateServiceTarget::AVaccinateServiceTarget() = default;

AVaccinateServiceTarget::AVaccinateServiceTarget(AUnit* unit) : AServiceTarget(unit, TARGET_VACCINATE, 100, 0)
{
}

AVaccinateServiceTarget::~AVaccinateServiceTarget() = default;

bool AVaccinateServiceTarget::Serialise(ASaveData& data)
{
	AServiceTarget::Serialise(data);
	data.PutValue("NumDiseaseTypes", static_cast<int>(DISEASE_COUNT));
	data.PutValue("Vaccine", m_abVaccines, DISEASE_COUNT);
	return true;
}

bool AVaccinateServiceTarget::Deserialise(ASaveData& data)
{
	AServiceTarget::Deserialise(data);
	int numDiseases = 0; // not checked in the original either
	data.GetValue("NumDiseaseTypes", numDiseases);
	data.GetValue("Vaccine", m_abVaccines, DISEASE_COUNT);
	return true;
}

bool AVaccinateServiceTarget::IsMatch(AUnit* unit) const
{
	return AServiceTarget::IsMatch(unit);
}

bool AVaccinateServiceTarget::IsMatch(AServiceTarget& other) const
{
	if (other.GetType() != GetType() || other.GetUnit() != GetUnit())
		return false;
	const bool* vaccines = static_cast<AVaccinateServiceTarget&>(other).m_abVaccines;
	return std::equal(m_abVaccines, m_abVaccines + DISEASE_COUNT, vaccines);
}

bool AVaccinateServiceTarget::IsValid() const
{
	return GetUnit() != nullptr;
}

bool AVaccinateServiceTarget::GetVaccinate(DISEASE_TYPES disease) const
{
	return m_abVaccines[disease];
}

void AVaccinateServiceTarget::AddVaccine(DISEASE_TYPES disease)
{
	m_abVaccines[disease] = true;
}

void AVaccinateServiceTarget::RemoveVaccine(DISEASE_TYPES disease)
{
	m_abVaccines[disease] = false;
}
