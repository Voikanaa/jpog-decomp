#include "game/AMinimap.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/AGUISystem.h"
#include "game/AParkManager.h"
#include "game/StateLink.h"
#include "pguirenderer/PGUITRDisplayContext.h"
#include "pguirenderer/PGUITRTextureFactory.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TTextureResource.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>

using namespace Toshi;

JPOG_DEFINE_CLASS(AMinimap, AHudElement)

TListener<AMinimap, TGUIScreen, TGUIScreenPaintEvent> AMinimap::sm_oGUIPaintListener;

namespace
{

constexpr unsigned int COMPONENT_MINIMAP = 0x10;
constexpr auto TEXTURE_FACTORY = static_cast<TRenderInterface::SYSRESOURCES>(0x12);
constexpr unsigned int MEMORY_FLAGS = 8;
constexpr float MAP_OPACITY = 0.3f;

// Quirk `minimap-blue`: the first number of the constant is the blue part.
unsigned short GetColour(AConstantTypes::eVector3Constants name)
{
	TVector3 colour = AConstants::GetVector3Constant(name);
	colour.Clip(0.0f, 255.0f);
	const auto convert = [](float part) { return static_cast<int>(part) >> 3; };
	return static_cast<unsigned short>(0x8000 | convert(colour.z) << 10 | convert(colour.y) << 5 | convert(colour.x));
}

THeightField& GetField()
{
	return *AParkManager::GetTerrain()->GetHeightField();
}

} // namespace

AMinimap::AMinimap()
    : m_uiLand(GetColour(AConstantTypes::MiniMapLandCol)), m_uiCoast(GetColour(AConstantTypes::MiniMapEdgeCol))
{
}

// Quirk `minimap-texture`: the first texture of the GUI, 0, isn't destroyed.
AMinimap::~AMinimap()
{
	AMinimap::OnChangeVisibility(false);
	m_pMap.reset();
	if (m_sTexture != 0)
		AGUISystem::GetGUISystem()->GetTextureFactory()->DestroyTexture(m_sTexture);
	if (m_pTexture != nullptr)
		m_pTexture->DestroyResource();
}

bool AMinimap::Init()
{
	CreateTexture();
	m_pArrow = AGUISystem::GetGUISystem()->GetGUIInterface()->FindTextureSection(
	    TSystem::GetCStringPool()->Get("minimap_pos"));
	SetVisible(true);
	return true;
}

int AMinimap::GetWidth() const
{
	return m_uiWidth;
}

int AMinimap::GetHeight() const
{
	return m_uiHeight;
}

void AMinimap::GetPosition(int& x, int& y) const
{
	x = m_uiX;
	y = m_uiY;
}

void AMinimap::GetBBox(TGUIRectangle& rectangle) const
{
	rectangle.iX = m_uiX;
	rectangle.iY = m_uiY;
	rectangle.iWidth = m_uiWidth;
	rectangle.iHeight = m_uiHeight;
}

void AMinimap::SetPosition(int x, int y)
{
	m_uiX = static_cast<unsigned short>(x);
	m_uiY = static_cast<unsigned short>(y);
}

void AMinimap::SetSize(int, int)
{
}

void AMinimap::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MINIMAP) != 0);
}

void AMinimap::Refresh(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int width = m_uiWidth;
	const int height = m_uiHeight;
	const int firstX = static_cast<int>(left >> m_uiShift);
	const int firstZ = static_cast<int>(top >> m_uiShift);
	const int lastX = std::min(static_cast<int>(right >> m_uiShift), width - 1);
	const int lastZ = std::min(static_cast<int>(bottom >> m_uiShift), height - 1);
	const auto pixel = [&](int x, int y) -> unsigned short&
	{ return m_aPixels[static_cast<std::size_t>(y * width + x)]; };

	for (int z = firstZ; z <= lastZ; ++z)
	{
		for (int x = firstX; x <= lastX; ++x)
		{
			const unsigned int squareX = static_cast<unsigned int>(x) << m_uiShift;
			const unsigned int squareZ = static_cast<unsigned int>(z) << m_uiShift;
			const bool isWater = terrain.IsWater(squareX, squareZ) || squareX >= GetField().GetFieldSizeX() ||
			                     squareZ >= GetField().GetFieldSizeZ();
			pixel(x, height - 1 - z) = isWater ? m_uiWater : m_uiLand;
		}
	}
	// Quirk `minimap-rows`: these rows aren't turned around, so that the coast is only right if the whole map is drawn.
	for (int y = firstZ; y <= lastZ; ++y)
	{
		for (int x = firstX; x <= lastX; ++x)
		{
			const auto isWater = [&](int nextX, int nextY)
			{ return nextX >= 0 && nextX < width && nextY >= 0 && nextY < height && pixel(nextX, nextY) == m_uiWater; };
			if (pixel(x, y) == m_uiLand &&
			    (isWater(x - 1, y) || isWater(x + 1, y) || isWater(x, y - 1) || isWater(x, y + 1)))
				pixel(x, y) = m_uiCoast;
		}
	}

	if (m_pTexture != nullptr)
		m_pTexture->DestroyResource();
	auto* textures = static_cast<TTextureFactory*>(jpog::GetRenderInterface()->GetSystemResource(TEXTURE_FACTORY));
	m_pTexture = textures->CreateTextureFromMemory(m_aPixels.get(), static_cast<unsigned int>(2 * width * height),
	                                               MEMORY_FLAGS, m_uiWidth, m_uiHeight);
	AGUISystem::GetGUISystem()->GetTextureFactory()->ReplaceTexture(m_sTexture, m_pTexture);
}

void AMinimap::AddSaveIcon(const TWString&, int, int, bool)
{
}

void AMinimap::OnChangeVisibility(bool isShown)
{
	if (isShown == m_bPaints)
		return;
	if (isShown)
	{
		TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
		sm_oGUIPaintListener.Connect(screen->GetPaintEmitter(), this, OnGUIPaint, 0);
	}
	else
		sm_oGUIPaintListener.Disconnect();
	m_bPaints = isShown;
}

bool AMinimap::OnGUIPaint(AMinimap* minimap, TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase != TGUIScreenPaintEvent::PHASE_BEGIN)
		return true;
	TGUIDisplayContext& display = *AGUISystem::GetGUISystem()->GetDisplayContext();
	const ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
	TGUIColour colour;
	colour.m_uiAlpha = static_cast<unsigned char>(MAP_OPACITY * 255.0f);
	screen->GetDisplayContext()->DrawTextureSection(minimap->m_pMap.get(), colour, minimap->m_uiX, minimap->m_uiY,
	                                                minimap->m_uiWidth, minimap->m_uiHeight, ALIGN_START, ALIGN_START);

	const TVector3 focalPoint = camera.GetFocalPoint();
	const auto sizeX = static_cast<float>(GetField().GetFieldSizeX());
	const auto sizeZ = static_cast<float>(GetField().GetFieldSizeZ());
	const float x =
	    focalPoint.x * (static_cast<float>(minimap->m_uiWidth) / sizeX) + static_cast<float>(minimap->m_uiX);
	const float y =
	    (sizeZ - focalPoint.z) * (static_cast<float>(minimap->m_uiHeight) / sizeZ) + static_cast<float>(minimap->m_uiY);
	const TGUITextureSection& arrow = *minimap->m_pArrow;
	const int width = arrow.GetWidth();
	const int height = arrow.GetHeight();
	display.PushRotation(const_cast<ACamera&>(camera).GetRotation(), static_cast<int>(x), static_cast<int>(y));
	display.DrawTextureSection(&arrow, TGUIColour(), static_cast<int>(x - static_cast<float>(width / 2)),
	                           static_cast<int>(y - static_cast<float>(height / 2)), width, height, ALIGN_CENTRE,
	                           ALIGN_CENTRE);
	display.PopTransform();
	return true;
}

void AMinimap::CreateTexture()
{
	const std::size_t count = static_cast<std::size_t>(m_uiWidth) * m_uiHeight;
	m_aPixels = std::make_unique<unsigned short[]>(count);
	std::fill_n(m_aPixels.get(), count, m_uiWater);
	auto* textures = static_cast<TTextureFactory*>(jpog::GetRenderInterface()->GetSystemResource(TEXTURE_FACTORY));
	m_pTexture = textures->CreateTextureFromMemory(m_aPixels.get(), static_cast<unsigned int>(2 * count), MEMORY_FLAGS,
	                                               m_uiWidth, m_uiHeight);
	m_sTexture = AGUISystem::GetGUISystem()->GetTextureFactory()->GetTextureID(m_pTexture);
	m_pMap = std::make_unique<TGUITextureSection>(m_sTexture, TSystem::GetCStringPool()->Get("AMiniMap"), 0, 0,
	                                              m_uiWidth, m_uiHeight, 0, false, false, false);
	Refresh(0, 0, GetField().GetFieldSizeX() - 1, GetField().GetFieldSizeZ() - 1);
}
