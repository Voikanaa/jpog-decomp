#include "game/ACRIMoviePlayer.h"

#include "game/AGUISystem.h"
#include "game/StateLink.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSpriteShader.h"
#include "toshi/render/TTextureResource.h"

#include <algorithm>
#include <cstring>

namespace Toshi
{

using Library = jpog::CriLibrary;

namespace
{

constexpr float SCREEN_WIDTH = 640.0f;
constexpr float SCREEN_HEIGHT = 448.0f;
constexpr float DEPTH = -10.0f;
constexpr const char* MOVIE_DIRECTORY = "Data\\Movies\\";
constexpr auto TEXTURE_FACTORY = static_cast<TRenderInterface::SYSRESOURCES>(0x12);

Library& GetLibrary()
{
	return *jpog::g_pCriLibrary;
}

// Quirk `cri-path-length`: the original doesn't look at the length.
void CopyName(char* target, const char* name, int size)
{
	if (name == nullptr)
	{
		TSystem::MemSet(target, 0, size);
		return;
	}
	const std::size_t length = std::min(std::strlen(name), static_cast<std::size_t>(size) - 1);
	std::memcpy(target, name, length);
	target[length] = 0;
}

constexpr int MAX_PATH_LENGTH = 0x110; // of our buffers: the folder, a name and the extension

void FormatPath(char* path, const char* format, const char* name)
{
	TCString text;
	text.Format(format, name);
	CopyName(path, text, MAX_PATH_LENGTH);
}

} // namespace

ACRIMoviePlayer::ACRIMoviePlayer()
{
	m_bStopped = true;
	m_bInitialized = false;
	SetFrameReady(false);
	SetDoAudio(true);
}

// Quirk `cri-destructor`: it doesn't shut the library down.
ACRIMoviePlayer::~ACRIMoviePlayer() = default;

bool ACRIMoviePlayer::InitializeMoviePlayer()
{
	if (m_bInitialized)
		return false;
	Library& library = GetLibrary();
	library.SetUpThreads();
	library.AddDirectory(MOVIE_DIRECTORY);
	library.AddDirectory("\\Data\\Movies\\");
	m_iDirectory = library.OpenDirectory(MOVIE_DIRECTORY);
	library.UseDirectory(m_iDirectory);
	InitializeAudioResource();
	InitializeVideoResource();
	library.StartFiles();
	library.SetErrorFunction(CRI_err_func, this);

	m_oSettings = {};
	m_oSettings.fRate = 60.0f;
	m_oSettings.i4 = 1;
	m_oSettings.i8 = 1;
	library.Start(m_oSettings);

	m_oMovieSettings = {};
	m_oMovieSettings.i20 = 0x11;
	m_oMovieSettings.iType = 1;
	m_oMovieSettings.iBitRate = 6000000;
	m_oMovieSettings.iWidth = 640;
	m_oMovieSettings.iHeight = 480;
	m_oMovieSettings.i10 = 1;
	m_oMovieSettings.i14 = 1;
	m_oMovieSettings.iWorkSize = library.GetWorkSize(m_oMovieSettings);
	// Quirk `cri-no-movie`: without a movie nothing frees this, as ShutdownMoviePlayer then does nothing.
	m_oMovieSettings.pWork = tmalloc(m_oMovieSettings.iWorkSize, nullptr, -1);
	m_pMovie = library.CreateMovie(m_oMovieSettings);
	m_bInitialized = m_pMovie != nullptr && m_oMovieSettings.pWork != nullptr;
	return false;
}

bool ACRIMoviePlayer::InitializeVideoResource()
{
	TSpriteShader* shader = AGUISystem::GetGUISystem()->GetShader();
	if (m_pTexture != nullptr)
		return false;
	auto* textures = static_cast<TTextureFactory*>(jpog::GetRenderInterface()->GetSystemResource(TEXTURE_FACTORY));
	const int size = m_iTextureWidth * 4 * m_iTextureHeight;
	void* black = tmalloc(size, nullptr, -1);
	TSystem::MemSet(black, 0, size);
	m_pTexture = textures->CreateTextureFromMemory(black, static_cast<unsigned int>(size), 0x20,
	                                               static_cast<unsigned int>(m_iTextureWidth),
	                                               static_cast<unsigned int>(m_iTextureHeight));
	m_pTexture->SetAddressModeMode(TTextureResource::ADDRESSMODE_CLAMP);
	m_pTexture->Validate();
	tfree(black);
	m_pMaterial = shader->CreateMaterial(nullptr);
	m_pMaterial->Create();
	m_pMaterial->m_pTexture = m_pTexture;
	m_pMaterial->SetBlendMode(TSpriteMaterial::BLEND_OPAQUE);
	m_pMaterial->Validate();
	return false;
}

// Quirk `cri-sound-off`: without sound it opens the device all the same, and then uses it.
bool ACRIMoviePlayer::InitializeAudioResource()
{
	if (!m_bDoAudio)
		GetLibrary().SetSound(nullptr);
	m_pSoundDevice = GetLibrary().OpenSound();
	GetLibrary().SetSound(m_pSoundDevice);
	return false;
}

bool ACRIMoviePlayer::ShutdownMoviePlayer()
{
	if (!m_bInitialized)
		return false;
	Library& library = GetLibrary();
	library.StopMovies();
	library.DestroyMovie(m_pMovie);
	m_pMovie = nullptr;
	tfree(m_oMovieSettings.pWork);
	m_oMovieSettings.pWork = nullptr;
	library.End();
	library.EndFiles();
	library.EndSound();
	library.CloseDirectory(m_iDirectory);
	library.EndThreads();
	m_bInitialized = false;
	FreeAudioResource();
	FreeVideoResource();
	return false;
}

// Quirk `cri-loop-name`: a movie that loops starts here without the extension of its file.
bool ACRIMoviePlayer::Update(float)
{
	if (m_bStopped)
		return false;
	Library& library = GetLibrary();
	library.Work();
	RenderToFrameBuffer();
	bool isPlaying = true;
	if (library.GetStatus(m_pMovie) == Library::STATUS_ENDED)
	{
		library.GetTime(m_pMovie);
		if (m_bLoop)
		{
			char path[MAX_PATH_LENGTH];
			FormatPath(path, "Data\\Movies\\%s", m_szMovie);
			library.StartLoop(m_pMovie, path);
		}
		else
			m_bStopped = true;
		isPlaying = false;
	}
	// The original asks for each of them.
	for (const Library::Status status : {Library::STATUS_STOPPED, Library::STATUS_PREPARING, Library::STATUS_ERROR})
	{
		if (library.GetStatus(m_pMovie) == status)
			isPlaying = false;
	}
	return isPlaying;
}

// Quirk `cri-load`: always the same movie, on the disk of a developer.
bool ACRIMoviePlayer::LoadMovie(char*)
{
	InitializeMoviePlayer();
	GetLibrary().StartFile(m_pMovie, "\\Projects\\SimJP\\CD\\Win\\Data\\Movies\\Intro.sfd");
	m_bStopped = false;
	return false;
}

bool ACRIMoviePlayer::StartMovie(char* name, bool isLooping, char* sound, bool isLocalised)
{
	m_iUnused2D0 = 0;
	m_bLoop = isLooping;
	SetFrameReady(false);
	CopyName(m_szMovie, name, PATH_SIZE);
	CopyName(m_szSound, sound, PATH_SIZE);
	if (!m_bInitialized)
		InitializeMoviePlayer();
	m_iMovieWidth = 0;
	m_iMovieHeight = 0;
	if (!m_bStopped || m_szMovie[0] == 0)
		return false;

	char path[MAX_PATH_LENGTH];
	if (isLocalised)
		SetLocaleInfoA(path);
	else
		FormatPath(path, "Data\\Movies\\%s.sfd", m_szMovie);
	Library& library = GetLibrary();
	if (m_bLoop)
		library.StartLoop(m_pMovie, path);
	else
		library.StartFile(m_pMovie, path);
	while (library.GetStatus(m_pMovie) == Library::STATUS_PREPARING)
		library.Work();
	m_bStopped = false;
	RenderMovie(true);
	return false;
}

bool ACRIMoviePlayer::StopMovie()
{
	if (m_pMovie == nullptr || m_bStopped)
		return false;
	Library& library = GetLibrary();
	library.GetTime(m_pMovie);
	m_bStopped = true;
	if (m_bLoop)
		library.EndLoop(m_pMovie);
	library.Stop(m_pMovie);
	FreeDolby();
	return false;
}

// The original also checks a flag that nothing sets, which would hide the movie.
bool ACRIMoviePlayer::Render()
{
	if (m_pTexture == nullptr || !m_bRender || (m_bStopped && !m_bFrameReady))
		return false;
	TSpriteShader* shader = AGUISystem::GetGUISystem()->GetShader();
	const TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
	const float scaleX = static_cast<float>(screen->GetWidth()) / SCREEN_WIDTH;
	const float scaleY = static_cast<float>(screen->GetHeight()) / SCREEN_HEIGHT;
	shader->SetColour(TGUIColour());
	shader->SetMaterial(m_pMaterial);
	shader->RenderTexturedRectangle(-0.0f, -0.0f, SCREEN_WIDTH * scaleX, SCREEN_HEIGHT * scaleY, DEPTH, 0.0f, 0.0f,
	                                static_cast<float>(m_iMovieWidth) / static_cast<float>(m_iTextureWidth),
	                                static_cast<float>(m_iMovieHeight) / static_cast<float>(m_iTextureHeight));
	return true;
}

// Quirk `cri-locale`: it isn't another path for any language.
void ACRIMoviePlayer::SetLocaleInfoA(char* path)
{
	FormatPath(path, "Data\\Movies\\%s.sfd", m_szMovie);
}

void ACRIMoviePlayer::SetLocaleInfoAIX(char* path)
{
	FormatPath(path, "Data\\Movies\\%s.aix", m_szSound);
}

bool ACRIMoviePlayer::RenderToTexture(TTextureResource* texture)
{
	if (texture == nullptr || m_bStopped)
		return false;
	Library& library = GetLibrary();
	library.GetFrame(m_pMovie, m_oFrame);
	if (m_oFrame.pPixels == nullptr)
	{
		library.GetTime(m_pMovie);
		return false;
	}
	SetFrameReady(true);
	m_iMovieWidth = m_oFrame.iWidth;
	m_iMovieHeight = m_oFrame.iHeight;
	TTextureResource::LOCKSTATE lock;
	if (texture->Lock(lock)) // Quirk `cri-lock`: the original expects that it works
	{
		library.SetOutput(m_pMovie, lock.iPitch, m_oFrame.iHeight);
		library.ConvertFrame(m_pMovie, m_oFrame, lock.pBits);
		texture->Unlock();
	}
	library.ReleaseFrame(m_pMovie);
	return true;
}

bool ACRIMoviePlayer::GetTextureUVs(TVector2& topLeft, TVector2& bottomRight)
{
	topLeft.x = 0.0f;
	topLeft.y = 0.0f;
	bottomRight.x = static_cast<float>(m_iMovieWidth) / static_cast<float>(m_iTextureWidth);
	bottomRight.y = static_cast<float>(m_iMovieHeight) / static_cast<float>(m_iTextureHeight);
	return false;
}

// Quirk `cri-convert`: it only makes the pixels red or opaque, depending on their format, and starts at the fifth one,
// so it writes four pixels behind the last one. Nothing calls it.
void ACRIMoviePlayer::ConvertARGBToRGBA(unsigned char* pixels, int width, int height)
{
	constexpr unsigned char VALUE[4] = {0xFF, 0, 0, 0};
	if (pixels == nullptr)
		return;
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x, pixels += 4)
			std::memcpy(pixels + 16, VALUE, sizeof(VALUE));
	}
}

void ACRIMoviePlayer::CRI_err_func(void*, char*)
{
}

TTextureResource* ACRIMoviePlayer::GetTexture()
{
	return m_pTexture;
}

int ACRIMoviePlayer::GetFrameBufferHeight()
{
	return m_iTextureHeight;
}

int ACRIMoviePlayer::GetFrameBufferWidth()
{
	return m_iTextureWidth;
}

unsigned char* ACRIMoviePlayer::GetFrameBufferBits()
{
	return nullptr;
}

bool ACRIMoviePlayer::FreeDolby()
{
	return false;
}

bool ACRIMoviePlayer::InitializeDolby()
{
	return false;
}

bool ACRIMoviePlayer::RenderToFrameBuffer()
{
	RenderToTexture(m_pTexture);
	return false;
}

bool ACRIMoviePlayer::IsMoviePlaying()
{
	return !m_bStopped;
}

bool ACRIMoviePlayer::FreeAudioResource()
{
	if (m_pSoundDevice != nullptr)
		GetLibrary().CloseSound(m_pSoundDevice);
	m_pSoundDevice = nullptr;
	return false;
}

bool ACRIMoviePlayer::FreeVideoResource()
{
	m_pTexture->DestroyResource();
	m_pTexture = nullptr;
	return false;
}

} // namespace Toshi
