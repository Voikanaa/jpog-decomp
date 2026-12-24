#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"

class ASaveData;

// The herds of the dinosaurs (SimJP.exe). Not written yet: only what finished code uses.
class AFlockManager : public Toshi::TObject
{
public:
	AFlockManager();
	AFlockManager(const AFlockManager&) = delete;
	AFlockManager& operator=(const AFlockManager&) = delete;
	~AFlockManager() override;
	Toshi::TClass& GetClass() const override;

	bool Create();
	void Update(float time);
	void RenderDebugData();
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static Toshi::TClass m_sClass;

private:
	unsigned char m_abUnknown[0x18 - sizeof(void*)]; // its members
};
