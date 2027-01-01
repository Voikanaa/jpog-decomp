#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "support/Differential.h"
#include "support/FloatCompare.h"
#include "support/OriginalModule.h"
#include "toshi/gui/TGUIActionMap.h"
#include "toshi/gui/TGUIDeserialisable.h"
#include "toshi/gui/TGUIFunction.h"
#include "toshi/gui/TGUIPoint.h"
#include "toshi/gui/TGUIPropertySpec.h"
#include "toshi/gui/TGUITextureAnimation.h"
#include "toshi/kernel/TSystem.h"

#include <cmath>
#include <cstring>
#include <doctest/doctest.h>
#include <memory>
#include <string>

using namespace jpog::test;
using namespace Toshi;

namespace
{

TPCString Name(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

using SetFunction = TGUIPropertySpecSimple::SetFunction;
using GetFunction = TGUIPropertySpecSimple::GetFunction;

constexpr const char* COLOURS[] = {"red", "green", "blue"};

// Something with a size, a colour by name, and a property that files can't set.
class TestObject : public TGUIDeserialisable
{
public:
	TestObject()
	{
		const TClass* source = &TGUIDeserialisable::m_sClass;
		Add(new TGUIPropertySpecSimple(Name("size"), static_cast<SetFunction>(&TestObject::SetSize),
		                               static_cast<GetFunction>(&TestObject::GetSize), PPropertyValue::TYPE_INT, true,
		                               source, 0));
		Add(new TGUIPropertySpecSimple(Name("colour"), static_cast<SetFunction>(&TestObject::SetColour),
		                               static_cast<GetFunction>(&TestObject::GetColour), PPropertyValue::TYPE_INT, true,
		                               source, 1, 3, COLOURS));
		Add(new TGUIPropertySpecSimple(Name("secret"), static_cast<SetFunction>(&TestObject::SetSecret),
		                               static_cast<GetFunction>(&TestObject::GetSecret), PPropertyValue::TYPE_INT,
		                               false, source, 2));
	}
	~TestObject() override
	{
		for (int i = 0; i < m_oSpecs.GetNumElements(); ++i)
			delete m_oSpecs[i];
	}

	void SetInterface(TGUIInterface*) override {}
	TGUIInterface* GetInterface() const override { return nullptr; }

	void SetSize(const PPropertyValue& value) { m_iSize = value.GetInteger(); }
	PPropertyValue GetSize() const { return PPropertyValue(m_iSize); }
	void SetColour(const PPropertyValue& value) { m_iColour = value.GetInteger(); }
	PPropertyValue GetColour() const { return PPropertyValue(m_iColour); }
	void SetSecret(const PPropertyValue& value) { m_iSecret = value.GetInteger(); }
	PPropertyValue GetSecret() const { return PPropertyValue(m_iSecret); }

	int m_iSize = 1;
	int m_iColour = 0;
	int m_iSecret = 3;

protected:
	const TArray<TGUIPropertySpec*>* GetPropertyInfoSet() const override { return &m_oSpecs; }
	const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* GetPropertyInfoOrderedSet() const override
	{
		return &m_oOrderedSpecs;
	}

private:
	void Add(TGUIPropertySpec* spec)
	{
		m_oSpecs.Push(spec);
		m_oOrderedSpecs.Insert(spec);
	}

	PropertySet m_oSpecs = PropertySet(4, 0);
	OrderedPropertySet m_oOrderedSpecs = OrderedPropertySet(4);
};

} // namespace

TEST_SUITE("TGUIDeserialisable")
{
	TEST_CASE("properties")
	{
		TestObject object;
		CHECK(object.GetPropertyCount() == 3);
		CHECK(object.FindPropertyInfo(Name("colour"))->IsEnumerated());
		CHECK(object.FindPropertyInfo(Name("nothing")) == nullptr);
		CHECK(object.SetProperty(Name("secret"), PPropertyValue(8)));
		CHECK(object.m_iSecret == 8);
		CHECK_FALSE(object.SetProperty(Name("nothing"), PPropertyValue(8)));
		bool found = false;
		CHECK(object.GetProperty(Name("secret"), found).GetInteger() == 8);
		CHECK(found);
		object.GetProperty(Name("nothing"), found);
		CHECK_FALSE(found);
	}

	TEST_CASE("reading and writing")
	{
		PProperties properties;
		properties.PutProperty(Name("size"), PPropertyValue(42));
		properties.PutProperty(Name("colour"), PPropertyValue(Name("blue")));
		properties.PutProperty(Name("secret"), PPropertyValue(5));
		TestObject object;
		CHECK(object.Deserialise(&properties));
		CHECK(object.m_iSize == 42);
		CHECK(object.m_iColour == 2);
		CHECK(object.m_iSecret == 3); // files can't set it

		PProperties written;
		CHECK(object.Serialise(&written));
		CHECK(written.GetPropertyCount() == 3);
		CHECK(written.GetProperty(Name("size"))->GetInteger() == 42);
		CHECK(written.GetProperty(Name("colour"))->GetTPCString() == Name("blue"));
		CHECK(written.GetProperty(Name("type"))->GetTPCString() == Name("TGUIDeserialisable"));
	}
}

TEST_SUITE("TGUIPropertySpec")
{
	TEST_CASE("copies")
	{
		const TGUIPropertySpecSimple colour(Name("colour"), nullptr, nullptr, PPropertyValue::TYPE_INT, true, nullptr,
		                                    7, 3, COLOURS);
		const std::unique_ptr<TGUIPropertySpecSimple> clone(colour.Clone());
		CHECK(clone->GetSortHint() == 7); // the original forgets it
		CHECK(clone->GetEnumCount() == 3);
		CHECK(clone->GetEnumValue(Name("green")) == 1);
		CHECK(clone->GetEnumValue(Name("yellow")) == -1);
		CHECK(clone->operator==(colour));

		const TGUIPropertySpecSimple style(Name("style"), nullptr, nullptr, PPropertyValue::TYPE_TPCSTRING, false,
		                                   nullptr, 1, &TGUIFunction::m_sClass);
		*clone = style;
		CHECK_FALSE(clone->IsEnumerated()); // the original keeps the kind, and would take the class for names
		CHECK(clone->IsClassName());
		CHECK(clone->GetBaseClass() == &TGUIFunction::m_sClass);
		CHECK_FALSE(clone->operator==(colour));
	}
}

TEST_SUITE("TGUIFunction")
{
	TEST_CASE("properties")
	{
		PProperties properties;
		properties.PutProperty(Name("frequency"), PPropertyValue(2.0f));
		properties.PutProperty(Name("offset"), PPropertyValue(3.0f));
		TGUISawtoothFunction function;
		CHECK(function.Deserialise(&properties));
		CHECK(function.Compute(0.125f) == 2.5f);
		CHECK(TGUIConstantFunction(1.0f, 2.0f, 3.0f, 4.0f).Compute(10.0f) == 4.0f);
		PProperties written;
		CHECK(function.Serialise(&written));
		CHECK(written.GetProperty(Name("frequency"))->GetFloat() == 2.0f);
		CHECK(written.GetProperty(Name("scale"))->GetFloat() == 1.0f);
	}
}

TEST_SUITE("TGUITextureAnimation")
{
	TEST_CASE("frames")
	{
		TGUITextureAnimation animation(1, TPCString(), 2, 0.5f, 1, 2, 3, 4, 0, false, false, false);
		animation.SetBBox(10, 10, 5, 5, 1);
		animation.SetBBox(20, 20, 6, 6, 2);
		TGUITextureAnimation::Frame box = {15, 15, 7, 7};
		animation.InsertFrame(2, box);
		CHECK(animation.GetFrames().GetNumElements() == 3);
		unsigned short x = 0, y = 0, width = 0, height = 0;
		animation.GetBBox(x, y, width, height, 0);
		CHECK(x == 1);
		animation.GetBBox(x, y, width, height, 2);
		CHECK(x == 15);
		animation.GetBBox(x, y, width, height, 1.25f);
		CHECK(x == 20);
		animation.GetBBox(x, y, width, height, 1.75f);
		CHECK(x == 10);
		// The original reads outside the frames.
		animation.GetBBox(x, y, width, height, -1.0f);
		CHECK(x == 10);
		animation.SetFrequency(0.0f);
		animation.GetBBox(x, y, width, height, 1.0f);
		CHECK(x == 10);
		const std::unique_ptr<TGUITextureAnimation> clone(animation.Clone());
		animation.RemoveFrame(1);
		CHECK(animation.GetFrame(1).m_uiX == 15);
		CHECK(clone->GetFrame(1).m_uiX == 10);
	}
}

TEST_SUITE("TGUIPoint")
{
	TEST_CASE("sums")
	{
		TGUIPoint point(1, 2);
		point += TGUIPoint(10, 20);
		point -= TGUIPoint(5, 5);
		CHECK(point.GetX() == 6);
		CHECK(point.GetY() == 17);
	}
}

TEST_SUITE("TGUIActionMap")
{
	TEST_CASE("mappings")
	{
		TGUIActionMap actions;
		actions.AddActionMapping(5, 1);
		actions.AddActionMapping(3, 2);
		actions.AddActionMapping(5, 4);
		CHECK(actions.TranslateDoodadToAction(5) == 5);
		CHECK(actions.TranslateDoodadToAction(3) == 2);
		CHECK(actions.TranslateDoodadToAction(4) == 0);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

template <typename Fn> Fn OriginalGui(const char* mangledName)
{
	const Fn fn = OriginalModule::TGuiInterface().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

bool GuiInterfaceMissing()
{
	return !OriginalModule::TGuiInterface().IsLoaded();
}

} // namespace

TEST_SUITE("TGUIFunction differential" * doctest::skip(GuiInterfaceMissing()))
{
	template <class Function> void CompareFunction(const char* constructor, const char* normalised, bool exact)
	{
		const auto construct = OriginalGui<Method<void*, float, float, float, float>>(constructor);
		const auto computeNormalised = OriginalGui<Method<float, float>>(normalised);
		const auto compute = OriginalGui<Method<float, float>>("?Compute@TGUIFunction@Toshi@@QBEMM@Z");
		const GamePrecisionScope precision;
		InputGenerator random;
		for (int i = 0; i < 50000; ++i)
		{
			float values[4];
			for (float& value : values)
				value = random.NextFloat(-10.0f, 10.0f);
			const float time = random.NextFloat(-100.0f, 1000.0f);
			alignas(Function) unsigned char theirs[sizeof(Function)] = {};
			construct(theirs, values[0], values[1], values[2], values[3]);
			const Function ours(values[0], values[1], values[2], values[3]);
			REQUIRE(Same(ours.ComputeNormalised(time), computeNormalised(theirs, time)));
			const float original = compute(theirs, time);
			const float reimplemented = ours.Compute(time);
			if (exact)
				REQUIRE(Same(reimplemented, original));
			else
			{
				// Two units in the last place of the largest value the sum can have.
				const float size = std::abs(values[2]) + std::abs(values[3]);
				REQUIRE(std::abs(reimplemented - original) <= size * 0x1p-22f);
			}
		}
	}

	TEST_CASE("sine")
	{
		// The original scales the sine before it is rounded to a float.
		CompareFunction<TGUISineFunction>("??0TGUISineFunction@Toshi@@QAE@MMMM@Z",
		                                  "?ComputeNormalised@TGUISineFunction@Toshi@@UBEMM@Z", false);
	}

	TEST_CASE("sawtooth")
	{
		CompareFunction<TGUISawtoothFunction>("??0TGUISawtoothFunction@Toshi@@QAE@MMMM@Z",
		                                      "?ComputeNormalised@TGUISawtoothFunction@Toshi@@UBEMM@Z", true);
	}
}

TEST_SUITE("TGUITextureAnimation differential" * doctest::skip(GuiInterfaceMissing()))
{
	TEST_CASE("frames")
	{
		using Box = Method<void, unsigned short*, unsigned short*, unsigned short*, unsigned short*, float>;
		const auto getBox = OriginalGui<Box>("?GetBBox@TGUITextureAnimation@Toshi@@UBEXAAG000M@Z");
		const GamePrecisionScope precision;
		InputGenerator random;
		for (int i = 0; i < 2000; ++i)
		{
			const int count = random.NextInt(0, 12);
			TGUITextureAnimation animation(1, TPCString(), count, random.NextFloat(0.01f, 3.0f), 1, 2, 3, 4, 0, false,
			                               false, false);
			for (int frame = 1; frame <= count; ++frame)
				animation.SetBBox(static_cast<unsigned short>(frame * 10), 1, 2, 3, frame);
			for (int j = 0; j < 20; ++j)
			{
				const float time = random.NextFloat(0.0f, 500.0f);
				unsigned short theirs[4] = {}, ours[4] = {};
				getBox(&animation, &theirs[0], &theirs[1], &theirs[2], &theirs[3], time);
				animation.GetBBox(ours[0], ours[1], ours[2], ours[3], time);
				REQUIRE(std::memcmp(ours, theirs, sizeof(ours)) == 0);
			}
		}
	}
}

TEST_SUITE("TGUIPropertySpec differential" * doctest::skip(GuiInterfaceMissing()))
{
	// Our pointers to member functions work in the original.
	TEST_CASE("simple properties")
	{
		using Construct =
		    Method<void*, const TPCString*, SetFunction, GetFunction, const TClass*, bool, const TClass*, int>;
		const auto construct = OriginalGui<Construct>("??0TGUIPropertySpecSimple@Toshi@@QAE@ABVTPCString@1@"
		                                              "P8TGUIDeserialisable@1@AEXABVPPropertyValue@@@ZP831@BE?AV"
		                                              "4@XZPBVTClass@1@_N4H@Z");
		const auto set = OriginalGui<Method<void, TGUIDeserialisable*, const PPropertyValue*>>(
		    "?set@TGUIPropertySpecSimple@Toshi@@UBEXPAVTGUIDeserialisable@2@ABVPPropertyValue@@@Z");
		const auto get = OriginalGui<Method<void, PPropertyValue*, const TGUIDeserialisable*>>(
		    "?get@TGUIPropertySpecSimple@Toshi@@UBE?AVPPropertyValue@@PBVTGUIDeserialisable@2@@Z");
		const TPCString name = Name("size");
		alignas(TGUIPropertySpecSimple) unsigned char theirs[sizeof(TGUIPropertySpecSimple)] = {};
		construct(theirs, &name, static_cast<SetFunction>(&TestObject::SetSize),
		          static_cast<GetFunction>(&TestObject::GetSize), PPropertyValue::TYPE_INT, true, nullptr, 9);
		TestObject object;
		const PPropertyValue value(77);
		set(theirs, &object, &value);
		CHECK(object.m_iSize == 77);
		alignas(PPropertyValue) unsigned char result[sizeof(PPropertyValue)] = {};
		get(theirs, reinterpret_cast<PPropertyValue*>(result), &object);
		CHECK(reinterpret_cast<const PPropertyValue*>(result)->GetInteger() == 77);

		const TGUIPropertySpecSimple ours(name, static_cast<SetFunction>(&TestObject::SetSize),
		                                  static_cast<GetFunction>(&TestObject::GetSize), PPropertyValue::TYPE_INT,
		                                  true, nullptr, 9);
		const auto* original = reinterpret_cast<const TGUIPropertySpecSimple*>(theirs);
		CHECK(original->GetSortHint() == ours.GetSortHint());
		CHECK(original->GetType() == ours.GetType());
		CHECK(original->GetName() == ours.GetName());
		CHECK(original->AllowsAutoInstall());
	}
}

TEST_SUITE("TGUIActionMap differential" * doctest::skip(GuiInterfaceMissing()))
{
	TEST_CASE("mappings")
	{
		const auto add =
		    OriginalGui<Method<void, int, unsigned int>>("?AddActionMapping@TGUIActionMap@Toshi@@QAEXHI@Z");
		const auto translate =
		    OriginalGui<Method<unsigned int, int>>("?TranslateDoodadToAction@TGUIActionMap@Toshi@@QAEIH@Z");
		alignas(TGUIActionMap) unsigned char theirs[sizeof(TGUIActionMap)] = {};
		OriginalGui<Method<void*>>("??0TGUIActionMap@Toshi@@QAE@XZ")(theirs);
		TGUIActionMap ours;
		InputGenerator random;
		for (int i = 0; i < 500; ++i)
		{
			const int doodad = random.NextInt(0, 60);
			const unsigned int action = 1U << random.NextInt(0, 31);
			add(theirs, doodad, action);
			ours.AddActionMapping(doodad, action);
			for (int j = 0; j <= 60; ++j)
				REQUIRE(ours.TranslateDoodadToAction(j) == translate(theirs, j));
		}
		OriginalGui<Method<void>>("??1TGUIActionMap@Toshi@@UAE@XZ")(theirs);
	}
}

#endif // JPOG_HAS_ORIGINAL_MODULES
