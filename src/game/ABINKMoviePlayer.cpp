#include "game/ABINKMoviePlayer.h"

#include "game/AGUISystem.h"
#include "game/BinkApi.h"
#include "game/StateLink.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSpriteShader.h"
#include "toshi/render/TTextureResource.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>
#include <vector>

namespace Toshi
{

namespace
{

constexpr float MOVIE_WIDTH = 640.0f;
constexpr float MOVIE_HEIGHT = 448.0f;
constexpr int TILE_SIZE = 256;
constexpr int TEXTURE_WIDTH = 1024;
constexpr int TEXTURE_HEIGHT = 512;
constexpr float DEPTH = -10.0f;
constexpr int WAIT_TIME = 500; // microseconds
constexpr auto TEXTURE_FACTORY = static_cast<TRenderInterface::SYSRESOURCES>(0x12);

TTextureFactory* GetTextures()
{
	return static_cast<TTextureFactory*>(jpog::GetRenderInterface()->GetSystemResource(TEXTURE_FACTORY));
}

// The original doesn't look at the length.
void CopyText(char* target, const char* text, int size)
{
	const std::size_t length = std::min(std::strlen(text), static_cast<std::size_t>(size) - 1);
	std::memcpy(target, text, length);
	target[length] = 0;
}

void CopyName(char* target, const char* name, int size)
{
	if (name != nullptr)
		CopyText(target, name, size);
	else
		TSystem::MemSet(target, 0, size);
}

TCString GetPath(const char* movie)
{
	TCString path;
	path.Format("Data\\Movies\\%s.bik", movie);
	return path;
}

} // namespace

ABINKMoviePlayer::ABINKMoviePlayer()
{
	RADSetMemory(RADMEMALLOC, RADMEMFREE);
	SetFrameReady(false);
}

ABINKMoviePlayer::~ABINKMoviePlayer() = default;

bool ABINKMoviePlayer::InitializeMoviePlayer()
{
	if (!m_bIsInitialized)
	{
		InitializeAudioResource();
		InitializeVideoResource();
		m_bIsInitialized = true;
	}
	return false;
}

bool ABINKMoviePlayer::ShutdownMoviePlayer()
{
	if (!m_bIsInitialized)
		return false;
	FreeAudioResource();
	FreeVideoResource();
	m_bIsInitialized = false;
	SetFrameReady(false);
	m_bHasFrame = false;
	m_bIsStopped = true;
	return false;
}

bool ABINKMoviePlayer::InitializeVideoResource()
{
	const bool is32Bit = jpog::GetRenderInterface()->Supports32BitTextures();
	const int size = TILE_SIZE * TILE_SIZE * (is32Bit ? 4 : 2);
	std::vector<unsigned char> white(static_cast<std::size_t>(size), 0xFF);
	TSpriteShader* shader = AGUISystem::GetGUISystem()->GetShader();
	for (int i = 0; i < TILE_COUNT; ++i)
	{
		TTextureResource* texture =
		    GetTextures()->CreateEx(white.data(), static_cast<unsigned int>(size), TILE_SIZE, TILE_SIZE, 1,
		                            is32Bit ? TEXTUREFORMAT_A8R8G8B8 : TEXTUREFORMAT_A1R5G5B5, is32Bit ? 0x20 : 8);
		texture->SetAddressModeMode(TTextureResource::ADDRESSMODE_CLAMP);
		texture->Validate();
		TSpriteMaterial* material = shader->CreateMaterial(nullptr);
		material->Create();
		material->m_pTexture = texture;
		material->SetBlendMode(TSpriteMaterial::BLEND_OPAQUE);
		material->Validate();
		m_apTileTextures[i] = texture;
		m_apTileMaterials[i] = material;

		// Three columns and two rows, of which the last ones only use a part of their textures.
		const auto left = static_cast<float>(i % 3 * TILE_SIZE);
		const auto top = static_cast<float>(i / 3 * TILE_SIZE);
		const float right = i % 3 == 2 ? MOVIE_WIDTH : left + TILE_SIZE;
		const float bottom = i / 3 == 1 ? MOVIE_HEIGHT : top + TILE_SIZE;
		m_aTiles[i] = {texture,
		               material,
		               left,
		               top,
		               right,
		               bottom,
		               0.0f,
		               0.0f,
		               (right - left) / TILE_SIZE,
		               (bottom - top) / TILE_SIZE};
	}
	return true;
}

bool ABINKMoviePlayer::InitializeAudioResource()
{
	m_pSoundDevice = jpog::OpenMovieSound();
	return true;
}

bool ABINKMoviePlayer::FreeVideoResource()
{
	for (int i = 0; i < TILE_COUNT; ++i)
	{
		m_apTileTextures[i]->DestroyResource();
		m_apTileTextures[i] = nullptr;
		m_apTileMaterials[i]->DestroyResource();
		m_apTileMaterials[i] = nullptr;
	}
	return true;
}

bool ABINKMoviePlayer::FreeAudioResource()
{
	if (m_pSoundDevice != nullptr)
		jpog::CloseMovieSound(m_pSoundDevice);
	return true;
}

// The result is whether the movie didn't have to wait.
bool ABINKMoviePlayer::Update(float)
{
	if (m_bIsStopped || m_pMovie == nullptr)
		return true;
	m_bIsFrameDone = false;
	BinkService(m_pMovie);
	m_bIsFrameDue = BinkWait(m_pMovie) == 0;
	if (m_bIsFrameDue)
	{
		RenderToFrameBuffer();
		return true;
	}
	BinkSleep(WAIT_TIME);
	return false;
}

bool ABINKMoviePlayer::StartMovie(char* name, bool isLooping, char* sound, bool isLocalised)
{
	m_bLoop = isLooping;
	CopyName(m_szMovie, name, PATH_SIZE);
	CopyName(m_szSound, sound, PATH_SIZE);
	char path[PATH_SIZE];
	if (isLocalised)
		SetLocaleInfoA(path);
	else
		CopyText(path, GetPath(m_szMovie), PATH_SIZE);
	m_bHasFrame = false;
	m_bIsFrameDue = true;
	SetFrameReady(false);
	m_uiFrame = 0;

	if (!m_bDoAudio)
		BinkSetSoundTrack(0, nullptr);
	m_pMovie = BinkOpen(path, m_bDoAudio ? 0 : BINKSNDTRACK);
	if (m_pMovie == nullptr)
		return false;
	InitializeMoviePlayer();
	m_iMovieWidth = static_cast<int>(m_pMovie->uiWidth);
	m_iMovieHeight = static_cast<int>(m_pMovie->uiHeight);
	if (GetCurrentTexture() == nullptr)
	{
		constexpr int SIZE = TEXTURE_WIDTH * TEXTURE_HEIGHT * 4;
		std::vector<unsigned char> white(SIZE, 0xFF);
		TTextureResource* texture =
		    GetTextures()->CreateEx(white.data(), SIZE, TEXTURE_WIDTH, TEXTURE_HEIGHT, 1, TEXTUREFORMAT_A8R8G8B8, 0x20);
		if (texture != nullptr)
		{
			texture->SetAddressModeMode(TTextureResource::ADDRESSMODE_CLAMP);
			texture->Validate();
			m_iTextureWidth = TEXTURE_WIDTH;
			m_iTextureHeight = TEXTURE_HEIGHT;
			SetCurrentTexture(texture);
		}
	}
	if (!m_bDoAudio)
		BinkSetSoundOnOff(m_pMovie, 0);
	RenderMovie(true);
	m_bIsStopped = false;
	return true;
}

bool ABINKMoviePlayer::CloseMovie()
{
	return false;
}

bool ABINKMoviePlayer::StopMovie()
{
	SetFrameReady(false);
	if (!m_bIsStopped)
	{
		BinkClose(m_pMovie);
		m_bIsStopped = true;
		m_pMovie = nullptr;
	}
	return false;
}

bool ABINKMoviePlayer::IsMoviePlaying()
{
	return !m_bIsStopped;
}

bool ABINKMoviePlayer::RenderToFrameBuffer()
{
	if (!m_bIsStopped && !m_bIsFrameDone)
	{
		RenderToTiles();
		m_bIsFrameDone = true;
	}
	return false;
}

bool ABINKMoviePlayer::RenderToFrameBuffer(unsigned char* buffer, int width, int height, int pitch, int x, int y,
                                           int sourceX, int sourceY)
{
	if (height < width)
		return false;
	BinkCopyToBufferRect(m_pMovie, buffer, pitch, static_cast<unsigned int>(width), static_cast<unsigned int>(x),
	                     static_cast<unsigned int>(y), static_cast<unsigned int>(sourceX),
	                     static_cast<unsigned int>(sourceY), m_pMovie->uiWidth, m_pMovie->uiHeight,
	                     BINKCOPYALL | BINKCOPYNOSCALING | BINKSURFACE32A);
	// Quirk `bink-pitch`: the first row is counted with the width, but the others with the pitch.
	unsigned char* row = buffer + 4 * static_cast<std::ptrdiff_t>(x + y * width);
	for (int i = 0; i < width; ++i)
	{
		for (int column = 0; column < width; ++column)
			row[4 * column + 3] = 0xFF;
		row += static_cast<std::ptrdiff_t>(pitch >> 2) * 4;
	}
	return false;
}

bool ABINKMoviePlayer::RenderToTexture(TTextureResource* texture)
{
	if (m_pMovie == nullptr)
		return false;
	m_iMovieWidth = static_cast<int>(m_pMovie->uiWidth);
	m_iMovieHeight = static_cast<int>(m_pMovie->uiHeight);
	if (texture == nullptr || m_bIsStopped || !m_bIsFrameDue)
		return false;
	// The original could also skip frames here, but nothing asks for that.
	++m_uiFrame;
	BinkDoFrame(m_pMovie);
	const bool isLast = !m_bLoop && m_uiFrame == m_pMovie->uiFrameCount;
	if (!isLast)
	{
		m_bHasFrame = true;
		SetFrameReady(true);
	}
	TTextureResource::LOCKSTATE lock;
	if (texture->Lock(lock)) // the original expects that it works
	{
		BinkCopyToBuffer(m_pMovie, lock.pBits, lock.iPitch, m_pMovie->uiHeight, 0, 0, BINKSURFACE32);
		texture->Unlock();
	}
	if (isLast)
	{
		StopMovie();
		m_bIsStopped = true;
	}
	else
		BinkNextFrame(m_pMovie);
	return false;
}

// Quirk `bink-last-frame`: the last frame of a movie that doesn't loop isn't shown.
bool ABINKMoviePlayer::RenderToTiles()
{
	if (m_pMovie == nullptr || m_bIsStopped || !m_bIsFrameDue)
		return false;
	++m_uiFrame;
	const bool is32Bit = jpog::GetRenderInterface()->Supports32BitTextures();
	BinkDoFrame(m_pMovie);
	if (!m_bLoop && m_uiFrame == m_pMovie->uiFrameCount)
	{
		StopMovie();
		m_bIsStopped = true;
		return false;
	}
	m_bHasFrame = true;
	SetFrameReady(true);
	for (const Tile& tile : m_aTiles)
	{
		TTextureResource::LOCKSTATE lock;
		if (!tile.pTexture->Lock(lock)) // the original expects that it works
			continue;
		BinkCopyToBufferRect(m_pMovie, lock.pBits, lock.iPitch, TILE_SIZE, 0, 0, static_cast<unsigned int>(tile.fLeft),
		                     static_cast<unsigned int>(tile.fTop), static_cast<unsigned int>(tile.fRight - tile.fLeft),
		                     static_cast<unsigned int>(tile.fBottom - tile.fTop),
		                     is32Bit ? BINKSURFACE32 : BINKSURFACE5551);
		tile.pTexture->Unlock();
	}
	m_bHasFrame = true;
	BinkNextFrame(m_pMovie);
	return true;
}

bool ABINKMoviePlayer::GetTextureUVs(TVector2& topLeft, TVector2& bottomRight)
{
	topLeft.x = 0.0f;
	topLeft.y = 0.0f;
	bottomRight.x = static_cast<float>(m_iMovieWidth) / static_cast<float>(m_iTextureWidth);
	bottomRight.y = static_cast<float>(m_iMovieHeight) / static_cast<float>(m_iTextureHeight);
	return false;
}

bool ABINKMoviePlayer::Render()
{
	if (!m_bRender || !FrameReady())
		return false;
	TSpriteShader* shader = AGUISystem::GetGUISystem()->GetShader();
	const TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
	const float scaleX = static_cast<float>(screen->GetWidth()) / MOVIE_WIDTH;
	const float scaleY = static_cast<float>(screen->GetHeight()) / MOVIE_HEIGHT;
	shader->SetColour(TGUIColour());
	for (const Tile& tile : m_aTiles)
	{
		shader->SetMaterial(tile.pMaterial);
		shader->RenderTexturedRectangle(tile.fLeft * scaleX, tile.fTop * scaleY, tile.fRight * scaleX,
		                                tile.fBottom * scaleY, DEPTH, tile.fU0, tile.fV0, tile.fU1, tile.fV1);
	}
	return true;
}

void ABINKMoviePlayer::BinkSleep(int microseconds)
{
	static int s_iPending = 0;
	static int s_iOverslept = 0; // by the last sleep, which was longer than it had to be
	s_iPending += microseconds;
	if (s_iPending - s_iOverslept <= 1000)
		return;
	s_iPending -= s_iOverslept;
	const auto start = std::chrono::steady_clock::now();
	std::this_thread::sleep_for(std::chrono::milliseconds(s_iPending / 1000));
	const auto slept = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
	s_iOverslept = static_cast<int>(slept.count()) - s_iPending;
	s_iPending %= 1000;
}

// Quirk `bink-locale`: it isn't another path for any language.
void ABINKMoviePlayer::SetLocaleInfoA(char* path)
{
	CopyText(path, GetPath(m_szMovie), PATH_SIZE);
}

void TSTDCALL ABINKMoviePlayer::RADMEMFREE(void* memory)
{
	tfree(memory);
}

void* TSTDCALL ABINKMoviePlayer::RADMEMALLOC(unsigned long size)
{
	return tmalloc(static_cast<int>(size), nullptr, -1);
}

void ABINKMoviePlayer::SetCurrentTexture(TTextureResource* texture)
{
	if (m_apTextures[m_iTexture] == nullptr)
		m_apTextures[m_iTexture] = texture;
}

TTextureResource* ABINKMoviePlayer::GetCurrentTexture()
{
	return m_apTextures[m_iTexture];
}

TTextureResource* ABINKMoviePlayer::GetTexture()
{
	return m_apTextures[m_iTexture];
}

bool ABINKMoviePlayer::ReleaseBuffer()
{
	BinkNextFrame(m_pMovie);
	return true;
}

bool ABINKMoviePlayer::GetBuffer()
{
	BinkDoFrame(m_pMovie);
	return true;
}

bool ABINKMoviePlayer::CanRenderTiles()
{
	return false;
}

int ABINKMoviePlayer::GetFrameBufferHeight()
{
	return m_iTextureHeight;
}

int ABINKMoviePlayer::GetFrameBufferWidth()
{
	return m_iTextureWidth;
}

unsigned char* ABINKMoviePlayer::GetFrameBufferBits()
{
	return m_pFrameBuffer;
}

bool ABINKMoviePlayer::LoadMovie(char*)
{
	return false;
}

} // namespace Toshi
