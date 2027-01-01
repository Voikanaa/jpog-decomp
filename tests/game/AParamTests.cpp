#include "game/AParamNamedType.h"
#include "game/ASaveData.h"
#include "game/TestGameKernel.h"
#include "game/TestParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "render/GameFiles.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"

#include <doctest/doctest.h>

using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TWString;

namespace
{

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

class RealType : public AParamNamedType
{
public:
	RealType(const char* name, const AParam& defaultValue) : AParamNamedType(Name(name), defaultValue), m_iIndex(-1) {}

	AParamNamedType* Clone() const override { return new RealType(*this); }
	bool IsReal() const override { return true; }
	int GetIndex() const override { return m_iIndex; }
	void SetIndex(int index) override { m_iIndex = index; }

private:
	int m_iIndex;
};

} // namespace

TEST_CASE("AParam: values and their types")
{
	CHECK(AParam().GetType() == PARAM_NONE);
	CHECK(AParam(true).GetBool());
	CHECK(AParam(3).GetFloat() == 3.0f);
	CHECK(AParam(-3.9f).GetInt32() == -3);
	CHECK(AParam(Toshi::TVector2(1.0f, 2.0f)).GetVector2().y == 2.0f);
	CHECK(AParam(Toshi::TVector3(1.0f, 2.0f, 3.0f)).GetVector3().z == 3.0f);
	CHECK(AParam(Toshi::TVector4(1.0f, 2.0f, 3.0f, 4.0f)).GetVector4().w == 4.0f);
	CHECK(AParam("text").GetType() == PARAM_CSTRING);
	CHECK(AParam("text").GetString() == "text");
	CHECK(AParam(TWString("wide")).GetWString() == TWString("wide"));
	CHECK(AParam(Name("pool")).GetTPCString() == Name("pool"));
	CHECK(AParam(Toshi::TLString()).GetType() == PARAM_LSTRING);
	int target = 0;
	CHECK(AParam(static_cast<const void*>(&target)).GetVoidPtr() == &target);
	CHECK(AParam(PPropertyValue(7)).GetInt32() == 7);
	CHECK(AParam(PPropertyValue(Name("x"))).GetType() == PARAM_POOLED_CSTRING);
	CHECK(AParam(PPropertyValue()).GetType() == PARAM_NONE);

	AParam value("first");
	const AParam copy = value;
	value = value.GetString(); // its own string
	CHECK(value.GetString() == "first");
	value = *&value;
	value = 5;
	CHECK(value.GetInt32() == 5);
	CHECK(copy.GetString() == "first");
	value.Clear();
	CHECK(value.GetType() == PARAM_NONE);
	value = 0;
	value.Clear();
	CHECK(value.GetType() == PARAM_INT); // a quirk of the original
}

TEST_CASE("AParam: comparisons")
{
	// In parentheses, as the original's operators aren't const and doctest would call them on const objects.
	AParam one(1);
	AParam two(2);
	AParam real(1.0f);
	CHECK((one == AParam(1)));
	CHECK((one != two));
	CHECK((one < two));
	CHECK((one <= two));
	CHECK((two > one));
	CHECK((two >= two));
	CHECK(!(one == real));
	CHECK(!(one != real)); // a quirk of the original
	AParam a(Name("a"));
	AParam b(Name("b"));
	CHECK((a < b));
	CHECK(!(a >= b));
	CHECK((b > a));
	AParam text("a");
	CHECK(!(text == AParam("a")));
	AParam no(false);
	CHECK((no < AParam(true)));
}

TEST_CASE("AParams: lists")
{
	AParams list(2);
	list.SetParam(0, AParam(4));
	list.Param(1) = "text";
	const AParam nested(list);
	list.Clear();
	CHECK(list.NumParams() == 0);
	CHECK(nested.GetParams().NumParams() == 2);
	CHECK(nested.GetParams().GetParam(1).GetString() == "text");
	list = nested.GetParams();
	list.SetNumParams(2); // the same number keeps the values
	CHECK(list.GetParam(0).GetInt32() == 4);
	list.SetNumParams(3);
	CHECK(list.GetParam(0).GetType() == PARAM_NONE);
}

TEST_CASE("AParams: saved and loaded")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_save_params");
	const TCString path(("abs:" + folder.Get().generic_string()).c_str());
	for (const auto type : {ASaveData::SAVEFILE_TEXT, ASaveData::SAVEFILE_BINARY})
	{
		CAPTURE(static_cast<int>(type));
		AParams list(9);
		list.Param(0) = true;
		list.Param(1) = -2;
		list.Param(2) = 0.5f;
		list.Param(3) = Toshi::TVector2(1.0f, 2.0f);
		list.Param(4) = Toshi::TVector4(1.0f, 2.0f, 3.0f, 4.0f);
		list.Param(5) = "text";
		list.Param(6) = Name("pool");
		AParams inner(1);
		inner.Param(0) = Toshi::TVector3(1.0f, 2.0f, 3.0f);
		list.Param(7) = inner;
		{
			ASaveData data(false);
			REQUIRE(data.CreateNew(path, TCString("test"), TWString(""), type));
			jpog::test::g_fnRootTask = [&](ASaveData& game) { CHECK(list.Serialise(game)); };
			data.Serialise();
		}
		ASaveData data(type == ASaveData::SAVEFILE_TEXT);
		REQUIRE(data.Open(path, TCString("test"), TWString("")));
		AParams loaded(1);
		jpog::test::g_fnRootTask = [&](ASaveData& game) { CHECK(loaded.Deserialise(game)); };
		data.Deserialise();
		REQUIRE(loaded.NumParams() == 9);
		CHECK(loaded.GetParam(0).GetBool());
		CHECK(loaded.GetParam(1).GetInt32() == -2);
		CHECK(loaded.GetParam(2).GetFloat() == 0.5f);
		CHECK(loaded.GetParam(3).GetVector2().y == 2.0f);
		CHECK(loaded.GetParam(4).GetVector4().w == 4.0f);
		CHECK(loaded.GetParam(5).GetString() == "text");
		CHECK(loaded.GetParam(6).GetTPCString() == Name("pool"));
		CHECK(loaded.GetParam(7).GetParams().GetParam(0).GetVector3().z == 3.0f);
		CHECK(loaded.GetParam(8).GetType() == PARAM_NONE);
	}
}

TEST_CASE("AParamNamedTypeArray: variables by name")
{
	AParamNamedTypeArray base;
	base.Initialise(1);
	base.AddReal(3, new RealType("Speed", AParam(1.5f)));
	AParamNamedTypeArray types;
	types.Initialise(base, 2);
	types.AddReal(4, new RealType("Health", AParam(10)));
	types.AddFake(new RealType("Alive", AParam(true)));
	CHECK(types.GetNumRealVariables() == 2);
	CHECK(types.GetNumFakeVariables() == 1);
	CHECK(types.GetTotalNumVariableTypes() == 3);
	CHECK(types.GetRealType(0)->GetName() == "Health");
	AParamNamedType* speed = types.FindType(Name("Speed"));
	REQUIRE(speed != nullptr);
	CHECK(speed != base.FindType(Name("Speed")));
	CHECK(speed->GetIndex() == 3);
	CHECK(speed->GetType() == PARAM_FLOAT);
	CHECK(types.FindType(Name("Alive"))->GetDefaultParam().GetBool());
	CHECK(types.FindType(Name("Size")) == nullptr);

	// The object isn't used by the plain variables.
	int memory = 0;
	auto& object = reinterpret_cast<AAutoLoadingData&>(memory);
	AParam variable(2.0f);
	AParam value;
	bool canDecrease = false;
	bool canIncrease = false;
	speed->AccessCanModify(object, variable, canDecrease, canIncrease);
	CHECK((canDecrease && canIncrease));
	speed->AccessModify(object, variable, AParam(1));
	speed->AccessGet(object, variable, value);
	CHECK(value.GetFloat() == 3.0f);
	speed->AccessSet(object, variable, AParam("text"));
	speed->AccessCanModify(object, variable, canDecrease, canIncrease);
	CHECK(!canDecrease);
}
