#pragma once

#include "common/layout.h"
#include "game/AExperienceModifiers.h"
#include "game/AMoveAnimationSet.h"
#include "game/AVisitorNameInfo.h"
#include "game/AVisitorTypeInfo.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"

class AAttachmentObjectTypeData;
class PProperties;

// The types of visitors, their names and what they can carry (SimJP.exe), from Data/VTypes.ini.
class AVisitorAllTypes : public Toshi::TObject
{
public:
	AVisitorAllTypes();
	AVisitorAllTypes(const AVisitorAllTypes&) = delete;
	AVisitorAllTypes& operator=(const AVisitorAllTypes&) = delete;
	~AVisitorAllTypes() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void CreateIfNeeded(); // reads the file

	unsigned char GetNumTypes();
	AVisitorTypeInfo& GetTypeInfo(unsigned char type);
	int FindType(int experienceType, unsigned int flags); // the first one with exactly these flags, or -1
	// A normal one of those that the park attracts; 0 if there are none.
	unsigned char ChooseRandomVisitorType();
	const AExperienceModifiers* GetExperienceModifiersForType(int type);

	// The four umbrellas (by what the visitor comes to see), a balloon, a toy and a bag.
	AAttachmentObjectTypeData* GetAttachmentTypeData(int attachment);

	// Better parks have visitors from more places.
	void AssignRandomVisitorName(AVisitorNameInfo& name, bool isMale);
	void AssignRandomVisitorName(AVisitorNameInfo& name, const AVisitorTypeInfo& type);
	Toshi::TLString GetVisitorName(const AVisitorNameInfo& name, bool isMale, AVisitorNameInfo::Style style);
	Toshi::TLString GetFirstVisitorName(const AVisitorNameInfo& name, bool isMale);
	Toshi::TLString GetSecondVisitorName(const AVisitorNameInfo& name, bool isMale);
	Toshi::TLString GetVisitorLocationName(const AVisitorNameInfo& name, bool isMale);
	// Appends "(Thrill Seeker)" or the like in a new line.
	void AppendNameWithTypePostfix(unsigned char type, Toshi::TWString& text);

private:
	static constexpr int NUM_ATTACHMENTS = 7;
	static constexpr int NUM_EXPERIENCE_TYPES = AVisitorTypeInfo::EXPERIENCE_NEUTRAL + 1;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void Create();
	void LoadTypeSection(const PProperties* properties, AVisitorTypeInfo::VisitorExperienceType experienceType);
	void LoadAttachments(const PProperties* properties);
	void LoadAttachmentDataSection(int attachment, int isEnd, int index, const PProperties* properties);

	Toshi::TArray<AVisitorTypeInfo*> m_oTypes;
	int m_iNumFemaleFirstNames;
	int m_iNumMaleFirstNames;
	int m_iNumLastNames;
	int m_iNumLocations;
	int m_iBaseNumLocations; // of a park without a rating
	AAttachmentObjectTypeData* m_apAttachments[NUM_ATTACHMENTS] = {};
	AMoveAnimationSet m_oAttachmentAnimations;
	AExperienceModifiers m_aExperienceModifiers[NUM_EXPERIENCE_TYPES];
};

JPOG_ASSERT_SIZE(AVisitorAllTypes, 0x124);
