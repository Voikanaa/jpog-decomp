#include "game/AUnitBehaviourMgr.h"

#include "game/AFSMParser.h"
#include "game/GameKernel.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TNodeList;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitBehaviourMgr, TObject)

namespace
{

template <class T> T* Find(const TNodeList<T>& list, const char* name)
{
	for (T* node = list.Begin(); node != list.End(); node = node->Next())
	{
		if (node->m_sName.CompareNoCase(name, -1) == 0)
			return node;
	}
	return nullptr;
}

} // namespace

AUnitBehaviourMgr::AUnitBehaviourMgr()
    : m_pFunctions(new TNodeList<AFunctionMap>), m_pMachines(new TNodeList<AFSM>), m_pUnits(new TNodeList<AUnitFSM>)
{
}

AUnitBehaviourMgr::~AUnitBehaviourMgr()
{
	delete m_pFunctions;
	delete m_pMachines;
	delete m_pUnits;
}

void AUnitBehaviourMgr::Create()
{
}

AFunctionMap* AUnitBehaviourMgr::RegisterBehaviourFn(const char* name, const AFnPtrWrapper& function,
                                                     AFunctionMap::GetConstant getConstant)
{
	if (AFunctionMap* known = GetFunctionMap(name))
		return known;
	auto* map = new AFunctionMap;
	map->m_sName = name;
	map->m_oFunction = function;
	map->m_fnGetConstant = getConstant;
	m_pFunctions->InsertTail(map);
	return map;
}

void AUnitBehaviourMgr::LoadBehaviour(const TCString& unit, const TCString& path, const TCString& name,
                                      unsigned int behaviour)
{
	AUnitFSM* unitMachines = nullptr;
	if (unit.Length() != 0)
	{
		unitMachines = GetUnitFSM(unit);
		if (!unitMachines)
		{
			unitMachines = new AUnitFSM;
			unitMachines->m_sName = unit.GetString(0);
			m_pUnits->InsertTail(unitMachines);
		}
	}

	AFSM* machine = GetFSM(name.GetString(0));
	if (!machine)
	{
		AFSMParser parser;
		machine = new AFSM;
		machine->m_sName = name.GetString(0);
		if (!parser.LoadFSMFile(this, path, machine, false))
		{
			delete machine;
			return;
		}
		m_pMachines->InsertTail(machine);
	}
	if (unitMachines)
		unitMachines->m_apMachines[behaviour] = machine;
}

void AUnitBehaviourMgr::LoadBehaviourCallable(const TCString& path, const TCString& name)
{
	if (GetFSM(name.GetString(0)))
		return;
	AFSMParser parser;
	auto* machine = new AFSM;
	machine->m_sName = name.GetString(0);
	if (!parser.LoadFSMFile(this, path, machine, true))
	{
		delete machine;
		return;
	}
	m_pMachines->InsertTail(machine);
}

AUnitFSM* AUnitBehaviourMgr::GetUnitFSM(const TCString& unit)
{
	return Find(*m_pUnits, unit.GetString(0));
}

AFunctionMap* AUnitBehaviourMgr::GetFunctionMap(const char* name)
{
	return Find(*m_pFunctions, name);
}

AFSM* AUnitBehaviourMgr::GetFSM(const char* name)
{
	return Find(*m_pMachines, name);
}
