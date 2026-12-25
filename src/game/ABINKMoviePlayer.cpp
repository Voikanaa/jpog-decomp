#include "game/ABINKMoviePlayer.h"

#include "game/AApplication.h"
#include "game/AGUISystem.h"
#include "game/ARootTask.h"
#include "game/BinkApi.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TSpriteShader.h"
#include "toshi/render/TTextureResource.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

// clang-format off: each needs the one before it
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
// clang-format on

#include <cstdint>
#include <vector>

using namespace Toshi;

namespace
{

constexpr float kMovieWidth = 640.0f;
constexpr float kMovieHeight = 448.0f;
constexpr unsigned int kTileSize = 256;
constexpr float kDepth = -10.0f;
constexpr TRenderInterface::SYSRESOURCES kTextureFactory = static_cast<TRenderInterface::SYSRESOURCES>(0x12);

// The part of the movie in each texture, in pixels.
struct Tile
{
	unsigned int x;
	unsigned int y;
	unsigned int width;
	unsigned int height;
};

constexpr Tile kTiles[] = {
    {0, 0, 256, 256},   {256, 0, 256, 256},   {512, 0, 128, 256},
    {0, 256, 256, 192}, {256, 256, 256, 192}, {512, 256, 128, 192},
};

} // namespace

ABINKMoviePlayer::~ABINKMoviePlayer()
{
	StopMovie();
	FreeAudioResource();
}

bool ABINKMoviePlayer::InitializeMoviePlayer()
{
	if (m_bInitialized)
		return false;
	InitializeAudioResource();
	InitializeVideoResource();
	m_bInitialized = true;
	return false;
}

void ABINKMoviePlayer::InitializeVideoResource()
{
	const TManagedPtr<TRenderInterface> renderer = g_oTheApp.GetRootTask()->GetRenderInterface();
	auto* factory = static_cast<TTextureFactory*>(renderer->GetSystemResource(kTextureFactory));
	const bool use32 = renderer->Supports32BitTextures();
	const unsigned int size = kTileSize * kTileSize * (use32 ? 4 : 2);
	std::vector<unsigned char> white(size, 0xFF);
	for (int i = 0; i < TILE_COUNT; i++)
	{
		TTextureResource* texture =
		    factory->CreateEx(white.data(), size, kTileSize, kTileSize, 1,
		                      use32 ? TEXTUREFORMAT_A8R8G8B8 : TEXTUREFORMAT_A1R5G5B5, use32 ? 0x20 : 8);
		texture->SetAddressModeMode(TTextureResource::ADDRESSMODE_CLAMP);
		texture->Validate();
		TSpriteMaterial* material = AGUISystem::GetGUISystem()->GetShader()->CreateMaterial(nullptr);
		material->Create();
		material->m_pTexture = texture;
		material->SetBlendMode(TSpriteMaterial::BLEND_OPAQUE);
		material->Validate();
		m_apTextures[i] = texture;
		m_apMaterials[i] = material;
	}
}

void ABINKMoviePlayer::InitializeAudioResource()
{
	if (FAILED(DirectSoundCreate(nullptr, &m_pDirectSound, nullptr)))
	{
		m_pDirectSound = nullptr;
		return;
	}
	auto* renderer = static_cast<TRenderD3DInterface*>(TRenderInterface::GetInterface());
	m_pDirectSound->SetCooperativeLevel(renderer->GetMSWindow()->GetHWND(), DSSCL_PRIORITY);
	BinkSetSoundSystem(BinkOpenDirectSound, reinterpret_cast<std::uintptr_t>(m_pDirectSound));
}

bool ABINKMoviePlayer::ShutdownMoviePlayer()
{
	if (!m_bInitialized)
		return false;
	// The original leaves this to its callers; the movie must not outlive the sound device.
	StopMovie();
	FreeAudioResource();
	FreeVideoResource();
	m_bInitialized = false;
	return false;
}

void ABINKMoviePlayer::FreeVideoResource()
{
	for (int i = 0; i < TILE_COUNT; i++)
	{
		m_apTextures[i]->DestroyResource();
		m_apTextures[i] = nullptr;
		m_apMaterials[i]->DestroyResource();
		m_apMaterials[i] = nullptr;
	}
}

void ABINKMoviePlayer::FreeAudioResource()
{
	if (m_pDirectSound != nullptr)
		m_pDirectSound->Release();
	m_pDirectSound = nullptr;
}

bool ABINKMoviePlayer::StartMovie(char* name, bool isLooping, char*, bool)
{
	StopMovie();
	// Bink takes the sound device when it opens the movie.
	InitializeMoviePlayer();
	TCString path;
	path.Format("Data\\Movies\\%s.bik", name);
	if (!m_bDoAudio)
		BinkSetSoundTrack(0, nullptr);
	m_pMovie = BinkOpen(path, m_bDoAudio ? 0 : BINKSNDTRACK);
	if (m_pMovie == nullptr)
		return false;
	if (!m_bDoAudio)
		BinkSetSoundOnOff(m_pMovie, 0);
	m_bLoop = isLooping;
	m_uiFrame = 0;
	m_bRender = true;
	return true;
}

bool ABINKMoviePlayer::StopMovie()
{
	m_bFrameReady = false;
	if (m_pMovie != nullptr)
		BinkClose(m_pMovie);
	m_pMovie = nullptr;
	return false;
}

bool ABINKMoviePlayer::IsMoviePlaying()
{
	return m_pMovie != nullptr;
}

// The original also sleeps for half a millisecond on average while it waits for the next frame.
bool ABINKMoviePlayer::Update(float)
{
	if (m_pMovie == nullptr)
		return true;
	BinkService(m_pMovie);
	if (BinkWait(m_pMovie) != 0)
		return false;
	RenderToTiles();
	return true;
}

void ABINKMoviePlayer::RenderToTiles()
{
	BinkDoFrame(m_pMovie);
	if (++m_uiFrame == m_pMovie->uiFrameCount && !m_bLoop)
	{
		StopMovie();
		return;
	}
	const TManagedPtr<TRenderInterface> renderer = g_oTheApp.GetRootTask()->GetRenderInterface();
	const unsigned int format = renderer->Supports32BitTextures() ? BINKSURFACE32 : BINKSURFACE5551;
	for (int i = 0; i < TILE_COUNT; i++)
	{
		const Tile& tile = kTiles[i];
		TTextureResource::LOCKSTATE lock;
		if (!m_apTextures[i]->Lock(lock))
			continue;
		BinkCopyToBufferRect(m_pMovie, lock.pBits, lock.iPitch, kTileSize, 0, 0, tile.x, tile.y, tile.width,
		                     tile.height, format);
		m_apTextures[i]->Unlock();
	}
	m_bFrameReady = true;
	BinkNextFrame(m_pMovie);
}

bool ABINKMoviePlayer::Render()
{
	if (!m_bRender || !m_bFrameReady)
		return false;
	AGUISystem* gui = AGUISystem::GetGUISystem();
	TSpriteShader* shader = gui->GetShader();
	const float scaleX = static_cast<float>(gui->GetScreen()->GetWidth()) / kMovieWidth;
	const float scaleY = static_cast<float>(gui->GetScreen()->GetHeight()) / kMovieHeight;
	shader->SetColour(TGUIColour());
	for (int i = 0; i < TILE_COUNT; i++)
	{
		const Tile& tile = kTiles[i];
		shader->SetMaterial(m_apMaterials[i]);
		shader->RenderTexturedRectangle(
		    static_cast<float>(tile.x) * scaleX, static_cast<float>(tile.y) * scaleY,
		    static_cast<float>(tile.x + tile.width) * scaleX, static_cast<float>(tile.y + tile.height) * scaleY, kDepth,
		    0.0f, 0.0f, static_cast<float>(tile.width) / kTileSize, static_cast<float>(tile.height) / kTileSize);
	}
	return true;
}
