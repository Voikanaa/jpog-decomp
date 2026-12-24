#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

// Something that a script or the player told a unit to do.
struct ADirectiveNode : Toshi::TNodeList<ADirectiveNode>::TNode
{
	unsigned int m_uiType;
};

JPOG_ASSERT_SIZE(ADirectiveNode, 0x10);

// What a unit was told to do, the most important first (SimJP.exe).
class ADirectivesList : public Toshi::TObject
{
public:
	ADirectivesList();
	~ADirectivesList() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	enum eDirectiveTypesEnum : int; // names unknown

	bool NewDirective(unsigned int type);          // comes first
	bool NewDirective(const ADirectiveNode& node); // comes last
	bool DeleteDirective();                        // the first one; false if there is none
	const ADirectiveNode* GetDirective() const;    // the first one, or null
	bool IsEmpty() const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TNodeList<ADirectiveNode> m_oDirectives;
	Toshi::TNodeList<ADirectiveNode> m_oUnused;
};

JPOG_ASSERT_SIZE(ADirectivesList, 0x24);
