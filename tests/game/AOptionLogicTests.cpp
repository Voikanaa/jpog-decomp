#include "game/AOptionLogic.h"
#include "game/AOptions.h"
#include "game/ColourCorrection.h"
#include "game/SwitchShaders.h"
#include "render/FakeAdapter.h"
#include "render/FakeRenderer.h"

#include <doctest/doctest.h>

using Options = AOptionLogic;
using jpog::test::SwitchTerrainShader;

namespace
{

class FakeColours : public jpog::ColourCorrection
{
public:
	bool IsCapable() override { return m_bCapable; }
	bool IsEnabled() override { return m_bEnabled; }
	void Enable(bool enable) override { m_bEnabled = enable && m_bCapable; }
	float GetBrightness() const override { return m_fBrightness; }
	void SetBrightness(float brightness) override { m_fBrightness = brightness; }
	float GetContrast() const override { return m_fContrast; }
	void SetContrast(float contrast) override { m_fContrast = contrast; }
	float GetGamma() const override { return m_fGamma; }
	void SetGamma(float gamma) override { m_fGamma = gamma; }

	bool m_bCapable = true;
	bool m_bEnabled = false;
	float m_fBrightness = 0.5f;
	float m_fContrast = 0.5f;
	float m_fGamma = 0.5f;
};

FakeColours g_oColours;

struct OptionFixture
{
	OptionFixture()
	{
		jpog::test::UseSwitchShaders();
		REQUIRE(m_oRenderer.CreateSystemResources());
		g_oColours = FakeColours();
		SwitchTerrainShader::s_bCapable = true;
	}
	~OptionFixture()
	{
		// The statics go back to how the game starts.
		m_oLogic.SetOption(Options::OPTION_TEXTUREQUALITY, Options::LMH_HIGH);
		m_oLogic.SetOption(Options::OPTION_TERRAINDETAIL, Options::LMH_HIGH);
		m_oLogic.SetOption(Options::OPTION_TERRAINQUALITY, Options::LMH_HIGH);
		m_oLogic.SetOption(Options::OPTION_MODELQUALITY, Options::LMH_MEDIUM);
	}
	Options::AOptionSetting GetMax(Options::OPTION option)
	{
		Options::AOptionSetting setting = {};
		setting.eOption = option;
		m_oLogic.GetOptionMax(setting);
		return setting;
	}

	jpog::test::FakeRenderer m_oRenderer;
	Options m_oLogic;
};

} // namespace

jpog::ColourCorrection& jpog::GetColourCorrection()
{
	return g_oColours;
}

TEST_SUITE("AOptionLogic")
{
	TEST_CASE_FIXTURE(OptionFixture, "screen modes")
	{
		m_oRenderer.GetAdapterList()->InsertTail(new jpog::test::FakeAdapter());
		const int before = m_oLogic.GetEnumeratedModeCount();
		m_oLogic.EnumerateModes();
		REQUIRE(m_oLogic.GetEnumeratedModeCount() == before + 3);
		const Options::ASetupMode& mode = m_oLogic.GetEnumeratedMode(static_cast<unsigned int>(before) + 2);
		CHECK(mode.uiWidth == 1024);
		CHECK(mode.uiHeight == 768);
		CHECK(mode.uiColourDepth == 32);
		m_oLogic.EnumerateModes(); // all are known
		CHECK(m_oLogic.GetEnumeratedModeCount() == before + 3);
	}

	TEST_CASE_FIXTURE(OptionFixture, "the terrain's quality is what the graphics card can do")
	{
		Options::LMH quality = Options::LMH_LOW;
		CHECK(m_oLogic.SetOption(Options::OPTION_TERRAINQUALITY, Options::LMH_HIGH));
		CHECK(m_oLogic.GetOption(Options::OPTION_TERRAINQUALITY, quality));
		CHECK(quality == Options::LMH_HIGH);
		CHECK(m_oLogic.SetOption(Options::OPTION_WATERREFLECTION, true));
		bool isWater = false;
		CHECK(m_oLogic.GetOption(Options::OPTION_WATERREFLECTION, isWater));
		CHECK(isWater);
		// The water's reflection needs the best terrain.
		CHECK(m_oLogic.SetOption(Options::OPTION_TERRAINQUALITY, Options::LMH_MEDIUM));
		CHECK_FALSE(m_oLogic.GetOption(Options::OPTION_WATERREFLECTION, isWater));
		CHECK_FALSE(isWater);

		SwitchTerrainShader::s_bCapable = false;
		CHECK_FALSE(m_oLogic.SetOption(Options::OPTION_TERRAINQUALITY, Options::LMH_HIGH));
		m_oLogic.GetOption(Options::OPTION_TERRAINQUALITY, quality);
		CHECK(quality == Options::LMH_MEDIUM);
	}

	TEST_CASE_FIXTURE(OptionFixture, "the best values")
	{
		CHECK(GetMax(Options::OPTION_SCREENRES).eLMH == Options::LMH_HIGH);
		CHECK(GetMax(Options::OPTION_EFFECTS).eLMH == Options::LMH_HIGH);
		CHECK_FALSE(GetMax(Options::OPTION_MODELQUALITY).bValid);
		CHECK(GetMax(Options::OPTION_TERRAINQUALITY).eLMH == Options::LMH_HIGH);
		CHECK(GetMax(Options::OPTION_GAMMA).fValue == 1.0f);
		CHECK(GetMax(Options::OPTION_GAMMA).bValid);
		g_oColours.m_bCapable = false;
		CHECK_FALSE(GetMax(Options::OPTION_COLOURCORRECTION).bValid);
		CHECK_FALSE(GetMax(Options::OPTION_GRASS).bValid);
		CHECK(GetMax(Options::OPTION_WATERREFLECTION).bValid);
		// Now the terrain isn't good enough.
		Options::AOptionSetting setting = {};
		setting.eOption = Options::OPTION_WATERREFLECTION;
		m_oLogic.GetCurrentOptionMax(setting);
		CHECK_FALSE(setting.bValid);

		SwitchTerrainShader::s_bCapable = false;
		CHECK(GetMax(Options::OPTION_TERRAINQUALITY).eLMH == Options::LMH_MEDIUM);
		CHECK_FALSE(GetMax(Options::OPTION_WATERREFLECTION).bValid);
	}

	TEST_CASE_FIXTURE(OptionFixture, "saving and going back")
	{
		m_oLogic.SetOption(Options::OPTION_TEXTUREQUALITY, Options::LMH_LOW);
		m_oLogic.SetOption(Options::OPTION_TERRAINQUALITY, Options::LMH_MEDIUM);
		m_oLogic.SetOption(Options::OPTION_CONTRAST, 0.25f);
		m_oLogic.SetOption(Options::OPTION_BRIGHTNESS, 0.5f);
		m_oLogic.SetOption(Options::OPTION_GRASS, true);
		Options::State state;
		m_oLogic.SaveOptions(state);
		CHECK(state.m_eTextureQuality == Options::LMH_LOW);
		CHECK(state.m_fContrast == 0.25f);
		CHECK(state.m_bGrass);
		// Not whether the game is in a window, but the first byte of the brightness: 0.5 is 0x3F000000.
		CHECK_FALSE(state.m_bWindowed);
		m_oLogic.SetOption(Options::OPTION_BRIGHTNESS, 0.3f);
		Options::State other;
		m_oLogic.SaveOptions(other);
		CHECK(other.m_bWindowed);

		m_oLogic.SetOption(Options::OPTION_TEXTUREQUALITY, Options::LMH_HIGH);
		m_oLogic.SetOption(Options::OPTION_CONTRAST, 0.75f);
		m_oLogic.SetOption(Options::OPTION_GRASS, false);
		m_oLogic.LoadOptions(state);
		Options::LMH quality = Options::LMH_HIGH;
		m_oLogic.GetOption(Options::OPTION_TEXTUREQUALITY, quality);
		CHECK(quality == Options::LMH_LOW);
		CHECK(g_oColours.m_fContrast == 0.25f);
		CHECK(g_oColours.m_fBrightness == 0.5f);
		bool isGrass = false;
		m_oLogic.GetOption(Options::OPTION_GRASS, isGrass);
		CHECK(isGrass);
	}
}
