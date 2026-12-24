#include "game/AApplication.h"

#include "game/ADummyTask.h"
#include "game/ALocale.h"
#include "game/ARootTask.h"
#include "game/ASteerTraits.h"
#include "game/ActiveUnitInfo.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/memory/TFreeList.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/kernel/strings/TWStringPool.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TTextureResourceHAL.h"
#include "toshi/renderd3d/TVertexBlockResource.h"

using namespace Toshi;

AApplication g_oTheApp;

TKernelInterface* jpog::GetGameKernel()
{
	return g_oTheApp.GetKernel();
}

// No park and nothing to save yet.

jpog::ParkSummary jpog::GetParkSummary()
{
	return ParkSummary();
}

void jpog::SerialiseRootTask(ASaveData&)
{
}

void jpog::DeserialiseRootTask(ASaveData&)
{
}

// jpog.exe has no park with a terrain yet.
float jpog::GetGroundHeight(float, float)
{
	return 0.0f;
}

void jpog::PutOnGround(Toshi::TVector3& position)
{
	position.y = 0.0f;
}

Toshi::TRandom& jpog::GetGameRandom()
{
	static TRandom random; // the root task doesn't have it yet
	return random;
}

// No units yet either, so nobody calls these.

const Toshi::TManagedPtr<AUnitProxy>& jpog::GetUnitProxy(const AUnit&)
{
	static const Toshi::TManagedPtr<AUnitProxy> none;
	return none;
}

unsigned int jpog::GetUnitId(const AUnit&)
{
	return 0;
}

const ASteerTraits& jpog::GetUnitSteerTraits(AUnit&)
{
	static const ASteerTraits none;
	return none;
}

const TClass& jpog::GetUnitClass(const AUnit&)
{
	return Toshi::TObject::m_sClass;
}

AUnitFactoryUnitType* jpog::GetUnitType(const AUnit&)
{
	return nullptr;
}

void jpog::SetUnitType(AUnit&, AUnitFactoryUnitType*)
{
}

bool jpog::IsUnitDying(const AUnit&)
{
	return false;
}

bool jpog::DoesHaveUnitCountIdentifier(AUnit&)
{
	return false;
}

void jpog::SetUnitCountIdentifier(AUnit&, unsigned int)
{
}

AUnit* jpog::CreateUnit(const TClass&)
{
	return nullptr;
}

void jpog::ForEachUnit(const std::function<void(AUnit&)>&)
{
}

AAnimationSystem* jpog::GetAnimationSystem()
{
	return g_oTheApp.GetRootTask()->GetAnimationSystem();
}

Toshi::TResource* jpog::GetSceneNode()
{
	return nullptr;
}

AVisitorTypeInfo::VisitorExperienceType jpog::GetRandomVisitorExperienceType()
{
	return AVisitorTypeInfo::EXPERIENCE_NEUTRAL;
}

Toshi::TLString jpog::GetCommandKeyName(const TPCString&)
{
	return TLString();
}

void jpog::CallUnit(AVisibleUnit&, const AAnimFnPtrWrapper&, const AAnimBreakpoint&)
{
}

bool jpog::AlertCameraOfBreakout(ASecurityCameraComponent&, const Toshi::TVector2&,
                                 const Toshi::TManagedPtr<AUnitProxy>&)
{
	return false;
}

const jpog::ActiveUnitInfo& jpog::GetActiveUnitInfo(const AActiveUnit&)
{
	std::abort();
}

const jpog::ActiveUnitInfo* jpog::FindDinosaur(unsigned int)
{
	return nullptr;
}

bool jpog::IsVehicle(const AUnit&)
{
	return false;
}

// SimJP.exe 0x4846C0. The original sizes the free lists through inline access to their static
// members; the exported GetFreeList functions reach the same objects.
bool AApplication::OnCreate(int argc, char** const argv)
{
	TSystem::CreateCStringPoolExplicit("data/strpool.dat", 0x400, 12000);
	PProperties::GetFreeList().SetCapacity(5500);
	PProperties::GetFreeList().SetGrowSize(250);
	PProperties::PProperty::GetFreeList().SetCapacity(40000);
	PProperties::PProperty::GetFreeList().SetGrowSize(2000);
	TGUIWidgetAction::GetFreeList().SetCapacity(32);
	TLocalisedString::GetFreeList().SetCapacity(5000);
	TPooledCString::GetFreeList().SetCapacity(2000);
	TPooledWString::GetFreeList().SetCapacity(4000);
	TTextureResourceHAL::GetFreeList().SetCapacity(256);
	TIndexBlockResource::GetFreeList().SetCapacity(200);
	TVertexBlockResource::GetFreeList().SetCapacity(450);

	TSystem::GetLocale()->LoadInfo(TCString("Data/GUI/Locales/Locales.txt"));
	TMemory::DebugPrintHALMemInfo(nullptr);
	ALocale::SetMeasurementSystem(ALocale::MeasurementSystem_Metric);

	GetKernel()->LoadInterface(TCString("TGUIInterface"));
	GetKernel()->LoadInterface(TCString("PGUICore"));
	const_cast<TClass*>(TClass::Find("TGUIInterface", nullptr))->InitialiseStatic();

	m_pRenderTask = CreateRootTask(const_cast<char*>("RenderTask"));
	m_pUpdate3Task = CreateRootTask(const_cast<char*>("Update3"));
	m_pUpdate2Task = CreateRootTask(const_cast<char*>("Update2"));
	m_pUpdate1Task = CreateRootTask(const_cast<char*>("Update1"));
	m_pInputTask = CreateRootTask(const_cast<char*>("InputTask"));

	TScheduler* scheduler = GetKernel()->GetScheduler();
	m_pRootTask = static_cast<ARootTask*>(scheduler->CreateTask(ARootTask::m_sClass, m_pUpdate2Task));
	if (m_pRootTask != nullptr)
	{
		if (!m_pRootTask->Create())
			return false;
		m_pRootTask->Activate(true);
	}
	scheduler->Debug_PrintTaskTree();
	return TApplication::OnCreate(argc, argv);
}

// Creates, activates and names one of the top-level task groups.
ADummyTask* AApplication::CreateRootTask(char* name)
{
	auto* task = static_cast<ADummyTask*>(GetKernel()->GetScheduler()->CreateTask(ADummyTask::m_sClass, nullptr));
	task->Create();
	task->Activate(true);
	task->SetName(name);
	return task;
}

// SimJP.exe 0x484DC0. The tasks are only marked dying; the scheduler deletes them with the kernel
// when the application object goes away at process exit.
bool AApplication::OnDestroy()
{
	m_pRootTask->DestroyTask();
	m_pInputTask->DestroyTask();
	m_pRenderTask->DestroyTask();
	return true;
}

ARootTask* AApplication::GetRootTask() const
{
	return m_pRootTask;
}

ADummyTask* AApplication::GetInputRootTask()
{
	return m_pInputTask;
}

ADummyTask* AApplication::GetUpdate1RootTask()
{
	return m_pUpdate1Task;
}

ADummyTask* AApplication::GetUpdate2RootTask()
{
	return m_pUpdate2Task;
}

ADummyTask* AApplication::GetUpdate3RootTask()
{
	return m_pUpdate3Task;
}

ADummyTask* AApplication::GetRenderRootTask()
{
	return m_pRenderTask;
}
