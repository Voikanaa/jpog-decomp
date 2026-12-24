#include "render/OriginalRender.h"
#include "support/FloatCompare.h"
#include "toshi/render/TAtmosphere.h"
#include "toshi/render/TSun.h"

#include <cstring>
#include <doctest/doctest.h>

using namespace jpog::test;
using namespace Toshi;

TEST_SUITE("TSun")
{
	TEST_CASE("the lower, the redder and darker")
	{
		const TSun noon(0.0f, 1.0f), evening(1.5f, 1.0f);
		CHECK(noon.GetDirection().y == 1.0f);
		CHECK(noon.GetColor().x > evening.GetColor().x);
		CHECK(evening.GetColor().x > 2.0f * evening.GetColor().z);
		CHECK(noon.GetColor().w == 1.0f);
	}

	TEST_CASE("intensity and bias")
	{
		TSun sun;
		sun.SetIntensity(2.0f);
		CHECK(sun.GetColorWithIntensity().x == sun.GetColor().x * 2.0f);
		TVector4 colour;
		sun.GetColorAndIntensity(colour);
		CHECK(colour.y == sun.GetColor().y);
		CHECK(colour.w == 2.0f);
		sun.SetBiasColour(TVector3(0.25f, 0.5f, 0.75f), 1.0f);
		CHECK(sun.GetColor().z == doctest::Approx(0.75f));
	}
}

TEST_SUITE("TAtmosphere")
{
	TEST_CASE("blue light scatters most in the air")
	{
		const TAtmosphere atmosphere;
		CHECK(atmosphere.GetBetaRayleigh().z > atmosphere.GetBetaRayleigh().y);
		CHECK(atmosphere.GetBetaRayleigh().y > atmosphere.GetBetaRayleigh().x);
	}

	TEST_CASE("Henyey-Greenstein constants")
	{
		TAtmosphere atmosphere;
		atmosphere.SetAtmHGg(0.5f);
		CHECK(atmosphere.GetVSC_HG().x == 0.25f);
		CHECK(atmosphere.GetVSC_HG().y == 1.25f);
		CHECK(atmosphere.GetVSC_HG().z == 1.0f);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

// An object of the original in zeroed memory, because some constructors leave members undefined.
template <class T> struct ZeroedOriginal
{
	alignas(void*) unsigned char memory[sizeof(T)] = {};

	// Everything but the virtual function table.
	bool operator==(const T& ours) const
	{
		return std::memcmp(memory + sizeof(void*), reinterpret_cast<const unsigned char*>(&ours) + sizeof(void*),
		                   sizeof(T) - sizeof(void*)) == 0;
	}
};

} // namespace

TEST_SUITE("TSun and TAtmosphere (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("TSun")
	{
		const auto create = OriginalRender<Method<void>>("??0TSun@Toshi@@QAE@XZ");
		const auto createWith = OriginalRender<Method<void, float, float>>("??0TSun@Toshi@@QAE@MM@Z");
		const auto set = OriginalRender<Method<void, float, float, const TVector3*, float>>(
		    "?Set@TSun@Toshi@@QAEXMMABVTVector3@2@M@Z");
		const auto setTheta = OriginalRender<Method<void, float>>("?SetTheta@TSun@Toshi@@QAEXM@Z");
		const auto setIntensity = OriginalRender<Method<void, float>>("?SetIntensity@TSun@Toshi@@QAEXM@Z");
		const auto setBias =
		    OriginalRender<Method<void, const TVector3*, float>>("?SetBiasColour@TSun@Toshi@@QAEXABVTVector3@2@M@Z");

		InputGenerator gen;
		const auto random = [&](float from, float to)
		{ return from + (to - from) * (static_cast<float>(gen.NextInt(0, 1 << 20)) / static_cast<float>(1 << 20)); };
		const GamePrecisionScope precision;
		for (int round = 0; round < 200; ++round)
		{
			ZeroedOriginal<TSun> original;
			create(original.memory);
			TSun ours;
			REQUIRE(original == ours);
			for (int step = 0; step < 50; ++step)
			{
				INFO("round ", round, " step ", step);
				const float theta = random(-1.6f, 1.6f), amount = random(0.0f, 2.0f);
				const TVector3 colour(random(0.0f, 1.0f), random(0.0f, 1.0f), random(0.0f, 1.0f));
				switch (gen.NextU32() % 4)
				{
				case 0:
					set(original.memory, theta, amount, &colour, amount * 0.5f);
					ours.Set(theta, amount, colour, amount * 0.5f);
					break;
				case 1:
					setTheta(original.memory, theta);
					ours.SetTheta(theta);
					break;
				case 2:
					setIntensity(original.memory, amount);
					ours.SetIntensity(amount);
					break;
				default:
					setBias(original.memory, &colour, amount * 0.5f);
					ours.SetBiasColour(colour, amount * 0.5f);
					break;
				}
				CAPTURE(theta);
				REQUIRE(original == ours);
			}
		}

		ZeroedOriginal<TSun> original;
		createWith(original.memory, 1.0f, 0.5f);
		const TSun ours(1.0f, 0.5f);
		// The bias, undefined in the original, only shows in itself.
		CHECK(std::memcmp(original.memory + 4, reinterpret_cast<const unsigned char*>(&ours) + 4, 0x34) == 0);
		CHECK(std::memcmp(original.memory + 0x44, reinterpret_cast<const unsigned char*>(&ours) + 0x44, 0x14) == 0);
	}

	TEST_CASE("TAtmosphere")
	{
		const auto create = OriginalRender<Method<void>>("??0TAtmosphere@Toshi@@QAE@XZ");
		const auto createWith =
		    OriginalRender<Method<void, float, float, float, float, float>>("??0TAtmosphere@Toshi@@QAE@MMMMM@Z");
		const auto setAll =
		    OriginalRender<Method<void, float, float, const TVector3*, const TVector3*, float, float, float>>(
		        "?SetAll@TAtmosphere@Toshi@@QAEXMMABVTVector3@2@0MMM@Z");
		const Method<void, float> setters[] = {
		    OriginalRender<Method<void, float>>("?SetAtmBetaRayMult@TAtmosphere@Toshi@@QAEXM@Z"),
		    OriginalRender<Method<void, float>>("?SetAtmBetaMieMult@TAtmosphere@Toshi@@QAEXM@Z"),
		    OriginalRender<Method<void, float>>("?SetAtmInscatteringMult@TAtmosphere@Toshi@@QAEXM@Z"),
		    OriginalRender<Method<void, float>>("?SetAtmExtinctionMult@TAtmosphere@Toshi@@QAEXM@Z"),
		    OriginalRender<Method<void, float>>("?SetAtmHGg@TAtmosphere@Toshi@@QAEXM@Z"),
		    OriginalRender<Method<void, float>>("?SetNear@TAtmosphere@Toshi@@QAEXM@Z"),
		    OriginalRender<Method<void, float>>("?SetFar@TAtmosphere@Toshi@@QAEXM@Z"),
		};
		void (TAtmosphere::* const ourSetters[])(float) = {
		    &TAtmosphere::SetAtmBetaRayMult,
		    &TAtmosphere::SetAtmBetaMieMult,
		    &TAtmosphere::SetAtmInscatteringMult,
		    &TAtmosphere::SetAtmExtinctionMult,
		    &TAtmosphere::SetAtmHGg,
		    &TAtmosphere::SetNear,
		    &TAtmosphere::SetFar,
		};

		InputGenerator gen;
		const auto random = [&]() { return static_cast<float>(gen.NextInt(-1000, 5000)) / 1024.0f; };
		const GamePrecisionScope precision;
		{
			ZeroedOriginal<TAtmosphere> original;
			create(original.memory);
			REQUIRE(original == TAtmosphere());
		}
		for (int round = 0; round < 200; ++round)
		{
			const float a = random(), b = random(), c = random(), d = random(), e = random();
			ZeroedOriginal<TAtmosphere> original;
			createWith(original.memory, a, b, c, d, e);
			TAtmosphere ours(a, b, c, d, e);
			REQUIRE(original == ours);
			for (int step = 0; step < 20; ++step)
			{
				const float value = random();
				const unsigned int index = gen.NextU32() % 8;
				INFO("round ", round, " step ", step, " setter ", index);
				if (index == 7)
				{
					const TVector3 ray(random(), random(), random()), mie(random(), random(), random());
					setAll(original.memory, a, value, &ray, &mie, b, c, d);
					ours.SetAll(a, value, ray, mie, b, c, d);
				}
				else
				{
					setters[index](original.memory, value);
					(ours.*ourSetters[index])(value);
				}
				REQUIRE(original == ours);
			}
		}
	}
}

#endif
