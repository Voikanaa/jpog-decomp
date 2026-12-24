#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

class ASaveData;

// The neural nets of the units (SimJP.exe). Not written yet: only what finished code uses.
class AUnitNNManager : public Toshi::TObject
{
public:
	AUnitNNManager();
	AUnitNNManager(const AUnitNNManager&) = delete;
	AUnitNNManager& operator=(const AUnitNNManager&) = delete;
	~AUnitNNManager() override;
	Toshi::TClass& GetClass() const override;

	void Create();

	static Toshi::TClass m_sClass;

private:
	unsigned char m_abUnknown[0x14 - sizeof(void*)]; // its members
};
