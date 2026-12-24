#include "game/AFlockManager.h"

#include "game/ASaveData.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AFlockManager, TObject)

AFlockManager::AFlockManager() : m_bRenderDebugData(false)
{
}

AFlockManager::~AFlockManager() = default;

bool AFlockManager::Create()
{
	return true;
}

void AFlockManager::Update(float)
{
	for (AFlock* flock = m_oFlocks.Begin(); flock != m_oFlocks.End(); flock = flock->Next())
		flock->CalcFlockGroupParams();
}

bool AFlockManager::Serialise(ASaveData& data)
{
	data.StartSubSection("Flocks");
	data.PutValue("NumFlocks", m_oFlocks.Count());
	for (AFlock* flock = m_oFlocks.Begin(); flock != m_oFlocks.End(); flock = flock->Next())
		flock->Serialise(data);
	data.EndSubSection("Flocks");
	return true;
}

bool AFlockManager::Deserialise(ASaveData& data)
{
	data.StartSubSection("Flocks");
	int count = 0;
	data.GetValue("NumFlocks", count);
	for (int i = 0; i < count; ++i)
		CreateFlock()->Deserialise(data);
	data.EndSubSection("Flocks");
	return true;
}

AFlock* AFlockManager::CreateFlock()
{
	auto* flock = new AFlock;
	m_oFlocks.InsertTail(flock);
	return flock;
}

bool AFlockManager::DestroyFlock(AFlock* flock)
{
	m_oFlocks.Remove(flock);
	delete flock;
	return true;
}

bool AFlockManager::JoinFlock(AFlock* flock, unsigned int id)
{
	return flock->AddUnitInternal(id);
}

bool AFlockManager::LeaveFlock(AFlock* flock, unsigned int id)
{
	flock->RemoveUnitInternal(id);
	return flock->GetFlockSize() == 1 && DestroyFlock(flock);
}

bool AFlockManager::MergeFlocks(AFlock* flock, AFlock* other)
{
	flock->AddFlock(other);
	return other->GetFlockSize() == 0 && DestroyFlock(other);
}

void AFlockManager::RenderDebugData()
{
	if (!m_bRenderDebugData)
		return;
	for (AFlock* flock = m_oFlocks.Begin(); flock != m_oFlocks.End(); flock = flock->Next())
		flock->RenderDebugData();
}

bool AFlockManager::GetRenderDebugData()
{
	return m_bRenderDebugData;
}

void AFlockManager::SetRenderDebugData(bool isOn)
{
	m_bRenderDebugData = isOn;
}
