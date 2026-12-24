#pragma once

#include "common/abi.h"
#include "game/ADiseaseManager.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"

class AAwardItem;
class AAwardManager;
class AResearchItem;
class AResearchManager;
class AUnitFactoryUnitType;
class PPropertyValue;

// What there has to be before something can be researched (SimJP.exe). The Create functions read a requirement from the
// game's data; null if it isn't valid.
class AResearchRequirement : public Toshi::TNodeList<AResearchRequirement>::TNode
{
public:
	AResearchRequirement();
	virtual ~AResearchRequirement();

	virtual bool IsSatisfied() = 0;
};

// One of these other items (SimJP.exe).
class AResearchItemRequirement : public AResearchRequirement
{
public:
	AResearchItemRequirement();
	~AResearchItemRequirement() override;

	bool IsSatisfied() override;
	static AResearchRequirement* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                             AResearchManager* manager);

private:
	Toshi::TArray<AResearchItem*> m_oItems;
};

// A unit of one of these types (SimJP.exe).
class AResearchUnitInParkRequirement : public AResearchRequirement
{
public:
	AResearchUnitInParkRequirement();
	~AResearchUnitInParkRequirement() override;

	bool IsSatisfied() override;
	static AResearchRequirement* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                             AResearchManager* manager);

private:
	Toshi::TArray<AUnitFactoryUnitType*> m_oUnitTypes;
};

// Never satisfied (SimJP.exe).
class AResearchParkRatingRequirement : public AResearchRequirement
{
public:
	AResearchParkRatingRequirement();
	~AResearchParkRatingRequirement() override;

	bool IsSatisfied() override;
	static AResearchRequirement* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                             AResearchManager* manager);
};

// The park's entrance (SimJP.exe).
class AResearchParkHasOpenedRequirement : public AResearchRequirement
{
public:
	AResearchParkHasOpenedRequirement();
	~AResearchParkHasOpenedRequirement() override;

	bool IsSatisfied() override;
	static AResearchRequirement* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                             AResearchManager* manager);
};

// A dinosaur that had this disease (SimJP.exe).
class AResearchDiseaseFoundRequirement : public AResearchRequirement
{
public:
	AResearchDiseaseFoundRequirement(DISEASE_TYPES disease);
	~AResearchDiseaseFoundRequirement() override;

	bool IsSatisfied() override;
	static AResearchRequirement* TSTDCALL Create(const PPropertyValue* value, AResearchItem* item,
	                                             AResearchManager* manager);

private:
	DISEASE_TYPES m_eDisease;
};

// What the player has to do for an award (SimJP.exe).
class AAwardRequirement : public Toshi::TNodeList<AAwardRequirement>::TNode
{
public:
	AAwardRequirement();
	virtual ~AAwardRequirement();

	virtual bool IsSatisfied() = 0;

protected:
	// From a name or an array of names; false if there is no such type.
	static bool TSTDCALL GetUnitList(const PPropertyValue* value, Toshi::TArray<AUnitFactoryUnitType*>& types);
};

// A dinosaur of one of these species (SimJP.exe).
class AAwardDinoInParkRequirement : public AAwardRequirement
{
public:
	AAwardDinoInParkRequirement();
	~AAwardDinoInParkRequirement() override;

	bool IsSatisfied() override;
	static AAwardRequirement* TSTDCALL Create(const PPropertyValue* value, AAwardItem* item, AAwardManager* manager);

private:
	int m_iMinDNA; // percent; not checked
	Toshi::TArray<AUnitFactoryUnitType*> m_oUnitTypes;
};

// Months without a dead visitor; never satisfied (SimJP.exe).
class AAwardVisitorSafetyRequirement : public AAwardRequirement
{
public:
	AAwardVisitorSafetyRequirement();
	~AAwardVisitorSafetyRequirement() override;

	bool IsSatisfied() override;
	static AAwardRequirement* TSTDCALL Create(const PPropertyValue* value, AAwardItem* item, AAwardManager* manager);

private:
	int m_iMonths;
};

// So many visitors of a type; never satisfied (SimJP.exe).
class AAwardVisitorEntryRequirement : public AAwardRequirement
{
public:
	AAwardVisitorEntryRequirement();
	~AAwardVisitorEntryRequirement() override;

	bool IsSatisfied() override;
	static AAwardRequirement* TSTDCALL Create(const PPropertyValue* value, AAwardItem* item, AAwardManager* manager);

private:
	int m_iVisitorType;
	int m_iCount;
};
