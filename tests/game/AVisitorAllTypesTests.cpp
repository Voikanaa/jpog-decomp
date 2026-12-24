// The types of visitors, with a made up file and with the game's.

#include "game/AAttachmentObjectTypeData.h"
#include "game/AMoveAnimationSet.h"
#include "game/AVisitorAllTypes.h"
#include "game/TestGameKernel.h"
#include "game/TestParkState.h"
#include "game/UnitFiles.h"
#include "support/OriginalModule.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <set>
#include <string>

using jpog::test::g_eNextVisitor;
using Toshi::TCString;
using Toshi::TWString;

namespace
{

const char FILE_TEXT[] = R"(
VisitorNames { NumMaleFirstNames=2; NumFemaleFirstNames=1; NumLastNames=3; NumLocations=6; BaseNumLocations=2; }
NeutralTypes {
	NumTypes=2;
	Type[0] { TypeName=man; IsMale=1; }
	Type[1] { TypeName=vip; IsMale=1; IsVip=1; IsSpecial=1; }
}
ViolentTypes {
	NumTypes=3;
	Type[0] { TypeName=fan; IsMale=0; }
	Type[1] { TypeName=test; IsSpecial=1; }
	Type[2] { TypeName=boy; IsMale=1; }
}
NonViolentTypes { NumTypes=0; }
EnvironmentalTypes { NumTypes=1; Type[0] { TypeName=nerd; } }
Attachments {
	NumAttachments=1;
	Attachment[0] {
		Model=umbrella; Skin=4; ShadowRadius=1.5;
		NumStartData=1;
		StartData[0] { ObjectAnim="obj_norm_st"; OwnerAnim="obj_umb_up"; AttachTime=2.5; }
		NumEndData=2;
		EndData[0] { ObjectAnim="obj_norm_ed"; OwnerAnim="obj_umb_dn"; AttachTime=3.0; }
		EndData[1] { ObjectAnim="obj_fast_ed"; OwnerAnim="unknown"; AttachTime=1.0; }
	}
}
)";

std::string Text(const Toshi::TLString& text)
{
	return TCString(text.GetLocalisedString()).GetString(0);
}

template <class Identifier> void AddText(Identifier identifier, const char* text)
{
	Toshi::TSystem::GetLocale()->Insert(identifier, Toshi::TSystem::GetWStringPool()->Get(TWString(text).GetString(0)));
}

struct Fixture
{
	Fixture()
	{
		std::filesystem::create_directories(folder.Get() / "Data");
		folder.Write("Data/VTypes.ini", jpog::test::Bytes(FILE_TEXT, FILE_TEXT + sizeof(FILE_TEXT) - 1));
		jpog::test::SetGameFolder(folder.Get());
		types.CreateIfNeeded();
	}
	~Fixture()
	{
		g_eNextVisitor = AVisitorTypeInfo::EXPERIENCE_NEUTRAL;
		jpog::test::g_oPark = {};
	}

	jpog::test::TemporaryFolder folder{"jpog_visitor_types_tests"};
	TestGameKernel kernel;
	AVisitorAllTypes types;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "AVisitorAllTypes: the types")
{
	REQUIRE(types.GetNumTypes() == 6);
	types.CreateIfNeeded(); // has them already
	CHECK(types.GetNumTypes() == 6);
	CHECK(*types.GetTypeInfo(1).GetTypeName() == "vip");
	CHECK(types.GetTypeInfo(2).GetExperienceType() == AVisitorTypeInfo::EXPERIENCE_VIOLENT);
	CHECK(types.FindType(AVisitorTypeInfo::EXPERIENCE_NEUTRAL, 1) == 0);
	CHECK(types.FindType(AVisitorTypeInfo::EXPERIENCE_VIOLENT, 1) == 4);
	CHECK(types.FindType(AVisitorTypeInfo::EXPERIENCE_VIOLENT, 2) == -1);

	g_eNextVisitor = AVisitorTypeInfo::EXPERIENCE_VIOLENT;
	std::set<int> chosen;
	for (int i = 0; i < 100; ++i)
		chosen.insert(types.ChooseRandomVisitorType());
	CHECK(chosen == std::set<int>{2, 4}); // without the special one
	g_eNextVisitor = AVisitorTypeInfo::EXPERIENCE_NONVIOLENT;
	CHECK(types.ChooseRandomVisitorType() == 0);

	CHECK(types.GetExperienceModifiersForType(0)->GetValue(1) == 1.0f);
	CHECK(types.GetExperienceModifiersForType(2)->GetValue(1) == 0.0f);
}

TEST_CASE_FIXTURE(Fixture, "AVisitorAllTypes: what they carry")
{
	const AAttachmentObjectTypeData* umbrella = types.GetAttachmentTypeData(0);
	REQUIRE(umbrella != nullptr);
	CHECK(*umbrella->m_sModel == "umbrella");
	CHECK(umbrella->m_iSkin == 4);
	CHECK(umbrella->m_fShadowRadius == 1.5f);
	REQUIRE(umbrella->m_oStart.GetNumElements() == 1);
	CHECK(umbrella->m_oStart[0].objectAnimation.m_eState == OBJECT_ANIM_OBJ);
	CHECK(umbrella->m_oStart[0].objectAnimation.m_sName == "norm_st");
	CHECK(umbrella->m_oStart[0].ownerAnimation.m_sName == "umb_up");
	CHECK(umbrella->m_oStart[0].attachTime == 2.5f);
	REQUIRE(umbrella->m_oEnd.GetNumElements() == 2);
	CHECK(umbrella->m_oEnd[1].objectAnimation.m_sName == "fast_ed");
	CHECK_FALSE(umbrella->m_oEnd[1].ownerAnimation.IsStateValid());
	CHECK(umbrella->m_pMoveAnimations->m_sStationary == "umb_lp");
	CHECK(umbrella->m_pMoveAnimations->m_aWalk[0] == "umb_lp");
	CHECK(umbrella->m_pMoveAnimations->m_aWalk[1] == "bck_lp");
	REQUIRE(types.GetAttachmentTypeData(6) != nullptr); // isn't in the file
	CHECK(types.GetAttachmentTypeData(6)->m_oStart.GetNumElements() == 0);
}

TEST_CASE_FIXTURE(Fixture, "AVisitorAllTypes: names")
{
	std::set<int> firstNames;
	std::set<int> lastNames;
	std::set<int> locations;
	const auto assign = [&](bool isMale, float rating)
	{
		firstNames.clear();
		lastNames.clear();
		locations.clear();
		jpog::test::g_oPark.rating = rating;
		for (int i = 0; i < 300; ++i)
		{
			AVisitorNameInfo name{};
			types.AssignRandomVisitorName(name, isMale);
			firstNames.insert(name.m_uiFirstName);
			lastNames.insert(name.m_uiLastName);
			locations.insert(name.m_uiLocation);
		}
	};
	assign(true, 0.0f);
	CHECK(firstNames == std::set<int>{0, 1});
	CHECK(lastNames == std::set<int>{0, 1, 2});
	CHECK(locations == std::set<int>{0, 1});
	assign(false, 0.5f);
	CHECK(firstNames == std::set<int>{0});
	CHECK(locations == std::set<int>{0, 1, 2, 3});
	assign(false, 1.0f);
	CHECK(locations == std::set<int>{0, 1, 2, 3, 4, 5});

	AddText("FieldFormat_FirstNameLastName", "%1 %2");
	AddText("FieldFormat_FirstNameLocation", "%1 from %2");
	AddText(0x3001, "Ann");
	AddText(0x3029, "Bob");
	AddText(0x3054, "Lee");
	AddText(0x3081, "Mars");
	AddText(0x30BC, "Mr. President");
	AddText(0x30BD, "Mrs. President");
	AddText(0x30BE, "X");
	AddText(0x30BF, "Venus");
	const AVisitorNameInfo name{1, 2, 3};
	CHECK(Text(types.GetVisitorName(name, true, AVisitorNameInfo::STYLE_FIRST_AND_LAST_NAME)) == "Bob Lee");
	CHECK(Text(types.GetVisitorName(name, false, AVisitorNameInfo::STYLE_FIRST_NAME_AND_LOCATION)) == "Ann from Mars");

	AVisitorNameInfo vip{};
	types.AssignRandomVisitorName(vip, types.GetTypeInfo(1));
	CHECK(vip.m_uiLocation == 100);
	CHECK(Text(types.GetVisitorName(vip, true, AVisitorNameInfo::STYLE_FIRST_AND_LAST_NAME)) == "Mr. President X");
	CHECK(Text(types.GetVisitorName(vip, false, AVisitorNameInfo::STYLE_FIRST_NAME_AND_LOCATION)) ==
	      "Mrs. President from Venus");
	types.AssignRandomVisitorName(vip, types.GetTypeInfo(0));
	CHECK(vip.m_uiFirstName < 2);

	AddText(0x30C1, "Thrill Seeker");
	TWString text("Ann");
	types.AppendNameWithTypePostfix(2, text);
	CHECK(std::string(TCString(text).GetString(0)) == "Ann\n (Thrill Seeker)");
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_CASE("AVisitorAllTypes: the game's file")
{
	const std::filesystem::path game = jpog::test::OriginalModuleDirectory();
	if (!std::filesystem::exists(game / "Data/VTypes.ini"))
		return;
	const TestGameKernel kernel;
	jpog::test::SetGameFolder(game);
	AVisitorAllTypes types;
	types.CreateIfNeeded();
	REQUIRE(types.GetNumTypes() > 5);
	CHECK(*types.GetTypeInfo(0).GetTypeName() == "vismneu1");
	CHECK(types.GetTypeInfo(2).IsVip());
	for (int i = 0; i < 7; ++i)
	{
		CAPTURE(i);
		const AAttachmentObjectTypeData& data = *types.GetAttachmentTypeData(i);
		CHECK(data.m_oStart.GetNumElements() == 1);
		REQUIRE(data.m_oEnd.GetNumElements() == 2);
		CHECK(data.m_oEnd[1].ownerAnimation.m_eState == OBJECT_ANIM_OBJ);
		CHECK(data.m_oEnd[1].objectAnimation.IsStateValid());
	}
}

#endif
