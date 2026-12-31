#include "game/AAnimParticleLibrary.h"
#include "game/AVisibleUnit.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/file/TNativeFile.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>

namespace
{

using Library = AAnimParticleLibrary;

// Reads `file` below `directory`.
bool Create(Library& library, const std::filesystem::path& directory, const char* file)
{
	Toshi::TFileManager manager;
	Toshi::TNativeFileSystem local("local"); // mounts itself
	manager.SetSystemPath("local");
	local.SetPrefix(directory.string().c_str());
	return library.Create(file);
}

} // namespace

TEST_SUITE("AAnimParticleLibrary")
{
	TEST_CASE("Settings of a file")
	{
		namespace fs = std::filesystem;
		const fs::path directory = fs::temp_directory_path() / "jpog_particle_library_test";
		fs::create_directories(directory);
		{
			std::ofstream out(directory / "test.ini");
			out << "[Plain]\n[Sparks]\nparticletype = \"sparks\"; sparkhead = 2.0; emitoverframes = 15;\n"
			       "emitoverframesspeed = \"inv_sq\"; startr = 51.0; enda = 0.0; locatordirx = 5.0;\n"
			       "[Splash]\nparticletype = \"splash\"; sparkhead = 2.0; splashloop = \"loop\"; numparticles = 7;\n"
			       "locatoroffsettype = \"world\"; locatoroffsety = 3.0; useonlyindry = 1; useonlyinwet = 0;\n"
			       "locatordirx = 1.0; locatordiry = 2.0; locatordirz = 3.0; emitoverframesspeed = \"sq\";\n"
			       "[Loop]\nparticletype = \"constant\"; splashloop = \"no\";\n[plain]\nweight = 4.0;\n";
		}
		Library library;
		CHECK_FALSE(Create(library, directory, "missing.ini"));
		CHECK(library.GetSetting("Plain") == nullptr);
		REQUIRE(Create(library, directory, "test.ini"));
		fs::remove_all(directory);

		CHECK(library.GetSetting("Missing") == nullptr);
		REQUIRE(library.GetSetting("PLAIN"));
		const Library::AAnimParticleSetting& plain = *library.GetSetting("PLAIN");
		CHECK(plain.m_fWeight == 4.0f); // the second one
		CHECK(plain.m_oCallback.m_pMethod == &AVisibleUnit::BloodCallback);
		CHECK(plain.m_iNumParticles == 10);
		CHECK(plain.m_vDirection == Toshi::TVector3::VEC_POSX);
		CHECK(plain.m_vStartColour.x == 1.0f);

		REQUIRE(library.GetSetting("Sparks"));
		const Library::AAnimParticleSetting& sparks = *library.GetSetting("Sparks");
		CHECK(sparks.m_oCallback.m_pMethod == &AVisibleUnit::SparkCallback);
		CHECK(sparks.m_fSparkHead == 2.0f);
		CHECK(sparks.m_fSparkTail == 3.0f);
		CHECK(sparks.m_fEmitTime == 0.5f);
		CHECK(sparks.m_eEmitSpeed == Library::EMIT_INVERSE_SQUARE);
		CHECK(sparks.m_vStartColour.x == 0.2f);
		CHECK(sparks.m_vEndColour.w == 0.0f);
		CHECK(sparks.m_vDirection == Toshi::TVector3::VEC_POSX); // needs all three

		REQUIRE(library.GetSetting("Splash"));
		const Library::AAnimParticleSetting& splash = *library.GetSetting("Splash");
		CHECK(splash.m_oCallback.m_pMethod == &AVisibleUnit::SplashCallback);
		CHECK(splash.m_fSparkHead == 1.0f); // only read for sparks
		CHECK_FALSE(splash.m_bLoop);
		CHECK(splash.m_iNumParticles == 7);
		CHECK(splash.m_uiFlags == (Library::SETTING_OFFSET_IN_WORLD | Library::SETTING_ONLY_IN_DRY));
		CHECK(splash.m_vOffset == Toshi::TVector3(0.0f, 3.0f, 0.0f));
		CHECK(splash.m_vDirection == Toshi::TVector3(1.0f, 2.0f, 3.0f));
		CHECK(splash.m_eEmitSpeed == Library::EMIT_AT_ONCE); // without "emitoverframes"

		REQUIRE(library.GetSetting("Loop"));
		CHECK(library.GetSetting("Loop")->m_bLoop);
		CHECK(library.GetSetting("Loop")->m_bConstant);
	}

	TEST_CASE("The settings of the game")
	{
		const std::filesystem::path original = JPOG_ORIGINAL_DIR;
		if (!std::filesystem::exists(original / "Data" / "Particle" / "dinopar.ini"))
		{
			MESSAGE("no original data, skipped");
			return;
		}
		Library library;
		REQUIRE(Create(library, original, "Data/Particle/dinopar.ini"));
		for (const char* name : {"Small_Splash", "Medium_Splash", "Large_Splash", "Jeep_Dust"})
			CHECK_MESSAGE(library.GetSetting(name) != nullptr, name);
		REQUIRE(library.GetSetting("Small_Impact"));
		const Library::AAnimParticleSetting& impact = *library.GetSetting("Small_Impact");
		CHECK(impact.m_iNumParticles == 20);
		CHECK(impact.m_fStartSize == 0.95f);
		CHECK(impact.m_vStartColour.x == 130.0f / 255.0f);
		CHECK(impact.m_eEmitSpeed == Library::EMIT_SQUARE);
		CHECK(impact.m_uiFlags == Library::SETTING_SPLASH_IN_WATER);
		CHECK(impact.m_fWeightRandom == 43.0f);
	}
}
