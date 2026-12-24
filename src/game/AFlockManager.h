#pragma once

#include "common/layout.h"
#include "game/AFlock.h"

// The herds of the dinosaurs (SimJP.exe).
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
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	AFlock* CreateFlock();
	bool DestroyFlock(AFlock* flock);
	bool JoinFlock(AFlock* flock, unsigned int id);  // see AFlock::AddUnitInternal
	bool LeaveFlock(AFlock* flock, unsigned int id); // deletes the herd and gives true if only one is left
	bool MergeFlocks(AFlock* flock, AFlock* other);  // deletes the other one and gives true if all could join

	void RenderDebugData();
	bool GetRenderDebugData();
	void SetRenderDebugData(bool isOn);

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TNodeList<AFlock> m_oFlocks;
	bool m_bRenderDebugData;
};

JPOG_ASSERT_SIZE(AFlockManager, 0x18);
