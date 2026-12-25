#pragma once

#include "game/ADiseaseManager.h"
#include "game/AServiceTarget.h"

// A dinosaur that a ranger shoots vaccines at (SimJP.exe).
class AVaccinateServiceTarget : public AServiceTarget
{
public:
	AVaccinateServiceTarget();
	explicit AVaccinateServiceTarget(AUnit* unit);
	AVaccinateServiceTarget(const AVaccinateServiceTarget&) = delete;
	AVaccinateServiceTarget& operator=(const AVaccinateServiceTarget&) = delete;
	~AVaccinateServiceTarget() override;

	Toshi::TClass& GetClass() const override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	bool IsMatch(AUnit* unit) const override;
	bool IsMatch(AServiceTarget& other) const override; // the same unit and vaccines
	bool IsValid() const override;

	bool GetVaccinate(DISEASE_TYPES disease) const;
	void AddVaccine(DISEASE_TYPES disease);
	void RemoveVaccine(DISEASE_TYPES disease);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool m_abVaccines[DISEASE_COUNT] = {};
};
JPOG_ASSERT_SIZE(AVaccinateServiceTarget, 0x30);
