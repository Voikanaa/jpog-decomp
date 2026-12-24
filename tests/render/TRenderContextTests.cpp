#include "render/OriginalRender.h"
#include "support/FloatCompare.h"
#include "toshi/kernel/math/TAABox.h"
#include "toshi/kernel/math/TSphere.h"
#include "toshi/render/TRenderContext.h"

#include <cstring>
#include <doctest/doctest.h>

using namespace jpog::test;
using namespace Toshi;

TEST_SUITE("TRenderContext")
{
	TEST_CASE("culling")
	{
		// Two planes facing outwards: x = 10 and x = -10.
		const TPlane planes[] = {TPlane(1.0f, 0.0f, 0.0f, 10.0f), TPlane(-1.0f, 0.0f, 0.0f, 10.0f)};
		const TSphere inside(0.0f, 0.0f, 0.0f, 1.0f), across(10.0f, 0.0f, 0.0f, 1.0f), outside(12.0f, 0.0f, 0.0f, 1.0f);
		CHECK(TRenderContext::CullSphereToFrustum(&inside, planes, 3, 3) == 0);
		CHECK(TRenderContext::CullSphereToFrustum(&across, planes, 3, 3) == 1);
		CHECK(TRenderContext::CullSphereToFrustum(&outside, planes, 3, 3) == -1);
		CHECK(TRenderContext::CullSphereToFrustum(&outside, planes, 3, 2) == 1); // plane 0 is not looked at
		const TAABox box(TVector3(9.0f, 0.0f, 0.0f), TVector3(2.0f, 1.0f, 1.0f));
		CHECK(TRenderContext::CullAABoxToFrustum(&box, planes, 3, 3) == 1);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

class FakeMode
{
public:
	virtual void Unknown0() {}
	virtual void Unknown1() {}
	virtual void Unknown2() {}
	virtual unsigned int GetWidth() { return 1024; }
	virtual unsigned int GetHeight() { return 768; }
};

class FakeDevice
{
public:
	virtual void Unknown0() {}
	virtual FakeMode* GetMode() { return &m_oMode; }

private:
	FakeMode m_oMode;
};

// Stands in for a TRenderInterface: a context only asks it for its device, by virtual slot 8.
class FakeRenderer
{
public:
	virtual void Unknown0() {}
	virtual void Unknown1() {}
	virtual void Unknown2() {}
	virtual void Unknown3() {}
	virtual void Unknown4() {}
	virtual void Unknown5() {}
	virtual void Unknown6() {}
	virtual void Unknown7() {}
	virtual FakeDevice* GetCurrentDevice() { return m_pDevice; }

	TRenderInterface& Get() { return *reinterpret_cast<TRenderInterface*>(this); }

	FakeDevice* m_pDevice = nullptr;
};

class FakeContext : public TRenderContext
{
public:
	using TRenderContext::IsDirty;
	using TRenderContext::SetDirty;
	using TRenderContext::TRenderContext;
	void Update() override {}
};

bool SameMatrix(const TMatrix44& a, const TMatrix44& b)
{
	return std::memcmp(&a, &b, sizeof(TMatrix44)) == 0;
}

bool SamePlanes(const TPlane* a, const TPlane* b)
{
	return std::memcmp(a, b, 6 * sizeof(TPlane)) == 0;
}

template <class T> T& At(unsigned char* object, std::size_t offset)
{
	return *reinterpret_cast<T*>(object + offset);
}

constexpr std::size_t FLAGS = 0x8, SUN = 0x2F4, VIEW_PLANES = 0x174, GUARD_PLANES = 0x234;

} // namespace

TEST_SUITE("TRenderContext (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("construction, matrices and planes")
	{
		const auto create =
		    OriginalRender<Method<void, FakeRenderer*>>("??0TRenderContext@Toshi@@QAE@AAVTRenderInterface@1@@Z");
		const auto destroy = OriginalRender<Method<void>>("??1TRenderContext@Toshi@@UAE@XZ");
		const auto setModelView = OriginalRender<Method<void, const TMatrix44*>>(
		    "?SetModelViewMatrix@TRenderContext@Toshi@@UAEXABVTMatrix44@2@@Z");
		const auto setWorldView = OriginalRender<Method<void, const TMatrix44*>>(
		    "?SetWorldViewMatrix@TRenderContext@Toshi@@UAEXABVTMatrix44@2@@Z");
		const auto setDirty = OriginalRender<Method<void, bool>>("?SetDirty@TRenderContext@Toshi@@IAEX_N@Z");
		const auto enableFog = OriginalRender<Method<void, bool>>("?EnableFog@TRenderContext@Toshi@@QAEX_N@Z");
		const Method<const TMatrix44*> matrixGetters[] = {
		    OriginalRender<Method<const TMatrix44*>>("?GetModelWorldMatrix@TRenderContext@Toshi@@QAEABVTMatrix44@2@XZ"),
		    OriginalRender<Method<const TMatrix44*>>("?GetViewWorldMatrix@TRenderContext@Toshi@@QAEABVTMatrix44@2@XZ"),
		    OriginalRender<Method<const TMatrix44*>>("?GetWorldModelMatrix@TRenderContext@Toshi@@QAEABVTMatrix44@2@XZ"),
		    OriginalRender<Method<const TMatrix44*>>("?GetViewModelMatrix@TRenderContext@Toshi@@QAEABVTMatrix44@2@XZ"),
		};
		const TMatrix44& (TRenderContext::* const ourMatrixGetters[])() = {
		    &TRenderContext::GetModelWorldMatrix, &TRenderContext::GetViewWorldMatrix,
		    &TRenderContext::GetWorldModelMatrix, &TRenderContext::GetViewModelMatrix};
		const auto worldPlanes =
		    OriginalRender<Method<const TPlane*>>("?GetWorldPlanes@TRenderContext@Toshi@@QAEPBVTPlane@2@XZ");
		const auto worldGuardPlanes =
		    OriginalRender<Method<const TPlane*>>("?GetWorldGuardPlanes@TRenderContext@Toshi@@QAEPBVTPlane@2@XZ");

		InputGenerator gen;
		const GamePrecisionScope precision;
		FakeDevice device;
		for (int round = 0; round < 100; ++round)
		{
			FakeRenderer renderer;
			renderer.m_pDevice = round % 2 == 0 ? nullptr : &device;
			alignas(void*) unsigned char original[sizeof(TRenderContext)] = {};
			create(original, &renderer);
			FakeContext context(renderer.Get());
			auto* ours = reinterpret_cast<unsigned char*>(&context);

			// Everything the constructor sets. The sun's bias is undefined in the original.
			REQUIRE(std::memcmp(original + 4, ours + 4, 0xCC - 4) == 0);
			REQUIRE(std::memcmp(original + 0x14C, ours + 0x14C, VIEW_PLANES - 0x14C) == 0);
			REQUIRE(std::memcmp(original + SUN + 4, ours + SUN + 4, 0x34) == 0);
			REQUIRE(std::memcmp(original + 0x350, ours + 0x350, 0x404 - 0x350) == 0);

			// The planes come from the derived class.
			for (std::size_t offset : {VIEW_PLANES, GUARD_PLANES})
			{
				for (int i = 0; i < 24; ++i)
				{
					const float value = gen.NextFloat(-1.0f, 1.0f);
					At<float>(original, offset + i * 4) = value;
					At<float>(ours, offset + i * 4) = value;
				}
			}
			for (int step = 0; step < 100; ++step)
			{
				INFO("round ", round, " step ", step);
				const unsigned int action = gen.NextU32() % 10;
				if (action < 2)
				{
					TMatrix44 matrix;
					for (int i = 0; i < 16; ++i)
						reinterpret_cast<float*>(&matrix)[i] =
						    i % 4 == 3 ? (i == 15 ? 1.0f : 0.0f) : gen.NextFloat(-2.0f, 2.0f);
					if (action == 0)
					{
						setModelView(original, &matrix);
						context.SetModelViewMatrix(matrix);
					}
					else
					{
						setWorldView(original, &matrix);
						context.SetWorldViewMatrix(matrix);
					}
				}
				else if (action < 6)
					REQUIRE(
					    SameMatrix(*matrixGetters[action - 2](original), (context.*ourMatrixGetters[action - 2])()));
				else if (action == 6)
					REQUIRE(SamePlanes(worldPlanes(original), context.GetWorldPlanes()));
				else if (action == 7)
					REQUIRE(SamePlanes(worldGuardPlanes(original), context.GetWorldGuardPlanes()));
				else
				{
					const bool on = (gen.NextU32() & 0x100) != 0;
					(action == 8 ? setDirty : enableFog)(original, on);
					if (action == 8)
						context.SetDirty(on);
					else
						context.EnableFog(on);
				}
				REQUIRE(At<int>(original, FLAGS) == At<int>(ours, FLAGS));
			}
			destroy(original);
		}
	}

	TEST_CASE("culling")
	{
		using CullSphere = int(__stdcall*)(const TSphere*, const TPlane*, int, int);
		using CullBox = int(__stdcall*)(const TAABox*, const TPlane*, int, int);
		using CullSimple = bool(__stdcall*)(const TSphere&, const TPlane*, int);
		const auto cullSphere =
		    OriginalRender<CullSphere>("?CullSphereToFrustum@TRenderContext@Toshi@@SGHPBVTSphere@2@PBVTPlane@2@HH@Z");
		const auto cullBox =
		    OriginalRender<CullBox>("?CullAABoxToFrustum@TRenderContext@Toshi@@SGHPBVTAABox@2@PBVTPlane@2@HH@Z");
		const auto cullSimple = OriginalRender<CullSimple>(
		    "?CullSphereToFrustumSimple@TRenderContext@Toshi@@SG_NABVTSphere@2@PBVTPlane@2@H@Z");

		InputGenerator gen;
		const GamePrecisionScope precision;
		int results[3] = {};
		for (int round = 0; round < 20000; ++round)
		{
			INFO("round ", round);
			TPlane planes[6];
			for (TPlane& plane : planes)
			{
				plane.Set(gen.NextFloat(-1.0f, 1.0f), gen.NextFloat(-1.0f, 1.0f), gen.NextFloat(-1.0f, 1.0f),
				          gen.NextFloat(0.0f, 20.0f));
			}
			const float x = gen.NextFloat(-10.0f, 10.0f), y = gen.NextFloat(-10.0f, 10.0f),
			            z = gen.NextFloat(-10.0f, 10.0f), size = gen.NextFloat(0.0f, 5.0f);
			const TSphere sphere(x, y, z, size);
			const TAABox box(TVector3(x, y, z), TVector3(size, gen.NextFloat(0.0f, 5.0f), gen.NextFloat(0.0f, 5.0f)));
			const int flags = gen.NextInt(0, 63), mask = gen.NextInt(0, 63);
			const int result = TRenderContext::CullSphereToFrustum(&sphere, planes, flags, mask);
			REQUIRE(cullSphere(&sphere, planes, flags, mask) == result);
			REQUIRE(cullBox(&box, planes, flags, mask) ==
			        TRenderContext::CullAABoxToFrustum(&box, planes, flags, mask));
			REQUIRE(cullSimple(sphere, planes, 0) == TRenderContext::CullSphereToFrustumSimple(sphere, planes, 0));
			++results[result == -1 ? 0 : result == flags ? 1 : 2];
		}
		for (const int count : results) // the inputs reach every outcome
			CHECK(count > 100);
	}
}

#endif
