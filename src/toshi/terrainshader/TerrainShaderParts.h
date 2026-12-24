#pragma once

// What the parts of the terrain shader (terrain, sky, water) share.

#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/renderd3d/Direct3D8.h"

#include <initializer_list>

namespace jpog::terrain
{

// Registers of the vertex shaders; see also the comments in TerrainGpuPrograms.h.
enum Constant : DWORD
{
	CONSTANT_PROJECTION = 0,
	CONSTANT_POSITION = 4, // high-end terrain
	CONSTANT_SCALE = 5,    // only y
	CONSTANT_COLOURS = 6,
	CONSTANT_TEXTURE0 = 8, // 2 registers each: from the world to the texture coordinates
	CONSTANT_TEXTURE1 = 10,
	CONSTANT_TEXTURE2 = 12,
	CONSTANT_MASK = 14,
	CONSTANT_MODEL_VIEW = 17,
	CONSTANT_CAMERA = 21,
	CONSTANT_SUN_DIRECTION = 22,
	CONSTANT_NUMBERS = 23, // 1, 1 / ln 2, 0
	CONSTANT_BETA = 24,
	CONSTANT_GROUND = 25, // how much light the ground reflects
	CONSTANT_HG = 26,
	CONSTANT_BETA_DASH_1 = 27,
	CONSTANT_BETA_DASH_2 = 28,
	CONSTANT_ONE_OVER_BETA = 29,
	CONSTANT_MULTS = 30, // of the extinction and the inscattering
	CONSTANT_SUN_COLOUR = 31,
	CONSTANT_WATER_FADE = 32,
	CONSTANT_AIR = 33, // (distance - x) * y
	CONSTANT_EXP = 34, // of the approximation of exp
	CONSTANT_HORIZON = 35,
	CONSTANT_FAR_FADE = 36,
	CONSTANT_HEIGHT_FADE = 37,
	CONSTANT_UP = 95,
};

// The heights of high-end vertices are bytes, and count from here. Up is negative.
inline constexpr float SEA_LEVEL = 16.0f;
inline constexpr float HEIGHT_SCALE = -31.875f;

// While it is on, everything is drawn onto the texture that the water reflects.
inline bool g_bRenderingEnvMap = false;
// The terrain has been drawn since the last flush, so the water has to be too.
inline bool g_bTerrainDrawn = false;
// Of the last time the sky was drawn.
inline Toshi::TMatrix44 g_oWorldView;
inline Toshi::TMatrix44 g_oViewWorld;

// The rotations and scales of the three volume textures, so that the repetition doesn't show.
struct TextureRotation
{
	float fX;
	float fY;
};
inline constexpr TextureRotation TEXTURE_ROTATIONS[] = {
    {0.0261974f, 0.0127645f}, {-0.006987575f, 0.0428245f}, {0.375031f, 0.561457f}};
void SetTextureRotations(IDirect3DDevice8* device);

struct StageState
{
	DWORD uiStage;
	DWORD uiState;
	DWORD uiValue;
};
void SetStageStates(IDirect3DDevice8* device, std::initializer_list<StageState> states);

struct RenderState
{
	DWORD uiState;
	DWORD uiValue;
};
void SetRenderStates(IDirect3DDevice8* device, std::initializer_list<RenderState> states);

template <class T> void SafeRelease(T*& object)
{
	if (object != nullptr)
		object->Release();
	object = nullptr;
}

// Loads a DDS or TGA file. False if there is none.
bool LoadTexture(IDirect3DDevice8* device, const char* fileName, IDirect3DTexture8*& texture);
// The textures that RenderToTexture leaves out quarters of a mesh with.
void LoadMasks(IDirect3DDevice8* device);
void ReleaseMasks();

} // namespace jpog::terrain
