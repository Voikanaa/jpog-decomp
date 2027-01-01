// The sound device of the movies in jpog.exe.

#include "game/AApplication.h"
#include "game/ARootTask.h"
#include "game/BinkApi.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

// clang-format off: each needs the one before it
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
// clang-format on

#include <cstdint>

void* jpog::OpenMovieSound()
{
	IDirectSound* device = nullptr;
	if (FAILED(DirectSoundCreate(nullptr, &device, nullptr)))
		return nullptr;
	auto* renderer = static_cast<Toshi::TRenderD3DInterface*>(Toshi::TRenderInterface::GetInterface());
	device->SetCooperativeLevel(renderer->GetMSWindow()->GetHWND(), DSSCL_PRIORITY);
	BinkSetSoundSystem(BinkOpenDirectSound, static_cast<unsigned int>(reinterpret_cast<std::uintptr_t>(device)));
	return device;
}

void jpog::CloseMovieSound(void* device)
{
	static_cast<IDirectSound*>(device)->Release();
}
