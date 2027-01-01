// The map in the corner of the screen. Expected values are worked out by hand.

#include "game/ACamera.h"
#include "game/AConstants.h"
#include "game/AMinimap.h"
#include "game/AWorldCamera.h"
#include "game/CameraFixture.h"
#include "game/ParkGui.h"
#include "render/FakeRenderer.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/render/TSpriteShader.h"

#include <cstring>
#include <doctest/doctest.h>
#include <memory>
#include <sstream>
#include <string>

using jpog::test::FakeTexture;
using Toshi::TRenderInterface;
using Toshi::TVector3;

namespace
{

constexpr auto TEXTURE_FACTORY = static_cast<TRenderInterface::SYSRESOURCES>(0x12);
constexpr int SIZE = 64;
constexpr int ISLAND = 8; // pixels: the terrain has 8x8 sections of 16x16
constexpr int WATER = 0;
constexpr int LAND = 0x8000 | 46 / 8 << 10 | 222 / 8 << 5 | 226 / 8;
constexpr int COAST = 0x8000 | 13 / 8 << 10 | 94 / 8 << 5 | 96 / 8;

// The arrow is drawn on the context of the GUI system instead of the screen's.
class ArrowContext : public PGUITRDisplayContext
{
public:
	using PGUITRDisplayContext::PushRotation;
	void PushRotation(float angle, int x, int y) override { s_oLog << "rotation " << angle << " " << x << " " << y; }
	void PopTransform() override { s_oLog << " end"; }

	static inline std::ostringstream s_oLog;

protected:
	void Imp_DrawTextureSection(const Toshi::TGUITextureSection* section, const Toshi::TGUIColour&, int x, int y,
	                            int width, int height, Toshi::TGUIAlignment, Toshi::TGUIAlignment) override
	{
		s_oLog << " " << section->GetName().GetCString().GetString(0) << " " << x << " " << y << " " << width << " "
		       << height;
	}
};

struct Fixture : jpog::test::ParkGui<jpog::test::CameraManagerFixture>
{
	Fixture()
	    : ParkGui("[texturesections]\nminimap_pos\tPictures\t0\t0\t10\t6\t0\tfalse\tfalse\tfalse;\n\n", {},
	              "jpog_minimap")
	{
		WriteConstants("Vector3Constants { MiniMapLandCol = { 226, 222, 46 }; MiniMapEdgeCol = { 96, 94, 13 }; }\n");
		REQUIRE(cameras->SetCameraType(&AWorldCamera::m_sClass));
		TRenderInterface& gameRenderer = *TRenderInterface::GetRenderer();
		static jpog::test::FakeClass<jpog::test::FakeSpriteShader> s_oClass("TMapShader", Toshi::TShader::m_sClass);
		gameRenderer.CreateResource(&s_oClass, "SHSPRITE",
		                            gameRenderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHADERS));
		gameRenderer.IncRefCount(nullptr); // so that nothing deletes it
		jpog::test::g_oStates.renderer = &gameRenderer;
		m_pAccess->SetDisplayContext(new ArrowContext());
		m_pAccess->CreateTextures(gameRenderer);
		// As in the original, the map doesn't free its texture if that is the first one.
		firstTexture = GetSystem().GetTextureFactory()->GetTextureID(Toshi::TSystem::GetCStringPool()->Get("first"));
		minimap = std::make_unique<AMinimap>();
		REQUIRE(minimap->Init());
	}
	~Fixture() { GetSystem().GetTextureFactory()->DestroyTexture(firstTexture); }

	// The newest texture: the older ones are only destroyed at the next frame.
	static int GetPixel(int x, int y)
	{
		const Toshi::TResource* first = TRenderInterface::GetRenderer()->GetSystemResource(TEXTURE_FACTORY)->Child();
		const auto* texture = static_cast<const FakeTexture*>(first->Prev());
		unsigned short pixel;
		std::memcpy(&pixel, texture->m_aData.data() + 2 * (y * SIZE + x), 2);
		return pixel;
	}

	std::unique_ptr<AMinimap> minimap;
	short firstTexture;
};

} // namespace

TEST_SUITE("AMinimap")
{
	TEST_CASE_FIXTURE(Fixture, "land, coast and water")
	{
		// The first row of the terrain is at the bottom, but the coast is searched from the top.
		CHECK(GetPixel(0, SIZE - 1) == LAND);
		CHECK(GetPixel(ISLAND - 1, SIZE - ISLAND) == LAND);
		CHECK(GetPixel(ISLAND, SIZE - 1) == WATER);
		CHECK(GetPixel(0, SIZE - ISLAND - 1) == WATER);
		CHECK(GetPixel(0, 0) == WATER);

		minimap->Refresh(0, 0, 2000, 2000); // all rows; the edge of the picture isn't a coast
		CHECK(GetPixel(0, SIZE - 1) == LAND);
		CHECK(GetPixel(ISLAND - 2, SIZE - 2) == LAND);
		CHECK(GetPixel(ISLAND - 1, SIZE - 1) == COAST);
		CHECK(GetPixel(0, SIZE - ISLAND) == COAST);
		CHECK(GetPixel(ISLAND, SIZE - 1) == WATER);

		minimap->Refresh(112, 0, 127, 15); // one pixel
		CHECK(GetPixel(ISLAND - 1, SIZE - 1) == LAND);
		CHECK(GetPixel(ISLAND - 1, SIZE - 2) == COAST);
	}

	TEST_CASE_FIXTURE(Fixture, "an arrow where the camera looks")
	{
		ACamera& camera = *cameras->GetActiveCamera();
		camera.SetFocalPoint(TVector3(32.0f, 0.0f, 32.0f), false);
		camera.StopAllInterpolations();
		minimap->SetPosition(100, 200);
		ArrowContext::s_oLog.str("");
		const std::string log = m_oGui.Paint(0.0f);
		CHECK(log.find(" picture AMiniMap 4cffffff 100 200 64 64 1 1") != std::string::npos);
		// A quarter from the left and from the bottom; the picture starts half of the arrow before that.
		std::ostringstream arrow;
		arrow << "rotation " << camera.GetRotation() << " 116 248 minimap_pos 111 245 10 6 end";
		CHECK(ArrowContext::s_oLog.str() == arrow.str());

		minimap->SetHudVisibility(AGUIGameHUD::HUD_NONE);
		CHECK(m_oGui.Paint(0.0f).find("AMiniMap") == std::string::npos);
		minimap->SetHudVisibility(static_cast<AGUIGameHUD::HUDComponents>(0x10));
		CHECK(m_oGui.Paint(0.0f).find("AMiniMap") != std::string::npos);
	}
}
