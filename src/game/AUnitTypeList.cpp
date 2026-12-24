#include "game/AUnitTypeList.h"

#include "game/UnitLink.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitTypeList, TObject)
JPOG_DEFINE_CLASS(AVisitorMemory, TObject)

AUnitTypeList::AUnitTypeList() = default;
AUnitTypeList::~AUnitTypeList() = default;

void AUnitTypeList::AddUnitType(const TClass& unitClass)
{
	if (Find(unitClass) == m_oClasses.End())
		m_oClasses.InsertTail(new Toshi::TConstNodeWrapper<TClass>(&unitClass));
}

void AUnitTypeList::AddUnitType(const AUnit& unit)
{
	AddUnitType(jpog::GetUnitClass(unit));
}

AUnitTypeList::List::Iterator AUnitTypeList::Find(const TClass& unitClass)
{
	auto* node = m_oClasses.Begin();
	while (node != m_oClasses.End() && node->m_pObject != &unitClass)
		node = node->Next();
	return node;
}

AVisitorMemory::AVisitorMemory() = default;
AVisitorMemory::~AVisitorMemory() = default;

void AVisitorMemory::SeenDinosaur(const AUnit& dinosaur)
{
	m_oSeenDinosaurs.AddUnitType(dinosaur);
}
