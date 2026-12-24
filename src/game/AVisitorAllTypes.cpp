#include "game/AVisitorAllTypes.h"

#include "game/AAttachmentObjectTypeData.h"
#include "game/AConstants.h"
#include "game/ALocale.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/ParkState.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;

namespace
{

// Numbers of texts (Data/GUI/Locales).
enum TextID : int
{
	TEXT_FEMALE_FIRST_NAMES = 0x3000,
	TEXT_MALE_FIRST_NAMES = 0x3028,
	TEXT_LAST_NAMES = 0x3052,
	TEXT_LOCATIONS = 0x307E,
	TEXT_VIP_MALE_FIRST_NAME = 0x30BC,
	TEXT_VIP_FEMALE_FIRST_NAME = 0x30BD,
	TEXT_VIP_LAST_NAME = 0x30BE,
	TEXT_VIP_LOCATION = 0x30BF,
	TEXT_NEUTRAL = 0x30C0,
	TEXT_VIOLENT = 0x30C1,
	TEXT_NONVIOLENT = 0x30C2,
	TEXT_ENVIRONMENTAL = 0x30C3
};

TLString GetText(int id)
{
	return Toshi::TSystem::GetLocale()->Get(id);
}

// Null if it is missing, which the original doesn't check.
const PProperties* GetSection(const PProperties& properties, const char* name)
{
	const PPropertyValue* section = properties.GetProperty(Toshi::TSystem::GetCStringPool()->Get(name));
	return section == nullptr ? nullptr : section->GetProperties();
}

template <class Value> void Read(Value& value, const char* name, const PProperties* properties)
{
	if (properties != nullptr)
		AUnitFactoryUnitType::GetUnitAttribute(value, name, properties);
}

const PProperties* GetSubSection(const char* name, int index, const PProperties* properties)
{
	return properties == nullptr ? nullptr : AUnitFactoryUnitType::GetSubSection(name, index, properties);
}

bool IsVip(const AVisitorNameInfo& name)
{
	return name.m_uiFirstName >= AVisitorNameInfo::VIP;
}

unsigned char GetRandomNumber(int count)
{
	return static_cast<unsigned char>(jpog::GetGameRandom().GetInt(0, count));
}

} // namespace

AVisitorNameInfo& AVisitorNameInfo::operator=(const AVisitorNameInfo& other) = default;

JPOG_DEFINE_CLASS(AVisitorAllTypes, TObject)

AVisitorAllTypes::AVisitorAllTypes()
    : m_oTypes(10, 0), m_iNumFemaleFirstNames(0), m_iNumMaleFirstNames(0), m_iNumLastNames(0), m_iNumLocations(0),
      m_iBaseNumLocations(0), m_oAttachmentAnimations(true)
{
}

AVisitorAllTypes::~AVisitorAllTypes()
{
	for (int i = 0; i < m_oTypes.GetNumElements(); ++i)
		delete m_oTypes[i];
	for (const AAttachmentObjectTypeData* attachment : m_apAttachments) // the original leaks these
		delete attachment;
}

void AVisitorAllTypes::CreateIfNeeded()
{
	if (m_oTypes.GetNumElements() == 0)
		Create();
}

void AVisitorAllTypes::Create()
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(Toshi::TCString("Data/VTypes.ini"), properties))
		return;

	const PProperties* names = GetSection(properties, "VisitorNames");
	Read(m_iNumMaleFirstNames, "NumMaleFirstNames", names);
	Read(m_iNumFemaleFirstNames, "NumFemaleFirstNames", names);
	Read(m_iNumLastNames, "NumLastNames", names);
	Read(m_iNumLocations, "NumLocations", names);
	Read(m_iBaseNumLocations, "BaseNumLocations", names);

	LoadTypeSection(GetSection(properties, "NeutralTypes"), AVisitorTypeInfo::EXPERIENCE_NEUTRAL);
	LoadTypeSection(GetSection(properties, "ViolentTypes"), AVisitorTypeInfo::EXPERIENCE_VIOLENT);
	LoadTypeSection(GetSection(properties, "NonViolentTypes"), AVisitorTypeInfo::EXPERIENCE_NONVIOLENT);
	LoadTypeSection(GetSection(properties, "EnvironmentalTypes"), AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL);
	LoadAttachments(GetSection(properties, "Attachments"));

	// Neutral visitors enjoy everything, the others mostly what they come for.
	const float special = AConstants::GetFloatConstant(AConstantTypes::VisSpecialisedExperienceModifier);
	for (int type = 0; type < NUM_EXPERIENCE_TYPES; ++type)
	{
		float values[AQualities::QUALITY_COUNT];
		for (int quality = 0; quality < AQualities::QUALITY_COUNT; ++quality)
			values[quality] = type == quality ? special : type == AVisitorTypeInfo::EXPERIENCE_NEUTRAL ? 1.0f : 0.0f;
		m_aExperienceModifiers[type].SetValues(values);
	}
}

void AVisitorAllTypes::LoadTypeSection(const PProperties* properties,
                                       AVisitorTypeInfo::VisitorExperienceType experienceType)
{
	int count = 0;
	Read(count, "NumTypes", properties);
	for (int i = 0; i < count; ++i)
	{
		const PProperties* section = GetSubSection("Type", i, properties);
		if (section == nullptr)
			continue;
		TPCString typeName;
		Read(typeName, "TypeName", section);
		auto* type = new AVisitorTypeInfo();
		type->Load(typeName, experienceType, section);
		m_oTypes.Push(type);
	}
}

void AVisitorAllTypes::LoadAttachments(const PProperties* properties)
{
	m_oAttachmentAnimations.m_sStationary = "umb_lp";
	m_oAttachmentAnimations.m_aWalk[0] = "umb_lp";
	// The file also has "NumAttachments", which the original reads but doesn't use.
	for (int i = 0; i < NUM_ATTACHMENTS; ++i)
	{
		const PProperties* section = GetSubSection("Attachment", i, properties);
		int numStart = 0;
		int numEnd = 0;
		Read(numStart, "NumStartData", section);
		Read(numEnd, "NumEndData", section);
		auto* attachment = new AAttachmentObjectTypeData();
		m_apAttachments[i] = attachment;
		Read(attachment->m_sModel, "Model", section);
		Read(attachment->m_iSkin, "Skin", section);
		Read(attachment->m_fShadowRadius, "ShadowRadius", section);
		attachment->m_pMoveAnimations = &m_oAttachmentAnimations;
		for (int index = 0; index < numStart; ++index)
		{
			attachment->m_oStart.Push(jpog::AttachmentAnimation());
			LoadAttachmentDataSection(i, 0, index, GetSubSection("StartData", index, section));
		}
		for (int index = 0; index < numEnd; ++index)
		{
			attachment->m_oEnd.Push(jpog::AttachmentAnimation());
			LoadAttachmentDataSection(i, 1, index, GetSubSection("EndData", index, section));
		}
	}
}

void AVisitorAllTypes::LoadAttachmentDataSection(int attachment, int isEnd, int index, const PProperties* properties)
{
	AAttachmentObjectTypeData& data = *m_apAttachments[attachment];
	jpog::AttachmentAnimation& animation = isEnd == 0 ? data.m_oStart[index] : data.m_oEnd[index];
	TPCString owner;
	TPCString object;
	Read(owner, "OwnerAnim", properties);
	Read(object, "ObjectAnim", properties);
	Read(animation.attachTime, "AttachTime", properties);
	animation.ownerAnimation.Initialise(owner->GetString(0));
	animation.objectAnimation.Initialise(object->GetString(0));
}

unsigned char AVisitorAllTypes::GetNumTypes()
{
	return static_cast<unsigned char>(m_oTypes.GetNumElements());
}

AVisitorTypeInfo& AVisitorAllTypes::GetTypeInfo(unsigned char type)
{
	return *m_oTypes[type];
}

int AVisitorAllTypes::FindType(int experienceType, unsigned int flags)
{
	for (int i = 0; i < GetNumTypes(); ++i)
	{
		if (m_oTypes[i]->GetExperienceType() == experienceType && m_oTypes[i]->GetFlags() == flags)
			return i;
	}
	return -1;
}

unsigned char AVisitorAllTypes::ChooseRandomVisitorType()
{
	constexpr int MAX_CANDIDATES = 8;
	const AVisitorTypeInfo::VisitorExperienceType experienceType = jpog::GetRandomVisitorExperienceType();
	unsigned char candidates[MAX_CANDIDATES] = {};
	int count = 0;
	for (int i = 0; i < m_oTypes.GetNumElements() && count < MAX_CANDIDATES; ++i)
	{
		if (m_oTypes[i]->GetExperienceType() == experienceType && !m_oTypes[i]->IsSpecial())
			candidates[count++] = static_cast<unsigned char>(i);
	}
	return candidates[count == 0 ? 0 : jpog::GetGameRandom().GetInt(0, count)];
}

const AExperienceModifiers* AVisitorAllTypes::GetExperienceModifiersForType(int type)
{
	return &m_aExperienceModifiers[m_oTypes[type & 0xFF]->GetExperienceType()];
}

AAttachmentObjectTypeData* AVisitorAllTypes::GetAttachmentTypeData(int attachment)
{
	return m_apAttachments[attachment];
}

void AVisitorAllTypes::AssignRandomVisitorName(AVisitorNameInfo& name, bool isMale)
{
	name.m_uiFirstName = GetRandomNumber(isMale ? m_iNumMaleFirstNames : m_iNumFemaleFirstNames);
	name.m_uiLastName = GetRandomNumber(m_iNumLastNames);
	const float rating = jpog::GetParkSummary().rating;
	int numLocations = m_iNumLocations;
	if (!(jpog::GetGameRandom().GetFloat() < AConstants::GetFloatConstant(AConstantTypes::VisAnyLocationChance)))
	{
		const float added = rating * static_cast<float>(m_iNumLocations - m_iBaseNumLocations);
		numLocations = m_iBaseNumLocations + static_cast<int>(std::lrint(static_cast<double>(added)));
	}
	name.m_uiLocation = GetRandomNumber(numLocations);
}

void AVisitorAllTypes::AssignRandomVisitorName(AVisitorNameInfo& name, const AVisitorTypeInfo& type)
{
	if (type.IsVip())
		name = {AVisitorNameInfo::VIP, AVisitorNameInfo::VIP, AVisitorNameInfo::VIP};
	else
		AssignRandomVisitorName(name, type.IsMale());
}

TLString AVisitorAllTypes::GetVisitorName(const AVisitorNameInfo& name, bool isMale, AVisitorNameInfo::Style style)
{
	const TLString first = GetFirstVisitorName(name, isMale);
	switch (style)
	{
	case AVisitorNameInfo::STYLE_FIRST_AND_LAST_NAME:
		return ALocale::FormatTags(Toshi::TSystem::GetLocale()->Get("FieldFormat_FirstNameLastName"),
		                           PPropertyValue(first), PPropertyValue(GetSecondVisitorName(name, isMale)));
	case AVisitorNameInfo::STYLE_FIRST_NAME_AND_LOCATION:
		return ALocale::FormatTags(Toshi::TSystem::GetLocale()->Get("FieldFormat_FirstNameLocation"),
		                           PPropertyValue(first), PPropertyValue(GetVisitorLocationName(name, isMale)));
	}
	return TLString();
}

TLString AVisitorAllTypes::GetFirstVisitorName(const AVisitorNameInfo& name, bool isMale)
{
	if (IsVip(name))
		return GetText((isMale ? TEXT_VIP_MALE_FIRST_NAME : TEXT_VIP_FEMALE_FIRST_NAME) + name.m_uiFirstName -
		               AVisitorNameInfo::VIP);
	return GetText((isMale ? TEXT_MALE_FIRST_NAMES : TEXT_FEMALE_FIRST_NAMES) + name.m_uiFirstName);
}

TLString AVisitorAllTypes::GetSecondVisitorName(const AVisitorNameInfo& name, bool)
{
	return GetText(IsVip(name) ? TEXT_VIP_LAST_NAME + name.m_uiLastName - AVisitorNameInfo::VIP
	                           : TEXT_LAST_NAMES + name.m_uiLastName);
}

TLString AVisitorAllTypes::GetVisitorLocationName(const AVisitorNameInfo& name, bool)
{
	return GetText(IsVip(name) ? TEXT_VIP_LOCATION + name.m_uiLocation - AVisitorNameInfo::VIP
	                           : TEXT_LOCATIONS + name.m_uiLocation);
}

void AVisitorAllTypes::AppendNameWithTypePostfix(unsigned char type, Toshi::TWString& text)
{
	static constexpr int TEXTS[NUM_EXPERIENCE_TYPES] = {TEXT_VIOLENT, TEXT_NONVIOLENT, TEXT_ENVIRONMENTAL,
	                                                    TEXT_NEUTRAL};
	text += Toshi::TWString("\n (");
	text += GetText(TEXTS[m_oTypes[type]->GetExperienceType()]).GetLocalisedString();
	text += Toshi::TWString(")");
}
