#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

class ASaveData;

// The diseases of the dinosaurs (SimJP.exe). Not written yet: only what finished code uses.
class ADiseaseManager : public Toshi::TObject
{
public:
	ADiseaseManager();
	ADiseaseManager(const ADiseaseManager&) = delete;
	ADiseaseManager& operator=(const ADiseaseManager&) = delete;
	~ADiseaseManager() override;
	Toshi::TClass& GetClass() const override;

	bool Create();
	void Update(float time);
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

private:
	unsigned char m_abUnknown[0x4C - sizeof(void*)]; // its members
};
